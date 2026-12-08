#line 4338 "tests/table_content_dxf_tests.cpp"
namespace {
bool mapProfileTests(const std::filesystem::path& dir) {
    const auto fail=[](const std::string& text){std::cerr<<text<<'\n';return false;};
    const auto path=dir/"map-profile.dxf";
    const auto mapSlot=[](const Tags& tags,int code,const std::string& value) {
        for(auto i=slot(tags,5,"C120");i<tags.size() && (tags[i].code!=0);++i)
            if(tags[i].code==code && tags[i].value==value)return i;
        throw std::runtime_error("map mutation slot missing");
    };
    const auto payloadMatches=[](const DRW_CellStyleMap& map) {
        if(!map.finalizeDxf()||map.handle!=0xC120u||map.parentHandle!=0xC110u
            ||map.reactorHandles!=std::vector<std::uint32_t>{0xC110u}||map.m_cellStyles.size()!=3u)return false;
        const auto plainColor=[](const DRW_TableStyleCmcColor& color) {
            return color.m_rgb==-1&&color.m_name.empty()&&color.m_bookName.empty()
                &&color.m_method==0&&color.m_flags==0&&color.m_reservedIndex==0;
        };
        const int ids[]{1,2,101};
        for(unsigned i=0;i<3u;++i) {
            const auto& s=map.m_cellStyles[i];const auto& f=s.m_contentFormat;
            if(s.m_type!=5||!s.m_hasData||s.m_propertyOverrideFlags!=512u||s.m_mergeFlags!=32768u
                ||s.m_backgroundColor!=257||!plainColor(s.m_backgroundColorCmc)||s.m_contentLayout!=1u
                ||s.m_marginOverrideFlags!=1||s.m_verticalMargin!=1||s.m_horizontalMargin!=2
                ||s.m_bottomMargin!=3||s.m_rightMargin!=4||s.m_marginHorizontalSpacing!=5||s.m_marginVerticalSpacing!=6
                ||s.m_id!=ids[i]||s.m_styleClass!=1||s.m_name!="generated-rich-"+std::to_string(ids[i])||s.m_borders.size()!=6u
                ||f.m_propertyOverrideFlags!=3u||f.m_propertyFlags!=256u||f.m_valueDataType!=512||f.m_valueUnitType!=0
                ||f.m_valueFormatString!="fmt-é"||f.m_rotation!=0.125||f.m_blockScale!=2||f.m_cellAlignment!=5
                ||f.m_contentColor!=0||f.m_contentColorCmc.m_rgb!=1193046||f.m_contentColorCmc.m_method!=0xC2u
                ||f.m_contentColorCmc.m_flags!=3u||f.m_contentColorCmc.m_reservedIndex!=0
                ||f.m_contentColorCmc.m_name!="legacy-color-"+std::to_string(ids[i])
                ||f.m_contentColorCmc.m_bookName!="legacy-book"
                ||f.m_textStyleHandle!=0xC101u||f.m_textHeight!=3.25)return false;
            for(unsigned edge=0;edge<6u;++edge) {
                const auto& b=s.m_borders[edge];
                if(b.m_edgeFlags!=static_cast<int>(1u<<edge)||b.m_propertyOverrideFlags!=63||b.m_borderType!=2
                    ||b.m_color!=7||!plainColor(b.m_colorCmc)||b.m_lineWeight!=17||b.m_lineTypeHandle!=0xC102u
                    ||b.m_visible!=1||b.m_doubleLineSpacing!=0.25)return false;
            }
        }
        return true;
    };
    const std::vector<std::function<void(Tags&)>> faults{
        [mapSlot](auto& t){t[mapSlot(t,62,"257")].value="258";},
        [mapSlot](auto& t){t[mapSlot(t,62,"257")].value="-1";},
        [mapSlot](auto& t){const auto i=mapSlot(t,62,"257");t.insert(t.begin()+static_cast<std::ptrdiff_t>(i+1u),{420,"1193046"});},
        [mapSlot](auto& t){const auto i=mapSlot(t,62,"257");t.insert(t.begin()+static_cast<std::ptrdiff_t>(i+1u),{430,"unproved-none-name"});},
        [mapSlot](auto& t){const auto i=mapSlot(t,62,"257");t.insert(t.begin()+static_cast<std::ptrdiff_t>(i+1u),{431,"unproved-none-book"});},
        [mapSlot](auto& t){t[mapSlot(t,62,"0")].value="257";},
        [mapSlot](auto& t){t[mapSlot(t,62,"7")].value="257";},
        [mapSlot](auto& t){t[mapSlot(t,90,"3")].value="4";},
        [mapSlot](auto& t){const auto i=mapSlot(t,1,"CELLSTYLE_BEGIN");t[i+1u].value="2";},
        [mapSlot](auto& t){const auto i=mapSlot(t,1,"CELLSTYLE_BEGIN");t[i+1u].value="5";},
        [mapSlot](auto& t){const auto i=mapSlot(t,1,"CELLSTYLE_BEGIN");t[i+1u].value="0";},
        [mapSlot](auto& t){const auto i=mapSlot(t,1,"CELLSTYLE_BEGIN");t[i+1u].value="-1";},
        [mapSlot](auto& t){t[mapSlot(t,309,"GRIDFORMAT_END")].value="UNKNOWN_GRID_END";},
        [mapSlot](auto& t){const auto i=mapSlot(t,340,"C102");t.erase(t.begin()+static_cast<std::ptrdiff_t>(i));},
        [mapSlot](auto& t){const auto i=mapSlot(t,94,"6");t[i].value="7";},
        [mapSlot](auto& t){const auto i=mapSlot(t,309,"CELLSTYLE_END");t.insert(t.begin()+static_cast<std::ptrdiff_t>(i),{100,"UnknownMapSubclass"});}
    };
    unsigned routes=0u,negative=0u,revisionChecks=0u,versionless=0u,budgetRetries=0u;
    for(const char* revision:{"AC1021","AC1024","AC1027","AC1032"})for(bool binary:{false,true}) {
        const auto good=richMapSource(revision);Probe probe;dx_data data;
        if(!write(path,good,binary)||!probe.fileImport(path.string(),&data,false)||probe.mapCallbacks!=1u||probe.rawMapCallbacks!=1u
            ||data.cellStyleMaps.size()!=1u||!payloadMatches(data.cellStyleMaps.front())
            ||dx_iface::tableContentBindingReport(data).state!=dx_iface::TableBindingState::Bound)return fail("rich map source payload/binding failed");
        ++routes;
        for(std::size_t index=0;index<faults.size();++index) {
            auto bad=good;faults[index](bad);dx_data rejected;
            const auto callbacks=probe.mapCallbacks,raw=probe.rawMapCallbacks;
            if(!write(path,bad,binary)||!probe.fileImport(path.string(),&rejected,false)||probe.mapCallbacks!=callbacks
                ||probe.rawMapCallbacks!=raw+1u||!rejected.cellStyleMaps.empty()
                ||dx_iface::tableContentBindingReport(rejected).state!=dx_iface::TableBindingState::MissingTarget)
                return fail("malformed map published typed data index="+std::to_string(index));
            dx_data corrected;
            if(!write(path,good,binary)||!probe.fileImport(path.string(),&corrected,false)
                ||corrected.cellStyleMaps.size()!=1u||!payloadMatches(corrected.cellStyleMaps.front())
                ||dx_iface::tableContentBindingReport(corrected).state!=dx_iface::TableBindingState::Bound)return fail("map profile corrected import failed");
            ++negative;
        }
        // A valid ID 4 is revision-specific, not a text codec tier decision.
        auto id4=good;
        const auto cell=slot(id4,1,"TABLECELL_BEGIN");id4[cell+1u].value="4";
        const auto identity=mapSlot(id4,1,"CELLSTYLE_BEGIN");id4[identity+1u].value="4";
        // Local ID 101 must remain in the map, while ID 1 is no longer used.
        const auto column=slot(id4,1,"TABLECOLUMN_BEGIN");id4[column+1u].value="4";
        dx_data versioned;const auto callbacks=probe.mapCallbacks;
        const bool modern=std::string(revision)!="AC1021";
        if(!write(path,id4,binary)||!probe.fileImport(path.string(),&versioned,false)
            ||probe.mapCallbacks!=callbacks+(modern?1u:0u)
            ||dx_iface::tableContentBindingReport(versioned).state!=(modern?dx_iface::TableBindingState::Bound:dx_iface::TableBindingState::SourceNotReady))
            return fail("declared-revision ID 4 check failed");
        ++revisionChecks;
        // Direct/internal readers with no declared source revision stay at
        // the conservative codec tier; do not silently assume R24.
        struct ExposedMap:DRW_CellStyleMap{using DRW_CellStyleMap::parseCode;};
        std::ostringstream body;
        const auto begin=mapSlot(id4,5,"C120");auto end=begin;while(id4[end].code!=0)++end;
        for(auto i=begin;i<end;++i)body<<id4[i].code<<'\n'<<id4[i].value<<'\n';
        std::istringstream stream(body.str());std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&stream));ExposedMap direct;
        int code=0;while(reader->readRec(&code))if(!direct.parseCode(code,reader))return false;
        if(reader->hasSourceVersion()||direct.finalizeDxf())return fail("versionless direct map assumed R24");
        ++versionless;
        // A public-reader retention failure cannot publish a partial typed or
        // raw map. Reuse the same codec for the explicitly increased-budget retry.
        Tags isolated{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,revision},{0,"ENDSEC"},
            {0,"SECTION"},{2,"OBJECTS"}};
        const auto record=slot(good,5,"C120")-1u;auto recordEnd=record+1u;
        while(good[recordEnd].code!=0)++recordEnd;
        isolated.insert(isolated.end(),good.begin()+static_cast<std::ptrdiff_t>(record),good.begin()+static_cast<std::ptrdiff_t>(recordEnd));
        isolated.insert(isolated.end(),{{0,"ENDSEC"},{0,"EOF"}});
        isolated[mapSlot(isolated,300,"generated-rich-1")].value=std::string(16000u,'q');
        if(!write(path,isolated,binary))return false;
        dxfRW codec(path.string().c_str());codec.setDxfReadRetainedByteBudget(4096u);
        Probe bounded;dx_data shortBudget;bounded.cData=&shortBudget;bounded.currentBlock=shortBudget.mBlock;
        if(codec.read(&bounded,false)||bounded.mapCallbacks||bounded.rawMapCallbacks)
            return fail("short public budget published a partial map");
        codec.setDxfReadRetainedByteBudget(2u*1024u*1024u);
        dx_data restored;bounded.cData=&restored;bounded.currentBlock=restored.mBlock;
        if(!codec.read(&bounded,false)||bounded.mapCallbacks!=1u||bounded.rawMapCallbacks!=1u
            ||restored.cellStyleMaps.size()!=1u||restored.cellStyleMaps.front().m_cellStyles[0].m_name.size()!=16000u)
            return fail("public map budget retry failed");
        ++budgetRetries;
    }
    DRW_CellStyleMap native;DRW_TableStyleCellStyle nativeStyle;
    nativeStyle.m_type=5;nativeStyle.m_hasData=true;nativeStyle.m_backgroundColor=256;
    nativeStyle.m_contentFormat.m_cellAlignment=5;nativeStyle.m_id=101;nativeStyle.m_styleClass=1;
    native.m_cellStyles.push_back(nativeStyle);
    if(!native.validateDwgPayload(DRW::AC1021))return fail("native guard control was not initially writable");
    native.m_cellStyles[0].m_backgroundColor=257;
    if(native.validateDwgPayload(DRW::AC1021))return fail("DXF no-color source profile widened native CMC output");
    std::cout<<"CELLSTYLEMAP source: "<<routes<<" rich routes; "<<negative<<" malformed/recovery pairs; "
        <<revisionChecks<<" declared revision checks; "<<versionless<<" versionless refusals; "<<budgetRetries<<" budget retries; native guard retained\n";
    return routes==8u&&negative==faults.size()*routes&&revisionChecks==8u&&versionless==8u&&budgetRetries==8u;
}

