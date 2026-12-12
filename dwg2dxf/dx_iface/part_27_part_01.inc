
template<typename Context>
dx_iface::LegacyBlockRecordAppIdResult dx_iface::indexLegacyBlockRecordAppIdProviders(
        Context& context,std::array<LegacyBlockRecordAppIdCandidate,4>& providerCandidates) {
    using Source=DRW_DxfIdentitySource;
    using Result=LegacyBlockRecordAppIdResult;
    auto& census=std::get<0>(context);auto& whole=std::get<1>(context);
    auto& index=std::get<2>(context);auto& tablesSection=std::get<3>(context);
    auto& appIdTableIndex=std::get<4>(context);auto& tableHandle=std::get<5>(context);
    auto& ownerNames=std::get<6>(context);auto& appIdNames=std::get<7>(context);
    auto& work=std::get<8>(context);auto& workLimit=std::get<9>(context);
    auto& pay=std::get<10>(context);auto& parseHandle=std::get<11>(context);
    auto& validName=std::get<12>(context);
    std::size_t rowCount=0u;
    for(const auto& record:census.records) {
        if(record.section!=tablesSection||record.table!=appIdTableIndex)continue;
        if(record.kind==Source::Kind::TableRecord) {
            if(!dx_legacy_identity_join::sameName(record.name,"APPID"))return Result::Rejected;
            ++rowCount;
        }
    }
    if(!rowCount)return Result::Rejected;
    if(!pay(rowCount,128u,work,workLimit))return Result::Failed;

    for(std::size_t recordIndex=0u;recordIndex<census.records.size();++recordIndex) {
        const auto& record=census.records[recordIndex];
        if(record.section!=tablesSection||record.table!=appIdTableIndex
            ||record.kind!=Source::Kind::TableRecord)continue;
        if(!record.marker.ordinal||record.endMarker.ordinal<=record.marker.ordinal
            ||record.endMarker.ordinal>whole.fieldCount())return Result::Rejected;
        const auto first=record.marker.ordinal-1u,last=record.endMarker.ordinal-1u;
        if(last>=whole.fieldCount()||!pay(last-first+1u,64u,work,workLimit))return Result::Failed;
        const auto opening=whole.field(first),closing=whole.field(last);
        if(!whole.bounds(opening)||opening.code!=0||opening.kind!=DxfReadRecordView::Text
            ||whole.value(opening)!="APPID"||opening.ordinal!=record.marker.ordinal
            ||opening.begin!=record.marker.beginOffset||opening.end!=record.marker.endOffset
            ||!whole.bounds(closing)||closing.code!=0||closing.ordinal!=record.endMarker.ordinal
            ||closing.begin!=record.endMarker.beginOffset||closing.end!=record.endMarker.endOffset)
            return Result::Rejected;
        unsigned nesting=0u,selfCount=0u,ownerCount=0u,nameCount=0u;
        bool body=false,xdata=false;std::uint32_t selfHandle=0u,owner=0u;
        std::string_view name;std::size_t priorEnd=opening.end;
        for(std::size_t fieldIndex=first+1u;fieldIndex<last;++fieldIndex) {
            const auto field=whole.field(fieldIndex);
            if(!whole.bounds(field)||field.ordinal!=fieldIndex+1u||field.begin!=priorEnd
                ||field.end<=field.begin||field.code==0)return Result::Rejected;
            priorEnd=field.end;
            if(!pay(field.valueSize,2u,work,workLimit)||!pay(field.rawSize,2u,work,workLimit))
                return Result::Failed;
            if(field.ignored) {if(field.code!=999)return Result::Rejected;continue;}
            if(field.code==102) {
                if(xdata||field.kind!=DxfReadRecordView::Text)return Result::Rejected;
                const auto marker=whole.value(field);
                if(marker=="}") {if(!nesting)return Result::Rejected;--nesting;}
                else if(!marker.empty()&&marker.front()=='{') {
                    if(++nesting>DRW::kMaxDxfApplicationGroupNesting)return Result::Rejected;
                } else return Result::Rejected;
                continue;
            }
            if(nesting)continue;
            if(field.code>=1000) {xdata=true;continue;}
            if(xdata)return Result::Rejected;
            if(field.code==100) {
                if(field.kind!=DxfReadRecordView::Text)return Result::Rejected;
                const auto subclass=whole.value(field);
                if(!pay(subclass.size(),2u,work,workLimit))return Result::Failed;
                if(subclass=="AcDbRegAppTableRecord") {if(body)return Result::Rejected;body=true;}
                else if(body)return Result::Rejected;
                continue;
            }
            if(field.code==5||field.code==330) {
                if(body||field.kind!=DxfReadRecordView::Text)return Result::Rejected;
                const auto spelling=whole.value(field);std::uint32_t handle=0u;
                if(!pay(spelling.size(),2u,work,workLimit))return Result::Failed;
                if(!parseHandle(spelling,handle))return Result::Rejected;
                if(field.code==5) {if(++selfCount!=1u)return Result::Rejected;selfHandle=handle;}
                else {if(++ownerCount!=1u)return Result::Rejected;owner=handle;}
                continue;
            }
            if(field.code==2) {
                if(!body||++nameCount!=1u||field.kind!=DxfReadRecordView::Text)
                    return Result::Rejected;
                name=whole.value(field);
                if(!pay(name.size(),4u,work,workLimit)||!validName(name))return Result::Rejected;
            }
        }
        if(priorEnd!=closing.begin||nesting||!body||selfCount!=1u||ownerCount!=1u
            ||owner!=tableHandle||nameCount!=1u
            ||dx_legacy_identity_join::record(census,index,selfHandle,Source::Kind::TableRecord,
                Source::Section::Tables,"APPID",1u)!=&record)return Result::Rejected;
        for(std::size_t i=0u;i<appIdNames;++i) {
            if(!dx_legacy_block_record_source::sameAsciiName(name,ownerNames[i]))continue;
            ++providerCandidates[i].matches;
            providerCandidates[i].record=recordIndex;
            providerCandidates[i].handle=selfHandle;
        }
    }
    for(std::size_t i=0u;i<appIdNames;++i)
        if(providerCandidates[i].matches!=1u||!providerCandidates[i].handle
            ||providerCandidates[i].record==Source::NoIndex)return Result::Rejected;

    return Result::Matched;
}