bool mapSourceProofTests(const std::filesystem::path& dir) {
    using S=dx_iface::TableBindingState;using R=dx_tableResourceRole;
    const auto fail=[](const std::string& text){std::cerr<<text<<'\n';return false;};
    const auto path=dir/"map-source-proof.dxf";
    std::vector<std::function<void(DRW_CellStyleMap&)>> mutations{
        [](auto& m){m.name="unserialized base name";},[](auto& m){m.flags=1;},
        [](auto& m){m.parentHandle=0;},[](auto& m){m.xDictHandle=0xABu;},
        [](auto& m){m.reactorHandles.push_back(0xABu);},
        [](auto& m){m.setDwgCommonObjectState(m.reactorCount()+1,m.extensionDictionaryFlag(),m.hasDataStorageBinaryData());},
        [](auto& m){m.setDwgCommonObjectState(m.reactorCount(),m.extensionDictionaryFlag()^1u,m.hasDataStorageBinaryData());},
        [](auto& m){m.setDwgCommonObjectState(m.reactorCount(),m.extensionDictionaryFlag(),true);},
        [](auto& m){m.setDwgCommonLinkTailValidated(true);},
        [](auto& m){m.pendingAppIdResolutions.push_back({0u,1u,0u,false});},
        [](auto& m){m.pendingLayerRefResolutions.push_back({0u,1u,0u,false});},
        [](auto& m){m.appData.front().front().addString(300,"changed common app data");},
        [](auto& m){for(auto* v:m.extData)if(v && v->code()==1000){v->addString(1000,"changed XDATA");break;}},
        [](auto& m){DRW_DwgSubrecordRange r{};m.m_subrecordRanges.push_back(r);},
        [](auto& m){m.m_cellStyles.pop_back();}
    };
    for(unsigned index=0;index<3u;++index) {
        const auto integer=[&](int DRW_TableStyleCellStyle::* member) {
            mutations.push_back([=](auto& m){++(m.m_cellStyles[index].*member);});
        };
        for(auto field:{&DRW_TableStyleCellStyle::m_type,&DRW_TableStyleCellStyle::m_backgroundColor,
            &DRW_TableStyleCellStyle::m_marginOverrideFlags,&DRW_TableStyleCellStyle::m_id,&DRW_TableStyleCellStyle::m_styleClass})integer(field);
        for(auto field:{&DRW_TableStyleCellStyle::m_propertyOverrideFlags,&DRW_TableStyleCellStyle::m_mergeFlags,&DRW_TableStyleCellStyle::m_contentLayout})
            mutations.push_back([=](auto& m){++(m.m_cellStyles[index].*field);});
        for(auto field:{&DRW_TableStyleCellStyle::m_verticalMargin,&DRW_TableStyleCellStyle::m_horizontalMargin,
            &DRW_TableStyleCellStyle::m_bottomMargin,&DRW_TableStyleCellStyle::m_rightMargin,
            &DRW_TableStyleCellStyle::m_marginHorizontalSpacing,&DRW_TableStyleCellStyle::m_marginVerticalSpacing})
            mutations.push_back([=](auto& m){(m.m_cellStyles[index].*field)+=0.5;});
        mutations.push_back([=](auto& m){m.m_cellStyles[index].m_hasData=false;});
        mutations.push_back([=](auto& m){m.m_cellStyles[index].m_name+=" edited";});
        for(auto field:{&DRW_TableStyleContentFormat::m_propertyOverrideFlags,&DRW_TableStyleContentFormat::m_propertyFlags})
            mutations.push_back([=](auto& m){++(m.m_cellStyles[index].m_contentFormat.*field);});
        for(auto field:{&DRW_TableStyleContentFormat::m_valueDataType,&DRW_TableStyleContentFormat::m_valueUnitType,
            &DRW_TableStyleContentFormat::m_cellAlignment,&DRW_TableStyleContentFormat::m_contentColor})
            mutations.push_back([=](auto& m){++(m.m_cellStyles[index].m_contentFormat.*field);});
        for(auto field:{&DRW_TableStyleContentFormat::m_rotation,&DRW_TableStyleContentFormat::m_blockScale,&DRW_TableStyleContentFormat::m_textHeight})
            mutations.push_back([=](auto& m){(m.m_cellStyles[index].m_contentFormat.*field)+=0.5;});
        mutations.push_back([=](auto& m){m.m_cellStyles[index].m_contentFormat.m_valueFormatString+=" edited";});
        mutations.push_back([=](auto& m){++m.m_cellStyles[index].m_contentFormat.m_textStyleHandle;});
        const auto colorMutations=[&](bool background) {
            const auto color=[=](DRW_CellStyleMap& m)->DRW_TableStyleCmcColor& {
                return background?m.m_cellStyles[index].m_backgroundColorCmc:m.m_cellStyles[index].m_contentFormat.m_contentColorCmc;
            };
            mutations.push_back([=](auto& m){++color(m).m_rgb;});
            mutations.push_back([=](auto& m){++color(m).m_method;});
            mutations.push_back([=](auto& m){++color(m).m_flags;});
            mutations.push_back([=](auto& m){++color(m).m_reservedIndex;});
            mutations.push_back([=](auto& m){color(m).m_name="changed name";});
            mutations.push_back([=](auto& m){color(m).m_bookName="changed book";});
        };
        colorMutations(true);colorMutations(false);
        for(unsigned border=0;border<6u;++border) {
            for(auto field:{&DRW_TableStyleBorder::m_edgeFlags,&DRW_TableStyleBorder::m_propertyOverrideFlags,
                &DRW_TableStyleBorder::m_borderType,&DRW_TableStyleBorder::m_color,&DRW_TableStyleBorder::m_lineWeight,&DRW_TableStyleBorder::m_visible})
                mutations.push_back([=](auto& m){++(m.m_cellStyles[index].m_borders[border].*field);});
            mutations.push_back([=](auto& m){++m.m_cellStyles[index].m_borders[border].m_lineTypeHandle;});
            mutations.push_back([=](auto& m){m.m_cellStyles[index].m_borders[border].m_doubleLineSpacing+=0.5;});
            mutations.push_back([=](auto& m){++m.m_cellStyles[index].m_borders[border].m_colorCmc.m_rgb;});
            mutations.push_back([=](auto& m){++m.m_cellStyles[index].m_borders[border].m_colorCmc.m_method;});
            mutations.push_back([=](auto& m){++m.m_cellStyles[index].m_borders[border].m_colorCmc.m_flags;});
            mutations.push_back([=](auto& m){++m.m_cellStyles[index].m_borders[border].m_colorCmc.m_reservedIndex;});
            mutations.push_back([=](auto& m){m.m_cellStyles[index].m_borders[border].m_colorCmc.m_name="changed name";});
            mutations.push_back([=](auto& m){m.m_cellStyles[index].m_borders[border].m_colorCmc.m_bookName="changed book";});
        }
        mutations.push_back([=](auto& m){m.m_cellStyles[index].m_borders.pop_back();});
    }
    const std::vector<std::function<void(DRW_RawDxfObject&)>> rawFaults{
        [](auto& r){r.rawValues.pop_back();},[](auto& r){r.hasRawValues=!r.hasRawValues;},
        [](auto& r){r.parentHandle=0;},[](auto& r){r.m_version=DRW::AC1018;},
        [](auto& r){r.groups.back().addString(309,"UNKNOWN_END");},
        [](auto& r){r.groups.pop_back();r.rawValues.pop_back();},
        [](auto& r){r.groups[0].addString(5,"C121");},
        [](auto& r){r.groups.emplace_back(100,"UnknownSubclass");r.rawValues.push_back("UnknownSubclass");},
        [](auto& r){r.rawValues[0]="wrong scalar";},
        [](auto& r){r.groups.emplace_back(10,DRW_Coord(1,2,3));r.rawValues.push_back("1");},
        [](auto& r){r.groups.front().setLayerRefName("not raw scalar metadata");}
    };
    unsigned routes=0u,negative=0u,rawRefusals=0u,boundaries=0u,sourceControls=0u;
    for(const char* revision:{"AC1021","AC1024","AC1027","AC1032"})for(bool binary:{false,true}) {
        auto tags=richMapSource(revision);const auto mapStart=slot(tags,5,"C120");auto mapEnd=mapStart;
        while(tags[mapEnd].code!=0)++mapEnd;
        tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(mapEnd),{{1001,"PROOF_APP"},{1000,"common ^J text-é"},
            {1002,"{"},{1003,"PROOF_LAYER"},{1005,"C101"},{1004,"01020304"},{1070,"12"},{1002,"}"}});
        tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(mapStart+1u),{{102,"{PROOF_META"},{300,"application payload"},{102,"}"}});
        if(!write(path,tags,binary))return false;
        Probe probe;dx_data clean;
        if(!probe.fileImport(path.string(),&clean,false))return fail("map proof source import failed");
        const auto report=dx_iface::tableContentBindingReport(clean);
        const auto& frozen=DxIfaceTableSourceTestAccess::mapResource(clean);
        // Two additional ATTDEF candidate records are captured, not two new
        // qualified families. Their modeled fields agree; full profiles do not.
        if(report.state!=S::Bound||report.sourceMapMatches!=1u||report.sourceStyleMatches!=1u||report.resourceProofRecords!=16u
            ||!DxIfaceTableSourceTestAccess::provisionalAttdefs(clean)||!frozen.rawTypedMatched
            ||frozen.references.empty()||!frozen.raw)return fail("map canonical proof failed");
        std::array<unsigned,11> roles{};unsigned handles=0u;
        for(const auto& ref:frozen.references) {
            ++roles[static_cast<unsigned>(ref.kind)];const auto& group=frozen.raw->groups.at(ref.groupIndex);
            if(group.code()!=ref.code)return fail("map reference span differs");
            if(ref.kind==R::LocalStyleDefinition) {if(group.i_val()!=static_cast<int>(ref.value))return false;}
            else if(ref.kind!=R::AppIdName&&ref.kind!=R::LayerName) {
                if(group.type()!=DRW_Variant::STRING||std::stoul(*group.content.s,nullptr,16)!=ref.value)return false;
                ++handles;
            }
        }
        const auto actualHandles=std::count_if(frozen.raw->groups.begin(),frozen.raw->groups.end(),[](const auto& v){return isDxfHandleCode(v.code());});
        if(handles!=actualHandles||roles[static_cast<unsigned>(R::TextStyle)]!=3u||roles[static_cast<unsigned>(R::LineType)]!=18u
            ||roles[static_cast<unsigned>(R::LocalStyleDefinition)]!=3u||roles[static_cast<unsigned>(R::AppIdName)]!=1u
            ||roles[static_cast<unsigned>(R::LayerName)]!=1u||roles[static_cast<unsigned>(R::XdataObjectId)]!=1u)return fail("map role census differs");
        ++routes;
        for(std::size_t i=0;i<mutations.size();++i) {
            probe.alterMap=mutations[i];dx_data bad;
            if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound
                ||DxIfaceTableSourceTestAccess::mapResource(bad).rawTypedMatched
                ||!DxIfaceTableSourceTestAccess::mapResource(bad).references.empty())return fail("typed map mutation escaped index="+std::to_string(i));
            probe.alterMap={};dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return fail("map proof same-facade recovery failed");
            probe.clear(); // Keep repeated proof controls from retaining every callback observation.
            ++negative;
        }
        for(std::size_t i=0;i<rawFaults.size();++i) {
            probe.alterMapRaw=rawFaults[i];dx_data bad;
            if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound
                ||!DxIfaceTableSourceTestAccess::mapResource(bad).references.empty())return fail("raw map mutation escaped index="+std::to_string(i));
            if(i+2u>=rawFaults.size() && DxIfaceTableSourceTestAccess::mapResource(bad).raw)
                return fail("unsupported raw map payload copied before refusal");
            probe.alterMapRaw={};dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return fail("raw map recovery failed");
            probe.clear();
            ++rawRefusals;
        }
        for(unsigned i=0;i<8u;++i) {
            dx_data limited;
            DxIfaceTableSourceTestAccess::resourceProofLimits(limited,
                i==0?report.resourceProofRecords-1u:i==4?report.resourceProofRecords:100000u,
                i==1?report.resourceProofGroups-1u:i==5?report.resourceProofGroups:4000000u,
                i==2?report.resourceProofBytes-1u:i==6?report.resourceProofBytes:64u*1024u*1024u,
                i==3?report.resourceProofWork-1u:i==7?report.resourceProofWork:4000000u);
            if(!probe.fileImport(path.string(),&limited,false)
                ||dx_iface::tableContentBindingReport(limited).state!=(i<4?S::CaptureFailed:S::Bound))return fail("map proof boundary failed index="+std::to_string(i));
            ++boundaries;
        }
        for(unsigned mode=0;mode<3u;++mode) {
            probe.skipMapRaw=mode==0u;probe.duplicateMapRaw=mode!=0u;dx_data bad;
            if(mode==2u)probe.alterMapRaw=rawFaults.back();
            if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state!=(mode==0u?S::ResourceProofMissing:S::CaptureFailed))return fail("missing/duplicate map source qualified");
            probe.skipMapRaw=false;probe.duplicateMapRaw=false;probe.alterMapRaw={};dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return fail("map source callback recovery failed");
            ++sourceControls;
        }
        // A consistent but unestablished common handle role is still unknown,
        // even though its raw/typed payload can be proved exactly.
        auto unknown=tags;const auto app=slot(unknown,300,"application payload");
        unknown.insert(unknown.begin()+static_cast<std::ptrdiff_t>(app+1u),{330,"C101"});
        if(!write(path,unknown,binary))return false;
        dx_data opaque;if(!probe.fileImport(path.string(),&opaque,false))return false;
        const auto unknownReport=dx_iface::tableContentBindingReport(opaque);
        if(unknownReport.state!=S::UnknownRole||unknownReport.sourceMapMatches!=1u||unknownReport.unknownResourceReferences!=1u)
            return fail("unknown common role acquired target qualification");
        if(!write(path,tags,binary))return false;
        clean.cellStyleMaps.front().m_cellStyles[0].m_name="live edit";
        clean.rawCellStyleMaps.front().groups.clear();
        const auto again=dx_iface::tableContentBindingReport(clean);
        if(again.state!=S::Bound||again.resourceProofWork!=report.resourceProofWork||!DxIfaceTableSourceTestAccess::mapResource(clean).raw->groups.size())return fail("editable carrier changed immutable source proof");
    }
    std::cout<<"CELLSTYLEMAP proof: "<<routes<<" routes; "<<mutations.size()<<" typed mutation kinds; "<<negative<<" mismatch/recovery pairs; "
        <<rawRefusals<<" raw refusals/recoveries; "<<boundaries<<" boundaries; "<<sourceControls<<" callback/recovery controls; exact roles and immutable cache\n";
    return routes==8u&&negative==mutations.size()*routes&&rawRefusals==rawFaults.size()*routes&&boundaries==64u&&sourceControls==24u;
}

Tags legacyTableStyleSource(const std::string& revision) {
    auto tags=richMapSource(revision);
    const auto begin=slot(tags,5,"C100");auto end=begin+1u;while(tags[end].code!=0)++end;
    for(auto i=begin;i<end;++i)if(tags[i].code==3)tags[i].value="local table ^J description-é";
    Tags rows;
    for(unsigned row=0;row<3u;++row) {
        rows.insert(rows.end(),{{7,"TableFont-é"},{140,std::to_string(row+2)+".5"},{170,"5"},
            {62,"256"},{420,"1193046"},{430,"Ink-é"},{431,"Book-é"},
            {63,"7"},{283,"1"},{90,"512"},{91,"0"},{1,"row ^J format-é"}});
        for(int edge=0;edge<6;++edge)rows.insert(rows.end(),{{274+edge,std::to_string(17+edge)},
            {284+edge,std::to_string(edge%2)},{64+edge,"7"},{420,"1193046"}});
    }
    rows.insert(rows.end(),{{1001,"STYLE_PROOF_APP"},{1000,"common ^J metadata-é"},{1003,"STYLE_PROOF_LAYER"},{1005,"C101"}});
    tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(end),rows.begin(),rows.end());
    return tags;
}

bool tableContentTableStyleReferenceWriteTests(
        const std::filesystem::path& dir) {
    const auto fail = [](const std::string& why) {
        std::cerr << "TABLECONTENT TABLESTYLE reference: " << why << '\n';
        return false;
    };
    const auto sourcePath = dir / "table-style-reference-source.dxf";
    const auto outputPath = dir / "table-style-reference-output.dxf";
    const std::uint32_t sourceStyleHandle = 0xC100u;
    for (bool sourceBinary : {false, true}) {
        for (bool outputBinary : {false, true}) {
            const Tags sourceTags{{0,"SECTION"},{2,"HEADER"},
                {9,"$ACADVER"},{1,"AC1027"},{0,"ENDSEC"},
                {0,"SECTION"},{2,"OBJECTS"},
                {0,"DICTIONARY"},{5,"C"},{330,"0"},
                {100,"AcDbDictionary"},{280,"0"},{281,"1"},
                {3,"ACAD_TABLESTYLE"},{350,"C130"},
                {0,"DICTIONARY"},{5,"C130"},{330,"C"},
                {100,"AcDbDictionary"},{280,"1"},{281,"1"},
                {3,"Standard"},{360,"C100"},
                {0,"TABLESTYLE"},{5,"C100"},{330,"C130"},
                {100,"AcDbTableStyle"},{280,"0"},{3,"Standard"},
                {70,"0"},{71,"0"},{40,"1"},{41,"1"},
                {280,"0"},{281,"0"},{0,"ENDSEC"},{0,"EOF"}};
            if (!write(sourcePath, sourceTags, sourceBinary))
                return fail("could not author the local TABLESTYLE source");
            dx_iface sourceReader;
            dx_data data;
            if (!sourceReader.fileImport(sourcePath.string(), &data, false)
                || data.sourceVersion != DRW::AC1027
                || data.tableStyles.size() != 1u
                || data.tableStyles.front().handle != sourceStyleHandle)
                return fail("source TABLESTYLE did not import as one typed record");

            dx_iface exporter;
            exporter.cData = &data;
            exporter.currentBlock = data.mBlock;
            DRW_TableContentObject table = tableContentScalarGrid();
            table.handle = 0xC200u;
            table.m_content.m_tableStyleHandle = sourceStyleHandle;
            table.m_content.m_columns.front().m_styleId = 1;
            table.m_content.m_rows.front().m_styleId = 2;
            table.m_content.m_rows.front().m_cells.front().m_styleId = 3;
            exporter.addTableContent(table);
            DRW_TableContentObject singleCell = tableContentScalarGrid();
            singleCell.handle = 0xC201u;
            singleCell.m_content.m_columns.resize(1u);
            singleCell.m_content.m_rows.resize(1u);
            singleCell.m_content.m_rows.front().m_cells.resize(1u);
            singleCell.m_content.m_tableStyleHandle = sourceStyleHandle;
            singleCell.m_content.m_rows.front().m_cells.front().m_styleId = 2;
            exporter.addTableContent(singleCell);
            if (!exporter.fileExport(outputPath.string(), DRW::AC1027,
                                     outputBinary, &data, true))
                return fail("rooted TABLESTYLE reference export failed");

            const auto wire = attdefWireTags(outputPath, outputBinary);
            std::string emittedStyleHandle;
            std::vector<std::string> contentStyleHandles;
            bool inTableStyle = false;
            bool inTableContent = false;
            bool inContentSubclass = false;
            bool awaitingColumnStyleId = false;
            bool awaitingRowStyleId = false;
            bool awaitingCellStyleId = false;
            std::vector<int> emittedColumnStyleIds;
            std::vector<int> emittedRowStyleIds;
            std::vector<int> emittedCellStyleIds;
            for (const AttdefWireTag& tag : wire) {
                if (tag.code == 0) {
                    inTableStyle = tag.text == "TABLESTYLE";
                    inTableContent = tag.text == "TABLECONTENT";
                    inContentSubclass = false;
                    awaitingColumnStyleId = false;
                    awaitingRowStyleId = false;
                    awaitingCellStyleId = false;
                } else if (inTableStyle && tag.code == 5) {
                    emittedStyleHandle = tag.text;
                } else if (inTableContent && tag.code == 100
                           && tag.text == "AcDbTableContent") {
                    inContentSubclass = true;
                } else if (inTableContent && inContentSubclass
                           && tag.code == 340) {
                    contentStyleHandles.push_back(tag.text);
                } else if (inTableContent && tag.code == 1
                           && tag.text == "TABLECOLUMN_BEGIN") {
                    awaitingColumnStyleId = true;
                } else if (inTableContent && tag.code == 1
                           && tag.text == "TABLEROW_BEGIN") {
                    awaitingRowStyleId = true;
                } else if (inTableContent && tag.code == 1
                           && tag.text == "TABLECELL_BEGIN") {
                    awaitingCellStyleId = true;
                } else if (awaitingCellStyleId && tag.code == 90) {
                    if (tag.kind != AttdefWireTag::Integer)
                        return fail("cell base-style ID was not an integer field");
                    emittedCellStyleIds.push_back(
                        static_cast<int>(tag.integer));
                    awaitingCellStyleId = false;
                } else if (awaitingColumnStyleId && tag.code == 90) {
                    if (tag.kind != AttdefWireTag::Integer)
                        return fail("column base-style ID was not an integer field");
                    emittedColumnStyleIds.push_back(
                        static_cast<int>(tag.integer));
                    awaitingColumnStyleId = false;
                } else if (awaitingRowStyleId && tag.code == 90) {
                    if (tag.kind != AttdefWireTag::Integer)
                        return fail("row base-style ID was not an integer field");
                    emittedRowStyleIds.push_back(
                        static_cast<int>(tag.integer));
                    awaitingRowStyleId = false;
                }
            }
            if (emittedStyleHandle.empty()
                || contentStyleHandles.size() != 2u
                || !std::all_of(contentStyleHandles.begin(),
                                contentStyleHandles.end(),
                                [&emittedStyleHandle](const auto& handle) {
                                    return handle == emittedStyleHandle;
                                })
                || emittedColumnStyleIds != std::vector<int>{1, 0, 0}
                || emittedRowStyleIds != std::vector<int>{2, 0, 0}
                || emittedCellStyleIds.size() != 5u
                || emittedCellStyleIds.front() != 3
                || !std::all_of(emittedCellStyleIds.begin() + 1,
                                emittedCellStyleIds.begin() + 4,
                                [](int styleId) { return styleId == 0; }))
                return fail("TABLECONTENT style reference or standard base-style ID did not match emitted TABLESTYLE output");
            if (emittedCellStyleIds.back() != 2)
                return fail("1x1 TABLECONTENT base-style ID did not round-trip on wire");

            dx_iface outputReader;
            dx_data parsed;
            if (!outputReader.fileImport(outputPath.string(), &parsed, false)
                || parsed.tableContents.size() != 2u
                || parsed.tableStyles.size() != 1u
                || parsed.tableContents.front().m_content.m_tableStyleHandle
                    != parsed.tableStyles.front().handle
                || parsed.tableContents.front().m_content.m_columns.front()
                    .m_styleId != 1
                || parsed.tableContents.front().m_content.m_rows.front()
                    .m_styleId != 2
                || parsed.tableContents.front().m_content.m_rows.front()
                    .m_cells.front().m_styleId != 3
                || parsed.tableContents.back().m_content.m_rows.front()
                    .m_cells.front().m_styleId != 2
                || parsed.tableStyles.front().handle
                    != static_cast<std::uint32_t>(
                        std::stoul(emittedStyleHandle, nullptr, 16)))
                return fail("fresh typed readback did not resolve TABLECONTENT to TABLESTYLE");

            DRW_TableCell& styledCell =
                data.tableContents.front().m_content.m_rows.front()
                    .m_cells.front();
            for (const int unsupportedStyleId : {4, 101}) {
                styledCell.m_styleId = unsupportedStyleId;
                const std::string sentinel =
                    "PRESERVE_TABLECONTENT_UNSUPPORTED_BASE_STYLE_"
                    + std::to_string(unsupportedStyleId);
                { std::ofstream out(outputPath, std::ios::binary); out << sentinel; }
                if (exporter.fileExport(outputPath.string(), DRW::AC1027,
                                        outputBinary, &data, false))
                    return fail("unresolved base-style ID escaped the standalone profile");
                { std::ifstream in(outputPath, std::ios::binary);
                  if (std::string(std::istreambuf_iterator<char>(in), {})
                      != sentinel)
                      return fail("base-style refusal replaced destination"); }
                if (styledCell.m_styleId != unsupportedStyleId)
                    return fail("failed export changed the caller base-style ID");
                styledCell.m_styleId = 3;
                if (!exporter.fileExport(outputPath.string(), DRW::AC1027,
                                         outputBinary, &data, false))
                    return fail("standard base-style same-adapter retry failed");
            }

            const std::uint32_t originalStyleHandle =
                data.tableContents.front().m_content.m_tableStyleHandle;
            data.tableContents.front().m_content.m_tableStyleHandle = 0xDEADu;
            const std::string styleSentinel =
                "PRESERVE_TABLECONTENT_TABLESTYLE_DESTINATION";
            { std::ofstream out(outputPath, std::ios::binary); out << styleSentinel; }
            if (exporter.fileExport(outputPath.string(), DRW::AC1027,
                                    outputBinary, &data, false))
                return fail("unrooted TABLESTYLE target was accepted");
            { std::ifstream in(outputPath, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(in), {})
                  != styleSentinel)
                  return fail("unrooted TABLESTYLE refusal replaced destination"); }
            if (data.tableContents.front().m_content.m_tableStyleHandle
                != 0xDEADu)
                return fail("failed export changed the caller TABLESTYLE handle");
            data.tableContents.front().m_content.m_tableStyleHandle =
                originalStyleHandle;
            if (!exporter.fileExport(outputPath.string(), DRW::AC1027,
                                     outputBinary, &data, false))
                return fail("corrected same-adapter retry failed");
            dx_data retried;
            if (!outputReader.fileImport(outputPath.string(), &retried, false)
                || retried.tableContents.size() != 2u
                || retried.tableStyles.size() != 1u
                || retried.tableContents.front().m_content.m_tableStyleHandle
                    != retried.tableStyles.front().handle
                || retried.tableContents.back().m_content.m_tableStyleHandle
                    != retried.tableStyles.front().handle)
                return fail("same-adapter retry readback lost TABLESTYLE closure");
        }
    }
    return true;
}

bool tableStyleProofTests(const std::filesystem::path& dir) {
    using S=dx_iface::TableBindingState;using R=dx_tableResourceRole;
    const auto fail=[](const std::string& text){std::cerr<<text<<'\n';return false;};
    const auto path=dir/"table-style-proof.dxf";
    std::vector<std::function<void(DRW_TableStyle&)>> mutations{
        [](auto& s){s.m_name+="changed";},[](auto& s){static_cast<DRW_TableEntry&>(s).name="changed";},
        [](auto& s){++s.flags;},[](auto& s){++s.m_flags;},[](auto& s){++s.m_flowDirection;},
        [](auto& s){s.m_horizontalCellMargin+=0.5;},[](auto& s){s.m_verticalCellMargin+=0.5;},
        [](auto& s){s.m_titleSuppressed=!s.m_titleSuppressed;},[](auto& s){s.m_headerSuppressed=!s.m_headerSuppressed;},
        [](auto& s){++s.m_unknownHandle;},[](auto& s){s.reactorHandles.push_back(0xC110u);},
        [](auto& s){s.setDwgCommonLinkTailValidated(true);},
        [](auto& s){s.setDwgCommonObjectState(s.reactorCount(),s.extensionDictionaryFlag(),true);},
        [](auto& s){s.setDwgCommonObjectState(s.reactorCount()+1,s.extensionDictionaryFlag(),false);},
        [](auto& s){s.setDwgCommonObjectState(s.reactorCount(),s.extensionDictionaryFlag()^1u,false);},
        [](auto& s){s.pendingAppIdResolutions.push_back({0u,1u,0u,false});},
        [](auto& s){s.pendingLayerRefResolutions.push_back({0u,1u,0u,false});},
        [](auto& s){s.extData[0]->addString(1001,"changed XDATA");},
        [](auto& s){s.m_tableCellStyle.m_name="unserialized native name";},
        [](auto& s){s.m_tableCellStyle.m_contentFormat.m_rotation=-0.0;},
        [](auto& s){s.m_cellStyles.emplace_back();},[](auto& s){s.m_subrecordRanges.emplace_back();},
        [](auto& s){s.m_rowStyles.pop_back();},
        [](auto& s){s.m_rowStyles.push_back(s.m_rowStyles.front());}
    };
    for(unsigned row=0;row<3u;++row) {
        mutations.push_back([=](auto& s){s.m_rowStyles[row].m_textStyleName+="changed";});
        mutations.push_back([=](auto& s){++s.m_rowStyles[row].m_textStyleHandle;});
        mutations.push_back([=](auto& s){s.m_rowStyles[row].m_textHeight+=0.5;});
        mutations.push_back([=](auto& s){s.m_rowStyles[row].m_hasBackgroundColor=false;});
        mutations.push_back([=](auto& s){s.m_rowStyles[row].m_valueFormatString+="changed";});
        for(auto field:{&DRW_TableStyleRowStyle::m_textAlignment,&DRW_TableStyleRowStyle::m_textColor,&DRW_TableStyleRowStyle::m_fillColor,
            &DRW_TableStyleRowStyle::m_valueDataType,&DRW_TableStyleRowStyle::m_valueUnitType})
            mutations.push_back([=](auto& s){++(s.m_rowStyles[row].*field);});
        for(bool text:{false,true}) {
            const auto color=[=](DRW_TableStyle& s)->DRW_TableStyleCmcColor& {
                return text?s.m_rowStyles[row].m_textColorCmc:s.m_rowStyles[row].m_fillColorCmc;
            };
            mutations.push_back([=](auto& s){++color(s).m_rgb;});
            mutations.push_back([=](auto& s){++color(s).m_method;});
            mutations.push_back([=](auto& s){++color(s).m_flags;});
            mutations.push_back([=](auto& s){++color(s).m_reservedIndex;});
            mutations.push_back([=](auto& s){color(s).m_name+="changed";});
            mutations.push_back([=](auto& s){color(s).m_bookName+="changed";});
        }
        for(unsigned edge=0;edge<6u;++edge) {
            for(auto field:{&DRW_TableStyleBorder::m_edgeFlags,&DRW_TableStyleBorder::m_propertyOverrideFlags,
                &DRW_TableStyleBorder::m_borderType,&DRW_TableStyleBorder::m_color,&DRW_TableStyleBorder::m_lineWeight,&DRW_TableStyleBorder::m_visible})
                mutations.push_back([=](auto& s){++(s.m_rowStyles[row].m_borders[edge].*field);});
            mutations.push_back([=](auto& s){++s.m_rowStyles[row].m_borders[edge].m_lineTypeHandle;});
            mutations.push_back([=](auto& s){s.m_rowStyles[row].m_borders[edge].m_doubleLineSpacing+=0.5;});
            mutations.push_back([=](auto& s){++s.m_rowStyles[row].m_borders[edge].m_colorCmc.m_rgb;});
            mutations.push_back([=](auto& s){++s.m_rowStyles[row].m_borders[edge].m_colorCmc.m_method;});
            mutations.push_back([=](auto& s){++s.m_rowStyles[row].m_borders[edge].m_colorCmc.m_flags;});
            mutations.push_back([=](auto& s){++s.m_rowStyles[row].m_borders[edge].m_colorCmc.m_reservedIndex;});
            mutations.push_back([=](auto& s){s.m_rowStyles[row].m_borders[edge].m_colorCmc.m_name="changed";});
            mutations.push_back([=](auto& s){s.m_rowStyles[row].m_borders[edge].m_colorCmc.m_bookName="changed";});
        }
        mutations.push_back([=](auto& s){s.m_rowStyles[row].m_borders.pop_back();});
    }
    const std::vector<std::function<void(DRW_RawDxfObject&)>> rawFaults{
        [](auto& r){r.rawValues.pop_back();},[](auto& r){r.hasRawValues=!r.hasRawValues;},
        [](auto& r){r.parentHandle=0;},[](auto& r){r.m_version=DRW::AC1018;},
        [](auto& r){r.groups[0].addString(5,"C121");},
        [](auto& r){r.groups.emplace_back(100,"UnknownSubclass");r.rawValues.push_back("UnknownSubclass");},
        [](auto& r){r.rawValues[0]="different scalar";},
        [](auto& r){for(std::size_t i=0;i<r.groups.size();++i)if(r.groups[i].code()==281){r.groups.erase(r.groups.begin()+static_cast<std::ptrdiff_t>(i));r.rawValues.erase(r.rawValues.begin()+static_cast<std::ptrdiff_t>(i));break;}},
        [](auto& r){for(auto& g:r.groups)if(g.code()==3){g.addString(3,"changed description");break;}},
        [](auto& r){r.groups.emplace_back(10,DRW_Coord(1,2,3));r.rawValues.push_back("1");},
        [](auto& r){r.groups.front().setLayerRefName("not raw scalar metadata");}
    };
    unsigned routes=0u,negative=0u,rawRefusals=0u,boundaries=0u,callbacks=0u,dependencies=0u,accounting=0u;
    for(const char* revision:{"AC1021","AC1024","AC1027","AC1032"})for(bool binary:{false,true}) {
        const auto good=legacyTableStyleSource(revision);
        if(!write(path,good,binary))return false;
        Probe probe;dx_data clean;
        if(!probe.fileImport(path.string(),&clean,false))return fail("TABLESTYLE source import failed");
        const auto report=dx_iface::tableContentBindingReport(clean);
        const auto& frozen=DxIfaceTableSourceTestAccess::mapResource(clean,0xC100u);
        const auto* style=dynamic_cast<const DRW_TableStyle*>(frozen.model.get());
        const std::string description=binary?"local table ^J description-é":"local table \n description-é";
        if(report.state!=S::Bound||report.sourceStyleMatches!=1u||report.sourceMapMatches!=1u||report.boundResourceReferences!=24u
            ||!frozen.rawTypedMatched||!style||style->m_rowStyles.size()!=3u||style->m_name!=description
            ||style->dxfOriginalDescription()!=description||style->dxfOriginalDescriptionRaw()!="local table ^J description-é")return fail("TABLESTYLE canonical source differs");
        unsigned names=0u;for(const auto& ref:frozen.references) {
            if(frozen.raw->groups[ref.groupIndex].code()!=ref.code)return false;
            if(ref.kind==R::TextStyleName)++names;
        }
        if(names!=3u||frozen.referenceNameKeys.size()!=3u)return fail("TABLESTYLE name reference census differs");
        ++routes;
        for(std::size_t i=0;i<mutations.size();++i) {
            probe.alterStyle=mutations[i];dx_data bad;
            if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound
                ||DxIfaceTableSourceTestAccess::mapResource(bad,0xC100u).rawTypedMatched
                ||!DxIfaceTableSourceTestAccess::mapResource(bad,0xC100u).references.empty())return fail("TABLESTYLE typed mutation escaped index="+std::to_string(i));
            probe.alterStyle={};dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return fail("TABLESTYLE mutation recovery failed");
            probe.clear();
            ++negative;
        }
        for(std::size_t i=0;i<rawFaults.size();++i) {
            probe.alterStyleRaw=rawFaults[i];dx_data bad;
            if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound
                ||!DxIfaceTableSourceTestAccess::mapResource(bad,0xC100u).references.empty())return fail("TABLESTYLE raw mutation escaped index="+std::to_string(i));
            if(i+2u>=rawFaults.size() && DxIfaceTableSourceTestAccess::mapResource(bad,0xC100u).raw)
                return fail("unsupported raw TABLESTYLE payload copied before refusal");
            probe.alterStyleRaw={};dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return fail("TABLESTYLE raw recovery failed");
            probe.clear();
            ++rawRefusals;
        }
        for(unsigned i=0;i<8u;++i) {
            dx_data limited;DxIfaceTableSourceTestAccess::resourceProofLimits(limited,
                i==0?report.resourceProofRecords-1u:i==4?report.resourceProofRecords:100000u,
                i==1?report.resourceProofGroups-1u:i==5?report.resourceProofGroups:4000000u,
                i==2?report.resourceProofBytes-1u:i==6?report.resourceProofBytes:64u*1024u*1024u,
                i==3?report.resourceProofWork-1u:i==7?report.resourceProofWork:4000000u);
            if(!probe.fileImport(path.string(),&limited,false)||dx_iface::tableContentBindingReport(limited).state!=(i<4u?S::CaptureFailed:S::Bound))return fail("TABLESTYLE proof boundary failed");
            ++boundaries;
        }
        for(unsigned i=0;i<3u;++i) {
            probe.skipStyleRaw=i==0u;probe.duplicateStyleRaw=i!=0u;dx_data bad;
            if(i==2u)probe.alterStyleRaw=rawFaults.back();
            if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state!=(i==0u?S::ResourceProofMissing:S::CaptureFailed))return fail("TABLESTYLE callback gap qualified");
            probe.skipStyleRaw=false;probe.duplicateStyleRaw=false;probe.alterStyleRaw={};dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return false;
            ++callbacks;
        }
        for(unsigned mode=0;mode<11u;++mode) {
            auto varied=good;S expected=S::Bound;
            const auto mapReference=[&](const std::string& handle) {
                for(auto i=slot(varied,5,"C120");i<varied.size() && varied[i].code!=0;++i)
                    if(varied[i].code==340 && varied[i].value==handle)return i;
                throw std::runtime_error("missing map dependency slot");
            };
            if(mode==0u){varied[slot(varied,7,"TableFont-é")].value="missing font";expected=S::MissingTarget;}
            if(mode==1u){varied[slot(varied,7,"TableFont-é")].value="tABLEFONT-é";}
            if(mode==2u){varied[mapReference("C101")].value="C102";expected=S::WrongFamily;}
            if(mode==3u){varied[mapReference("C102")].value="C101";expected=S::WrongFamily;}
            if(mode==4u){const auto s=slot(varied,5,"C101")-1u;auto e=s+1u;while(varied[e].code!=0)++e;
                varied.erase(varied.begin()+static_cast<std::ptrdiff_t>(s),varied.begin()+static_cast<std::ptrdiff_t>(e));expected=S::MissingTarget;}
            if(mode==5u){varied[slot(varied,7,"TableFont-é")].value="";expected=S::InvalidNamespace;}
            if(mode==6u){varied[mapReference("C101")].value="0";}
            if(mode==7u){varied[mapReference("C102")].value="0";}
            if(mode==8u){varied[mapReference("C101")].value="FFFF";expected=S::MissingTarget;}
            if(mode==9u){const auto begin=slot(varied,0,"STYLE");auto end=begin+1u;while(varied[end].code!=0)++end;
                Tags duplicate(varied.begin()+static_cast<std::ptrdiff_t>(begin),varied.begin()+static_cast<std::ptrdiff_t>(end));
                for(auto& t:duplicate){if(t.code==5)t.value="C103";if(t.code==2)t.value="tablefont-é";}
                varied.insert(varied.begin()+static_cast<std::ptrdiff_t>(end),duplicate.begin(),duplicate.end());expected=S::AmbiguousIdentity;}
            if(mode==10u){const auto i=slot(varied,1001,"STYLE_PROOF_APP");varied.insert(varied.begin()+static_cast<std::ptrdiff_t>(i),{340,"C101"});expected=S::UnknownRole;}
            if(!write(path,varied,binary))return false;
            dx_data data;if(!probe.fileImport(path.string(),&data,false)||dx_iface::tableContentBindingReport(data).state!=expected)return fail("resource format dependency mode="+std::to_string(mode));
            if(!write(path,good,binary))return false;
            dx_data restored;if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return false;
            ++dependencies;
        }
        // Strip only the private description baseline by constructing an
        // otherwise equal authored model. Its two string copies must be charged.
        DRW_TableStyle authored;static_cast<DRW_TableEntry&>(authored)=static_cast<const DRW_TableEntry&>(*style);
        authored.m_name=style->m_name;authored.m_flowDirection=style->m_flowDirection;authored.m_flags=style->m_flags;
        authored.m_horizontalCellMargin=style->m_horizontalCellMargin;authored.m_verticalCellMargin=style->m_verticalCellMargin;
        authored.m_titleSuppressed=style->m_titleSuppressed;authored.m_headerSuppressed=style->m_headerSuppressed;
        authored.m_unknownHandle=style->m_unknownHandle;authored.m_tableCellStyle=style->m_tableCellStyle;
        authored.m_rowStyles=style->m_rowStyles;authored.m_cellStyles=style->m_cellStyles;authored.m_subrecordRanges=style->m_subrecordRanges;
        dx_data authoredData;dx_iface author;author.cData=&authoredData;author.addTableStyle(authored);
        const auto extra=style->dxfOriginalDescription().size()+style->dxfOriginalDescriptionRaw().size()+2u;
        if(clean.tableStylesRetainedBytes!=authoredData.tableStylesRetainedBytes+extra)return fail("TABLESTYLE baseline strings were not accounted exactly");
        ++accounting;
        clean.tableStyles.front().m_rowStyles[0].m_textStyleName="live changed font";
        clean.rawTableStyles.front().groups.clear();
        const auto again=dx_iface::tableContentBindingReport(clean);
        if(again.state!=S::Bound||again.resourceProofWork!=report.resourceProofWork)return fail("mutable TABLESTYLE changed immutable proof");
    }
    std::cout<<"TABLESTYLE proof: "<<routes<<" routes; "<<mutations.size()<<" typed mutation kinds; "<<negative<<" mismatch/recovery pairs; "
        <<rawRefusals<<" raw pairs; "<<boundaries<<" boundaries; "<<callbacks<<" callback recoveries; "<<dependencies<<" dependency routes; "<<accounting<<" baseline accounting controls\n";
    return routes==8u&&negative==mutations.size()*routes&&rawRefusals==rawFaults.size()*routes&&boundaries==64u&&callbacks==24u&&dependencies==88u&&accounting==8u;
}

// All source bodies in this test are authored locally, not copied from corpus
// drawings. Complex dash metadata exercises the public normalized projection;
// its STYLE dependencies do not establish full common/transitive qualification.
Tags complexSymbolSource(const std::string& revision) {
    auto good=legacyTableStyleSource(revision);
    const auto line=slot(good,5,"C102");auto lineEnd=line;while(good[lineEnd].code!=0)++lineEnd;
    good[slot(good,73,"0")].value="2";
    const Tags segments{{49,"1.25"},{74,"2"},{75,"0"},{340,"C101"},{46,"0.75"},
        {50,"30"},{44,"0.125"},{45,"-0.25"},{9,"dash-é"},
        {49,"-0.5"},{74,"4"},{75,"7"},{340,"C103"},{46,"2"},{50,"45"},{44,"0"},{45,"0"}};
    good.insert(good.begin()+static_cast<std::ptrdiff_t>(lineEnd),segments.begin(),segments.end());
    const auto text=slot(good,5,"C101");auto textEnd=text;while(good[textEnd].code!=0)++textEnd;
    const Tags shape{{0,"STYLE"},{5,"C103"},{330,"20"},{100,"AcDbSymbolTableRecord"},
        {100,"AcDbTextStyleTableRecord"},{2,""},{70,"1"},{40,"0"},{41,"1"},
        {50,"0"},{71,"0"},{42,"1"},{3,"local-shape.shx"},{4,""}};
    good.insert(good.begin()+static_cast<std::ptrdiff_t>(textEnd),shape.begin(),shape.end());
    return good;
}