// Bind one selected AC1018 BLOCK_RECORD EED APPID name to its original APPID
// table row. This is a source/role join only; it does not authorize replay,
// graph closure, output or semantic support.
dx_iface::LegacyBlockRecordAppIdResult dx_iface::legacyBlockRecordAppIdSource(
        const dx_data& data,std::uint32_t ownerHandle,std::size_t workLimit,
        std::size_t bytesLimit,
        std::shared_ptr<const dx_data::TableDxfSourceCapture::LegacyBlockRecordAppIdJoin>& output) noexcept {
    using Source=DRW_DxfIdentitySource;
    using Capture=dx_data::TableDxfSourceCapture;
    using Join=Capture::LegacyBlockRecordAppIdJoin;
    using Result=LegacyBlockRecordAppIdResult;
    output.reset();
    try {
        const auto& capture=data.m_tableDxfSource;
        if(capture.version!=DRW::AC1018||!capture.legacyIdentityObservation
            ||!capture.wholeInput||!capture.wholeInput->source)return Result::NotSelected;
        const auto same=[](const auto& a,const auto& b) noexcept {
            return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
        };
        const auto sameContext=[](const Capture::EntitiesReadContext& a,
                                  const Capture::EntitiesReadContext& b) noexcept {
            return a.captured&&b.captured
                &&std::tie(a.sourceVersion,a.codecVersion,a.codecCodePage,a.declaration,a.hasDeclaration,
                    a.compatibilityProfile,a.textEncoding,a.codePagePolicy,a.applyExtrusion,a.binary)
                  ==std::tie(b.sourceVersion,b.codecVersion,b.codecCodePage,b.declaration,b.hasDeclaration,
                    b.compatibilityProfile,b.textEncoding,b.codePagePolicy,b.applyExtrusion,b.binary);
        };
        const auto pay=[](std::size_t n,std::size_t unit,std::size_t& used,std::size_t cap) noexcept {
            if(unit&&n>cap/unit)return false;
            const auto amount=n*unit;
            if(used>cap||amount>cap-used)return false;
            used+=amount;return true;
        };
        const auto parseHandle=[](std::string_view text,std::uint32_t& out) noexcept {
            if(text.empty()||text.size()>16u)return false;
            std::uint64_t value=0u;
            const auto parsed=std::from_chars(text.data(),text.data()+text.size(),value,16);
            if(parsed.ec!=std::errc{}||parsed.ptr!=text.data()+text.size()
                ||!value||value>UINT32_MAX)return false;
            out=static_cast<std::uint32_t>(value);return true;
        };
        const auto validName=[](std::string_view text) noexcept {
            if(text.empty()||text.size()>255u)return false;
            for(const unsigned char c:text)if(c<=32u||c>=127u||c=='\\')return false;
            return true;
        };
        const auto text=[](const DRW_Variant& value) noexcept {
            return value.type()==DRW_Variant::STRING&&value.content.s
                ?std::string_view(*value.content.s):std::string_view{};
        };

        const auto& identity=capture.legacyIdentityObservation;
        const auto& wholeInput=capture.wholeInput;
        if(!identity||!identity->source||!identity->context||!wholeInput||!wholeInput->source)
            return Result::Failed;
        const auto& census=*identity->source;
        const auto& whole=*wholeInput->source;
        if(!same(identity,capture.legacyIdentityObservationOwner)||!identity->source||!identity->context
            ||!same(identity->source,capture.legacyIdentitySourceOwner)||!identity->deliveryTicket
            ||!capture.legacyIdentityContextSnapshot
            ||!sameContext(*identity->context,*capture.legacyIdentityContextSnapshot)
            ||identity->container!=&data||identity->generation!=capture.generation
            ||capture.generation!=data.importGeneration||identity->containerId!=data.m_entitiesContainerIdentity.value
            ||identity->source->status!=Source::Status::Complete||identity->source->version!=DRW::AC1018
            ||identity->source->binary!=whole.binary()
            ||!wholeInput->source||!same(wholeInput, capture.wholeInputOwner)
            ||!same(wholeInput->source,capture.wholeSourceOwner)||wholeInput->container!=&data
            ||wholeInput->generation!=capture.generation||wholeInput->containerId!=identity->containerId
            ||!wholeInput->codec||!sameContext(*identity->context,wholeInput->context)
            ||whole.state()!=WholeSourceV2::State::ThroughEof||whole.version()!=DRW::AC1018
            ||!capture.wholeSelected||!capture.wholePending||!capture.wholeFinished||capture.wholeFailed
            ||!capture.successful||!capture.closed||capture.contextFailed||capture.structuralCaptureFailed
            ||capture.resourceCaptureFailed||capture.resourceProofCaptureFailed||capture.legacyIdentityCaptureFailed)
            return Result::Failed;

        const auto ownerInput=capture.structuralInputs.find(ownerHandle);
        const auto ownerResource=capture.resources.find(ownerHandle);
        if(ownerInput==capture.structuralInputs.end()||!ownerInput->second
            ||ownerResource==capture.resources.end()
            ||ownerResource->second.family!=dx_tableResourceFamily::BlockRecord
            ||!ownerResource->second.model||!ownerResource->second.raw)return Result::Rejected;
        const auto ownerStructural=ownerInput->second;
        const auto ownerModel=std::dynamic_pointer_cast<const DRW_Block_Record>(ownerResource->second.model);
        const auto& ownerRaw=ownerResource->second.raw;
        if(!ownerModel||!same(ownerStructural->model,ownerResource->second.model)
            ||!same(ownerStructural->raw,ownerRaw)||!ownerStructural->paired
            ||!ownerStructural->legacyBlockRecordReplayMatched
            ||!ownerStructural->legacyBlockRecordProfile.complete()
            ||ownerStructural->kind!=dxfRW::DxfStructuralSourceView::Kind::BlockRecord
            ||ownerStructural->container!=&data||ownerStructural->generation!=capture.generation
            ||ownerStructural->containerId!=identity->containerId||!ownerStructural->context
            ||!sameContext(*identity->context,*ownerStructural->context)
            ||ownerRaw->name!="BLOCK_RECORD"||ownerRaw->m_version!=DRW::AC1018
            ||ownerRaw->hasRawValues==whole.binary()||ownerRaw->handle!=ownerHandle
            ||ownerModel->tType!=DRW::BLOCK_RECORD||ownerModel->handle!=ownerHandle
            ||ownerModel->parentHandle!=ownerRaw->parentHandle)return Result::Rejected;

        std::array<std::size_t,4> ownerNameGroups{{Source::NoIndex,Source::NoIndex,Source::NoIndex,Source::NoIndex}};
        std::array<std::string_view,4> ownerNames{};
        std::size_t appIdNames=0u;
        std::size_t xdataObjectIdGroup=Source::NoIndex;
        std::uint32_t xdataObjectIdHandle=0u;
        for(const auto& span:ownerStructural->legacyBlockRecordProfile.spans) {
            if(span.role==dx_legacy_block_record_source::Role::AppIdName) {
                if(appIdNames==ownerNameGroups.size()||span.code!=1001
                    ||span.index>=ownerRaw->groups.size())return Result::Rejected;
                const auto name=text(ownerRaw->groups[span.index]);
                if(!validName(name))return Result::Rejected;
                for(std::size_t i=0u;i<appIdNames;++i)
                    if(dx_legacy_block_record_source::sameAsciiName(name,ownerNames[i]))
                        return Result::Rejected;
                ownerNameGroups[appIdNames]=span.index;
                ownerNames[appIdNames]=name;
                ++appIdNames;
            } else if(span.role==dx_legacy_block_record_source::Role::XdataObjectId) {
                if(xdataObjectIdGroup!=Source::NoIndex||span.code!=1005||!span.handle
                    ||span.index>=ownerRaw->groups.size())return Result::Rejected;
                std::uint32_t rawHandle=0u;
                if(!parseHandle(text(ownerRaw->groups[span.index]),rawHandle)||rawHandle!=span.handle)
                    return Result::Rejected;
                xdataObjectIdGroup=span.index;xdataObjectIdHandle=span.handle;
            }
        }
        if(!appIdNames)return Result::NotSelected;
        if(xdataObjectIdGroup!=Source::NoIndex
            &&(appIdNames!=1u
                ||!dx_legacy_block_record_source::sameAsciiName(ownerNames[0],"AcDbBlockRepBTag")))
            return Result::NotSelected;

        std::size_t bytes=0u,work=0u,depth=8u;
        for(auto n=census.candidates.size();n;n>>=1u)++depth;
        if(!pay(census.sections.size(),256u,work,workLimit)
            ||!pay(census.records.size(),256u,work,workLimit)
            ||!pay(census.candidates.size(),128u*depth,work,workLimit)
            ||!pay(whole.fieldCount(),8u,work,workLimit)
            ||!pay(census.candidates.size(),sizeof(std::pair<const std::uint64_t,dx_legacy_identity_join::Hit>)+12u*sizeof(void*),bytes,bytesLimit)
            ||!pay(census.records.size(),sizeof(std::uint8_t),bytes,bytesLimit)
            ||!pay(ownerStructural->legacyBlockRecordProfile.spans.size(),sizeof(dx_legacy_block_record_source::Span),bytes,bytesLimit)
            ||!pay(ownerRaw->groups.size(),64u*appIdNames,work,workLimit))return Result::Failed;
        for(const auto& candidate:census.candidates)
            if(!pay(candidate.lexeme.size(),4u,work,workLimit)
                ||!pay(candidate.rawValue.size(),2u,work,workLimit))return Result::Failed;
        for(const auto& group:ownerRaw->groups)if(group.type()==DRW_Variant::STRING&&group.content.s
            &&!pay(group.content.s->size(),4u,work,workLimit))return Result::Failed;

        dx_legacy_identity_join::Index index;
        if(!dx_legacy_identity_join::buildIndex(census,index))return Result::Failed;
        const auto* ownerRecord=dx_legacy_identity_join::record(census,index,ownerHandle,
            Source::Kind::TableRecord,Source::Section::Tables,"BLOCK_RECORD",0u);
        if(!ownerRecord||ownerRecord->table>=census.records.size())return Result::Rejected;
        const auto& ownerTable=census.records[ownerRecord->table];
        if(ownerTable.kind!=Source::Kind::TableControl||ownerTable.section!=ownerRecord->section
            ||!dx_legacy_identity_join::sameName(ownerTable.tableName,"BLOCK_RECORD")
            ||!wholeDxfSourceRecordMatchesRaw(whole,*ownerRecord,DRW::AC1018,*ownerRaw))
            return Result::Rejected;
        std::array<WholeSourceV2::Field,4> ownerNameFields{};
        for(std::size_t i=0u;i<appIdNames;++i) {
            if(!wholeDxfSourceRecordMatchesRaw(whole,*ownerRecord,DRW::AC1018,*ownerRaw,
                    ownerNameGroups[i],&ownerNameFields[i])
                ||ownerNameFields[i].code!=1001||whole.value(ownerNameFields[i])!=ownerNames[i])
                return Result::Rejected;
        }
        std::size_t liveOwnerCount=0u;const DRW_Block_Record* liveOwner=nullptr;
        for(const auto& item:data.blockRecords)if(item.handle==ownerHandle) {++liveOwnerCount;liveOwner=&item;}
        if(liveOwnerCount!=1u||!liveOwner||!blockRecordSourceEqual(*ownerModel,*liveOwner,DRW::AC1018))
            return Result::Rejected;

        Join::XdataObjectId xdataObjectId;
        if(xdataObjectIdGroup!=Source::NoIndex) {
            std::uint32_t blockRecordTableHandle=0u;
            for(const auto& id:index.ids)if(id.second.record==ownerRecord->table) {
                if(id.second.ambiguous||!id.first||id.first>UINT32_MAX||blockRecordTableHandle)
                    return Result::Rejected;
                blockRecordTableHandle=static_cast<std::uint32_t>(id.first);
            }
            if(!blockRecordTableHandle||ownerRaw->parentHandle!=blockRecordTableHandle
                ||dx_legacy_identity_join::record(census,index,blockRecordTableHandle,
                    Source::Kind::TableControl,Source::Section::Tables,"TABLE",0u)!=&ownerTable)
                return Result::Rejected;
            WholeSourceV2::Field xdataObjectIdField{};
            if(!wholeDxfSourceRecordMatchesRaw(whole,*ownerRecord,DRW::AC1018,*ownerRaw,
                    xdataObjectIdGroup,&xdataObjectIdField)
                ||xdataObjectIdField.code!=1005
                ||whole.value(xdataObjectIdField)!=text(ownerRaw->groups[xdataObjectIdGroup]))
                return Result::Rejected;

            const auto* targetRecord=dx_legacy_identity_join::record(census,index,xdataObjectIdHandle,
                Source::Kind::TableRecord,Source::Section::Tables,"BLOCK_RECORD",0u);
            if(!targetRecord||targetRecord->table!=ownerRecord->table)return Result::Rejected;
            const auto targetRecordIndex=static_cast<std::size_t>(targetRecord-census.records.data());
            const auto targetResource=capture.resources.find(xdataObjectIdHandle);
            const auto targetStructuralIt=capture.structuralInputs.find(xdataObjectIdHandle);
            if(targetResource==capture.resources.end()
                ||targetResource->second.family!=dx_tableResourceFamily::BlockRecord
                ||targetResource->second.awaitingSymbol||targetResource->second.invalidName
                ||targetResource->second.ambiguousName||!targetResource->second.model
                ||!targetResource->second.raw||targetStructuralIt==capture.structuralInputs.end()
                ||!targetStructuralIt->second)return Result::Rejected;
            const auto targetStructural=targetStructuralIt->second;
            const auto targetModel=std::dynamic_pointer_cast<const DRW_Block_Record>(targetResource->second.model);
            const auto& targetRaw=targetResource->second.raw;
            std::size_t targetRawBytes=0u,targetModelBytes=0u,targetItems=0u;
            if(!targetModel||!estimateRawDxfObjectBytes(*targetRaw,targetRawBytes)
                ||!estimateBlockRecordTypedBytes(*targetModel,targetModelBytes,targetItems)
                ||!pay(targetRaw->groups.size(),64u,work,workLimit)
                ||!pay(targetRawBytes,8u,work,workLimit)
                ||!pay(targetModelBytes,4u,work,workLimit)
                ||!pay(targetRawBytes,8u,bytes,bytesLimit)
                ||!pay(targetModelBytes,2u,bytes,bytesLimit))return Result::Failed;
            if(targetStructural->kind!=dxfRW::DxfStructuralSourceView::Kind::BlockRecord
                ||!targetStructural->paired||targetStructural->container!=&data
                ||targetStructural->generation!=capture.generation
                ||targetStructural->containerId!=identity->containerId||!targetStructural->context
                ||!sameContext(*identity->context,*targetStructural->context)
                ||!same(targetStructural->model,targetResource->second.model)
                ||!same(targetStructural->raw,targetRaw)
                ||targetRaw->name!="BLOCK_RECORD"||targetRaw->m_version!=DRW::AC1018
                ||targetRaw->hasRawValues==whole.binary()||targetRaw->handle!=xdataObjectIdHandle
                ||targetRaw->parentHandle!=blockRecordTableHandle
                ||targetModel->tType!=DRW::BLOCK_RECORD||targetModel->handle!=xdataObjectIdHandle
                ||targetModel->parentHandle!=blockRecordTableHandle
                ||!wholeDxfSourceRecordMatchesRaw(whole,*targetRecord,DRW::AC1018,*targetRaw))
                return Result::Rejected;
            std::size_t targetNameGroup=Source::NoIndex;
            for(std::size_t groupIndex=0u;groupIndex<targetRaw->groups.size();++groupIndex) {
                const auto& group=targetRaw->groups[groupIndex];
                if(group.code()!=2)continue;
                if(targetNameGroup!=Source::NoIndex||group.type()!=DRW_Variant::STRING||!group.content.s
                    ||!validName(*group.content.s))return Result::Rejected;
                targetNameGroup=groupIndex;
            }
            if(targetNameGroup==Source::NoIndex
                ||*targetRaw->groups[targetNameGroup].content.s!=targetModel->name)return Result::Rejected;
            WholeSourceV2::Field targetNameField{};
            if(!wholeDxfSourceRecordMatchesRaw(whole,*targetRecord,DRW::AC1018,*targetRaw,
                    targetNameGroup,&targetNameField)
                ||targetNameField.code!=2
                ||whole.value(targetNameField)!=*targetRaw->groups[targetNameGroup].content.s)
                return Result::Rejected;
            std::size_t liveTargetCount=0u;const DRW_Block_Record* liveTarget=nullptr;
            for(const auto& item:data.blockRecords)if(item.handle==xdataObjectIdHandle) {
                ++liveTargetCount;liveTarget=&item;
            }
            if(liveTargetCount!=1u||!liveTarget
                ||!blockRecordSourceEqual(*targetModel,*liveTarget,DRW::AC1018))return Result::Rejected;
            xdataObjectId.targetModel=targetResource->second.model;
            xdataObjectId.targetRaw=targetRaw;xdataObjectId.targetStructural=targetStructural;
            xdataObjectId.ownerGroup=xdataObjectIdGroup;xdataObjectId.targetRecord=targetRecordIndex;
            xdataObjectId.targetNameGroup=targetNameGroup;
            xdataObjectId.ownerOrdinal=xdataObjectIdField.ordinal;
            xdataObjectId.ownerBegin=xdataObjectIdField.begin;xdataObjectId.ownerEnd=xdataObjectIdField.end;
            xdataObjectId.targetNameOrdinal=targetNameField.ordinal;
            xdataObjectId.targetNameBegin=targetNameField.begin;xdataObjectId.targetNameEnd=targetNameField.end;
            xdataObjectId.handle=xdataObjectIdHandle;xdataObjectId.tableHandle=blockRecordTableHandle;
        }

        std::size_t tablesSections=0u,tablesSection=Source::NoIndex,appIdTableIndex=Source::NoIndex;
        for(std::size_t i=0u;i<census.sections.size();++i)
            if(census.sections[i].kind==Source::Section::Tables) {++tablesSections;tablesSection=i;}
        if(tablesSections!=1u)return Result::Rejected;
        for(std::size_t i=0u;i<census.records.size();++i) {
            const auto& record=census.records[i];
            if(record.kind==Source::Kind::TableControl&&record.section==tablesSection
                &&dx_legacy_identity_join::sameName(record.tableName,"APPID")) {
                if(appIdTableIndex!=Source::NoIndex)return Result::Rejected;
                appIdTableIndex=i;
            }
        }
        if(appIdTableIndex==Source::NoIndex)return Result::Rejected;
        const auto& appIdTable=census.records[appIdTableIndex];
        std::uint32_t tableHandle=0u;
        for(const auto& id:index.ids)if(id.second.record==appIdTableIndex) {
            if(id.second.ambiguous||id.first==0u||id.first>UINT32_MAX||tableHandle)
                return Result::Rejected;
            tableHandle=static_cast<std::uint32_t>(id.first);
        }
        if(!tableHandle||dx_legacy_identity_join::record(census,index,tableHandle,
            Source::Kind::TableControl,Source::Section::Tables,"TABLE",0u)!=&appIdTable)
            return Result::Rejected;

        std::array<LegacyBlockRecordAppIdCandidate,4> providerCandidates{};
        auto providerContext=std::tie(census,whole,index,tablesSection,appIdTableIndex,tableHandle,
            ownerNames,appIdNames,work,workLimit,pay,parseHandle,validName);
        const Result providerResult=indexLegacyBlockRecordAppIdProviders(
            providerContext,providerCandidates);
        if(providerResult!=Result::Matched)return providerResult;

        std::array<Capture::LegacyBlockRecordAppIdProvider,4> providers{};
        for(std::size_t i=0u;i<appIdNames;++i) {
            const auto providerHandle=providerCandidates[i].handle;
            const auto providerRecordIndex=providerCandidates[i].record;
            const auto resource=capture.resources.find(providerHandle);
            if(resource==capture.resources.end()||resource->second.family!=dx_tableResourceFamily::AppId
                ||resource->second.awaitingSymbol||resource->second.invalidName||resource->second.ambiguousName
                ||!resource->second.model||!resource->second.raw)return Result::Rejected;
            const auto providerModel=std::dynamic_pointer_cast<const DRW_AppId>(resource->second.model);
            const auto& providerRaw=resource->second.raw;
            const auto& providerIdentity=census.records[providerRecordIndex];
            std::size_t rawBytes=0u,modelBytes=0u,items=0u;
            if(!providerModel||!estimateRawDxfObjectBytes(*providerRaw,rawBytes)
                ||!estimateAppIdTypedBytes(*providerModel,modelBytes,items)
                ||!pay(providerRaw->groups.size(),64u,work,workLimit)
                ||!pay(rawBytes,8u,work,workLimit)||!pay(modelBytes,4u,work,workLimit)
                ||!pay(rawBytes,8u,bytes,bytesLimit)||!pay(modelBytes,2u,bytes,bytesLimit))
                return Result::Failed;
            std::size_t providerNameGroup=Source::NoIndex;
            for(std::size_t groupIndex=0u;groupIndex<providerRaw->groups.size();++groupIndex) {
                const auto& group=providerRaw->groups[groupIndex];
                if(group.code()!=2)continue;
                if(providerNameGroup!=Source::NoIndex||group.type()!=DRW_Variant::STRING||!group.content.s
                    ||!dx_legacy_block_record_source::sameAsciiName(*group.content.s,ownerNames[i]))
                    return Result::Rejected;
                providerNameGroup=groupIndex;
            }
            WholeSourceV2::Field providerNameField{};
            if(providerRaw->name!="APPID"||providerRaw->m_version!=DRW::AC1018
                ||providerRaw->hasRawValues==whole.binary()||providerRaw->handle!=providerHandle
                ||providerRaw->parentHandle!=tableHandle||providerModel->tType!=DRW::APPID
                ||providerModel->handle!=providerHandle||providerModel->parentHandle!=tableHandle
                ||providerNameGroup==Source::NoIndex
                ||providerModel->name!=*providerRaw->groups[providerNameGroup].content.s
                ||!dx_legacy_block_record_source::sameAsciiName(providerModel->name,ownerNames[i])
                ||!wholeDxfSourceRecordMatchesRaw(whole,providerIdentity,DRW::AC1018,*providerRaw,
                    providerNameGroup,&providerNameField)
                ||providerNameField.code!=2
                ||whole.value(providerNameField)!=*providerRaw->groups[providerNameGroup].content.s)
                return Result::Rejected;
            std::size_t liveProviderCount=0u;const DRW_AppId* liveProvider=nullptr;
            for(const auto& item:data.appIds)if(item.handle==providerHandle) {++liveProviderCount;liveProvider=&item;}
            if(liveProviderCount!=1u||!liveProvider
                ||!standardDwgCommonEqual(*providerModel,*liveProvider,DRW::AC1018)
                ||providerModel->unknown71!=liveProvider->unknown71
                ||!providerModel->sameDwgNameSource(*liveProvider))return Result::Rejected;

            std::string body;
            const std::size_t readerRetainedLimit=bytesLimit-bytes;
            if(!tableResourceSourceBody(*providerRaw,readerRetainedLimit,body))return Result::Failed;
            dxfRW::DxfObjectsWriteView view{};view.bytes=body;view.version=DRW::AC1018;
            view.binary=!providerRaw->hasRawValues;view.codePage=wholeInput->context.codecCodePage;
            view.compatibilityProfile=wholeInput->context.compatibilityProfile;
            dx_standard_output::InputBuffer buffer(body);std::istream input(&buffer);
            auto budget=std::make_shared<DxfReadRetainedBudget>(readerRetainedLimit);
            auto reader=dx_standard_output::readerFor(input,view,budget);
            if(!reader)return Result::Failed;
            reader->setDxfTextEncoding(wholeInput->context.textEncoding);
            reader->setDxfCodePagePolicy(wholeInput->context.codePagePolicy);
            reader->setSemanticStringMode(true);
            reader->setRecordBudget(providerRaw->groups.size());
            reader->setTypedVariantNodeBudget(workLimit-work);
            reader->setDecodeWorkBudget(workLimit-work);
            struct Replay:DRW_AppId {using DRW_AppId::parseCode;using DRW_AppId::validateDxf;};
            Replay parsed;int code=0;bool decoded=true;
            while(buffer.position()<body.size())
                if(!reader->readRec(&code)||code==0||!parsed.parseCode(code,reader)) {decoded=false;break;}
            const auto decodeWork=reader->decodeWorkCount();
            if(!pay(decodeWork,1u,work,workLimit)||budget->exceeded()||reader->recordBudgetExceeded()
                ||reader->tokenByteBudgetExceeded()||reader->inputByteBudgetExceeded()
                ||reader->decodeWorkBudgetExceeded()||reader->typedVariantNodeBudgetExceeded()
                ||!decoded||reader->recordCount()!=providerRaw->groups.size()||!parsed.validateDxf()
                ||!standardDwgCommonEqual(parsed,*providerModel,DRW::AC1018)
                ||parsed.unknown71!=providerModel->unknown71
                ||!parsed.sameDwgNameSource(*providerModel))return Result::Rejected;

            auto& provider=providers[i];
            provider.model=resource->second.model;provider.raw=providerRaw;
            provider.ownerNameGroup=ownerNameGroups[i];provider.providerRecord=providerRecordIndex;
            provider.providerNameGroup=providerNameGroup;provider.handle=providerHandle;
            provider.ownerNameOrdinal=ownerNameFields[i].ordinal;
            provider.ownerNameBegin=ownerNameFields[i].begin;
            provider.ownerNameEnd=ownerNameFields[i].end;
            provider.providerNameOrdinal=providerNameField.ordinal;
            provider.providerNameBegin=providerNameField.begin;
            provider.providerNameEnd=providerNameField.end;
        }

        if(!pay(sizeof(Join)+sizeof(std::pair<const std::uint32_t,
                std::shared_ptr<const Join>>)+12u*sizeof(void*),1u,bytes,bytesLimit))
            return Result::Failed;
        auto joined=std::make_shared<Join>();joined->identity=identity;joined->wholeInput=wholeInput;
        joined->ownerStructural=ownerStructural;
        joined->ownerRecord=static_cast<std::size_t>(ownerRecord-census.records.data());
        joined->tableRecord=appIdTableIndex;joined->ownerHandle=ownerHandle;
        joined->tableHandle=tableHandle;joined->providerCount=appIdNames;joined->providers=std::move(providers);
        joined->hasXdataObjectId=xdataObjectIdGroup!=Source::NoIndex;
        if(joined->hasXdataObjectId)joined->xdataObjectId=std::move(xdataObjectId);
        joined->providerHandle=joined->providers[0].handle;
        for(std::size_t i=0u;i<appIdNames;++i)
            if(dx_legacy_block_record_source::sameAsciiName(ownerNames[i],"ACAD"))
                joined->providerHandle=joined->providers[i].handle;
        joined->retainedBytes=bytes;joined->work=work;
        output=std::move(joined);return Result::Matched;
    } catch(...) {output.reset();return Result::Failed;}
}