bool symbolSourceProofTests(const std::filesystem::path& dir) {
    using S=dx_iface::TableBindingState;
    const auto fail=[](const std::string& text){std::cerr<<text<<'\n';return false;};
    const auto path=dir/"symbol-source-proof.dxf";
    const std::vector<std::function<void(DRW_Textstyle&)>> styleFaults{
        [](auto& s){s.font+="changed";},[](auto& s){s.bigFont+="changed";},
        [](auto& s){++s.genFlag;},[](auto& s){++s.fontFamily;},
        [](auto& s){s.height+=0.5;},[](auto& s){s.width+=0.5;},
        [](auto& s){s.oblique+=0.5;},[](auto& s){s.lastHeight+=0.5;},
        [](auto& s){++s.xrefBlockHandle.code;},[](auto& s){++s.xrefBlockHandle.size;},
        [](auto& s){++s.xrefBlockHandle.ref;},[](auto& s){++s.xrefBlockHandle.ref64;},
        [](auto& s){++s.flags;},[](auto& s){s.reactorHandles.push_back(0xC110u);},
        [](auto& s){s.setDwgCommonLinkTailValidated(true);}
    };
    const std::vector<std::function<void(DRW_LType&)>> lineFaults{
        [](auto& s){s.desc+="changed";},[](auto& s){++s.size;},[](auto& s){++s.alignment;},
        [](auto& s){s.length+=0.5;},[](auto& s){s.path[0]+=0.5;},
        [](auto& s){s.segments[0].length+=0.5;},[](auto& s){++s.segments[0].complexShapeCode;},
        [](auto& s){++s.segments[0].shapeFlags;},[](auto& s){s.segments[0].text+="changed";},
        [](auto& s){s.segments[0].xOffset+=0.5;},[](auto& s){s.segments[0].yOffset+=0.5;},
        [](auto& s){s.segments[0].scale+=0.5;},[](auto& s){s.segments[0].rotation+=0.5;},
        [](auto& s){++s.segments[0].styleHandle.code;},[](auto& s){++s.segments[0].styleHandle.size;},
        [](auto& s){++s.segments[0].styleHandle.ref;},[](auto& s){++s.segments[0].styleHandle.ref64;},
        [](auto& s){s.shapeHandles.push_back(0xC101u);},[](auto& s){++s.xrefBlockHandle.code;},
        [](auto& s){++s.xrefBlockHandle.size;},[](auto& s){++s.xrefBlockHandle.ref;},
        [](auto& s){++s.xrefBlockHandle.ref64;},[](auto& s){++s.flags;},
        [](auto& s){s.reactorHandles.push_back(0xC110u);},
        [](auto& s){s.setDwgCommonLinkTailValidated(true);}
    };
    const std::vector<std::function<void(DRW_RawDxfObject&)>> rawFaults{
        [](auto& r){r.m_version=DRW::AC1015;},[](auto& r){r.name="LAYER";},
        [](auto& r){++r.handle;},[](auto& r){++r.parentHandle;},
        [](auto& r){r.groups[0].addString(5,"FFFF");},
        [](auto& r){for(auto& g:r.groups)if(g.code()==100){g.addString(100,"UnknownSubclass");break;}},
        [](auto& r){for(std::size_t i=0;i<r.groups.size();++i)if(r.groups[i].code()==70){r.groups.erase(r.groups.begin()+static_cast<std::ptrdiff_t>(i));if(r.hasRawValues)r.rawValues.erase(r.rawValues.begin()+static_cast<std::ptrdiff_t>(i));break;}},
        [](auto& r){r.groups.emplace_back(70,0);if(r.hasRawValues)r.rawValues.push_back("0");},
        [](auto& r){if(r.hasRawValues)r.rawValues[0]="wrong scalar";else r.hasRawValues=true;},
        [](auto& r){r.groups.emplace_back(10,DRW_Coord(1,2,3));if(r.hasRawValues)r.rawValues.push_back("1");},
        [](auto& r){r.groups.front().setLayerRefName("not a raw scalar");}
    };
    unsigned routes=0u,typed=0u,raw=0u,callbacks=0u,boundaries=0u,transport=0u;
    for(const char* revision:{"AC1021","AC1024","AC1027","AC1032"})for(bool binary:{false,true}) {
        const auto good=complexSymbolSource(revision);
        if(!write(path,good,binary))return false;
        Probe probe;probe.observeSymbols=true;dx_data clean;
        if(!probe.fileImport(path.string(),&clean,false))return fail("symbol source import failed");
        const auto report=dx_iface::tableContentBindingReport(clean);
        const std::vector<std::string> events{"raw:STYLE","typed:STYLE","raw:STYLE","typed:STYLE","raw:LTYPE","typed:LTYPE"};
        if(report.state!=S::Bound||report.resourceProofRecords!=17u||!DxIfaceTableSourceTestAccess::provisionalAttdefs(clean)
            ||report.symbolProofUses==0u||probe.symbolEvents!=events)
            return fail("symbol canonical proof/order failed");
        for(auto handle:{0xC101u,0xC102u,0xC103u}) {
            const auto& frozen=DxIfaceTableSourceTestAccess::mapResource(clean,handle);
            if(!frozen.raw||!frozen.rawTypedMatched||frozen.awaitingSymbol||frozen.references.empty())return fail("symbol snapshot missing");
            for(const auto& ref:frozen.references)if(frozen.raw->groups.at(ref.groupIndex).code()!=ref.code)return fail("symbol span differs");
        }
        const auto* ltype=dynamic_cast<const DRW_LType*>(DxIfaceTableSourceTestAccess::resource(clean,0xC102u));
        if(!ltype||ltype->segments.size()!=2u||ltype->length!=1.75||ltype->segments[1].styleHandle.ref!=0xC103u)
            return fail("complex LTYPE normalization changed");
        ++routes;
        for(unsigned family=0;family<2u;++family) {
            const auto count=family?lineFaults.size():styleFaults.size();
            for(std::size_t i=0;i<count;++i) {
                if(family)probe.alterLType=lineFaults[i];else probe.alterTextStyle=styleFaults[i];
                dx_data bad;
                if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound)
                    return fail("symbol typed mutation escaped family="+std::to_string(family)+" index="+std::to_string(i));
                probe.alterTextStyle={};probe.alterLType={};dx_data restored;
                if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return fail("symbol typed recovery failed");
                probe.clear();++typed;
            }
        }
        for(const auto& fault:rawFaults) {
            probe.alterSymbolRaw=fault;dx_data bad;
            if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound)return fail("symbol raw mutation qualified");
            probe.alterSymbolRaw={};dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return fail("symbol raw recovery failed");
            probe.clear();++raw;
        }
        for(unsigned mode=0;mode<4u;++mode) {
            probe.skipSymbolRaw=mode==0u;probe.duplicateSymbolRaw=mode==1u||mode==2u;
            if(mode==2u)probe.alterSymbolRaw=rawFaults.back();
            probe.symbolOptIn=mode!=3u;dx_data bad;
            if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound)return fail("missing/duplicate/optout symbol qualified");
            probe.skipSymbolRaw=false;probe.duplicateSymbolRaw=false;probe.alterSymbolRaw={};probe.symbolOptIn=true;
            dx_data restored;if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return false;
            probe.clear();++callbacks;
        }
        for(unsigned i=0;i<8u;++i) {
            dx_data limited;DxIfaceTableSourceTestAccess::resourceProofLimits(limited,
                i==0?report.resourceProofRecords-1u:i==4?report.resourceProofRecords:100000u,
                i==1?report.resourceProofGroups-1u:i==5?report.resourceProofGroups:4000000u,
                i==2?report.resourceProofBytes-1u:i==6?report.resourceProofBytes:64u*1024u*1024u,
                i==3?report.resourceProofWork-1u:i==7?report.resourceProofWork:4000000u);
            if(!probe.fileImport(path.string(),&limited,false)||dx_iface::tableContentBindingReport(limited).state!=(i<4u?S::CaptureFailed:S::Bound))return fail("symbol cumulative proof cap failed");
            ++boundaries;
        }
        probe.throwSymbolRaw=true;dx_data thrown;bool threw=false;
        try{(void)probe.fileImport(path.string(),&thrown,false);}catch(const std::runtime_error&){threw=true;}
        if(!threw||dx_iface::tableContentBindingReport(thrown).state==S::Bound)return fail("symbol callback throw qualified");
        probe.throwSymbolRaw=false;dx_data retry;
        if(!probe.fileImport(path.string(),&retry,false)||dx_iface::tableContentBindingReport(retry).state!=S::Bound)return fail("symbol exception recovery failed");
        const auto& snapshot=DxIfaceTableSourceTestAccess::mapResource(retry,0xC101u);
        probe.addDxfSymbolSource(*snapshot.model,*snapshot.raw);
        if(dx_iface::tableContentBindingReport(retry).state==S::Bound)return fail("late symbol callback qualified");
        // Direct public-reader transport: default opt-out costs no raw variant
        // nodes. Opt-in is latched for the table and fails atomically on a bad
        // later row or missing ENDTAB, then succeeds on the same reader retry.
        for(const char* family:{"STYLE","LTYPE"}) {
            Tags minimal{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,revision},{0,"ENDSEC"},{0,"SECTION"},{2,"TABLES"}};
            const auto table=slot(good,2,family)-1u;auto end=table;while(!(good[end].code==0&&good[end].value=="ENDTAB"))++end;
            minimal.insert(minimal.end(),good.begin()+static_cast<std::ptrdiff_t>(table),good.begin()+static_cast<std::ptrdiff_t>(end+1u));
            minimal.insert(minimal.end(),{{0,"ENDSEC"},{0,"EOF"}});
            if(!write(path,minimal,binary))return false;
            Probe direct;direct.observeSymbols=true;direct.symbolOptIn=false;dx_data directData;direct.cData=&directData;
            dxfRW codec(path.string().c_str());codec.setDxfReadTypedVariantNodeBudget(2u);
            if(!codec.read(&direct,false)||direct.symbolEvents.empty()||direct.symbolEvents.front().find("typed:")!=0u)return fail("symbol optout charged raw nodes");
            direct.clear();direct.symbolOptIn=true;direct.forceSymbols=true;
            if(codec.read(&direct,false)||!direct.symbolEvents.empty())return fail("symbol raw node exhaustion published batch");
            codec.setDxfReadTypedVariantNodeBudget(100000u);
            if(!codec.read(&direct,false)||direct.symbolEvents.empty()||direct.symbolEvents.front().find("raw:")!=0u)return fail("symbol public-reader retry failed");
            for(unsigned fault=0;fault<2u;++fault) {
                auto bad=minimal;const auto endtab=slot(bad,0,"ENDTAB");
                if(fault==0u)bad[endtab].value="ENDSEC";
                else {
                    const auto row=slot(bad,0,family);
                    const Tags duplicate(bad.begin()+static_cast<std::ptrdiff_t>(row),bad.begin()+static_cast<std::ptrdiff_t>(endtab));
                    bad.insert(bad.begin()+static_cast<std::ptrdiff_t>(endtab),duplicate.begin(),duplicate.end());
                }
                direct.clear();if(!write(path,bad,binary)||codec.read(&direct,false)||!direct.symbolEvents.empty())return fail("malformed symbol batch published callbacks");
                direct.clear();if(!write(path,minimal,binary)||!codec.read(&direct,false)||direct.symbolEvents.empty())return fail("malformed symbol batch retry failed");
                ++transport;
            }
        }
    }
    std::cout<<"symbol source: "<<routes<<" routes; "<<typed<<" typed pairs; "<<raw<<" raw pairs; "<<callbacks
        <<" callback pairs; "<<boundaries<<" exact/below caps; "<<transport<<" malformed batch/retry controls\n";
    return routes==8u&&typed==320u&&raw==88u&&callbacks==32u&&boundaries==64u&&transport==32u;
}

bool complexSymbolBindingTests(const std::filesystem::path& dir) {
    using S=dx_iface::TableBindingState;using R=dx_tableResourceRole;
    const auto fail=[](const std::string& text){std::cerr<<text<<'\n';return false;};
    const auto path=dir/"complex-symbol-binding.dxf";
    const auto element=[](const Tags& tags,int code,bool shape=false) {
        auto i=slot(tags,5,"C102");while(tags[i].code!=49)++i;
        if(shape){++i;while(tags[i].code!=49)++i;}
        for(++i;i<tags.size()&&tags[i].code!=0&&tags[i].code!=49;++i)if(tags[i].code==code)return i;
        throw std::runtime_error("missing complex segment mutation slot");
    };
    const auto removeRow=[](Tags& tags,const char* handle) {
        const auto begin=slot(tags,5,handle)-1u;auto end=begin+1u;while(tags[end].code!=0)++end;
        tags.erase(tags.begin()+static_cast<std::ptrdiff_t>(begin),tags.begin()+static_cast<std::ptrdiff_t>(end));
    };
    std::vector<std::pair<std::function<void(Tags&)>,S>> faults{
        {[element](auto& t){t[element(t,340,true)].value="C199";},S::MissingTarget},
        {[element](auto& t){t[element(t,340,true)].value="0";},S::MissingTarget},
        {[element](auto& t){t[element(t,340,true)].value="F100";},S::WrongFamily},
        {[element](auto& t){t[element(t,340,true)].value="C102";},S::WrongFamily},
        {[element](auto& t){t[element(t,340,true)].value="C101";},S::WrongSymbolKind},
        {[element](auto& t){t[element(t,340)].value="C103";},S::WrongSymbolKind},
        {[removeRow](auto& t){removeRow(t,"C103");},S::MissingTarget},
        {[](auto& t){const auto i=slot(t,5,"C103");t[i+4u].value="not-a-shape";t[i+5u].value="0";},S::WrongSymbolKind},
        {[element](auto& t){t[element(t,75)].value="7";},S::ResourceRawTypedMismatch},
        {[element](auto& t){t[element(t,74)].value="6";},S::ResourceRawTypedMismatch},
        {[](auto& t){const auto i=slot(t,5,"C102");auto end=i;while(t[end].code!=0)++end;
            t.insert(t.begin()+static_cast<std::ptrdiff_t>(end),{341,"C101"});},S::UnknownRole},
        {[](auto& t){t[slot(t,73,"2")].value="3";},S::SourceNotReady}
    };
    for(int code:{340,74,75,50,9})faults.push_back({[element,code](auto& t){
        const auto i=element(t,code);t.erase(t.begin()+static_cast<std::ptrdiff_t>(i));},code==74?S::SourceNotReady:S::ResourceRawTypedMismatch});
    for(int code:{340,74,75,50,9,44,45,46})faults.push_back({[element,code](auto& t){
        const auto i=element(t,code);const auto copy=t[i];t.insert(t.begin()+static_cast<std::ptrdiff_t>(i),copy);},S::ResourceRawTypedMismatch});
    unsigned routes=0u,pairs=0u,variants=0u,callbacks=0u,boundaries=0u,refusals=0u,allocations=0u;
    for(const char* revision:{"AC1021","AC1024","AC1027","AC1032"})for(bool binary:{false,true}) {
        const auto good=complexSymbolSource(revision);Probe probe;dx_data clean;
        if(!write(path,good,binary)||!probe.fileImport(path.string(),&clean,false))return false;
        const auto report=dx_iface::tableContentBindingReport(clean);
        if(report.state!=S::Bound||report.lineTypeDependencyRows!=1u||report.complexTextStyleBindings!=1u
            ||report.complexShapeStyleBindings!=1u||report.outputEligible)return fail("complex symbol closure failed");
        const auto& frozen=DxIfaceTableSourceTestAccess::mapResource(clean,0xC102u);
        unsigned text=0u,shape=0u;for(const auto& ref:frozen.references) {
            if(ref.kind==R::LTypeTextStyle)++text;
            if(ref.kind==R::LTypeShapeStyle)++shape;
        }
        if(text!=1u||shape!=1u)return fail("complex source roles differ");
        bool allocationSweepComplete=false;
        for(long i=0;i<16;++i) {
            dx_iface::TableContentBindingReport observed;
            {SymbolAllocationFailure fault(i);observed=dx_iface::tableContentBindingReport(clean);}
            if(observed.state==S::Bound){allocationSweepComplete=true;break;}
            if(observed.state!=S::CaptureFailed||observed.outputEligible)return fail("allocation failure escaped bounded inspection");
            if(dx_iface::tableContentBindingReport(clean).state!=S::Bound)return fail("allocation fault poisoned frozen report retry");
            ++allocations;
        }
        if(!allocationSweepComplete)return fail("complex report allocation sweep did not finish");
        ++routes;
        for(std::size_t i=0;i<faults.size();++i) {
            auto bad=good;faults[i].first(bad);dx_data rejected;
            if(!write(path,bad,binary))return false;
            const bool imported=probe.fileImport(path.string(),&rejected,false);
            if(imported==(faults[i].second==S::SourceNotReady))return fail("complex source read outcome changed index="+std::to_string(i));
            const auto failed=dx_iface::tableContentBindingReport(rejected);
            if(failed.state!=faults[i].second||failed.outputEligible)return fail("complex dependency fault index="+std::to_string(i)+" actual="+std::to_string(static_cast<int>(failed.state)));
            dx_data restored;if(!write(path,good,binary)||!probe.fileImport(path.string(),&restored,false)
                ||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return fail("complex same-facade correction failed");
            probe.clear();++pairs;
        }
        for(unsigned mode=0;mode<7u;++mode) {
            auto tags=good;
            if(mode==0u){tags[element(tags,74)].value="3";tags[element(tags,74,true)].value="5";}
            if(mode==1u){tags[element(tags,74)].value="10";tags[element(tags,74,true)].value="12";}
            if(mode==2u)std::swap(tags[element(tags,74,true)],tags[element(tags,340,true)]);
            if(mode==3u)for(int code:{44,45,46}){const auto i=element(tags,code);tags.erase(tags.begin()+static_cast<std::ptrdiff_t>(i));}
            if(mode==4u) {
                const auto end=slot(tags,2,"OBJECTS");for(std::size_t i=0;i<end;++i)
                    if(tags[i].code==340&&tags[i].value=="C102")tags[i].value="0";
            }
            if(mode==5u) {
                const auto begin=slot(tags,5,"C102")-1u;auto end=begin+1u;while(tags[end].code!=0)++end;
                Tags other(tags.begin()+static_cast<std::ptrdiff_t>(begin),tags.begin()+static_cast<std::ptrdiff_t>(end));
                other[slot(other,5,"C102")].value="C104";other[slot(other,2,"TABLE-LTYPE")].value="UNSELECTED-LTYPE";
                other[slot(other,340,"C103")].value="FFFF";
                tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(end),other.begin(),other.end());
            }
            if(mode==6u) {
                const auto begin=slot(tags,5,"C103");tags[begin+4u].value="named-shape-entry";
            }
            dx_data variant;if(!write(path,tags,binary)||!probe.fileImport(path.string(),&variant,false))return false;
            const auto actual=dx_iface::tableContentBindingReport(variant);
            if(actual.state!=S::Bound||actual.lineTypeDependencyRows!=1u||actual.complexTextStyleBindings!=1u||actual.complexShapeStyleBindings!=1u)
                return fail("complex positive variant failed mode="+std::to_string(mode));
            probe.clear();++variants;
        }
        if(!write(path,good,binary))return false;
        for(unsigned mode=0;mode<3u;++mode) {
            if(mode==0u)probe.skipSymbolTypedHandle=0xC103u;
            if(mode==1u)probe.alterSymbolRaw=[](auto& r){if(r.handle==0xC103u)r.m_version=DRW::AC1015;};
            if(mode==2u)probe.alterTextStyle=[](auto& s){if(s.handle==0xC103u)s.font+="modified";};
            dx_data bad;if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound)return fail("unproved shape target qualified");
            probe.skipSymbolTypedHandle=0u;probe.alterSymbolRaw={};probe.alterTextStyle={};dx_data retry;
            if(!probe.fileImport(path.string(),&retry,false)||dx_iface::tableContentBindingReport(retry).state!=S::Bound)return fail("shape callback correction failed");
            probe.clear();++callbacks;
        }
        for(bool exact:{false,true}) {
            dx_data limited;DxIfaceTableSourceTestAccess::resourceLimits(limited,100000u,4000000u,64u*1024u*1024u,report.examinedSlots-(exact?0u:1u));
            if(!probe.fileImport(path.string(),&limited,false)||dx_iface::tableContentBindingReport(limited).state!=(exact?S::Bound:S::WorkLimit))return fail("complex worklist bound failed");
            ++boundaries;
        }
        clean.lineTypes.front().segments.clear();clean.textStyles.back().flags=0;
        if(dx_iface::tableContentBindingReport(clean).state!=S::Bound)return fail("live edit altered frozen dependency receipt");
        for(bool strict:{false,true}) {
            const auto output=dir/"complex-refused.dxf";{std::ofstream out(output);out<<"preserve";}
            dx_iface exporter;if(exporter.fileExport(output.string(),clean.sourceVersion,binary,&clean,false,strict))return fail("complex proof promoted output");
            std::ifstream old(output);if(std::string(std::istreambuf_iterator<char>(old),{})!="preserve")return fail("complex refusal replaced destination");
            dx_data plain;dx_iface author;author.cData=&plain;author.currentBlock=plain.mBlock;
            DRW_Line line;line.basePoint={1,2,3};line.secPoint={4,5,6};author.addLine(line);
            if(!exporter.fileExport(output.string(),clean.sourceVersion,binary,&plain,false,strict))return fail("complex refusal poisoned exporter retry");
            dx_data readback;dx_iface reader;
            if(!reader.fileImport(output.string(),&readback,false)||readback.mBlock->ent.size()!=1u)return fail("complex retry readback failed");
            const auto* actual=dynamic_cast<const DRW_Line*>(readback.mBlock->ent.front());
            if(!actual||actual->basePoint.z!=3||actual->secPoint.z!=6)return fail("complex retry changed coordinates");
            ++refusals;
        }
    }
    std::cout<<"complex LTYPE bindings: "<<routes<<" routes; "<<faults.size()<<" fault kinds; "<<pairs<<" fault/recovery pairs; "
        <<variants<<" variants; "<<callbacks<<" callback corrections; "<<boundaries<<" work boundaries; "
        <<allocations<<" allocation refusal/retries; "<<refusals<<" atomic refusal/retry readbacks\n";
    return routes==8u&&pairs==faults.size()*routes&&variants==56u&&callbacks==24u&&boundaries==16u&&allocations>=16u&&refusals==16u;
}

// Authored from scratch. FIELD children cover all retained payload categories;
// DATALINK connection text is inert and must never cause external access.
Tags auxiliaryResourceSource(const std::string& revision) {
    auto tags=complexSymbolSource(revision);
    const auto replace=[&](const char* handle,const Tags& body) {
        const auto begin=slot(tags,5,handle)-1u;auto end=begin+1u;while(tags[end].code!=0)++end;
        tags.erase(tags.begin()+static_cast<std::ptrdiff_t>(begin),tags.begin()+static_cast<std::ptrdiff_t>(end));
        tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(begin),body.begin(),body.end());
    };
    Tags field{{0,"FIELD"},{5,"F100"},{102,"{FIELD_META"},{300,"common-é"},{102,"}"},
        {102,"{ACAD_REACTORS"},{330,"A0"},{102,"}"},{102,"{ACAD_XDICTIONARY"},{360,"C110"},{102,"}"},
        {330,"A0"},{100,"AcDbObject"},{100,"AcDbField"},{1,"AcExpr"},{2,"first-é"},{3," + tail ^J code"},
        {4,"outer-format"},{90,"2"},{360,"F101"},{360,"F102"},{97,"2"},{331,"B100"},{331,"C101"},
        {91,"3"},{92,"4"},{94,"5"},{95,"6"},{96,"7"},{300,"status ^J message-é"},{93,"8"}};
    const int types[]{0,1,2,4,8,16,32,64};
    for(unsigned i=0;i<8u;++i) {
        field.insert(field.end(),{{6,"key-"+std::to_string(i)},{93,"0"},{90,std::to_string(types[i])}});
        if(i==0u||i==1u)field.push_back({91,i?"-9":"11"});
        if(i==2u)field.push_back({140,"2.25"});
        if(i==3u)field.insert(field.end(),{{1,"first-é"},{2," + second ^J chunk"}});
        if(i==4u)field.insert(field.end(),{{92,"4"},{310,"00FF"},{310,"1080"}});
        if(i==5u)field.insert(field.end(),{{92,"16"},{11,"1.25"},{21,"-2.5"}});
        if(i==6u)field.insert(field.end(),{{92,"24"},{11,"1"},{21,"2"},{31,"3"}});
        if(i==7u)field.push_back({330,"C101"});
        field.insert(field.end(),{{94,"0"},{300,"fmt-"+std::to_string(i)},{302,"cache-é"},{304,"ACVALUE_END"}});
    }
    field.insert(field.end(),{{7,"ACFD_FIELD_VALUE"},{93,"0"},{90,"64"},{330,"F001"},{94,"0"},
        {300,"object-format"},{302,"cached-object"},{304,"ACVALUE_END"},
        {301,"display-é"},{9," + tail ^J display"},{98,"31"},
        {1001,"FIELD_APP"},{1000,"field xdata-é"},{1003,"FIELD_LAYER"},{1005,"C101"}});
    replace("F100",field);
    const Tags dataLink{{0,"DATALINK"},{5,"F001"},{102,"{ACAD_REACTORS"},{330,"C"},{102,"}"},
        {330,"C"},{100,"AcDbObject"},{100,"AcDbDataLink"},{1,"EXCEL"},{300,"link description-é"},
        {301,"tooltip ^J text"},{302,"never-open://authored-control.xlsx"},{90,"7"},{91,"511"},{92,"-3"},
        {170,"2026"},{171,"10"},{172,"25"},{173,"23"},{174,"59"},{175,"1"},{176,"250"},{177,"3"},
        {93,"19"},{304,"ready ^J status-é"},{94,"2"},{305,"CUSTOMDATA"},
        {330,"F100"},{304,"field ref-é"},{330,"C101"},{304,"style ref-é"},{309,"DATAMAP_END"},{360,"F200"},
        {1001,"LINK_APP"},{1000,"link xdata-é"},{1003,"LINK_LAYER"},{1005,"C101"}};
    replace("F001",dataLink);
    return tags;
}

Tags spineResourceSource(const std::string& revision) {
    auto tags=auxiliaryResourceSource(revision);
    const auto check=slot(tags,300,"CHECKSUM");
    tags[check+3u]={90,"64"};tags[check+4u]={330,"E200"};
    tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(slot(tags,5,"B1")-1u),{{3,"spine-é"},{350,"E100"}});
    const Tags extra={{0,"DICTIONARY"},{5,"E100"},{102,"{ACAD_REACTORS"},{330,"C101"},{102,"}"},{330,"C"},
        {100,"AcDbDictionary"},{280,"0"},{281,"2"},{3,"data-é"},{350,"E200"},{3,"style-é"},{360,"C101"},
        {1001,"SPINE_APP"},{1000,"dictionary xdata-é"},{1003,"SPINE_LAYER"},{1005,"C101"},
        {0,"XRECORD"},{5,"E200"},{102,"{ACAD_REACTORS"},{330,"E100"},{102,"}"},
        {102,"{ACAD_XDICTIONARY"},{360,"E100"},{102,"}"},{330,"E100"},{100,"AcDbXrecord"},{280,"2"},
        {1,"arbitrary ^J text-é"},{100,"application class string"},{102,"{ACAD_REACTORS"},{330,"C101"},{102,"}"},
        {280,"4"},{40,"-0.0"},{160,"9007199254740993"},{10,"1"},{20,"2"},{30,"3"},{310,"00FF1080"},
        {320,"C101"},{329,"0"},{339,"0"},{340,"C101"},{349,"0"},{350,"C101"},{359,"0"},{360,"C101"},{369,"0"},
        {1001,"SPINE_APP"},{1000,"xrecord xdata-é"},{1003,"SPINE_LAYER"},{1005,"C101"}};
    tags.insert(tags.end()-2,extra.begin(),extra.end());return tags;
}

Tags blockRecordResourceSource(const std::string& revision) {
    auto tags=spineResourceSource(revision);
    const auto start=slot(tags,5,"B100");auto end=start+1u;
    while(tags[end].code!=0)++end;
    for(auto i=start;i<end;++i)if(tags[i].code==70)tags[i].value="4";
    const Tags extra={{280,"0"},{281,"1"},{340,"EE01"},{310,"00FF1080"},{310,"80010203"},
        {102,"{BLKREFS"},{331,"E001"},{331,"0"},{2,"not-the-block-name"},{331,"E002"},{102,"}"},
        {102,"{ACAD_XDICTIONARY"},{360,"C110"},{102,"}"},
        {102,"{OPAQUE_BLOCK_APP"},{2,"not-the-block-name"},{70,"99"},{280,"1"},{281,"0"},
        {102,"{NESTED"},{310,"FFFF"},{102,"}"},{102,"}"},
        {1001,"BLOCK_APP"},{1000,"block xdata-é"},{1003,"BLOCK_LAYER"},{1005,"C101"}};
    tags.insert(tags.begin()+static_cast<std::ptrdiff_t>(end),extra.begin(),extra.end());return tags;
}

bool blockRecordSourceProofTests(const std::filesystem::path& dir) {
    using S=dx_iface::TableBindingState;using R=dx_tableResourceRole;
    const auto path=dir/"block-record-source.dxf";
    const auto fail=[](const std::string& message){std::cerr<<message<<'\n';return false;};
    std::vector<std::function<void(DRW_Block_Record&)>> faults={
        [](auto& r){r.name+="changed";},[](auto& r){++r.insUnits;},[](auto& r){++r.flags;},
        [](auto& r){r.canExplode=true;},[](auto& r){r.blockScaling=0;},[](auto& r){++r.layoutHandle;},
        [](auto& r){r.previewData[0]^=1u;},[](auto& r){r.previewData.pop_back();},
        [](auto& r){++r.insertHandles[0];},[](auto& r){r.insertHandles.pop_back();},
        [](auto& r){std::reverse(r.insertHandles.begin(),r.insertHandles.end());},
        [](auto& r){r.xrefUnloaded=true;},[](auto& r){r.basePoint.x=-0.0;},[](auto& r){r.basePoint.y=1.0;},
        [](auto& r){r.basePoint.z=1.0;},[](auto& r){r.xrefIndex=2;},[](auto& r){r.xrefPath="injected";},
        [](auto& r){r.description="injected";},[](auto& r){r.xrefBlockHandle.ref=5u;},
        [](auto& r){r.xrefBlockHandle.ref64=5u;},[](auto& r){r.xrefBlockHandle.code=3u;},
        [](auto& r){r.xrefBlockHandle.size=1u;},[](auto& r){r.insertCount=2u;},
        [](auto& r){++r.xDictHandle;},[](auto& r){r.reactorHandles.push_back(1u);},
        [](auto& r){r.setDwgCommonLinkTailValidated(true);},
        [](auto& r){r.setDwgCommonObjectState(r.reactorCount(),r.extensionDictionaryFlag(),true);},
        [](auto& r){r.extData[0]->addString(1001,"different-app");}
    };
    for(unsigned i=0;i<5u;++i)faults.push_back([i](auto& r){DrwObjectEncodeTestAccess::nativeBlockLinks(r,i);});
    const std::vector<std::function<void(DRW_RawDxfObject&)>> rawFaults={
        [](auto& r){r.m_version=DRW::AC1015;},[](auto& r){r.name="STYLE";},[](auto& r){++r.parentHandle;},
        [](auto& r){r.groups.front().addString(5,"FFFF");},
        [](auto& r){if(r.hasRawValues)r.rawValues[0]="inconsistent";else r.hasRawValues=true;},
        [](auto& r){r.groups.front().setLayerRefName("not raw");},
        [](auto& r){r.groups.emplace_back(100,"WrongClass");if(r.hasRawValues)r.rawValues.push_back("WrongClass");}
    };
    unsigned routes=0u,typed=0u,raw=0u,callbacks=0u,limits=0u,allocations=0u,wire=0u;
    for(const char* revision:{"AC1021","AC1024","AC1027","AC1032"})for(bool binary:{false,true}) {
        const auto tags=blockRecordResourceSource(revision);if(!write(path,tags,binary))return false;
        Probe probe;dx_data clean;
        if(!probe.fileImport(path.string(),&clean,false))return fail("block source import failed");
        const auto report=dx_iface::tableContentBindingReport(clean);
        if(report.state!=S::Bound||!report.blockRecordProofUses||probe.blockSources!=3u||probe.blockTyped!=3u)
            return fail("canonical block source failed state="+std::to_string(static_cast<int>(report.state)));
        const std::vector<std::string> events={"source:31","typed:31","source:45312","typed:45312","source:45568","typed:45568"};
        if(probe.blockEvents!=events)return fail("block source callback order differs");
        const auto& row=DxIfaceTableSourceTestAccess::mapResource(clean,0xB100u);
        const auto* model=dynamic_cast<const DRW_Block_Record*>(row.model.get());
        if(!row.rawTypedMatched||!model||model->name!="TABLE-BLOCK"||model->insUnits!=4||model->canExplode||model->blockScaling!=1u
            ||model->previewData!=std::vector<std::uint8_t>({0,255,16,128,128,1,2,3})
            ||model->insertHandles!=std::vector<std::uint32_t>({0xE001u,0xE002u}))return fail("application groups changed row payload");
        std::array<unsigned,28> roles{};
        for(const auto& ref:row.references) {
            if(row.raw->groups.at(ref.groupIndex).code()!=ref.code)return false;
            ++roles.at(static_cast<unsigned>(ref.kind));
        }
        if(roles[static_cast<unsigned>(R::BlockInsert)]!=3u||roles[static_cast<unsigned>(R::BlockLayout)]!=1u
            ||roles[static_cast<unsigned>(R::ExtensionDictionary)]!=1u)return fail("block reference census differs");
        ++routes;
        for(const auto& fault:faults) {
            probe.alterBlockRecord=[fault](auto& value){if(value.handle==0xB100u)fault(value);};dx_data bad;
            if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound)return fail("typed block mutation qualified index="+std::to_string(typed%faults.size()));
            const auto& changed=DxIfaceTableSourceTestAccess::mapResource(bad,0xB100u);
            if(changed.rawTypedMatched||!changed.references.empty())return fail("partial block source receipt");
            probe.alterBlockRecord={};dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return fail("typed block corrected retry failed");
            ++typed;
        }
        for(const auto& fault:rawFaults) {
            probe.alterBlockSource=[fault](auto& source){if(source.handle==0xB100u)fault(source);};dx_data bad;
            if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound)return fail("raw block mutation qualified");
            probe.alterBlockSource={};dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return false;
            ++raw;
        }
        for(unsigned mode=0u;mode<4u;++mode) {
            probe.skipBlockSource=mode==0u?0xB100u:0u;probe.duplicateBlockSource=mode==1u?0xB100u:0u;
            probe.skipBlockTyped=mode==2u?0xB100u:0u;probe.duplicateBlockTyped=mode==3u?0xB100u:0u;dx_data bad;
            if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound)return fail("block callback gap qualified");
            probe.addDxfBlockRecordSource(*model,*row.raw);
            if(dx_iface::tableContentBindingReport(bad).state==S::Bound)return fail("late block source repaired failure");
            probe.skipBlockSource=probe.duplicateBlockSource=probe.skipBlockTyped=probe.duplicateBlockTyped=0u;dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return false;
            ++callbacks;
        }
        for(unsigned phase=0u;phase<2u;++phase)for(long schedule=0;schedule<6;++schedule) {
            probe.blockSourceAllocation=phase? -1:schedule;probe.blockTypedAllocation=phase?schedule:-1;dx_data interrupted;
            if(!probe.fileImport(path.string(),&interrupted,false))return fail("block allocation control interrupted ordinary import");
            const auto result=dx_iface::tableContentBindingReport(interrupted);
            if(result.state==S::Bound) {
                if(result.resourceProofRecords!=report.resourceProofRecords)return fail("partial block allocation receipt qualified");
                for(const auto handle:{0x1Fu,0xB100u,0xB200u})if(!DxIfaceTableSourceTestAccess::mapResource(interrupted,handle).rawTypedMatched)
                    return fail("missing block allocation receipt qualified");
            }
            probe.blockSourceAllocation=probe.blockTypedAllocation=-1;dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return false;
            ++allocations;
        }
        for(unsigned i=0u;i<8u;++i) {
            dx_data bounded;DxIfaceTableSourceTestAccess::resourceProofLimits(bounded,
                i==0u?report.resourceProofRecords-1u:i==4u?report.resourceProofRecords:100000u,
                i==1u?report.resourceProofGroups-1u:i==5u?report.resourceProofGroups:4000000u,
                i==2u?report.resourceProofBytes-1u:i==6u?report.resourceProofBytes:64u*1024u*1024u,
                i==3u?report.resourceProofWork-1u:i==7u?report.resourceProofWork:4000000u);
            if(!probe.fileImport(path.string(),&bounded,false)||dx_iface::tableContentBindingReport(bounded).state!=(i<4u?S::CaptureFailed:S::Bound))return fail("block shared proof bound differs");
            ++limits;
        }
        for(unsigned mode=0u;mode<4u;++mode) {
            auto malformed=tags;
            if(mode==0u)malformed.erase(malformed.begin()+static_cast<std::ptrdiff_t>(slot(malformed,0,"ENDTAB")));
            if(mode==1u)malformed[slot(malformed,331,"E002")].value="E001";
            if(mode==2u)malformed[slot(malformed,102,"{BLKREFS")].value="}";
            if(mode==3u)malformed[slot(malformed,280,"0")].value="2";
            if(!write(path,malformed,binary))return false;
            Probe broken;dx_data bad;
            if(broken.fileImport(path.string(),&bad,false)||broken.blockSources||broken.blockTyped)return fail("invalid BLOCK_RECORD batch published callbacks");
            ++wire;
        }
        if(!write(path,tags,binary))return false;
        Probe disabled;disabled.blockSourceOptIn=false;dx_data without;
        if(!disabled.fileImport(path.string(),&without,false)||disabled.blockSources||disabled.blockTyped!=3u
            ||dx_iface::tableContentBindingReport(without).state==S::Bound)return fail("block source opt-out not preserved");
        Probe latched;latched.disableBlockSourceInCallback=true;dx_data all;
        if(!latched.fileImport(path.string(),&all,false)||latched.blockSources!=3u||latched.blockTyped!=3u)return fail("block source opt-in not batch-latched");
        probe.throwBlockSource=true;dx_data interrupted;bool threw=false;
        try{(void)probe.fileImport(path.string(),&interrupted,false);}catch(const std::runtime_error&){threw=true;}
        if(!threw||dx_iface::tableContentBindingReport(interrupted).state==S::Bound)return fail("block source callback exception qualified");
        probe.throwBlockSource=false;dx_data corrected;
        if(!probe.fileImport(path.string(),&corrected,false)||dx_iface::tableContentBindingReport(corrected).state!=S::Bound)return false;
    }
    std::cout<<"BLOCK_RECORD source proof: "<<routes<<" routes; "<<typed<<" typed + "<<raw<<" raw mismatch/corrected pairs; "
        <<callbacks<<" callback controls; "<<allocations<<" allocation schedules; "<<limits<<" exact/below aggregate caps; "
        <<wire<<" atomic batch refusals; opt-out/latched request/throw/retry\n";
    return routes==8u&&typed==faults.size()*routes&&raw==56u&&callbacks==32u&&allocations==96u&&limits==64u&&wire==32u;
}