void dx_iface::finishLegacyBlockRecordAppIdJoins(dx_data& data) noexcept {
    using Capture=dx_data::TableDxfSourceCapture;
    auto& source=data.m_tableDxfSource;
    if(source.version!=DRW::AC1018||!source.legacyIdentityObservation
        ||source.legacyIdentityCaptureFailed||!source.wholeInput||!source.wholeInput->source)return;
    source.legacyBlockRecordAppIdJoins.clear();
    source.legacyBlockRecordAppIdBytes=source.legacyBlockRecordAppIdWork=0u;
    const auto fail=[&]() noexcept {
        source.legacyBlockRecordAppIdCaptureFailed=true;
        source.legacyBlockRecordAppIdJoins.clear();
        source.legacyBlockRecordAppIdBytes=source.legacyBlockRecordAppIdWork=0u;
    };
    try {
        std::size_t enumerationWork=0u;
        if(!addAssociativeSlotBytes(source.structuralInputs.size(),128u,enumerationWork)
            ||enumerationWork>source.maxLegacyBlockRecordAppIdWork) {fail();return;}
        for(const auto& item:source.structuralInputs)if(item.second
            &&item.second->kind==dxfRW::DxfStructuralSourceView::Kind::BlockRecord
            &&item.second->legacyBlockRecordProfile.complete()) {
            if(!addAssociativeSlotBytes(item.second->legacyBlockRecordProfile.spans.size(),32u,enumerationWork)
                ||enumerationWork>source.maxLegacyBlockRecordAppIdWork) {fail();return;}
        }
        source.legacyBlockRecordAppIdWork=enumerationWork;
        enum class SelectedProfile {SingleAcad,DynamicGuidAcad,BlockRepBTag,
            BlockRepBTagRepeatedTarget,DynamicBlockTargetAppIds};
        struct ProfileCandidate {std::size_t count;std::uint32_t owner;SelectedProfile profile;};
        std::uint32_t singleAcadOwner=0u,dynamicGuidAcadOwner=0u,blockRepBTagOwner=0u;
        std::uint32_t repeatedBlockRepBTagOwner=0u,dynamicTargetOwner=0u;
        std::size_t singleAcadProfiles=0u,dynamicGuidAcadProfiles=0u,blockRepBTagProfiles=0u;
        std::size_t repeatedBlockRepBTagProfiles=0u,dynamicTargetProfiles=0u;
        for(const auto& item:source.structuralInputs) {
            if(!item.second||item.second->kind!=dxfRW::DxfStructuralSourceView::Kind::BlockRecord
                ||!item.second->legacyBlockRecordProfile.complete())continue;
            const auto resource=source.resources.find(item.first);
            if(resource==source.resources.end()||!resource->second.raw)continue;
            std::array<std::string_view,4> names{};std::size_t nameCount=0u;
            std::string_view blockName;std::size_t blockNames=0u,xdataObjectIds=0u;
            std::uint32_t xdataObjectIdHandle=0u;
            for(const auto& span:item.second->legacyBlockRecordProfile.spans) {
                if(span.index>=resource->second.raw->groups.size()) {fail();return;}
                if(span.role==dx_legacy_block_record_source::Role::AppIdName) {
                    if(nameCount==names.size()) {fail();return;}
                    const auto& name=resource->second.raw->groups[span.index];
                    if(name.type()!=DRW_Variant::STRING||!name.content.s) {fail();return;}
                    names[nameCount++]=*name.content.s;
                } else if(span.role==dx_legacy_block_record_source::Role::BlockName) {
                    const auto& name=resource->second.raw->groups[span.index];
                    if(name.type()!=DRW_Variant::STRING||!name.content.s) {fail();return;}
                    blockName=*name.content.s;++blockNames;
                } else if(span.role==dx_legacy_block_record_source::Role::XdataObjectId) {
                    if(span.code!=1005||!span.handle) {fail();return;}
                    ++xdataObjectIds;xdataObjectIdHandle=span.handle;
                }
            }
            if(nameCount==1u&&dx_legacy_block_record_source::sameAsciiName(names[0],"ACAD")) {
                ++singleAcadProfiles;singleAcadOwner=item.first;
            } else if(nameCount==2u
                &&((dx_legacy_block_record_source::sameAsciiName(names[0],"ACAD")
                        &&dx_legacy_block_record_source::sameAsciiName(names[1],"AcDbDynamicBlockGUID"))
                    ||(dx_legacy_block_record_source::sameAsciiName(names[1],"ACAD")
                        &&dx_legacy_block_record_source::sameAsciiName(names[0],"AcDbDynamicBlockGUID")))) {
                ++dynamicGuidAcadProfiles;dynamicGuidAcadOwner=item.first;
            } else if(nameCount==1u&&blockNames==1u&&xdataObjectIds==1u
                &&dx_legacy_block_record_source::sameAsciiName(names[0],"AcDbBlockRepBTag")
                &&blockName=="*U18"&&xdataObjectIdHandle==0xA7Eu) {
                ++blockRepBTagProfiles;blockRepBTagOwner=item.first;
            } else if(nameCount==1u&&blockNames==1u&&xdataObjectIds==1u
                &&dx_legacy_block_record_source::sameAsciiName(names[0],"AcDbBlockRepBTag")
                &&blockName=="*U19"&&xdataObjectIdHandle==0xA7Eu) {
                ++repeatedBlockRepBTagProfiles;repeatedBlockRepBTagOwner=item.first;
            } else if(nameCount==4u&&blockNames==1u&&!xdataObjectIds&&blockName=="*U17"
                &&dx_legacy_block_record_source::sameAsciiName(names[0],"AcDbBlockRepETag")
                &&dx_legacy_block_record_source::sameAsciiName(names[1],"AcDbDynamicBlockTrueName")
                &&dx_legacy_block_record_source::sameAsciiName(names[2],"AcDbDynamicBlockGUID")
                &&dx_legacy_block_record_source::sameAsciiName(names[3],"ACAD")) {
                ++dynamicTargetProfiles;dynamicTargetOwner=item.first;
            }
        }
        const std::array<ProfileCandidate,5> selected{{
            {singleAcadProfiles,singleAcadOwner,SelectedProfile::SingleAcad},
            {dynamicGuidAcadProfiles,dynamicGuidAcadOwner,SelectedProfile::DynamicGuidAcad},
            {blockRepBTagProfiles,blockRepBTagOwner,SelectedProfile::BlockRepBTag},
            {repeatedBlockRepBTagProfiles,repeatedBlockRepBTagOwner,SelectedProfile::BlockRepBTagRepeatedTarget},
            {dynamicTargetProfiles,dynamicTargetOwner,SelectedProfile::DynamicBlockTargetAppIds}}};
        for(const auto& candidate:selected) {
            if(candidate.count!=1u||!candidate.owner)continue;
            if(source.legacyBlockRecordAppIdWork>source.maxLegacyBlockRecordAppIdWork
                ||source.legacyBlockRecordAppIdBytes>source.maxLegacyBlockRecordAppIdBytes) {fail();return;}
            const auto workRemaining=source.maxLegacyBlockRecordAppIdWork-source.legacyBlockRecordAppIdWork;
            const auto bytesRemaining=source.maxLegacyBlockRecordAppIdBytes-source.legacyBlockRecordAppIdBytes;
            std::shared_ptr<const Capture::LegacyBlockRecordAppIdJoin> joined;
            const auto result=legacyBlockRecordAppIdSource(data,candidate.owner,workRemaining,bytesRemaining,joined);
            if(result==LegacyBlockRecordAppIdResult::Failed) {fail();return;}
            if(result!=LegacyBlockRecordAppIdResult::Matched)continue;
            if(candidate.profile==SelectedProfile::BlockRepBTag
                ||candidate.profile==SelectedProfile::BlockRepBTagRepeatedTarget) {
                if(!joined||!joined->hasXdataObjectId
                    ||!joined->xdataObjectId.targetModel||!joined->xdataObjectId.targetRaw
                    ||joined->xdataObjectId.targetNameGroup>=joined->xdataObjectId.targetRaw->groups.size())continue;
                const auto& targetName=joined->xdataObjectId.targetRaw->groups[joined->xdataObjectId.targetNameGroup];
                const auto* targetModel=dynamic_cast<const DRW_Block_Record*>(joined->xdataObjectId.targetModel.get());
                if(targetName.type()!=DRW_Variant::STRING||!targetName.content.s
                    ||*targetName.content.s!="*U17"||!targetModel||targetModel->name!="*U17")continue;
            }
            if(!joined||!joined->providerCount
                ||joined->work>workRemaining||joined->retainedBytes>bytesRemaining
                ||!source.legacyBlockRecordAppIdJoins.emplace(candidate.owner,joined).second) {fail();return;}
            source.legacyBlockRecordAppIdWork+=joined->work;
            source.legacyBlockRecordAppIdBytes+=joined->retainedBytes;
        }
    } catch(...) {fail();}
}

// Three selected AC1018 entity layer providers under a bounded ASCII source
// census. No native collation, layer behavior, graph or output is certified.
bool dx_iface::legacyCompoundLayerSources(const dx_data& data,std::uint32_t blockId,std::uint32_t insertId,
        std::size_t limit,std::size_t bytesLimit,std::array<std::uint32_t,3>& providers) noexcept {
 providers={};try {
  blockref_source_relation::Result relation;
  // Conservative independent shares bound the aggregate of the prior relation
  // and this census, even though each component fails without retaining state.
  const auto workLimit=limit/2u,memLimit=bytesLimit/2u;
  if(!legacyBlockRefSourceRelation(data,blockId,insertId,workLimit,memLimit,relation))return false;
  const auto& s=data.m_tableDxfSource;const auto& census=*s.legacyIdentityObservation->source;
  const auto& whole=*s.wholeInput->source;
  const auto pay = [&](std::size_t n, std::size_t unit, std::size_t &used,
                       std::size_t cap) noexcept {
    if (unit && n > cap / unit)
      return false;
    const auto amount = n * unit;
    if (used > cap || amount > cap - used)
      return false;
    used += amount;
    return true;
  };
  const auto validName = [](std::string_view text) noexcept {
    if (text.empty() || text.size() > 255u)
      return false;
    for (unsigned char c : text)
      if (c < 32u || c >= 127u || c == '\\')
        return false;
    return true;
  };
  const auto parseHandle = [](std::string_view text,
                              std::uint32_t &out) noexcept {
    if (text.empty() || text.size() > 16u)
      return false;
    std::uint64_t value = 0u;
    const auto p =
        std::from_chars(text.data(), text.data() + text.size(), value, 16);
    if (p.ec != std::errc{} || p.ptr != text.data() + text.size() || !value ||
        value > UINT32_MAX)
      return false;
    out = static_cast<std::uint32_t>(value);
    return true;
  };
  std::size_t work=0u,bytes=0u,depth=8u;for(auto n=census.candidates.size();n;n>>=1u)++depth;
  if(!pay(census.records.size(),256u,work,workLimit)||!pay(census.sections.size(),256u,work,workLimit)
    ||!pay(census.candidates.size(),128u*depth,work,workLimit)
    ||!pay(census.candidates.size(),sizeof(std::pair<const std::uint64_t,dx_legacy_identity_join::Hit>)+12u*sizeof(void*),bytes,memLimit)
    ||!pay(census.records.size(),sizeof(std::uint8_t),bytes,memLimit))return false;
  for(const auto& c:census.candidates)if(!pay(c.lexeme.size(),4u,work,workLimit)||!pay(c.rawValue.size(),2u,work,workLimit))return false;
  dx_legacy_identity_join::Index index;if(!dx_legacy_identity_join::buildIndex(census,index))return false;
  using S=DRW_DxfIdentitySource;std::size_t tables=0u,tableIndex=S::NoIndex,tablesSection=S::NoIndex;
  for(std::size_t i=0;i<census.sections.size();++i)if(census.sections[i].kind==S::Section::Tables){++tables;tablesSection=i;}
  if(tables!=1u)return false;
  for(std::size_t i=0;i<census.records.size();++i){const auto& r=census.records[i];
   if(r.kind==S::Kind::TableControl&&r.section==tablesSection&&dx_legacy_identity_join::sameName(r.tableName,"LAYER")){
     if (tableIndex != S::NoIndex)
       return false;
     tableIndex = i;
   }
  }
  if(tableIndex==S::NoIndex)return false;
  const auto j=s.legacyEntitiesCompoundJoins.find(insertId);
  if(j==s.legacyEntitiesCompoundJoins.end()||!j->second||!j->second->audit
   ||j->second->proof>=j->second->audit->proofs.size()||!j->second->audit->physical)return false;
  const auto& proof=j->second->audit->proofs[j->second->proof];
  if(proof.next<proof.first||proof.next-proof.first!=3u||proof.next>j->second->audit->physical->records.size())return false;
  const auto& records=j->second->audit->physical->records;
  for(std::size_t i=proof.first;i<proof.next;++i){const auto& record=records[i];
   if(!pay(record.groups.size(),256u,work,workLimit))return false;
   for(const auto& group:record.groups)if(group.type()==DRW_Variant::STRING&&group.content.s
      &&!pay(group.content.s->size(),4u,work,workLimit))return false;
  }
  dx_legacy_attribute_compound_profile::Roles root,attribute,footer;
  if(!dx_legacy_attribute_compound_profile::root(records[proof.first],DRW::AC1018,root)
   ||!dx_legacy_attribute_compound_profile::attribute(records[proof.first+1u],DRW::AC1018,attribute)
   ||!dx_legacy_attribute_compound_profile::footer(records[proof.first+2u],DRW::AC1018,footer))return false;
  const std::array<std::string_view,3> targets{{root.layer,attribute.layer,footer.layer}};
  for(auto target:targets)if(!pay(target.size(),2u,work,workLimit)||!validName(target))return false;
  std::uint32_t tableHandle=0u;const auto& table=census.records[tableIndex];
  for(const auto& item:index.ids)if(item.second.record==tableIndex&&!item.second.ambiguous&&item.first<=UINT32_MAX){
      if (tableHandle)
        return false;
      tableHandle = static_cast<std::uint32_t>(item.first);
    }
  if(!tableHandle||dx_legacy_identity_join::record(census,index,tableHandle,S::Kind::TableControl,S::Section::Tables,"TABLE",0u)!=&table)return false;
  std::array<unsigned,3> matches{};std::array<std::uint32_t,3> selected{};
  for(const auto& r:census.records){
   // No record in the selected table may evade the name census by claiming
   // an unknown row type. Its group-2 role is otherwise not qualified.
   if(r.section==tablesSection&&r.table==tableIndex&&r.kind==S::Kind::TableRecord
      &&!dx_legacy_identity_join::sameName(r.name,"LAYER"))return false;
   if(!dx_legacy_identity_join::sameName(r.name,"LAYER"))continue;
   if(r.kind!=S::Kind::TableRecord||r.section!=tablesSection||r.table!=tableIndex
    ||!r.marker.ordinal||r.endMarker.ordinal<=r.marker.ordinal||r.endMarker.ordinal>whole.fieldCount())return false;
   const auto first=r.marker.ordinal-1u,last=r.endMarker.ordinal-1u;if(last>=whole.fieldCount()||!pay(last-first+1u,256u,work,workLimit))return false;
   const auto opening=whole.field(first),closing=whole.field(last);
   if(opening.code!=0||opening.kind!=DxfReadRecordView::Text||!whole.bounds(opening)||whole.value(opening)!="LAYER"
    ||opening.ordinal!=r.marker.ordinal||opening.begin!=r.marker.beginOffset||opening.end!=r.marker.endOffset
    ||closing.code!=0||closing.ordinal!=r.endMarker.ordinal||closing.begin!=r.endMarker.beginOffset||closing.end!=r.endMarker.endOffset)return false;
   unsigned nesting=0u,selfCount=0u,ownerCount=0u,nameCount=0u;bool body=false,xdata=false;std::uint32_t self=0u,owner=0u;
   std::string_view name;std::size_t priorEnd=opening.end;
   for(std::size_t i=first+1u;i<last;++i){const auto f=whole.field(i);
     if (!whole.bounds(f) || f.ordinal != i + 1u || f.begin != priorEnd ||
         f.end <= f.begin || f.code == 0)
       return false;
     priorEnd = f.end;
     if (f.ignored) {
       if (f.code != 999)
         return false;
       continue;
     }
    if(f.code==102){if(xdata||f.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(f);
     if(!pay(t.size(),2u,work,workLimit))return false;
     if(t=="}"){if(!nesting)return false;--nesting;}
     else if(!t.empty()&&t.front()=='{'){if(++nesting>DRW::kMaxDxfApplicationGroupNesting)return false;
     } else
       return false;
     continue;
    }
    if (nesting)
      continue;
    if (f.code >= 1000) {
      xdata = true;
      continue;
    }
    if (xdata)
      return false;
    if(f.code==100){if(f.kind!=DxfReadRecordView::Text)return false;const auto t=whole.value(f);
      if (!pay(t.size(), 2u, work, workLimit))
        return false;
      if (t == "AcDbLayerTableRecord") {
        if (body)
          return false;
        body = true;
      } else if (body)
        return false;
      continue;
    }
    if(f.code==5||f.code==330){if(body||f.kind!=DxfReadRecordView::Text)return false;
     const auto spelling=whole.value(f);std::uint32_t h=0u;
     if(!pay(spelling.size(),2u,work,workLimit)||!parseHandle(spelling,h))return false;
     if(f.code==5){if(++selfCount!=1u)return false;self=h;}else{if(++ownerCount!=1u)return false;owner=h;}continue;}
    if(f.code==2){if(!body||++nameCount!=1u||f.kind!=DxfReadRecordView::Text)return false;name=whole.value(f);
     if(!pay(name.size(),8u,work,workLimit)||!validName(name))return false;}
   }
   // This selected captured route parses both raw and typed LAYER values;
   // require its observed one repeated self admission, not a general DXF rule.
   if(priorEnd!=closing.begin||nesting||!body||selfCount!=1u||ownerCount!=1u||owner!=tableHandle||nameCount!=1u
    ||dx_legacy_identity_join::record(census,index,self,S::Kind::TableRecord,S::Section::Tables,"LAYER",1u)!=&r)return false;
   for(std::size_t i=0u;i<targets.size();++i)if(dx_legacy_block_record_source::sameAsciiName(name,targets[i])){++matches[i];selected[i]=self;}
  }
  for (std::size_t i = 0u; i < matches.size(); ++i)
    if (matches[i] != 1u || !selected[i])
      return false;
  providers = selected;
  return true;
 }catch(...) {providers={};return false;}
}

void dx_iface::finishStructuralSourceAudits(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;if(s.structuralCaptureFailed)return;
    const auto identities=identitySourceReportInternal(data, true);
    const bool ready=identities.state==IdentitySourceState::NamespaceReady;
    try {
        for(const auto& row:s.structuralInputs) {
            using A=dx_data::TableDxfSourceCapture::StructuralAudit;
            A audit;audit.input=row.second;audit.identities=s.identityAudit;audit.index=s.structuralAuditOwners.size();
            audit.stateComplete=!row.second->originalState.first&&!row.second->originalState.second;
            const auto resource=s.resources.find(row.first);
            audit.bodyMatched=resource!=s.resources.end()&&resource->second.rawTypedMatched;
            // The legacy identity snapshot is admitted only for the root
            // dictionary used by the default-plot observer. Existing legacy
            // block and extension audits must retain their previous status.
            const bool legacyRoot=(data.sourceVersion==DRW::AC1015 || s.legacyPlotAc1018Selected)
                &&row.second->kind==dxfRW::DxfStructuralSourceView::Kind::RootDictionary;
            if(s.legacyPlotAc1018Selected && legacyRoot)
                audit.legacyPlotRootBodyMatched=resource!=s.resources.end()&&resource->second.legacyPlotRootRawTypedMatched;
            if(ready&&((data.sourceVersion!=DRW::AC1015 && !s.legacyPlotAc1018Selected)||legacyRoot)) {
                const auto& source=*s.identityInput->source;const auto id=s.identityAudit->identities.find(row.first);
                if(id!=s.identityAudit->identities.end()&&id->second<source.records.size()) {
                    const auto& physical=source.records[id->second];const auto& section=source.sections[physical.section];
                    const bool block=row.second->kind==dxfRW::DxfStructuralSourceView::Kind::BlockRecord;
                    const bool scope=block?(physical.kind==DRW_DxfIdentitySource::Kind::TableRecord&&section.kind==DRW_DxfIdentitySource::Section::Tables
                        &&physical.table<source.records.size()&&asciiIdentifierEquals(source.records[physical.table].tableName,"BLOCK_RECORD")
                        &&asciiIdentifierEquals(physical.name,"BLOCK_RECORD")):
                        (physical.kind==DRW_DxfIdentitySource::Kind::Object&&section.kind==DRW_DxfIdentitySource::Section::Objects
                         &&asciiIdentifierEquals(physical.name,"DICTIONARY")
                         &&((!id->second||source.records[id->second-1u].section!=physical.section)
                            ==(row.second->kind==dxfRW::DxfStructuralSourceView::Kind::RootDictionary)));
                    if(scope&&(s.legacyPlotAc1018Selected?audit.legacyPlotRootBodyMatched:audit.bodyMatched)&&audit.stateComplete&&row.second->paired) {
                        if(s.legacyPlotAc1018Selected)audit.legacyPlotRootOriginBound=true;else audit.originBound=true;
                        audit.physical=id->second;
                    }
                }
            }
            auto saved=std::make_shared<const A>(std::move(audit));s.structuralAudits.emplace(row.first,saved);s.structuralAuditOwners.push_back(std::move(saved));
        }
    }catch(...) {s.structuralCaptureFailed=true;}
}

void dx_iface::finishLayoutRoleAudit(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;if(s.layoutRoleCaptureFailed)return;
    using A=dx_data::TableDxfSourceCapture::LayoutRoleAudit;using S=LayoutRoleState;
    try {
        const auto base=sizeof(A)+16u*sizeof(void*);
        if(base>s.maxLayoutRoleBytes||base>s.maxLayoutRoleWork) {s.layoutRoleCaptureFailed=true;return;}
        s.layoutRoleBytes=base;s.layoutRoleWork=base;
        A audit;audit.container=&data;audit.generation=s.generation;audit.containerId=data.m_entitiesContainerIdentity.value;
        audit.identity=s.identityInput;audit.identities=s.identityAudit;
        const auto save=[&](S state,std::uint32_t handle=0u) {
            audit.state=state;audit.firstHandle=handle;
            s.layoutRoleAudit=std::make_shared<const A>(std::move(audit));s.layoutRoleOwner=s.layoutRoleAudit;
        };
        const auto structural=structuralSourceReport(data);const auto layout=layoutSourceReport(data);
        if(identitySourceReport(data).state!=IdentitySourceState::NamespaceReady
            ||structural.state==StructuralSourceState::CaptureFailed||structural.state==StructuralSourceState::ContextMismatch
            ||layout.state==LayoutSourceState::CaptureFailed||layout.state==LayoutSourceState::ContextMismatch) {save(S::SourceNotReady);return;}
        const auto& source=*s.identityInput->source;
        std::size_t bytes=sizeof(A)+64u*sizeof(void*),work=4096u;
        if(!addAssociativeSlotBytes(source.records.size(),192u,bytes)
            ||!addAssociativeSlotBytes(s.structuralAudits.size()+s.layoutAudits.size(),128u,bytes)) {s.layoutRoleCaptureFailed=true;return;}
        for(const auto& row:s.structuralInputs)if(row.second->model) {
            if(!addAssociativeSlotBytes(row.second->model->name.size(),2u,bytes)) {s.layoutRoleCaptureFailed=true;return;}
            if(const auto* dict=dynamic_cast<const DRW_Dictionary*>(row.second->model.get())) {
                if(!addAssociativeSlotBytes(dict->m_entries.size(),128u,bytes)) {s.layoutRoleCaptureFailed=true;return;}
                for(const auto& entry:dict->m_entries)if(!addAssociativeSlotBytes(entry.m_name.size(),2u,bytes)) {s.layoutRoleCaptureFailed=true;return;}
            }
        }
        for(const auto& row:s.layoutInputs)if(!addAssociativeSlotBytes(row.second.input->model->name.size(),2u,bytes)) {s.layoutRoleCaptureFailed=true;return;}
        if(!addAssociativeRetainedBytes(bytes,work)||!addAssociativeSlotBytes(source.records.size(),128u,work)
            ||bytes>s.maxLayoutRoleBytes||work>s.maxLayoutRoleWork) {s.layoutRoleCaptureFailed=true;return;}
        s.layoutRoleBytes=bytes;s.layoutRoleWork=work;
        const auto context=[&](const auto& c) {
            const auto& original=*s.identityInput->context;
            return c&&c->captured&&std::tie(c->sourceVersion,c->codecVersion,c->codecCodePage,c->declaration,c->hasDeclaration,
                c->compatibilityProfile,c->textEncoding,c->codePagePolicy,c->applyExtrusion,c->binary)
                ==std::tie(original.sourceVersion,original.codecVersion,original.codecCodePage,original.declaration,original.hasDeclaration,
                original.compatibilityProfile,original.textEncoding,original.codePagePolicy,original.applyExtrusion,original.binary);
        };
        std::map<std::uint32_t,const DRW_Block_Record*> blocks;
        std::map<std::uint32_t,const DRW_Layout*> layouts;
        std::map<std::uint32_t,const DRW_Dictionary*> dictionaries;
        std::vector<std::uint32_t> roots;
        for(const auto& id:s.identityAudit->identities) {
            const auto& physical=source.records.at(id.second);const auto section=source.sections.at(physical.section).kind;
            const bool isBlock=physical.kind==DRW_DxfIdentitySource::Kind::TableRecord&&asciiIdentifierEquals(physical.name,"BLOCK_RECORD");
            const bool isLayout=section==DRW_DxfIdentitySource::Section::Objects&&asciiIdentifierEquals(physical.name,"LAYOUT");
            const bool isRoot=section==DRW_DxfIdentitySource::Section::Objects&&asciiIdentifierEquals(physical.name,"DICTIONARY")
                &&(!id.second||source.records[id.second-1u].section!=physical.section);
            if(!isBlock&&!isLayout&&!isRoot)continue;
            if(id.first>UINT32_MAX) {save(S::MissingBody);return;}const auto handle=static_cast<std::uint32_t>(id.first);
            if(isLayout) {
                const auto found=s.layoutAudits.find(handle);
                if(found==s.layoutAudits.end()||found->second->state!=dx_data::TableDxfSourceCapture::LayoutAudit::State::Matched
                    ||!context(found->second->input->context)) {save(S::MissingBody,handle);return;}
                audit.layouts.push_back(found->second);layouts.emplace(handle,found->second->input->model.get());
            } else {
                const auto found=s.structuralAudits.find(handle);
                if(found==s.structuralAudits.end()||!found->second->originBound||!context(found->second->input->context)) {save(S::MissingBody,handle);return;}
                audit.structural.push_back(found->second);
                if(isBlock) {
                    const auto* block=static_cast<const DRW_Block_Record*>(found->second->input->model.get());
                    const auto owner=s.identityAudit->identities.find(block->parentHandle);
                    if(!block->parentHandle||owner==s.identityAudit->identities.end()||owner->second!=physical.table) {save(S::WrongOwner,handle);return;}
                    blocks.emplace(handle,block);
                }
                else {roots.push_back(handle);dictionaries.emplace(handle,static_cast<const DRW_Dictionary*>(found->second->input->model.get()));}
            }
        }
        audit.blocks=blocks.size();
        if(roots.empty()) {
            const bool needsRoot=!layouts.empty()||std::any_of(blocks.begin(),blocks.end(),[](const auto& b){return b.second->layoutHandle!=0u;});
            save(needsRoot?S::MissingRoot:S::NoLayouts);return;
        }
        if(roots.size()!=1u) {save(S::AmbiguousRoot);return;}audit.root=roots.front();
        const auto& root=*dictionaries.at(audit.root);
        if(root.parentHandle) {save(S::WrongOwner,audit.root);return;}
        std::set<std::string> rootNames;std::uint32_t target=0u;std::size_t layoutEntries=0u;
        for(const auto& entry:root.m_entries) {
            const auto key=layoutSymbolKey(entry.m_name);
            if(key.empty()||!rootNames.insert(key).second) {save(S::InvalidNames,audit.root);return;}
            if(key=="ACAD_LAYOUT") {target=entry.m_handle;++layoutEntries;}
        }
        if(layouts.empty()&&!layoutEntries) {
            if(std::any_of(blocks.begin(),blocks.end(),[](const auto& b){return b.second->layoutHandle!=0u;})) {save(S::MissingBody);return;}
            save(S::NoLayouts);return;
        }
        if(layoutEntries!=1u||!target) {save(S::MissingLayoutDictionary);return;}
        if(std::count_if(root.m_entries.begin(),root.m_entries.end(),[&](const auto& e){return e.m_handle==target;})!=1) {save(S::InvalidNames,target);return;}
        const auto dictionary=s.structuralAudits.find(target);
        if(dictionary==s.structuralAudits.end()||!dictionary->second->originBound
            ||dictionary->second->input->kind!=dxfRW::DxfStructuralSourceView::Kind::Dictionary
            ||!context(dictionary->second->input->context)) {save(S::MissingLayoutDictionary,target);return;}
        audit.structural.push_back(dictionary->second);audit.layoutDictionary=target;
        const auto& dict=static_cast<const DRW_Dictionary&>(*dictionary->second->input->model);
        if(dict.parentHandle!=audit.root) {save(S::WrongOwner,target);return;}
        audit.dictionaryEntries=dict.m_entries.size();
        if(dict.m_entries.size()!=layouts.size()) {save(S::ReferenceMismatch,target);return;}
        std::set<std::string> names,blockNames;std::set<std::uint32_t> targets;
        for(const auto& block:blocks)if(block.second->name.empty()||!blockNames.insert(layoutSymbolKey(block.second->name)).second) {save(S::InvalidNames,block.first);return;}
        for(const auto& entry:dict.m_entries) {
            const auto found=layouts.find(entry.m_handle);const auto key=layoutSymbolKey(entry.m_name);
            if(key.empty()||!names.insert(key).second||!targets.insert(entry.m_handle).second||found==layouts.end()
                ||layoutSymbolKey(found->second->name)!=key) {save(S::InvalidNames,entry.m_handle);return;}
            if(found->second->parentHandle!=target) {save(S::WrongOwner,entry.m_handle);return;}
        }
        std::string failure;
        if(!reciprocalLayoutAssociations(layouts,blocks,failure)) {save(S::ReferenceMismatch);return;}
        audit.associations=layouts.size();save(S::Matched);
    }catch(...) {s.layoutRoleCaptureFailed=true;}
}

void dx_iface::finishDxfBlockOriginAudits(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;if(s.blockOriginCaptureFailed)return;
    using A=dx_data::TableDxfSourceCapture::BlockOriginAudit;
    try {
        const bool ready=identitySourceReport(data).state==IdentitySourceState::NamespaceReady;
        for(const auto& item:s.blockSources) {
            const auto& row=item.second;std::size_t bytes=sizeof(A)+16u*sizeof(void*),work=1024u;
            if(row.children&&(!addAssociativeRetainedBytes(row.children->bytes,work)||!addAssociativeSlotBytes(row.children->records.size(),128u,work))){s.blockOriginCaptureFailed=true;return;}
            if(s.blockOriginBytes>s.maxBlockOriginBytes||bytes>s.maxBlockOriginBytes-s.blockOriginBytes
                ||s.blockOriginWork>s.maxBlockOriginWork||work>s.maxBlockOriginWork-s.blockOriginWork){s.blockOriginCaptureFailed=true;return;}
            s.blockOriginBytes+=bytes;s.blockOriginWork+=work;
            A audit;audit.container=&data;audit.generation=s.generation;audit.containerId=data.m_entitiesContainerIdentity.value;
            audit.original=row.original;audit.effective=row.effective;audit.footer=row.footer;audit.beginRaw=row.beginRaw;audit.endRaw=row.endRaw;
            audit.children=row.children;audit.delivery=row.delivery;audit.context=row.context;audit.identity=s.identityInput;audit.identities=s.identityAudit;
            audit.events=row.originEvents;
            audit.publications=!row.originFailed&&row.originPhases==255u&&!row.originPending&&!row.publishedEndpoint&&!row.publishedEndpointRaw
                &&!row.publishedChildren&&!row.publishedDelivery&&row.closed&&row.contextMatched&&row.context
                &&row.delivery&&row.deliveryFinished&&row.originEvents==row.delivery->events.size();
            if(audit.publications&&ready&&row.original&&row.footer&&row.children) {
                const auto first=s.identityAudit->identities.find(row.original->handle),last=s.identityAudit->identities.find(row.footer->handle);
                if(first!=s.identityAudit->identities.end()&&last!=s.identityAudit->identities.end()&&first->second<last->second) {
                    const auto& source=*s.identityInput->source;const auto& begin=source.records.at(first->second);const auto& end=source.records.at(last->second);
                    bool bound=begin.kind==DRW_DxfIdentitySource::Kind::Entity&&end.kind==DRW_DxfIdentitySource::Kind::Entity&&begin.section==end.section
                        &&source.sections.at(begin.section).kind==DRW_DxfIdentitySource::Section::Blocks&&asciiIdentifierEquals(begin.name,"BLOCK")&&asciiIdentifierEquals(end.name,"ENDBLK")
                        &&last->second-first->second-1u==row.children->records.size()&&blockDeliverySpanEqual(end.marker,row.children->endMarker);
                    for(std::size_t i=0u;bound&&i<row.children->records.size();++i) {
                        const auto& p=source.records[first->second+1u+i];const auto& child=row.children->records[i];
                        bound=p.kind==DRW_DxfIdentitySource::Kind::Entity&&p.section==begin.section&&p.name==child.name&&blockDeliverySpanEqual(p.marker,child.marker)
                            &&p.endMarker.ordinal==child.endOrdinal&&p.endMarker.beginOffset==child.endOffset;
                    }
                    audit.bound=bound;audit.first=first->second;audit.last=last->second;
                }
            }
            auto frozen=std::make_shared<const A>(std::move(audit));
            if(!s.blockOriginOwners.emplace(item.first,frozen).second||!s.blockOriginAudits.emplace(item.first,std::move(frozen)).second){s.blockOriginCaptureFailed=true;return;}
        }
    }catch(...){s.blockOriginCaptureFailed=true;}
}

void dx_iface::finishBlockRoleAudit(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;if(s.blockRoleCaptureFailed)return;
    using A=dx_data::TableDxfSourceCapture::BlockRoleAudit;using S=A::State;using R=A::Reason;using I=DRW_DxfIdentitySource;
    try {
        const auto base=sizeof(A)+16u*sizeof(void*);s.blockRoleBytes=s.blockRoleWork=base;
        if(base>s.maxBlockRoleBytes||base>s.maxBlockRoleWork){s.blockRoleCaptureFailed=true;return;}
        A result;result.container=&data;result.generation=s.generation;result.containerId=data.m_entitiesContainerIdentity.value;
        result.identity=s.identityInput;result.identities=s.identityAudit;result.graph=s.layoutRoleAudit;result.published=s.blockOriginAudits.size();
        const auto save=[&](S state){result.state=state;s.blockRoleAudit=std::make_shared<const A>(std::move(result));s.blockRoleOwner=s.blockRoleAudit;};
        if(!s.identityInput||!s.identityInput->source||!s.identityInput->context){save(S::SourceNotReady);return;}
        const auto& source=*s.identityInput->source;std::size_t bytes=base,work=4096u;
        if(!addAssociativeSlotBytes(source.records.size(),sizeof(A::Scope)+sizeof(A::Row)+256u,bytes)
            ||!addAssociativeSlotBytes(source.records.size(),256u,work)){s.blockRoleCaptureFailed=true;return;}
        for(const auto& item:s.blockSources) {
            const auto& b=item.second;
            if(b.children&&(!addAssociativeSlotBytes(b.children->bytes,8u,bytes)||!addAssociativeSlotBytes(b.children->groups,128u,work))){s.blockRoleCaptureFailed=true;return;}
            if(!addAssociativeSlotBytes(b.beginProfile.spans.size()+b.endProfile.spans.size(),sizeof(dx_attdef_source::Span),bytes)){s.blockRoleCaptureFailed=true;return;}
            for(const auto& raw:{b.beginRaw,b.endRaw})if(raw)for(const auto& v:raw->groups) {
                std::size_t payload=0u;if(!v.estimateRetainedPayloadBytes(s.maxBlockRoleBytes,payload)||!addAssociativeSlotBytes(payload+sizeof(dx_attdef_source::Span),8u,bytes)){s.blockRoleCaptureFailed=true;return;}
            }
        }
        if(result.graph) {
            for(const auto& p:result.graph->structural)if(!addAssociativeSlotBytes(p->input->model->name.size()+128u,8u,bytes)){s.blockRoleCaptureFailed=true;return;}
            for(const auto& p:result.graph->layouts)if(!addAssociativeSlotBytes(p->input->model->name.size()+128u,8u,bytes)){s.blockRoleCaptureFailed=true;return;}
        }
        if(!addAssociativeRetainedBytes(bytes,work)||bytes>s.maxBlockRoleBytes||work>s.maxBlockRoleWork){s.blockRoleCaptureFailed=true;return;}
        s.blockRoleBytes=bytes;s.blockRoleWork=work;result.scopes.reserve(source.records.size());result.rows.reserve(source.records.size());
        std::vector<std::uint32_t> ids(source.records.size(),0u);
        if(s.identityAudit)for(const auto& id:s.identityAudit->identities)if(id.first<=UINT32_MAX&&id.second<ids.size())ids[id.second]=static_cast<std::uint32_t>(id.first);
        std::size_t open=I::None;bool census=true;
        const auto scope=[&](std::size_t first,std::size_t last,bool boundary){A::Scope row;row.first=first;row.last=last;row.section=source.records[first].section;
            row.handle=ids[first];row.boundary=boundary;row.reason=boundary?R::NotPublished:R::InvalidBoundary;result.scopes.push_back(std::move(row));if(!boundary)census=false;};
        for(std::size_t i=0u;i<source.records.size();++i) {
            const auto& p=source.records[i];const bool blocks=p.section<source.sections.size()&&source.sections[p.section].kind==I::Section::Blocks;
            if(open!=I::None&&(!blocks||p.section!=source.records[open].section)){scope(open,i-1u,false);open=I::None;}
            if (!blocks)
              continue;
            ++result.records;
            if(p.kind!=I::Kind::Entity){if(open!=I::None){scope(open,i-1u,false);open=I::None;}scope(i,i,false);continue;}
            if(asciiIdentifierEquals(p.name,"BLOCK")){if(open!=I::None)scope(open,i-1u,false);open=i;}
            else if(asciiIdentifierEquals(p.name,"ENDBLK")){if(open==I::None)scope(i,i,false);else {scope(open,i,true);open=I::None;}}
            else if(open==I::None)scope(i,i,false);
        }
        if(open!=I::None)scope(open,source.records.size()-1u,false);
        result.censusComplete=census&&source.status==I::Status::Complete;
        const auto graph=layoutRoleReport(data);const auto origins=blockOriginReport(data);
        const bool ready=identitySourceReport(data).state==IdentitySourceState::NamespaceReady
            &&(graph.rolesMatched||graph.state==LayoutRoleState::NoLayouts)&&origins.state!=BlockOriginState::CaptureFailed;
        std::map<std::uint32_t,std::shared_ptr<const dx_data::TableDxfSourceCapture::StructuralAudit>> blocks;
        std::map<std::uint32_t,const DRW_Layout*> layouts;
        if(result.graph){for(const auto& p:result.graph->structural)if(p->input->kind==dxfRW::DxfStructuralSourceView::Kind::BlockRecord)blocks.emplace(p->input->model->handle,p);
            for(const auto& p:result.graph->layouts)layouts.emplace(p->input->model->handle,p->input->model.get());}
        const auto& c=*s.identityInput->context;DRW_TextCodec codec;const char* version=nullptr;
        for(const auto& v:DRW::dwgVersionStrings)if(v.second==c.sourceVersion)version=v.first;
        if(!version){save(S::SourceNotReady);return;}codec.setVersion(version,true);codec.setDxfTextEncoding(c.textEncoding);codec.setDxfCodePagePolicy(c.codePagePolicy);
        codec.setCodePage(c.hasDeclaration?c.declaration:c.codecCodePage,true);
        const auto context=[&](const auto& p){return p&&p->captured&&std::tie(p->sourceVersion,p->codecVersion,p->codecCodePage,p->declaration,p->hasDeclaration,p->compatibilityProfile,p->textEncoding,p->codePagePolicy,p->applyExtrusion,p->binary)
            ==std::tie(c.sourceVersion,c.codecVersion,c.codecCodePage,c.declaration,c.hasDeclaration,c.compatibilityProfile,c.textEncoding,c.codePagePolicy,c.applyExtrusion,c.binary);};
        std::map<std::uint32_t,std::size_t> owners;
        for(std::size_t index=0u;index<result.scopes.size();++index) {
            auto& target=result.scopes[index];if(!target.boundary)continue;
            const auto input=s.blockSources.find(target.handle);const auto origin=s.blockOriginAudits.find(target.handle);
            if(input==s.blockSources.end()||origin==s.blockOriginAudits.end())continue;
            const auto& b=input->second;target.origin=origin->second;target.membership=b.membership;target.block=b.original?b.original->parentHandle:0u;
            if(!ready){target.reason=R::SourceNotReady;continue;}
            if(!target.origin->bound||!target.origin->publications||target.origin->first!=target.first||target.origin->last!=target.last
                ||!context(b.context)){target.reason=R::OriginMismatch;continue;}
            if(!b.original||!b.effective||!b.footer||!b.beginRaw||!b.endRaw||!b.beginFieldsMatched||!b.footerFieldsMatched
                ||b.originalCursor.present||b.originalCursor.coordinateMask||b.footerCursor.present||b.footerCursor.coordinateMask){target.reason=R::BodyNotReady;continue;}
            const auto found=blocks.find(target.block);
            if(found==blocks.end()||b.footer->parentHandle!=target.block){target.reason=R::OwnerMissing;continue;}
            target.record=found->second;const auto& record=static_cast<const DRW_Block_Record&>(*target.record->input->model);
            if(b.effective->name!=(record.name.empty()?b.original->name:record.name)||b.effective->insUnits!=record.insUnits||b.effective->previewData!=record.previewData){target.reason=R::BodyNotReady;continue;}
            const auto key=layoutSymbolKey(record.name);constexpr std::string_view prefix="*PAPER_SPACE";
            const bool model=key=="*MODEL_SPACE",active=key==prefix;
            const bool inactive=key.size()>prefix.size()&&key.compare(0u,prefix.size(),prefix)==0&&std::all_of(key.begin()+static_cast<std::ptrdiff_t>(prefix.size()),key.end(),[](char ch){return ch>='0'&&ch<='9';});
            target.definition=!model&&!active&&!inactive;target.paper=active||inactive;target.layout=record.layoutHandle;target.reason=R::Matched;
            if((target.definition&&record.layoutHandle)||((model||target.paper)&&!layouts.count(record.layoutHandle))
                ||(target.definition&&key.compare(0u,prefix.size(),prefix)==0)){target.reason=R::OwnerMissing;continue;}
            const auto owner=owners.emplace(target.block,index);if(!owner.second){target.reason=R::DuplicateDefinition;result.scopes[owner.first->second].reason=R::DuplicateDefinition;}
            const bool placement=(model||active)&&target.last-target.first>1u;
            const auto emit=[&](const auto& groups,const dx_attdef_source::Audit& profile,std::size_t physical,std::uint32_t self,std::uint32_t wireOwner,std::size_t parent,bool endpoint,bool primary,R reason) {
                A::Row row;row.scope=index;row.physical=physical;row.self=self;row.wireOwner=wireOwner;row.parent=parent;row.block=target.block;row.layout=target.layout;
                row.endpoint=endpoint;row.primary=primary;row.selected=reason!=R::UnsupportedPrimary;row.paper=target.paper;row.definition=target.definition;row.reason=reason;
                if(reason==R::Matched)for(const auto& span:profile.spans)if(span.scope==dx_attdef_source::Scope::Host&&span.field==dx_attdef_source::Field::Common) {
                    if(span.code==67){row.spacePresent=true;row.space=groups[span.groupIndex].i_val();}
                    if(span.role==dx_attdef_source::Role::LayoutName){row.layoutPresent=true;row.layoutGroup=span.groupIndex;}
                }
                // Endpoint default space is definition metadata, not the location
                // of its members. Member67 retains its actual model-space default.
                if(row.reason==R::Matched&&!endpoint&&row.space!=(target.paper?1:0))row.reason=R::SpaceConflict;
                if(row.reason==R::Matched&&row.layoutPresent) {
                    const auto name=codec.toUtf8(dx_attdef_source::text(groups[row.layoutGroup]),!c.binary);
                    if(codec.lastDecodeObservation().issues)row.reason=R::TextUnqualified;
                    else if(!target.layout)row.reason=R::LayoutUnresolved;
                    else if(layoutSymbolKey(name)!=layoutSymbolKey(layouts.at(target.layout)->name))row.reason=R::LayoutConflict;
                }
                result.rows.push_back(row);
            };
            for(bool footer:{false,true}) {
                const auto& raw=footer?*b.endRaw:*b.beginRaw;const auto& block=footer?*b.footer:*b.original;
                bool redundant=true;
                auto profile=dx_block_source::audit(raw,footer,true,true);
                if(profile.complete())for(const auto& span:profile.spans)if(span.role==dx_attdef_source::Role::RedundantBlockName) {
                    const auto name=codec.toUtf8(dx_attdef_source::text(raw.groups[span.groupIndex]),!c.binary);
                    if(codec.lastDecodeObservation().issues||name!=block.name)redundant=false;
                }
                emit(raw.groups,profile,footer?target.last:target.first,block.handle,block.parentHandle,target.first,true,false,
                    profile.complete()&&redundant?R::Matched:R::BodyNotReady);
            }
            if(!b.membership||!hasMatchedBlockMembership(data,target.handle)){target.reason=R::BodyNotReady;continue;}
            for(std::size_t d=0u;d<b.membership->ranges.size();++d) {
                const auto range=b.membership->ranges[d];const auto& p=b.children->records[range.first];
                const bool attdef=dx_block_membership::equal(p.name,"ATTDEF");
                const bool table=dx_block_membership::equal(p.name,"ACAD_TABLE");
                const bool selected=table||attdef||dx_block_membership::equal(p.name,"POINT")||dx_block_membership::equal(p.name,"LINE")||dx_block_membership::equal(p.name,"VIEWPORT")||dx_block_membership::equal(p.name,"POLYLINE")||dx_block_membership::equal(p.name,"INSERT")||dx_block_membership::equal(p.name,"MINSERT");
                const auto body=b.compoundBodies.find(d);const auto tableBody=s.tableBodies.find(b.membership->members[range.first].self);
                const bool tableReady=table&&tableBody!=s.tableBodies.end()&&tableBody->second->source->inBlock&&tableBody->second->source->block==target.handle
                    &&tableBody->second->dispatch==d&&tableBody->second->first==range.first&&tableBody->second->next==range.next
                    &&hasMatchedTableSource(data,tableBody->second);
                const bool modeled=table?tableReady:selected&&hasMatchedCompoundBody(data,target.handle,d)&&body!=b.compoundBodies.end()&&body->second->profilesComplete
                    &&(!attdef||attdefPairReady(data,body->second->attdef,target.handle));
                if(body!=b.compoundBodies.end())target.bodies.emplace_back(d,body->second);
                if(tableReady)target.tableBodies.emplace_back(d,tableBody->second);
                for(auto i=range.first;i<range.next;++i) {
                    const auto& member=b.membership->members[i];const auto physical=target.first+1u+i;
                    const auto reason=!selected?R::UnsupportedPrimary:!modeled?R::BodyNotReady:placement?R::WrongPlacement:
                        physical>=target.last||ids[physical]!=member.self?R::OriginMismatch:R::Matched;
                    const dx_attdef_source::Audit empty;
                    emit(b.children->records[i].groups,!modeled?empty:table?tableBody->second->profiles[i-range.first]:body->second->profiles[i-range.first],physical,member.self,member.owner,
                        target.first+1u+member.parent,false,i==range.first,reason);
                }
            }
        }
        std::vector<bool> matched(result.scopes.size(),true);
        for(auto& row:result.rows){if(result.scopes[row.scope].reason==R::DuplicateDefinition&&row.reason==R::Matched)row.reason=R::DuplicateDefinition;
            if(row.reason!=R::Matched)matched[row.scope]=false;}
        for(std::size_t i=0u;i<result.scopes.size();++i)if(result.scopes[i].reason==R::Matched&&!matched[i])result.scopes[i].reason=R::BodyNotReady;
        const auto published=static_cast<std::size_t>(std::count_if(result.scopes.begin(),result.scopes.end(),[](const auto& p){return p.origin!=nullptr;}));
        const bool complete=result.censusComplete&&published==result.published&&std::all_of(result.scopes.begin(),result.scopes.end(),[](const auto& p){return p.reason==R::Matched;});
        save(!ready?S::SourceNotReady:result.scopes.empty()?S::NoScopes:complete?S::RolesReady:S::Unqualified);
    }catch(...){s.blockRoleCaptureFailed=true;}
}

void dx_iface::finishEntitiesRoleAudit(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;if(s.entitiesRoleCaptureFailed)return;
    using A=dx_data::TableDxfSourceCapture::EntitiesRoleAudit;using S=A::State;using R=A::Reason;
    try {
        const auto base=sizeof(A)+16u*sizeof(void*);
        if(base>s.maxEntitiesRoleBytes||base>s.maxEntitiesRoleWork){s.entitiesRoleCaptureFailed=true;return;}
        s.entitiesRoleBytes=s.entitiesRoleWork=base;
        A result;result.container=&data;result.generation=s.generation;result.containerId=data.m_entitiesContainerIdentity.value;result.graph=s.layoutRoleAudit;
        const auto save=[&](S state){result.state=state;s.entitiesRoleAudit=std::make_shared<const A>(std::move(result));s.entitiesRoleOwner=s.entitiesRoleAudit;};
        const auto bodies=entitiesCompoundReport(data);
        if(!layoutRoleReport(data).rolesMatched||bodies.state==EntitiesCompoundState::ContextMismatch||bodies.state==EntitiesCompoundState::CaptureFailed
            ||bodies.state==EntitiesCompoundState::SourceNotReady||bodies.state==EntitiesCompoundState::NotCaptured){save(S::SourceNotReady);return;}
        std::size_t records=0u,groups=0u,bytes=base,work=4096u;
        for(const auto& scope:s.entitiesCompoundAudits) {
            // Reuse the already attested physical source's retained bound;
            // precharge decoding/folding temporaries before scanning tags.
            if(!addAssociativeRetainedBytes(scope->members.size(),records)||!addAssociativeRetainedBytes(scope->physical->groups,groups)
                ||!addAssociativeSlotBytes(scope->physical->bytes,8u,bytes)){s.entitiesRoleCaptureFailed=true;return;}
        }
        if(!addAssociativeSlotBytes(records,sizeof(A::Row)+128u,bytes)
            ||!addAssociativeSlotBytes(s.entitiesCompoundAudits.size(),sizeof(DRW_TextCodec)+512u,bytes)
            ||!addAssociativeSlotBytes(result.graph->structural.size()+result.graph->layouts.size(),192u,bytes)
            ||!addAssociativeSlotBytes(groups,128u,work)){s.entitiesRoleCaptureFailed=true;return;}
        for(const auto& p:result.graph->structural)if(!addAssociativeSlotBytes(p->input->model->name.size(),2u,bytes)){s.entitiesRoleCaptureFailed=true;return;}
        for(const auto& p:result.graph->layouts)if(!addAssociativeSlotBytes(p->input->model->name.size(),2u,bytes)){s.entitiesRoleCaptureFailed=true;return;}
        if(!addAssociativeRetainedBytes(bytes,work)
            ||bytes>s.maxEntitiesRoleBytes||work>s.maxEntitiesRoleWork){s.entitiesRoleCaptureFailed=true;return;}
        s.entitiesRoleBytes=bytes;s.entitiesRoleWork=work;result.scopes=s.entitiesCompoundAudits;result.rows.reserve(records);
        std::map<std::uint32_t,const DRW_Block_Record*> blocks;std::map<std::uint32_t,const DRW_Layout*> layouts;
        for(const auto& p:result.graph->structural)if(p->input->kind==dxfRW::DxfStructuralSourceView::Kind::BlockRecord)
            blocks.emplace(p->input->model->handle,static_cast<const DRW_Block_Record*>(p->input->model.get()));
        for(const auto& p:result.graph->layouts)layouts.emplace(p->input->model->handle,p->input->model.get());
        unsigned modelSpaces=0u;
        for(const auto& block:blocks)if(layoutSymbolKey(block.second->name)=="*MODEL_SPACE")++modelSpaces;
        if(modelSpaces!=1u){save(S::SourceNotReady);return;}
        const auto& identity=*result.graph->identity->source;const auto& context=*result.graph->identity->context;
        for(std::size_t section=0;section<result.scopes.size();++section) {
            const auto& scope=*result.scopes[section];const auto& c=*scope.context;
            if(!c.captured||std::tie(c.sourceVersion,c.codecVersion,c.codecCodePage,c.declaration,c.hasDeclaration,c.compatibilityProfile,c.textEncoding,c.codePagePolicy,c.applyExtrusion,c.binary)
                !=std::tie(context.sourceVersion,context.codecVersion,context.codecCodePage,context.declaration,context.hasDeclaration,context.compatibilityProfile,context.textEncoding,context.codePagePolicy,context.applyExtrusion,context.binary)) {
                save(S::SourceNotReady);return;
            }
            DRW_TextCodec codec;const char* version=nullptr;
            for(const auto& v:DRW::dwgVersionStrings)if(v.second==c.sourceVersion)version=v.first;
            if(!version){save(S::SourceNotReady);return;}
            codec.setVersion(version,true);codec.setDxfTextEncoding(c.textEncoding);codec.setDxfCodePagePolicy(c.codePagePolicy);
            codec.setCodePage(c.hasDeclaration?c.declaration:c.codecCodePage,true);
            for(const auto& proof:scope.proofs) {
                const bool selected=proof.tablePrimary||proof.primary||proof.compound||proof.attributeDefinition;
                const auto& root=scope.members[proof.first];const auto block=blocks.find(root.owner);
                R target=R::Matched;std::uint32_t layout=0u;bool paper=false;
                if(!selected)target=R::UnsupportedPrimary;
                // The old body pass cannot resolve an absent child410 against
                // an original target. This pinned graph can, without inventing
                // a source field or relaxing a real space/name conflict.
                else if((proof.state!=EntitiesCompoundProof::State::Matched&&proof.state!=EntitiesCompoundProof::State::LayoutUnresolved)
                    ||(proof.attributeDefinition&&!attdefPairReady(data,proof.attdef,0u)))target=R::BodyNotReady;
                else if(block==blocks.end())target=R::OwnerMissing;
                else {
                    const auto key=layoutSymbolKey(block->second->name);const auto found=layouts.find(block->second->layoutHandle);
                    if(key!="*MODEL_SPACE"&&key!="*PAPER_SPACE") {
                        constexpr std::string_view prefix="*PAPER_SPACE";
                        const bool inactive=key.size()>prefix.size()&&key.compare(0u,prefix.size(),prefix)==0
                            &&std::all_of(key.begin()+static_cast<std::ptrdiff_t>(prefix.size()),key.end(),[](char ch){return ch>='0'&&ch<='9';});
                        target=inactive?R::InactivePaper:R::NotLayoutBlock;
                    } else if(found==layouts.end())target=R::OwnerMissing;
                    else {paper=key=="*PAPER_SPACE";layout=found->first;}
                }
                for(std::size_t i=proof.first;i<proof.next;++i) {
                    const auto& member=scope.members[i];const auto& record=scope.physical->records[i];
                    A::Row row;row.section=section;row.record=i;row.self=member.self;row.wireOwner=member.owner;
                    row.primary=i==proof.first;row.reason=target;row.paper=paper;row.block=root.owner;row.layout=layout;
                    if(selected)++result.selected;else ++result.unsupported;
                    if(row.reason==R::Matched) {
                        const auto original=result.graph->identities->identities.find(member.self);
                        if(original==result.graph->identities->identities.end())row.reason=R::OriginMismatch;
                        else {
                            row.physical=original->second;const auto& p=identity.records.at(original->second);const auto& ownerSection=identity.sections.at(p.section);
                            if(p.kind!=DRW_DxfIdentitySource::Kind::Entity||ownerSection.kind!=DRW_DxfIdentitySource::Section::Entities
                                ||!dx_block_membership::equal(p.name,record.name)||!blockDeliverySpanEqual(p.marker,record.marker)
                                ||p.endMarker.ordinal!=record.endOrdinal||p.endMarker.beginOffset!=record.endOffset
                                ||ownerSection.endMarker.ordinal!=scope.physical->endMarker.ordinal)row.reason=R::OriginMismatch;
                        }
                    }
                    if(row.reason==R::Matched) {
                        int space=0;
                        const auto& profile=proof.tablePrimary?proof.table->profiles[i-proof.first]:proof.profiles[i-proof.first];
                        for(const auto& span:profile.spans)if(span.scope==dx_attdef_source::Scope::Host&&span.field==dx_attdef_source::Field::Common) {
                            if(span.code==67){space=record.groups[span.groupIndex].i_val();row.spacePresent=true;}
                            if(span.role==dx_attdef_source::Role::LayoutName){row.layoutPresent=true;row.layoutGroup=span.groupIndex;}
                        }
                        // An absent67 is the documented model-space default,
                        // not permission to infer paper space from an owner.
                        if(space!=(paper?1:0))row.reason=R::SpaceConflict;
                        if(row.layoutPresent) {
                            const auto decoded=codec.toUtf8(dx_attdef_source::text(record.groups[row.layoutGroup]),!c.binary);
                            if(codec.lastDecodeObservation().issues)row.reason=R::TextUnqualified;
                            else if(layoutSymbolKey(decoded)!=layoutSymbolKey(layouts.at(layout)->name))row.reason=R::LayoutConflict;
                        }
                    }
                    if (row.reason == R::Matched)
                      ++result.matched;
                    result.rows.push_back(row);
                }
            }
        }
        save(!result.selected&&!result.unsupported?S::NoSelected:result.selected==result.matched&&!result.unsupported?S::SelectedRolesReady:S::Unqualified);
    }catch(...){s.entitiesRoleCaptureFailed=true;}
}

bool dx_iface::wantsDxfLayoutSource() const {
    if(!tableSourceCaptureOpen())return false;
    const auto* input=cData->m_tableDxfSource.entitiesReadInput;dxfRW::DxfReadContext context;
    return input&&input->getDxfReadContext(context)&&context.sourceVersion>=DRW::AC1021&&context.sourceVersion<=DRW::AC1032;
}

bool dx_iface::chargeLayoutSource(std::size_t bytes,std::size_t groups,std::size_t work) noexcept {
    auto& s=cData->m_tableDxfSource;
    if(s.layoutBytes>s.maxLayoutBytes||bytes>s.maxLayoutBytes-s.layoutBytes||s.layoutGroups>s.maxLayoutGroups||groups>s.maxLayoutGroups-s.layoutGroups
        ||s.layoutWork>s.maxLayoutWork||work>s.maxLayoutWork-s.layoutWork){s.layoutCaptureFailed=true;return false;}
    s.layoutBytes+=bytes;s.layoutGroups+=groups;s.layoutWork+=work;return true;
}

void dx_iface::addDxfLayoutSource(const DRW_Layout& value,const DRW_RawDxfObject& raw) {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  const auto fail = [&]() { s.layoutCaptureFailed = true; };
  if (s.layoutCaptureFailed)
    return;
  dxfRW::DxfReadContext live;
  dxfRW::DxfLayoutSourceView publication;
  if (!tableSourceCaptureOpen() || !s.entitiesReadInput ||
      !s.entitiesReadInput->getDxfReadContext(live) ||
      !s.entitiesReadInput->getDxfLayoutSourceView(publication) ||
      publication.phase != dxfRW::DxfLayoutSourceView::Phase::Source ||
      publication.model != &value || publication.source != &raw ||
      s.layoutPendingModel || s.layoutPendingHandle ||
      s.layoutRecords >= s.maxLayoutRecords || !value.handle ||
      typeid(value) != typeid(DRW_Layout) || value.tType != DRW::LAYOUT ||
      raw.handle != value.handle || raw.parentHandle != value.parentHandle ||
      !asciiIdentifierEquals(raw.name, "LAYOUT") ||
      raw.groups.size() != raw.rawValues.size() ||
      raw.m_version != live.sourceVersion || raw.hasRawValues == live.binary ||
      live.sourceVersion < DRW::AC1021 || live.sourceVersion > DRW::AC1032 ||
      live.codecVersion != DRW::AC1021 || live.codecCodePage.size() > 128u ||
      s.layoutInputs.count(value.handle)) {
    fail();
    return;
  }
    const auto groups=raw.groups.size();std::size_t bytes=sizeof(dx_data::TableDxfSourceCapture::LayoutInput)+sizeof(dx_data::TableDxfSourceCapture::LayoutCaptured)+32u*sizeof(void*);
    std::size_t model=0u,items=0u,rawBytes=sizeof(raw),work=0u;
    if(!addAssociativeSlotBytes(groups,64u,work)||!chargeLayoutSource(0u,0u,work))return;
    if(!estimateLayoutTypedBytes(value,model,items)||!addAssociativeRetainedBytes(raw.name.size(),rawBytes)
        ||!addAssociativeSlotBytes(groups,sizeof(DRW_Variant)+sizeof(UTF8STRING),rawBytes)){fail();return;}
    for(std::size_t i=0;i<groups;++i) {
        std::size_t payload=0u;
        if(raw.groups[i].code()==0||!dx_compound_source::scalarType(raw.groups[i])||!raw.groups[i].estimateRetainedPayloadBytes(s.maxLayoutBytes,payload)
            ||!addAssociativeRetainedBytes(payload,rawBytes)||!addAssociativeRetainedBytes(raw.rawValues[i].size(),rawBytes)){fail();return;}
    }
    if(!addAssociativeSlotBytes(model,2u,bytes)||!addAssociativeSlotBytes(rawBytes,2u,bytes)
        ||!addAssociativeRetainedBytes(sizeof(dx_data::TableDxfSourceCapture::EntitiesReadContext)+live.codecCodePage.size(),bytes)
        ||!addAssociativeRetainedBytes(live.declaration.size(),bytes)||!chargeLayoutSource(bytes,groups,bytes)){fail();return;}
    ++s.layoutRecords;
    try {
        using Input=dx_data::TableDxfSourceCapture::LayoutInput;using Context=dx_data::TableDxfSourceCapture::EntitiesReadContext;
        auto context=std::make_shared<Context>();context->sourceVersion=live.sourceVersion;context->codecVersion=live.codecVersion;
        context->codecCodePage=live.codecCodePage;context->declaration=live.declaration;context->hasDeclaration=live.hasDeclaration;
        context->compatibilityProfile=live.compatibilityProfile;context->textEncoding=live.textEncoding;context->codePagePolicy=live.codePagePolicy;
        context->binary=live.binary;context->applyExtrusion=live.applyExtrusion;context->captured=true;
        auto input=std::make_shared<Input>();input->container=cData;input->generation=s.generation;input->containerId=cData->m_entitiesContainerIdentity.value;
        input->state=dxfLayout::Decoder::observe(value);input->context=std::move(context);
        input->model=std::make_shared<const DRW_Layout>(value);input->raw=std::make_shared<const DRW_RawDxfObject>(raw);
        if(!s.layoutInputs.emplace(value.handle,dx_data::TableDxfSourceCapture::LayoutCaptured{std::move(input)}).second){fail();return;}
        s.layoutPendingModel=&value;s.layoutPendingHandle=value.handle;
    }catch(...){fail();}
}

void dx_iface::pairLayoutSource(const DRW_Layout& value) noexcept {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  if (s.layoutCaptureFailed)
    return;
  dxfRW::DxfLayoutSourceView publication;
  const bool publishing =
      s.entitiesReadInput &&
      s.entitiesReadInput->getDxfLayoutSourceView(publication);
  if (!s.layoutPendingHandle && !s.layoutPendingModel) {
    if (publishing &&
        publication.phase == dxfRW::DxfLayoutSourceView::Phase::Typed)
      s.layoutCaptureFailed = true;
    return;
  }
    const auto pending=s.layoutInputs.find(s.layoutPendingHandle);using Pair=dx_data::TableDxfSourceCapture::LayoutPair;
    if(!tableSourceCaptureOpen()||!publishing||publication.phase!=dxfRW::DxfLayoutSourceView::Phase::Typed||publication.model!=&value
        ||s.layoutPendingModel!=&value||pending==s.layoutInputs.end()||pending->second.pair!=Pair::Pending||value.handle!=s.layoutPendingHandle) {
        s.layoutCaptureFailed=true;s.layoutPendingHandle=0u;s.layoutPendingModel=nullptr;return;
    }
    auto& row=pending->second;const auto& input=*row.input;
    row.pair=!(dxfLayout::Decoder::observe(value)==input.state)?Pair::StateMismatch:
        dxfLayout::Decoder::sameModel(*input.model,value,[&](const auto& a,const auto& b){return standardDwgCommonEqual(a,b,input.context->sourceVersion);})
        ?Pair::Matched:Pair::ModelMismatch;
    s.layoutPendingHandle=0u;s.layoutPendingModel=nullptr;
}

void dx_iface::finishLayoutSourceAudits(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;using A=dx_data::TableDxfSourceCapture::LayoutAudit;using Pair=dx_data::TableDxfSourceCapture::LayoutPair;
    if(s.layoutCaptureFailed||!s.successful)return;
    try {for(const auto& row:s.layoutInputs) {
        const auto& source=*row.second.input;const auto& raw=*source.raw;const auto& context=*source.context;
        std::size_t rawBytes=0u,modelBytes=0u,items=0u,bytes=sizeof(A)+32u*sizeof(void*),work=0u;
        if(!estimateRawDxfObjectBytes(raw,rawBytes)||!estimateLayoutTypedBytes(*source.model,modelBytes,items)
            ||!addAssociativeSlotBytes(rawBytes,6u,bytes)||!addAssociativeSlotBytes(modelBytes,3u,bytes)
            ||!addAssociativeSlotBytes(raw.groups.size(),sizeof(dx_layout_source::Span),bytes)
            ||!addAssociativeSlotBytes(raw.groups.size(),128u,work)||!addAssociativeRetainedBytes(bytes,work)||!chargeLayoutSource(bytes,0u,work))return;
        auto audit=std::make_shared<A>();audit->input=row.second.input;audit->index=s.layoutAuditOwners.size();
        audit->profile=dx_layout_source::audit(raw);audit->profilesMatched=audit->profile.complete();
        if(row.second.pair!=Pair::Matched)audit->state=A::State::PairMismatch;
        else {
            std::string wire;if(!tableResourceSourceBody(raw,s.maxLayoutBytes,wire)){s.layoutCaptureFailed=true;return;}
            dxfRW::DxfObjectsWriteView view{};view.bytes=wire;view.version=context.sourceVersion;view.binary=context.binary;
            view.codePage=context.codecCodePage;view.compatibilityProfile=context.compatibilityProfile;
            dx_standard_output::InputBuffer buffer(wire);std::istream input(&buffer);auto budget=std::make_shared<DxfReadRetainedBudget>(s.maxLayoutBytes);
            auto reader=dx_standard_output::readerFor(input,view,budget);if(!reader){s.layoutCaptureFailed=true;return;}
            reader->setDxfCodePagePolicy(context.codePagePolicy);reader->setDxfTextEncoding(context.textEncoding);reader->setSemanticStringMode(true);
            reader->setRecordBudget(raw.groups.size());reader->setTypedVariantNodeBudget(raw.groups.size());reader->setDecodeWorkBudget(s.maxLayoutWork-s.layoutWork);
            DRW_Layout parsed;dxfLayout::Decoder decoder(parsed);int code=0;bool decoded=true;
            while(buffer.position()<wire.size())if(!reader->readRec(&code)||code==0||!decoder.parseCode(code,reader)){decoded=false;break;}
            if(!chargeLayoutSource(0u,0u,reader->decodeWorkCount()))return;
            if(!decoded||reader->recordCount()!=raw.groups.size()||budget->exceeded()||reader->recordBudgetExceeded()||reader->tokenByteBudgetExceeded()
                ||reader->inputByteBudgetExceeded()||reader->decodeWorkBudgetExceeded()||reader->typedVariantNodeBudgetExceeded()){s.layoutCaptureFailed=true;return;}
            audit->replayState=dxfLayout::Decoder::observe(parsed);
            audit->modeledMatched=dxfLayout::Decoder::sameModel(parsed,*source.model,[&](const auto& a,const auto& b){return standardDwgCommonEqual(a,b,context.sourceVersion);});
            if(!source.state.complete()||!audit->replayState.complete()||!(source.state==audit->replayState))audit->state=A::State::StateMismatch;
            else if(!audit->modeledMatched)audit->state=A::State::ModelMismatch;
            else audit->state=audit->profilesMatched?A::State::Matched:A::State::ProfileMismatch;
        }
        s.layoutAuditOwners.push_back(audit);s.layoutAudits.emplace(row.first,std::move(audit));
    }}catch(...){s.layoutCaptureFailed=true;}
}

void dx_iface::addSection(const DRW_Section& data) {
    if (cData == nullptr || cData->sectionRecordsCaptureFailed)
        return;
    if (cData->sectionRecordsRetainedRecords
            >= SectionCaptureMaxRecords) {
        cData->sectionRecordsCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateSectionRetainedBytes(data, estimatedBytes)
        || cData->sectionRecordsRetainedBytes
            > SectionCaptureMaxRetainedBytes
        || estimatedBytes > SectionCaptureMaxRetainedBytes
                                - cData->sectionRecordsRetainedBytes) {
        cData->sectionRecordsCaptureFailed = true;
        return;
    }

    try {
        cData->sectionRecords.push_back(data);
        ++cData->sectionRecordsRetainedRecords;
        cData->sectionRecordsRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->sectionRecordsCaptureFailed = true;
    }
}