bool spineSourceProofTests(const std::filesystem::path& dir) {
    using S=dx_iface::TableBindingState;using R=dx_tableResourceRole;
    const auto path=dir/"spine-proof.dxf";
    const auto fail=[](const std::string& message){std::cerr<<message<<'\n';return false;};
    std::vector<std::function<void(DRW_Dictionary&)>> dictionaryFaults={
        [](auto& r){++r.cloning;},[](auto& r){r.hardOwner=1;},[](auto& r){r.countCap.emplace();},
        [](auto& r){r.m_entries[0].m_name+="changed";},[](auto& r){++r.m_entries[0].m_handle;},
        [](auto& r){r.m_entries[0].m_dxfHandleCode=DRW_Dictionary::Entry::DxfHandleCode::HardOwner;},
        [](auto& r){r.m_entries.pop_back();},[](auto& r){std::swap(r.m_entries[0],r.m_entries[1]);},
        [](auto& r){++r.flags;},[](auto& r){r.name="invented";},[](auto& r){++r.xDictHandle;},
        [](auto& r){r.reactorHandles.push_back(0xC101u);},[](auto& r){r.setDwgCommonLinkTailValidated(true);},
        [](auto& r){r.setDwgCommonObjectState(r.reactorCount(),r.extensionDictionaryFlag(),true);},
        [](auto& r){r.extData[0]->addString(1001,"different-app");}
    };
    dictionaryFaults.push_back([](auto& r){DrwObjectEncodeTestAccess::pendingDictionaryEntry(r);});
    std::vector<std::function<void(DRW_XRecord&)>> xrecordFaults={
        [](auto& r){++r.m_cloning;},[](auto& r){r.m_values[0].addString(1,"different");},
        [](auto& r){r.m_values.pop_back();},[](auto& r){r.m_handleValues[0].first=340;},
        [](auto& r){++r.m_handleValues[0].second;},[](auto& r){r.m_handleValues.pop_back();},
        [](auto& r){r.m_dataEntries[0].addString(1,"different");},[](auto& r){r.m_dataEntries.pop_back();},
        [](auto& r){std::swap(r.m_dataEntries[0],r.m_dataEntries[1]);},
        [](auto& r){for(auto& v:r.m_values)if(v.type()==DRW_Variant::BINARY){v.addBinary(v.code(),{1,2});break;}},
        [](auto& r){for(auto& v:r.m_dataEntries)if(v.type()==DRW_Variant::COORD){v.setCoordZ(4.0);break;}},
        [](auto& r){for(auto& v:r.m_dataEntries)if(v.code()==40){v.addDouble(40,0.0);break;}},
        [](auto& r){for(auto& v:r.m_dataEntries)if(v.code()==160){v.addInt64(160,9007199254740992LL);break;}},
        [](auto& r){r.m_rawData.push_back(17u);},[](auto& r){r.m_rawDataValid=true;},
        [](auto& r){++r.flags;},[](auto& r){r.name="invented";},[](auto& r){++r.xDictHandle;},
        [](auto& r){r.reactorHandles.push_back(0xC101u);},[](auto& r){r.setDwgCommonLinkTailValidated(true);},
        [](auto& r){r.extData[0]->addString(1001,"different-app");}
    };
    const std::vector<std::function<void(DRW_RawDxfObject&)>> rawFaults={
        [](auto& r){r.m_version=DRW::AC1015;},[](auto& r){r.name="WRONG_FAMILY";},
        [](auto& r){++r.parentHandle;},[](auto& r){r.groups.front().addString(5,"FFFF");},
        [](auto& r){if(r.hasRawValues)r.rawValues[0]="inconsistent";else r.hasRawValues=true;},
        [](auto& r){r.groups.emplace_back(281,std::int32_t{2});if(r.hasRawValues)r.rawValues.emplace_back("2");},
        [](auto& r){r.groups.front().addCoord(5,DRW_Coord());},
        [](auto& r){r.groups.front().setLayerRefName("not an original scalar");}
    };
    unsigned routes=0u,typed=0u,callbacks=0u,limits=0u,wire=0u,raw=0u,allocations=0u;
    for(const char* revision:{"AC1021","AC1024","AC1027","AC1032"})for(bool binary:{false,true}) {
        const auto tags=spineResourceSource(revision);if(!write(path,tags,binary))return false;
        Probe probe;dx_data clean;if(!probe.fileImport(path.string(),&clean,false))return fail("spine import failed");
        const auto report=dx_iface::tableContentBindingReport(clean);
        if(report.state!=S::Bound||!report.dictionaryProofUses||!report.xRecordProofUses||probe.rootSources!=1u)
            return fail("spine canonical binding failed state="+std::to_string(static_cast<int>(report.state)));
        const auto matched=[&](const dx_data& data,std::uint32_t handle) {
            const auto& rows=DxIfaceTableSourceTestAccess::resources(data);const auto it=rows.find(handle);
            return it!=rows.end()&&it->second.rawTypedMatched&&!it->second.rawTypedMismatch;
        };
        for(const auto handle:{0xCu,0xB1u,0xB0u,0xC110u,0xE100u,0xE200u})if(!matched(clean,handle))return fail("missing spine proof");
        const auto& resource=DxIfaceTableSourceTestAccess::mapResource(clean,0xE200u);
        std::array<unsigned,26> roles{};
        for(const auto& ref:resource.references) {
            const auto& tag=resource.raw->groups.at(ref.groupIndex);
            if(tag.code()!=ref.code)return fail("spine reference position differs");
            ++roles.at(static_cast<unsigned>(ref.kind));
        }
        if(roles[static_cast<unsigned>(R::Reactor)]!=1u||roles[static_cast<unsigned>(R::ExtensionDictionary)]!=1u
            ||roles[static_cast<unsigned>(R::XRecordSoftPointer)]!=2u||roles[static_cast<unsigned>(R::XRecordHandle)]!=2u
            ||roles[static_cast<unsigned>(R::XRecordHardPointer)]!=2u||roles[static_cast<unsigned>(R::XRecordSoftOwner)]!=2u
            ||roles[static_cast<unsigned>(R::XRecordHardOwner)]!=2u||roles[static_cast<unsigned>(R::Unknown)])return fail("spine role census differs");
        ++routes;
        for(const auto handle:{0xC110u,0xB0u}) {
            if(handle==0xC110u)probe.alterDictionary=[](auto& r){if(r.handle==0xC110u)++r.cloning;};
            else probe.alterXRecord=[](auto& r){if(r.handle==0xB0u)++r.m_cloning;};
            dx_data mismatch;
            if(!probe.fileImport(path.string(),&mismatch,false)||dx_iface::tableContentBindingReport(mismatch).state!=S::ResourceRawTypedMismatch)
                return fail("selected dictionary/wrapper payload lacked binding proof");
            probe.alterDictionary={};probe.alterXRecord={};
        }
        for(unsigned family=0u;family<2u;++family)for(std::size_t i=0;i<(family?xrecordFaults.size():dictionaryFaults.size());++i) {
            if(family)probe.alterXRecord=[&,i](auto& r){if(r.handle==0xE200u)xrecordFaults[i](r);};
            else probe.alterDictionary=[&,i](auto& r){if(r.handle==0xE100u)dictionaryFaults[i](r);};
            dx_data bad;if(!probe.fileImport(path.string(),&bad,false)||matched(bad,family?0xE200u:0xE100u))return fail("typed spine mutation escaped "+std::to_string(family)+"/"+std::to_string(i));
            const auto& row=DxIfaceTableSourceTestAccess::mapResource(bad,family?0xE200u:0xE100u);
            if(!row.references.empty())return fail("partial spine receipt");
            probe.alterDictionary={};probe.alterXRecord={};dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||!matched(restored,0xE100u)||!matched(restored,0xE200u)
                ||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return fail("spine corrected retry failed");
            ++typed;
        }
        for(const auto handle:{0xCu,0xB1u,0xB0u,0xC110u,0xE100u,0xE200u})for(unsigned mode=0u;mode<4u;++mode) {
            probe.skipSpineRaw=mode==0u?handle:0u;probe.duplicateSpineRaw=mode==1u?handle:0u;
            probe.skipSpineTyped=mode==2u?handle:0u;probe.duplicateSpineTyped=mode==3u?handle:0u;
            dx_data bad;if(!probe.fileImport(path.string(),&bad,false))return false;
            const auto failure=dx_iface::tableContentBindingReport(bad);
            if(mode==0u&&matched(bad,handle))return fail("missing source callback qualified handle="+std::to_string(handle));
            if(mode==1u&&failure.state==S::Bound)return fail("duplicate source callback qualified");
            if((handle==0xB1u||handle==0xB0u||handle==0xC110u||handle==0xE200u)&&failure.state==S::Bound)return fail("selected spine callback gap bound");
            probe.skipSpineRaw=probe.duplicateSpineRaw=probe.skipSpineTyped=probe.duplicateSpineTyped=0u;
            dx_data restored;if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return false;
            ++callbacks;
        }
        probe.wrongSpineThenOriginal=true;dx_data collision;
        if(!probe.fileImport(path.string(),&collision,false)||dx_iface::tableContentBindingReport(collision).state!=S::CaptureFailed)return fail("mismatched-family then original repaired proof");
        probe.wrongSpineThenOriginal=false;
        for(const auto handle:{0xC110u,0xE200u})for(const auto& fault:rawFaults) {
            probe.alterSpineRaw=[handle,fault](auto& r){if(r.handle==handle)fault(r);};
            dx_data bad;
            if(!probe.fileImport(path.string(),&bad,false)||matched(bad,handle)||dx_iface::tableContentBindingReport(bad).state==S::Bound)
                return fail("raw spine mutation qualified");
            const auto& row=DxIfaceTableSourceTestAccess::mapResource(bad,handle);
            if(!row.references.empty())return fail("raw spine mutation published partial references");
            probe.alterSpineRaw={};dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return false;
            ++raw;
        }
        for(long schedule=0;schedule<6;++schedule) {
            probe.rootSourceAllocation=schedule;dx_data interrupted;
            if(!probe.fileImport(path.string(),&interrupted,false))return fail("source allocation refused ordinary import");
            if(!matched(interrupted,0xCu)&&dx_iface::tableContentBindingReport(interrupted).state==S::Bound)return fail("partial root allocation qualified");
            probe.rootSourceAllocation=-1;dx_data restored;
            if(!probe.fileImport(path.string(),&restored,false)||!matched(restored,0xCu)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return false;
            ++allocations;
        }
        for(unsigned i=0u;i<8u;++i) {
            dx_data bounded;DxIfaceTableSourceTestAccess::resourceProofLimits(bounded,
                i==0?report.resourceProofRecords-1u:i==4?report.resourceProofRecords:100000u,
                i==1?report.resourceProofGroups-1u:i==5?report.resourceProofGroups:4000000u,
                i==2?report.resourceProofBytes-1u:i==6?report.resourceProofBytes:64u*1024u*1024u,
                i==3?report.resourceProofWork-1u:i==7?report.resourceProofWork:4000000u);
            if(!probe.fileImport(path.string(),&bounded,false)||dx_iface::tableContentBindingReport(bounded).state!=(i<4u?S::CaptureFailed:S::Bound))return fail("spine aggregate bound mismatch");
            ++limits;
        }
        for(unsigned mode=0u;mode<4u;++mode) {
            auto bad=tags;
            const auto key=slot(bad,3,"data-é");
            if(mode==0u)bad[key+1u].code=340;
            if(mode==1u)bad.insert(bad.begin()+static_cast<std::ptrdiff_t>(key),{100,"AcDbDictionary"});
            if(mode==2u)bad[slot(bad,160,"9007199254740993")].value="9007199254740992";
            if(mode==3u)bad[slot(bad,160,"9007199254740993")+2u].code=21;
            if(!write(path,bad,binary))return false;
            dx_data data;const bool ok=probe.fileImport(path.string(),&data,false);
            if(mode==2u) {if(!ok||!matched(data,0xE200u))return fail("valid application scalar change rejected");}
            else if(ok&&matched(data,mode<2u?0xE100u:0xE200u))return fail("incomplete/duplicate spine source qualified");
            ++wire;
        }
        if(!write(path,tags,binary))return false;
        Probe optOut;optOut.rootOptIn=false;dx_data noRoot;
        if(!optOut.fileImport(path.string(),&noRoot,false)||optOut.rootSources||matched(noRoot,0xCu))return fail("root opt-out copied source");
        probe.throwRootSource=true;dx_data interrupted;bool threw=false;
        try{(void)probe.fileImport(path.string(),&interrupted,false);}catch(const std::runtime_error&){threw=true;}
        if(!threw||dx_iface::tableContentBindingReport(interrupted).state==S::Bound)return fail("root source exception qualified");
        probe.throwRootSource=false;dx_data recovered;
        if(!probe.fileImport(path.string(),&recovered,false)||dx_iface::tableContentBindingReport(recovered).state!=S::Bound)return false;
    }
    std::cout<<"spine source proof: "<<routes<<" routes; "<<typed<<" typed mismatch/recovery pairs; "<<callbacks
        <<" callback corrections; "<<raw<<" raw mismatch/recovery pairs; "<<allocations<<" allocation schedules; "
        <<limits<<" exact/below aggregate limits; "<<wire<<" wire controls; root opt-out/throw/retry and mismatched-family recovery refusal\n";
    return routes==8u&&typed==(dictionaryFaults.size()+xrecordFaults.size())*routes&&callbacks==192u&&raw==128u&&allocations==48u&&limits==64u&&wire==32u;
}

bool auxiliarySourceProofTests(const std::filesystem::path& dir) {
    using S=dx_iface::TableBindingState;using R=dx_tableResourceRole;
    const auto fail=[](const std::string& text){std::cerr<<text<<'\n';return false;};
    const auto path=dir/"auxiliary-source-proof.dxf";
    const auto rowSlot=[](const Tags& tags,const char* handle,int code,std::string_view value={}) {
        for(auto i=slot(tags,5,handle);i<tags.size()&&tags[i].code!=0;++i)
            if(tags[i].code==code&&(value.empty()||tags[i].value==value))return i;
        throw std::runtime_error("missing auxiliary row mutation slot");
    };
    std::vector<std::function<void(DRW_Field&)>> fieldFaults{
        [](auto& f){f.m_evaluatorId+="changed";},[](auto& f){f.m_fieldCode+="changed";},[](auto& f){f.m_formatString+="changed";},
        [](auto& f){++f.m_evaluationOptionFlags;},[](auto& f){++f.m_filingOptionFlags;},[](auto& f){++f.m_fieldStateFlags;},
        [](auto& f){++f.m_evaluationStatusFlags;},[](auto& f){++f.m_evaluationErrorCode;},[](auto& f){f.m_evaluationErrorMessage+="changed";},
        [](auto& f){f.m_valueString+="changed";},[](auto& f){++f.m_valueStringLength;},
        [](auto& f){++f.m_childHandles[0];},[](auto& f){f.m_childHandles.pop_back();},
        [](auto& f){++f.m_objectHandles[0];},[](auto& f){f.m_objectHandles.pop_back();},[](auto& f){f.m_childValues.pop_back();},
        [](auto& f){++f.flags;},[](auto& f){f.name="injected-name";},[](auto& f){++f.xDictHandle;},
        [](auto& f){f.reactorHandles.push_back(0xC101u);},[](auto& f){f.setDwgCommonLinkTailValidated(true);},
        [](auto& f){f.setDwgCommonObjectState(f.reactorCount(),f.extensionDictionaryFlag(),true);},
        [](auto& f){f.appData.front().push_back(DRW_Variant(300,"injected"));},
        [](auto& f){f.extData.front()->addString(1001,"different-app");}
    };
    const std::vector<std::function<void(DRW_CadValue&)>> valueFaults{
        [](auto& v){++v.m_formatFlags;},[](auto& v){++v.m_dataType;},[](auto& v){++v.m_dataSize;},
        [](auto& v){++v.m_unitType;},[](auto& v){v.m_formatString+="changed";},[](auto& v){v.m_valueString+="changed";},
        [](auto& v){++v.m_handle;},[](auto& v){v.m_rawData.push_back(17u);},
        [](auto& v){v.m_value.addInt(331,99);},[](auto& v){DRW_DwgCmColor color;color.flags=1u;v.m_value.setDwgCmColor(color);}
    };
    for(const auto& fault:valueFaults) {
        fieldFaults.push_back([fault](auto& f){fault(f.m_value);});
        fieldFaults.push_back([fault](auto& f){fault(f.m_childValues[0].m_value);});
    }
    for(unsigned i=0;i<8u;++i)fieldFaults.push_back([i](auto& f){f.m_childValues[i].m_key+="changed";});
    fieldFaults.push_back([](auto& f){f.m_childValues[0].m_value.m_value.addInt(91,12);});
    fieldFaults.push_back([](auto& f){f.m_childValues[1].m_value.m_value.addInt(91,-10);});
    fieldFaults.push_back([](auto& f){f.m_childValues[2].m_value.m_value.addDouble(140,-0.0);});
    fieldFaults.push_back([](auto& f){f.m_childValues[3].m_value.m_value.addString(1,"changed");});
    fieldFaults.push_back([](auto& f){auto& v=f.m_childValues[3].m_value.m_value;v.setLayerRefName(*v.content.s);});
    fieldFaults.push_back([](auto& f){f.m_childValues[4].m_value.m_rawData[0]^=1u;});
    fieldFaults.push_back([](auto& f){f.m_childValues[4].m_value.m_value.addBinary(310,{1,2,3,4});});
    fieldFaults.push_back([](auto& f){f.m_childValues[5].m_value.m_value.setCoordZ(-0.0);});
    fieldFaults.push_back([](auto& f){f.m_childValues[6].m_value.m_value.setCoordY(4.0);});
    fieldFaults.push_back([](auto& f){++f.m_childValues[7].m_value.m_handle;});
    const std::vector<std::function<void(DRW_DataLink&)>> linkFaults{
        [](auto& l){l.m_dataAdapter+="changed";},[](auto& l){l.m_description+="changed";},[](auto& l){l.m_tooltip+="changed";},
        [](auto& l){l.m_connectionString+="changed";},[](auto& l){++l.m_option;},[](auto& l){++l.m_updateOption;},
        [](auto& l){++l.m_value92;},[](auto& l){++l.m_year;},[](auto& l){++l.m_month;},[](auto& l){++l.m_day;},
        [](auto& l){++l.m_hour;},[](auto& l){++l.m_minute;},[](auto& l){++l.m_seconds;},[](auto& l){++l.m_milliseconds;},
        [](auto& l){++l.m_pathOption;},[](auto& l){++l.m_value93;},[](auto& l){l.m_updateStatus+="changed";},
        [](auto& l){++l.m_customDataCount;},[](auto& l){l.m_customData.pop_back();},[](auto& l){++l.m_hardOwnerHandle;},
        [](auto& l){++l.m_customData[0].m_targetHandle;},[](auto& l){l.m_customData[1].m_text+="changed";},
        [](auto& l){++l.m_customData[0].m_dxfRetainedTextBytes;},[](auto& l){++l.flags;},
        [](auto& l){l.name="injected-name";},[](auto& l){l.reactorHandles.push_back(0xC101u);},
        [](auto& l){l.setDwgCommonLinkTailValidated(true);},[](auto& l){l.extData.front()->addString(1001,"different-app");}
    };
    const std::vector<std::function<void(DRW_RawDxfObject&)>> rawFaults{
        [](auto& r){r.m_version=DRW::AC1015;},[](auto& r){r.name="UNKNOWN_RESOURCE";},
        [](auto& r){++r.handle;},[](auto& r){++r.parentHandle;},[](auto& r){r.groups[0].addString(5,"FFFF");},
        [](auto& r){r.groups.emplace_back(100,"UnknownSubclass");r.rawValues.emplace_back("UnknownSubclass");},
        [](auto& r){if(r.hasRawValues)r.rawValues[0]="wrong scalar";else r.hasRawValues=true;},
        [](auto& r){for(std::size_t i=0;i<r.groups.size();++i)if(r.groups[i].code()==1){r.groups.erase(r.groups.begin()+static_cast<std::ptrdiff_t>(i));r.rawValues.erase(r.rawValues.begin()+static_cast<std::ptrdiff_t>(i));break;}},
        [](auto& r){r.groups.emplace_back(10,DRW_Coord(1,2,3));r.rawValues.emplace_back("1");},
        [](auto& r){r.groups.front().setLayerRefName("not a raw scalar");}
    };
    unsigned routes=0u,typed=0u,raw=0u,callbacks=0u,boundaries=0u,refusals=0u,wire=0u,variants=0u,publicBudgets=0u;
    for(const char* revision:{"AC1021","AC1024","AC1027","AC1032"})for(bool binary:{false,true}) {
        const auto good=auxiliaryResourceSource(revision);Probe probe;dx_data clean;
        if(!write(path,good,binary)||!probe.fileImport(path.string(),&clean,false))return fail("rich auxiliary source import failed");
        const auto report=dx_iface::tableContentBindingReport(clean);
        if(report.state!=S::Bound||report.fieldProofUses==0u||report.dataLinkProofUses==0u||report.resourceProofRecords!=17u
            ||!DxIfaceTableSourceTestAccess::provisionalAttdefs(clean))return fail("auxiliary canonical proof failed");
        const auto& field=DxIfaceTableSourceTestAccess::mapResource(clean,0xF100u);
        const auto& link=DxIfaceTableSourceTestAccess::mapResource(clean,0xF001u);
        if(!field.rawTypedMatched||!link.rawTypedMatched)return false;
        std::array<unsigned,19> roles{};
        for(const auto* resource:{&field,&link})for(const auto& ref:resource->references) {
            if(resource->raw->groups.at(ref.groupIndex).code()!=ref.code)return fail("auxiliary source position differs");
            if(isDxfHandleCode(ref.code)) {
                const auto& scalar=resource->raw->groups[ref.groupIndex];
                if(scalar.type()!=DRW_Variant::STRING||std::stoull(*scalar.content.s,nullptr,16)!=ref.value)return fail("auxiliary source handle differs");
            }
            ++roles.at(static_cast<unsigned>(ref.kind));
        }
        if(roles[static_cast<unsigned>(R::FieldChild)]!=2u||roles[static_cast<unsigned>(R::FieldObject)]!=2u
            ||roles[static_cast<unsigned>(R::FieldValueObject)]!=2u||roles[static_cast<unsigned>(R::DataLinkCustomTarget)]!=2u
            ||roles[static_cast<unsigned>(R::DataLinkHardOwner)]!=1u)return fail("auxiliary reference census differs");
        ++routes;
        for(unsigned family=0;family<2u;++family) {
            const auto count=family?linkFaults.size():fieldFaults.size();
            for(std::size_t i=0;i<count;++i) {
                if(family)probe.alterDataLink=linkFaults[i];else probe.alterField=fieldFaults[i];
                dx_data bad;if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound)
                    return fail("auxiliary typed mutation escaped family="+std::to_string(family)+" index="+std::to_string(i));
                const auto& resources=DxIfaceTableSourceTestAccess::resources(bad);
                const auto found=resources.find(family?0xF001u:0xF100u);
                if(found!=resources.end()&&(found->second.rawTypedMatched||!found->second.references.empty()))return fail("partial auxiliary typed proof published");
                probe.alterField={};probe.alterDataLink={};dx_data restored;
                if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return fail("auxiliary typed correction failed");
                probe.clear();++typed;
            }
            const std::uint32_t handle=family?0xF001u:0xF100u;
            for(const auto& fault:rawFaults) {
                probe.alterAuxRaw=[fault,handle](auto& r){if(r.handle==handle)fault(r);};dx_data bad;
                if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound)return fail("auxiliary raw fault qualified");
                const auto& resource=DxIfaceTableSourceTestAccess::mapResource(bad,handle);
                if(resource.rawTypedMatched||!resource.references.empty())return fail("partial auxiliary raw proof published");
                probe.alterAuxRaw={};dx_data restored;
                if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return fail("auxiliary raw correction failed");
                probe.clear();++raw;
            }
            for(unsigned mode=0;mode<5u;++mode) {
                probe.skipAuxRaw=mode==0u?handle:0u;probe.duplicateAuxRaw=(mode==1u||mode==4u)?handle:0u;
                probe.skipAuxTyped=mode==2u?handle:0u;probe.duplicateAuxTyped=mode==3u?handle:0u;
                if(mode==4u)probe.alterAuxRaw=[handle](auto& r){if(r.handle==handle)r.groups.front().setLayerRefName("not raw");};
                dx_data bad;if(!probe.fileImport(path.string(),&bad,false)||dx_iface::tableContentBindingReport(bad).state==S::Bound)return fail("auxiliary callback gap qualified");
                const auto& original=family?link:field;probe.addRawDxfObject(*original.raw);
                if(dx_iface::tableContentBindingReport(bad).state==S::Bound)return fail("late raw callback repaired source evidence");
                probe.skipAuxRaw=probe.duplicateAuxRaw=probe.skipAuxTyped=probe.duplicateAuxTyped=0u;probe.alterAuxRaw={};
                dx_data restored;if(!probe.fileImport(path.string(),&restored,false)||dx_iface::tableContentBindingReport(restored).state!=S::Bound)return false;
                probe.clear();++callbacks;
            }
            probe.throwAuxTyped=handle;dx_data interrupted;bool threw=false;
            try{(void)probe.fileImport(path.string(),&interrupted,false);}catch(const std::runtime_error&){threw=true;}
            if(!threw||dx_iface::tableContentBindingReport(interrupted).state==S::Bound)return fail("auxiliary callback exception qualified");
            probe.throwAuxTyped=0u;dx_data corrected;
            if(!probe.fileImport(path.string(),&corrected,false)||dx_iface::tableContentBindingReport(corrected).state!=S::Bound)return fail("auxiliary exception recovery failed");
            probe.clear();++callbacks;
        }
        for(unsigned mode=0;mode<8u;++mode) {
            auto bad=good;const bool fieldFault=mode>=4u;const auto start=slot(bad,5,fieldFault?"F100":"F001");
            auto end=start;while(bad[end].code!=0)++end;
            if(mode==0u)bad.erase(bad.begin()+static_cast<std::ptrdiff_t>(rowSlot(bad,"F001",309,"DATAMAP_END")));
            if(mode==1u)bad.insert(bad.begin()+static_cast<std::ptrdiff_t>(rowSlot(bad,"F001",309,"DATAMAP_END")),{330,"C102"});
            if(mode==2u)for(auto i=start;i<end;++i)if(bad[i].code==94){bad.insert(bad.begin()+static_cast<std::ptrdiff_t>(i),{94,"2"});break;}
            if(mode==3u)bad.insert(bad.begin()+static_cast<std::ptrdiff_t>(end),{1,"ignored second adapter"});
            if(mode==4u)bad.insert(bad.begin()+static_cast<std::ptrdiff_t>(end),{1,"duplicate evaluator"});
            if(mode==5u)for(auto i=start;i<end;++i)if(bad[i].code==2){bad.erase(bad.begin()+static_cast<std::ptrdiff_t>(i));break;}
            if(mode==6u||mode==7u) {
                const auto tail=rowSlot(bad,mode==6u?"F100":"F001",1001);
                bad.insert(bad.begin()+static_cast<std::ptrdiff_t>(tail),{341,"C101"});
            }
            dx_data rejected;if(!write(path,bad,binary)||!probe.fileImport(path.string(),&rejected,false)
                ||dx_iface::tableContentBindingReport(rejected).state==S::Bound)return fail("auxiliary wire profile fault qualified mode="+std::to_string(mode));
            if(dx_iface::tableSourceReport(rejected).state!=dx_iface::TableSourceState::StructurallyComplete
                ||(mode>=6u&&dx_iface::tableContentBindingReport(rejected).state!=S::UnknownRole))return fail("auxiliary wire fault affected the wrong source scope");
            dx_data retry;if(!write(path,good,binary)||!probe.fileImport(path.string(),&retry,false)||dx_iface::tableContentBindingReport(retry).state!=S::Bound)return fail("auxiliary wire recovery failed");
            probe.clear();++wire;
        }
        for(unsigned mode=0;mode<5u;++mode) {
            auto tags=good;
            if(mode==0u)tags[slot(tags,0,"FIELD")].value="ACAD_FIELD";
            if(mode==4u)tags[slot(tags,0,"FIELD")].value="ACDBFIELD";
            if(mode==1u) {
                const auto start=slot(tags,5,"F100");auto end=start;while(tags[end].code!=0)++end;
                for(auto i=end;i-->start;)if((tags[i].code==93&&tags[i].value=="0")||(tags[i].code==304&&tags[i].value=="ACVALUE_END"))tags.erase(tags.begin()+static_cast<std::ptrdiff_t>(i));
            }
            if(mode==2u) {
                auto i=rowSlot(tags,"F001",305,"CUSTOMDATA");tags[i]={1,"DATAMAP_BEGIN"};
                i=rowSlot(tags,"F001",309,"DATAMAP_END");tags[i]={1,"DATAMAP_END"};
            }
            if(mode==3u) {
                const auto i=rowSlot(tags,"F100",100,"AcDbObject");tags.erase(tags.begin()+static_cast<std::ptrdiff_t>(i));
            }
            dx_data variant;if(!write(path,tags,binary)||!probe.fileImport(path.string(),&variant,false)
                ||dx_iface::tableContentBindingReport(variant).state!=S::Bound)return fail("auxiliary compatibility variant failed mode="+std::to_string(mode));
            probe.clear();++variants;
        }
        if(!write(path,good,binary))return false;
        for(unsigned i=0;i<8u;++i) {
            dx_data limited;DxIfaceTableSourceTestAccess::resourceProofLimits(limited,
                i==0?report.resourceProofRecords-1u:i==4?report.resourceProofRecords:100000u,
                i==1?report.resourceProofGroups-1u:i==5?report.resourceProofGroups:4000000u,
                i==2?report.resourceProofBytes-1u:i==6?report.resourceProofBytes:64u*1024u*1024u,
                i==3?report.resourceProofWork-1u:i==7?report.resourceProofWork:4000000u);
            if(!probe.fileImport(path.string(),&limited,false)||dx_iface::tableContentBindingReport(limited).state!=(i<4u?S::CaptureFailed:S::Bound))return fail("auxiliary cumulative proof boundary failed");
            ++boundaries;
        }
        clean.fields.front().m_childValues[4].m_value.m_rawData.clear();clean.dataLinks.front().m_customData.clear();
        if(dx_iface::tableContentBindingReport(clean).state!=S::Bound)return fail("public edit changed immutable auxiliary evidence");
        for(bool strict:{false,true}) {
            const auto output=dir/"auxiliary-refused.dxf";{std::ofstream out(output);out<<"preserve";}
            dx_iface exporter;if(exporter.fileExport(output.string(),clean.sourceVersion,binary,&clean,false,strict))return fail("auxiliary proof promoted output");
            std::ifstream old(output);if(std::string(std::istreambuf_iterator<char>(old),{})!="preserve")return fail("auxiliary refusal replaced destination");
            dx_data plain;dx_iface author;author.cData=&plain;author.currentBlock=plain.mBlock;
            DRW_Line line;line.basePoint={1,2,3};line.secPoint={4,5,6};author.addLine(line);
            if(!exporter.fileExport(output.string(),clean.sourceVersion,binary,&plain,false,strict))return fail("auxiliary refusal poisoned retry");
            dx_data readback;dx_iface reader;
            if(!reader.fileImport(output.string(),&readback,false)||readback.mBlock->ent.size()!=1u)return fail("auxiliary retry readback failed");
            const auto* actual=dynamic_cast<const DRW_Line*>(readback.mBlock->ent.front());
            if(!actual||actual->basePoint.z!=3||actual->secPoint.z!=6)return fail("auxiliary retry changed coordinates");
            ++refusals;
        }
        Tags minimal{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,revision},{0,"ENDSEC"},{0,"SECTION"},{2,"OBJECTS"}};
        const auto begin=slot(good,5,"F100")-1u;auto end=begin+1u;while(good[end].code!=0)++end;
        minimal.insert(minimal.end(),good.begin()+static_cast<std::ptrdiff_t>(begin),good.begin()+static_cast<std::ptrdiff_t>(end));
        minimal.insert(minimal.end(),{{0,"ENDSEC"},{0,"EOF"}});
        if(!write(path,minimal,binary))return false;
        Probe direct;dx_data directData;direct.cData=&directData;dxfRW codec(path.string().c_str());
        codec.setDxfReadTypedVariantNodeBudget(2u);
        if(codec.read(&direct,false)||direct.fieldCallbacks)return fail("FIELD node exhaustion published a callback");
        codec.setDxfReadTypedVariantNodeBudget(100000u);
        if(!codec.read(&direct,false)||direct.fieldCallbacks!=1u)return fail("FIELD node exhaustion retry failed");
        ++publicBudgets;
        codec.setDxfReadRetainedByteBudget(64u);
        if(codec.read(&direct,false)||direct.fieldCallbacks!=1u)return fail("FIELD byte exhaustion published a callback");
        codec.setDxfReadRetainedByteBudget(2u*1024u*1024u);
        if(!codec.read(&direct,false)||direct.fieldCallbacks!=2u)return fail("FIELD byte exhaustion retry failed");
        ++publicBudgets;
    }
    std::cout<<"auxiliary source proof: "<<routes<<" routes; "<<fieldFaults.size()<<" FIELD + "<<linkFaults.size()<<" DATALINK mutation kinds; "
        <<typed<<" typed pairs; "<<raw<<" raw pairs; "<<callbacks<<" callback corrections; "<<wire<<" wire pairs; "<<variants<<" variants; "
        <<boundaries<<" proof boundaries; "<<publicBudgets<<" reader budget retries; "<<refusals<<" atomic refusal/retry readbacks\n";
    return routes==8u&&typed==(fieldFaults.size()+linkFaults.size())*routes&&raw==160u&&callbacks==96u&&wire==64u&&variants==40u
        &&boundaries==64u&&publicBudgets==16u&&refusals==16u;
}

int inspect(const char* path) {
    Probe p; dx_data data;
    const bool ok=p.fileImport(path,&data,false);
    const auto compound=dx_iface::tableSourceReport(data);
    const auto bindings=dx_iface::tableContentBindingReport(data);
    std::cout<<"binding-state="<<static_cast<int>(bindings.state)<<" first="<<std::hex<<bindings.firstHandle
        <<std::dec<<" resources="<<bindings.resourceRecords<<" items="<<bindings.resourceItems
        <<" bytes="<<bindings.retainedBytes<<" bound="<<bindings.boundReferences
        <<" null="<<bindings.nullReferences<<" local="<<bindings.localStyleUses<<" absent="<<bindings.absentStyleUses<<'\n';
    std::cout<<"resource-proof records="<<bindings.resourceProofRecords<<" groups="<<bindings.resourceProofGroups
        <<" bytes="<<bindings.resourceProofBytes<<" work="<<bindings.resourceProofWork<<" map-matches="<<bindings.sourceMapMatches
        <<" style-matches="<<bindings.sourceStyleMatches<<" bound-formats="<<bindings.boundResourceReferences
        <<" inherited-formats="<<bindings.inheritedResourceReferences<<" symbol-proof-uses="<<bindings.symbolProofUses
        <<" ltype-dependency-rows="<<bindings.lineTypeDependencyRows<<" complex-text-bindings="<<bindings.complexTextStyleBindings
        <<" complex-shape-bindings="<<bindings.complexShapeStyleBindings
        <<" field-proof-uses="<<bindings.fieldProofUses<<" datalink-proof-uses="<<bindings.dataLinkProofUses
        <<" dictionary-proof-uses="<<bindings.dictionaryProofUses<<" xrecord-proof-uses="<<bindings.xRecordProofUses
        <<" block-record-proof-uses="<<bindings.blockRecordProofUses
        <<" unknown-references="<<bindings.unknownResourceReferences<<'\n';
    std::cout<<"compound-state="<<static_cast<int>(compound.state)<<" tables="<<compound.tables
             <<" contents="<<compound.contents<<" geometries="<<compound.geometries
             <<" compounds="<<compound.compounds<<" records="<<compound.records
             <<" dictionary-candidates="<<compound.dictionaryCandidates<<" table-wrappers="<<compound.tableWrappers
             <<" groups="<<compound.groups<<" bytes="<<compound.retainedBytes<<'\n';
    std::cout<<"content-raw-matches="<<compound.contentRawMatches<<" proof-slots="<<compound.contentProofSlots
             <<" nonnull-unknown-content-references="<<compound.nonnullUnknownContentReferences<<" role-counts=";
    for (const auto count:compound.contentReferenceSlots) std::cout<<count<<',';
    std::cout<<'\n';
    if (compound.contentRawMatches==1u) {
        std::map<std::pair<unsigned,std::uint32_t>,unsigned> ids;
        for (const auto& ref:DxIfaceTableSourceTestAccess::references(data))
            ++ids[{static_cast<unsigned>(ref.kind),ref.value}];
        for (const auto& id:ids) std::cout<<"source-role="<<id.first.first<<" id="<<std::hex<<id.first.second
            <<std::dec<<" slots="<<id.second<<'\n';
        for (const auto& ref:DxIfaceTableSourceTestAccess::references(data))
            std::cout<<"source-reference kind="<<static_cast<unsigned>(ref.kind)<<" index="<<ref.groupIndex
                <<" code="<<ref.code<<" value="<<std::hex<<ref.value<<std::dec<<'\n';
    }
    std::cout<<"imported="<<ok<<" matched="<<p.content.size()<<" unknown="<<p.unknown<<'\n';
    const auto resourceReferences=[&](const DRW_TableEntry& row,const char* prefix,const auto& resource) {
        for(const auto& ref:resource.references)std::cout<<prefix<<"-reference handle="<<std::hex<<row.handle<<std::dec
            <<" kind="<<static_cast<unsigned>(ref.kind)<<" index="<<ref.groupIndex<<" code="<<ref.code<<" value="<<std::hex<<ref.value<<std::dec<<'\n';
    };
    const auto symbol=[&](const DRW_TableEntry& row,const char* prefix,const auto& resource) {
        std::cout<<"symbol-row handle="<<std::hex<<row.handle<<std::dec<<" family="<<prefix<<" flags="<<row.flags<<'\n';
        resourceReferences(row,prefix,resource);
        if(const auto* ltype=dynamic_cast<const DRW_LType*>(&row))for(std::size_t i=0;i<ltype->segments.size();++i) {
            const auto& segment=ltype->segments[i];
            std::cout<<"symbol-segment handle="<<std::hex<<row.handle<<std::dec<<" index="<<i<<" flags="<<segment.shapeFlags
                <<" shape="<<segment.complexShapeCode<<" style="<<std::hex<<segment.styleHandle.ref<<std::dec<<'\n';
        }
    };
    for(const auto& item:DxIfaceTableSourceTestAccess::resources(data)) {
        const auto& resource=item.second;
        if(!resource.rawTypedMatched||!resource.model)continue;
        if(resource.family==dx_tableResourceFamily::TextStyle)symbol(*resource.model,"STYLE",resource);
        if(resource.family==dx_tableResourceFamily::LineType)symbol(*resource.model,"LTYPE",resource);
        if(resource.family==dx_tableResourceFamily::Field)resourceReferences(*resource.model,"FIELD",resource);
        if(resource.family==dx_tableResourceFamily::DataLink)resourceReferences(*resource.model,"DATALINK",resource);
        if(resource.family==dx_tableResourceFamily::Dictionary)resourceReferences(*resource.model,"DICTIONARY",resource);
        if(resource.family==dx_tableResourceFamily::XRecord)resourceReferences(*resource.model,"XRECORD",resource);
        if(resource.family==dx_tableResourceFamily::BlockRecord) {
            const auto& row=dynamic_cast<const DRW_Block_Record&>(*resource.model);
            std::cout<<"BLOCK_RECORD-row handle="<<std::hex<<row.handle<<std::dec<<" units="<<row.insUnits
                <<" explode="<<row.canExplode<<" scale="<<static_cast<unsigned>(row.blockScaling)
                <<" layout="<<std::hex<<row.layoutHandle<<std::dec<<'\n';
            resourceReferences(row,"BLOCK_RECORD",resource);
        }
    }
    if(bindings.sourceStyleMatches)for(const auto& style:data.tableStyles) {
        const auto& resource=DxIfaceTableSourceTestAccess::mapResource(data,style.handle);
        if(!resource.rawTypedMatched)continue;
        std::cout<<"TABLESTYLE source-handle="<<std::hex<<style.handle<<std::dec<<" rows="<<style.m_rowStyles.size()<<'\n';
        for(const auto& ref:resource.references)std::cout<<"style-reference handle="<<std::hex<<style.handle<<std::dec
            <<" kind="<<static_cast<unsigned>(ref.kind)<<" index="<<ref.groupIndex<<" code="<<ref.code<<" value="<<std::hex<<ref.value<<std::dec<<'\n';
    }
    for(const auto& map:data.cellStyleMaps) {
        std::cout<<"CELLSTYLEMAP handle="<<std::hex<<map.handle<<" owner="<<map.parentHandle<<std::dec
            <<" styles="<<map.m_cellStyles.size()<<" complete="<<map.finalizeDxf()<<'\n';
        for(const auto& s:map.m_cellStyles)std::cout<<"map-style id="<<s.m_id<<" type="<<s.m_type<<" class="<<s.m_styleClass
            <<" data="<<s.m_hasData<<" background="<<s.m_backgroundColor<<" borders="<<s.m_borders.size()<<'\n';
        if(bindings.sourceMapMatches)for(const auto& ref:DxIfaceTableSourceTestAccess::mapResource(data,map.handle).references)
            std::cout<<"map-reference handle="<<std::hex<<map.handle<<std::dec<<" kind="<<static_cast<unsigned>(ref.kind)
                <<" index="<<ref.groupIndex<<" code="<<ref.code<<" value="<<std::hex<<ref.value<<std::dec<<'\n';
    }
    for (const auto& o:p.content) {
        unsigned cells=0u,items=0u,contents=0u,styles=0u,formats=0u;
        for (const auto& col:o.m_dxfMetadata->m_columns) items+=static_cast<unsigned>(col.m_customItems.size());
        for (const auto& row:o.m_dxfMetadata->m_rows) {
            items+=static_cast<unsigned>(row.m_scope.m_customItems.size());
            for (const auto& cell:row.m_cells) {
                ++cells; items+=static_cast<unsigned>(cell.m_scope.m_customItems.size());
                styles+=cell.m_scope.m_style.m_hasData?1u:0u;
                contents+=static_cast<unsigned>(cell.m_contentFormats.size());
                for (const auto& format:cell.m_contentFormats) formats+=format?1u:0u;
            }
        }
        std::cout<<"TABLECONTENT handle="<<std::hex<<o.handle<<" owner="<<o.parentHandle<<std::dec
                 <<" columns="<<o.m_content.m_columns.size()<<" rows="<<o.m_content.m_rows.size()
                 <<" cells="<<cells<<" custom-items="<<items<<" contents="<<contents<<" cell-overrides="<<styles
                 <<" content-formats="<<formats<<" semantic-core="<<o.m_semanticContentComplete<<'\n';
    }
    return ok?0:1;
}
} // namespace
int main(int argc,char** argv) {
    if(argc==2&&std::string(argv[1])=="--legacy-table-merge") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-legacy-table-merge-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=legacyTableMergeTests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';
        return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--legacy-table-height") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-legacy-table-height-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=legacyTableTextHeightTests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';
        return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--legacy-table-presence-allocation") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-legacy-table-presence-allocation-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=legacyTablePresenceAllocationTests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';
        return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--legacy-table-177") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-legacy-table-177-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=legacyTableOverride177Tests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';
        return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--table-row-alignment-overrides") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-table-row-alignment-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=tableRowAlignmentOverrideParseTests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';
        return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--full-style-carriers") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-full-style-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=fullStyleCarrierControls::tests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--render-preset-transactions") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-preset-transactions-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=renderPresetTransactionControls::tests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--render-preset-edits") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-preset-edits-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=renderPresetEditControls::tests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--shade-consumer-output") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-shade-consumer-output-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=shadeConsumerOutputControls::tests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--render-preset-graph-output") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-render-preset-graph-output-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=renderPresetGraphOutputControls::tests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--render-preset-output") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-render-preset-output-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=renderPresetOutputControls::tests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--render-presets") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-render-presets-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=renderPresetControls::tests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--object-physical") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-object-physical-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=objectPhysicalControls::test(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--rendering-sources") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-rendering-source-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=renderingSourceTests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--rendering-model-failures") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-rendering-model-failure-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=renderingModelFailureTests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';
        return ok?0:1;
    }
    if(argc==2&&std::string(argv[1])=="--rendering-input-failures") {
        std::error_code error;
        const auto dir=reserveTestScratch(std::filesystem::temp_directory_path(),
            "libdxfrw-rendering-input-failure-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()),error);
        if(dir.empty())return 1;
        const bool ok=renderingInputFailureTests(dir);
        if(ok)std::filesystem::remove_all(dir,error);else std::cerr<<"Evidence: "<<dir<<'\n';
        return ok?0:1;
    }
    if (argc==3 && std::string(argv[1])=="--inspect") return inspect(argv[2]);
    if(argc==5 && (std::string(argv[1])=="--generate-symbol-source"||std::string(argv[1])=="--generate-auxiliary-source"||std::string(argv[1])=="--generate-spine-source"||std::string(argv[1])=="--generate-block-record-source")) {
        const std::string revision=argv[2],encoding=argv[3];
        if((revision!="AC1021"&&revision!="AC1024"&&revision!="AC1027"&&revision!="AC1032") || (encoding!="ascii"&&encoding!="binary"))return 2;
        const auto tags=std::string(argv[1])=="--generate-symbol-source"?complexSymbolSource(revision):
            std::string(argv[1])=="--generate-spine-source"?spineResourceSource(revision):
            std::string(argv[1])=="--generate-block-record-source"?blockRecordResourceSource(revision):auxiliaryResourceSource(revision);
        return write(argv[4],tags,encoding=="binary")?0:1;
    }
    const bool compound=argc==2 && std::string(argv[1])=="--compound-source";
    const bool proof=argc==2 && std::string(argv[1])=="--compound-content-proof";
    const bool bindings=argc==2 && std::string(argv[1])=="--compound-bindings";
    const bool blockBindings=argc==2 && std::string(argv[1])=="--block-source-bindings";
    const bool blockNames=argc==2 && std::string(argv[1])=="--block-name-bindings";
    const bool entitiesSource=argc==2 && std::string(argv[1])=="--entities-source";
    const bool entitiesDelivery=argc==2 && std::string(argv[1])=="--entities-delivery";
    const bool entitiesOrigins=argc==2 && std::string(argv[1])=="--entities-origins";
    const bool entitiesCompounds=argc==2 && std::string(argv[1])=="--entities-compounds";
    const bool entitiesPrimaries=argc==2 && std::string(argv[1])=="--entities-primaries";
    const bool layoutSource=argc==2 && std::string(argv[1])=="--layout-source";
    const bool identitySource=argc==2 && std::string(argv[1])=="--identity-source";
    const bool structuralSource=argc==2 && std::string(argv[1])=="--structural-source";
    const bool dictionarySource=argc==2 && std::string(argv[1])=="--dictionary-source";
    const bool layoutRoles=argc==2 && std::string(argv[1])=="--layout-roles";
    const bool entitiesRoles=argc==2 && std::string(argv[1])=="--entities-roles";
    const bool blockRoles=argc==2 && std::string(argv[1])=="--block-roles";
    const bool attdefRoles=argc==2 && std::string(argv[1])=="--attdef-roles";
    const bool tableBlockSource=argc==2 && std::string(argv[1])=="--table-block-source";
    const bool tableInputs=argc==2 && std::string(argv[1])=="--table-inputs";
    const bool tableBodies=argc==2 && std::string(argv[1])=="--table-bodies";
    const bool tableProfiles=argc==2 && std::string(argv[1])=="--table-profiles";
    const bool tableValueScopes=argc==2 && std::string(argv[1])=="--table-value-scopes";
    const bool tableGridWrite=argc==2 && std::string(argv[1])=="--table-grid-write";
    const bool tableCellAppearanceWrite=argc==2
        && std::string(argv[1])=="--table-cell-appearance-write";
    const bool tableCellBorderVisibilityEdges=argc==2
        && std::string(argv[1])=="--table-cell-border-visibility-edges";
    const bool tableRowMarginWrite=argc==2 && std::string(argv[1])=="--table-row-margin-write";
    const bool tableColumnTableMarginWrite=argc==2 && std::string(argv[1])=="--table-column-table-margin-write";
    const bool tableSingleCellStyleMarginWrite=argc==2 && std::string(argv[1])=="--table-single-cell-style-margin-write";
    const bool tableStyleFormatWrite=argc==2 && std::string(argv[1])=="--table-style-format-write";
    const bool tableStyleReferenceWrite=argc==2 && std::string(argv[1])=="--table-style-reference-write";
    const bool tableLinkedGridWrite=argc==2 && std::string(argv[1])=="--table-linked-grid-write";
    const bool tableExportReuse=argc==2 && std::string(argv[1])=="--table-export-reuse";
    const bool tableStrictTarget=argc==2 && std::string(argv[1])=="--table-strict-target";
    const bool tableValuePayload=argc==2 && std::string(argv[1])=="--table-value-payload";
    const bool tableValueProfiles=argc==2 && std::string(argv[1])=="--table-value-profiles";
    const bool tableReferences=argc==2 && std::string(argv[1])=="--table-references";
    const bool resourceOrigins=argc==2 && std::string(argv[1])=="--resource-origins";
    const bool symbolOrigins=argc==2 && std::string(argv[1])=="--symbol-origins";
    const bool dependencies=argc==2 && std::string(argv[1])=="--dependencies";
    const bool styleFont=argc==2 && std::string(argv[1])=="--style-font-xdata";
    const bool plotSources=argc==2 && std::string(argv[1])=="--plotstyle-sources";
    const bool plotDefaultOutput=argc==2 && std::string(argv[1])=="--plotstyle-default-output";
    const bool effectiveOwnership=argc==2 && std::string(argv[1])=="--effective-ownership";
    const bool tableGeometryDependencies=argc==2 && std::string(argv[1])=="--table-geometry-dependencies";
    const bool entityDependencies=argc==2 && std::string(argv[1])=="--entity-dependencies";
    const bool layoutDependencies=argc==2 && std::string(argv[1])=="--layout-dependencies";
    const bool viewUcsSources=argc==2 && std::string(argv[1])=="--view-ucs-sources";
    const bool viewportSources=argc==2 && std::string(argv[1])=="--viewport-sources";
    const bool maps=argc==2 && std::string(argv[1])=="--cell-style-map-source";
    const bool mapProof=argc==2 && std::string(argv[1])=="--cell-style-map-proof";
    const bool styleProof=argc==2 && std::string(argv[1])=="--table-style-proof";
    const bool symbolProof=argc==2 && std::string(argv[1])=="--symbol-source-proof";
    const bool complexBindings=argc==2 && std::string(argv[1])=="--complex-symbol-bindings";
    const bool auxiliaryProof=argc==2 && std::string(argv[1])=="--auxiliary-source-proof";
    const bool spineProof=argc==2 && std::string(argv[1])=="--spine-source-proof";
    const bool blockRecordProof=argc==2 && std::string(argv[1])=="--block-record-source-proof";
    if (argc!=1 && !viewportSources && !viewUcsSources && !layoutDependencies && !entityDependencies && !tableGeometryDependencies && !effectiveOwnership && !plotSources && !plotDefaultOutput && !styleFont && !dependencies && !symbolOrigins && !resourceOrigins && !compound && !proof && !bindings && !blockBindings && !blockNames && !entitiesSource && !entitiesDelivery && !entitiesOrigins && !entitiesCompounds && !entitiesPrimaries && !layoutSource && !identitySource && !structuralSource && !dictionarySource && !layoutRoles && !entitiesRoles && !blockRoles && !attdefRoles && !tableBlockSource && !tableInputs && !tableBodies && !tableProfiles && !tableValueScopes && !tableGridWrite && !tableCellAppearanceWrite && !tableCellBorderVisibilityEdges && !tableRowMarginWrite && !tableColumnTableMarginWrite && !tableSingleCellStyleMarginWrite && !tableStyleFormatWrite && !tableStyleReferenceWrite && !tableLinkedGridWrite && !tableExportReuse && !tableStrictTarget && !tableValuePayload && !tableValueProfiles && !tableReferences && !maps && !mapProof && !styleProof && !symbolProof && !complexBindings && !auxiliaryProof && !spineProof && !blockRecordProof) return 2;
    const auto parent=std::filesystem::temp_directory_path();
    const auto stem="libdxfrw-table-content-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::error_code error;const auto dir=reserveTestScratch(parent,stem,error);
    if(dir.empty()){std::cerr<<"Cannot reserve test scratch "<<(parent/stem)<<": "<<error.message()<<'\n';return 1;}
    const bool ok = viewportSources ? viewportSourceTests(dir)
        : viewUcsSources ? viewUcsSourceTests(dir)
        : layoutDependencies ? layoutDependencyTests(dir)
        : entityDependencies ? entityDependencyTests(dir)
        : tableGeometryDependencies ? tableGeometryDependencyTests(dir)
        : effectiveOwnership ? effectiveOwnershipTests(dir)
        : plotSources ? plotSourceTests(dir)
        : plotDefaultOutput ? plotStyleDefaultOnlyAdapterOutputTests(dir)
        : styleFont ? styleFontTests(dir)
        : dependencies ? dependencyTests(dir)
        : symbolOrigins ? symbolOriginTests(dir)
        : resourceOrigins ? resourceOriginTests(dir)
        : compound ? compoundTests(dir)
        : proof ? contentProofTests(dir)
        : bindings ? bindingTests(dir)
        : blockBindings ? tableBlockBindingTests(dir)
        : blockNames ? tableBlockNameTests(dir)
        : entitiesSource ? entitiesSourceTests(dir)
        : entitiesDelivery ? entitiesDeliveryTests(dir)
        : entitiesOrigins ? entitiesOriginTests(dir)
        : entitiesCompounds ? entitiesCompoundTests(dir)
        : entitiesPrimaries ? entitiesPrimaryTests(dir)
        : layoutSource ? layoutSourceTests(dir)
        : identitySource ? identitySourceTests(dir)
        : structuralSource ? structuralSourceTests(dir)
        : dictionarySource ? dictionarySourceTests(dir)
        : layoutRoles ? layoutRoleTests(dir)
        : entitiesRoles ? entitiesRoleTests(dir)
        : blockRoles ? blockRoleTests(dir)
        : attdefRoles ? attdefRoleTests(dir)
        : tableBlockSource ? tableBlockSourceTests(dir)
        : tableInputs ? tableInputTests(dir)
        : tableBodies ? tableBodyTests(dir)
        : tableProfiles ? tableProfileTests(dir)
        : tableValueScopes ? tableValueScopeTests(dir)
        : tableGridWrite ? tableContentGridWriteTests(dir)
        : tableCellAppearanceWrite
            ? tableCellAppearanceOverrideWriteTests(dir)
        : tableCellBorderVisibilityEdges
            ? tableContentCellBorderVisibilityEdgesWriteTests(dir)
        : tableRowMarginWrite ? tableContentRowMarginWriteTests(dir)
        : tableColumnTableMarginWrite
            ? tableContentColumnTableMarginWriteTests(dir)
        : tableSingleCellStyleMarginWrite
            ? tableContentSingleCellStyleMarginWriteTests(dir)
        : tableStyleFormatWrite ? tableContentTableStyleFormatWriteTests(dir)
        : tableStyleReferenceWrite
            ? tableContentTableStyleReferenceWriteTests(dir)
        : tableLinkedGridWrite ? tableContentLinkedGridWriteTests(dir)
        : tableExportReuse ? tableExportReuseTests(dir)
        : tableStrictTarget ? tableStrictBlockTargetTests(dir)
        : tableValuePayload ? tableValuePayloadTests(dir)
        : tableValueProfiles ? tableValueProfileTests(dir)
        : tableReferences ? tableReferenceTests(dir)
        : maps ? mapProfileTests(dir)
        : mapProof ? mapSourceProofTests(dir)
        : styleProof ? tableStyleProofTests(dir)
        : symbolProof ? symbolSourceProofTests(dir)
        : complexBindings ? complexSymbolBindingTests(dir)
        : auxiliaryProof ? auxiliarySourceProofTests(dir)
        : spineProof ? spineSourceProofTests(dir)
        : blockRecordProof ? blockRecordSourceProofTests(dir)
        : tests(dir);
    const char* keepScratch=std::getenv("LIBDXFRW_TEST_KEEP_SCRATCH");
    if (ok&&(keepScratch==nullptr||keepScratch[0]=='\0'))
        std::filesystem::remove_all(dir,error);
    else
        std::cerr<<"Evidence: "<<dir<<'\n';
    return ok?0:1;
}
