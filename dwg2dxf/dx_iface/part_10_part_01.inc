
bool dx_iface::validateVerifiedTableCandidates(const dx_data& data,
        const dx_data::VerifiedXRecordSources& xrecords,
        const dx_data::VerifiedTableCandidateSources& sources,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry,
        DwgTableContentAc1018Candidate::Result& content,
        DwgDataTableAc1018Candidate::Result& table,
        DwgTableGeometryAc1018Candidate::Result* geometry) noexcept {
    content={};table={};if(geometry)*geometry={};
    if (!xrecords.importToken || xrecords.importToken!=sources.importToken
        || xrecords.importToken!=data.m_verifiedXRecordImportToken
        || xrecords.generation!=data.importGeneration || sources.generation!=data.importGeneration
        || !data.dwgReadOutcome.operationSucceeded || data.dwgReadOutcome.opaqueSourceCaptureFailed
        || data.m_standardDwgObjectCaptureFailed || data.m_standardDwgObjectPayloadFailed
        || xrecords.records.empty() || xrecords.records.size()>64u
        || (xrecords.requiresTableRoundtripChildren && !xrecords.requiresTableRoundtripRoot)
        || ((xrecords.selectedExtensionDictionary!=0u)!=(xrecords.selectedTableEntity!=0u))
        || (xrecords.selectedExtensionDictionary && !xrecords.requiresTableRoundtripChildren)
        || (xrecords.requiresReciprocalTableSource && !xrecords.selectedExtensionDictionary)
        || (xrecords.requiresUnchangedTableModel && !xrecords.requiresReciprocalTableSource)
        || (xrecords.requiresUnchangedTableProjection && !xrecords.requiresUnchangedTableModel)
        || (xrecords.selectedTableStyle && !xrecords.requiresReciprocalTableSource)
        || ((xrecords.selectedStyleDictionary!=0u)!=(xrecords.selectedStyleXRecord!=0u))
        || ((xrecords.selectedStyleDictionary!=0u)!=(xrecords.selectedCellStyleMap!=0u))
        || (xrecords.selectedStyleDictionary && !xrecords.selectedTableStyle)
        || (xrecords.requiresVerifiedStyleXRecord && !xrecords.selectedStyleDictionary)
        || (xrecords.requiresVerifiedCellStyleMap && !xrecords.requiresVerifiedStyleXRecord)
        || sources.records.size()!=(xrecords.requiresVerifiedCellStyleMap?8u:xrecords.selectedStyleDictionary?7u:xrecords.selectedTableStyle?6u:xrecords.requiresReciprocalTableSource?5u:xrecords.selectedExtensionDictionary?4u:tableGeometry?3u:2u)
        || (tableGeometry!=0u)!=(geometry!=nullptr)
        || tableContent==0u || dataTable==0u || tableContent==dataTable
        || (tableGeometry && (tableGeometry==tableContent || tableGeometry==dataTable))) return false;
    try {
        const dx_data::VerifiedTableCandidateSource* contentSource=nullptr;
        const dx_data::VerifiedTableCandidateSource* dataSource=nullptr;
        const dx_data::VerifiedTableCandidateSource* geometrySource=nullptr;
        const dx_data::VerifiedTableCandidateSource* dictionarySource=nullptr;
        const dx_data::VerifiedTableCandidateSource* entitySource=nullptr;
        const dx_data::VerifiedTableCandidateSource* styleSource=nullptr;
        const dx_data::VerifiedTableCandidateSource* styleDictionarySource=nullptr;
        const dx_data::VerifiedTableCandidateSource* mapSource=nullptr;
        for (const auto& row:sources.records) {
            const auto key=dx_data::StandardDwgFrameKey{sources.generation,row.raw.m_handle};
            using Kind=dx_data::VerifiedTableCandidateSource::Kind;
            if(row.kind==Kind::TableEntity) {
                if(entitySource || !xrecords.requiresReciprocalTableSource
                    || row.raw.m_handle!=xrecords.selectedTableEntity || row.space!=DRW_DwgFrameOffsetSpace::DecodedBuffer)return false;
                entitySource=&row;continue;
            }
            if(row.kind==Kind::ExtensionDictionary || row.kind==Kind::StyleExtensionDictionary) {
                const bool styleDictionary=row.kind==Kind::StyleExtensionDictionary;
                if(styleDictionary ? (styleDictionarySource || row.raw.m_handle!=xrecords.selectedStyleDictionary)
                    : (dictionarySource || row.raw.m_handle!=xrecords.selectedExtensionDictionary))return false;
                const auto f=data.m_standardDwgObjectFrames.find(key);
                if(f==data.m_standardDwgObjectFrames.end() || !f->second.publicationSeen || !f->second.payloadMatched
                    || !f->second.sourceProfileBound || f->second.generation!=sources.generation
                    || !row.typedBaseline || f->second.typedBaseline!=row.typedBaseline
                    || !sameVerifiedXRecordRaw(f->second.raw,row.raw)
                    || !sameVerifiedXRecordPublication(f->second.publication,row.publication))return false;
                const DRW_Dictionary* live=nullptr;
                for(const auto& candidate:data.dictionaries)if(candidate.handle==row.raw.m_handle) {
                    if(live)return false;
                    live=&candidate;
                }
                if(!live || !standardDwgModelsEqual(*row.typedBaseline,*live,row.raw.m_version,dwgObjType::DICTIONARY))return false;
                if(styleDictionary)styleDictionarySource=&row;else dictionarySource=&row;
                continue;
            }
            const auto found=data.m_opaqueDwgSourceFrames.find(key);
            if (found==data.m_opaqueDwgSourceFrames.end()
                || data.m_opaqueDwgSourceFrameIdentities.count(key)!=1u
                || !sameVerifiedXRecordRaw(found->second,row.raw)) return false;
            if (row.kind==Kind::CellStyleMap && row.raw.m_handle==xrecords.selectedCellStyleMap && !mapSource) mapSource=&row;
            else if (row.kind==Kind::TableStyle && row.raw.m_handle==xrecords.selectedTableStyle && !styleSource) styleSource=&row;
            else if (row.kind==Kind::TableContent && row.raw.m_handle==tableContent && !contentSource) contentSource=&row;
            else if (row.kind==Kind::DataTable && row.raw.m_handle==dataTable && !dataSource) dataSource=&row;
            else if (row.kind==Kind::TableGeometry && row.raw.m_handle==tableGeometry && !geometrySource) geometrySource=&row;
            else return false;
        }
        if (!contentSource || !dataSource || (tableGeometry && !geometrySource)
            || (xrecords.selectedExtensionDictionary && !dictionarySource)
            || (xrecords.requiresReciprocalTableSource && !entitySource)
            || (xrecords.selectedTableStyle && !styleSource)
            || (xrecords.selectedStyleDictionary && !styleDictionarySource)
            || (xrecords.requiresVerifiedCellStyleMap && !mapSource)) return false;
        for(std::size_t i=0;i<sources.records.size();++i)
            for(std::size_t j=0;j<i;++j) {
                const auto& a=sources.records[i];const auto& b=sources.records[j];
                if(a.ordinal==b.ordinal || (a.space==b.space && a.raw.m_objectOffset==b.raw.m_objectOffset))return false;
            }
        for (const auto& row:xrecords.records) {
            if (!verifiedXRecordMemberUnchanged(data,row)) return false;
            for(const auto& candidate:sources.records)
                if(row.publication.m_sourceMapOrdinal==candidate.ordinal
                    || (row.publication.m_sourceOffsetSpace==candidate.space
                        && row.publication.m_sourceOffset==candidate.raw.m_objectOffset))return false;
        }
        DwgTableContentAc1018Candidate::Result parsedContent;
        DwgDataTableAc1018Candidate::Result parsedTable;
        if (!DwgTableContentAc1018Candidate::inspect(contentSource->raw,parsedContent)
            || !DwgDataTableAc1018Candidate::inspect(dataSource->raw,parsedTable)
            || parsedContent.parentHandle!=parsedTable.parentHandle
            || parsedTable.ownedChildren.size()+1u+(xrecords.requiresVerifiedStyleXRecord?1u:0u)!=xrecords.records.size()) return false;
        const auto classMetadataMatches = [&data](
                const DRW_UnsupportedObject& raw,
                std::uint16_t classNumber) noexcept {
            if (!data.hasUnchangedDwgClassEvidence())
                return false;
            const DRW_DwgClassCoverageEntry* selected = nullptr;
            std::size_t matches = 0u;
            for (const DRW_DwgClassCoverageEntry& entry :
                 data.dwgClassCoverage.m_entries) {
                if (entry.m_classNumber != classNumber)
                    continue;
                selected = &entry;
                ++matches;
            }
            return matches == 1u && selected != nullptr
                && selected->m_state == DRW_DwgClassCoverageState::Published
                && selected->m_classNumber == raw.m_objectType
                && selected->m_recordName == raw.m_recordName
                && selected->m_className == raw.m_className
                && selected->m_appName == raw.m_classAppName
                && selected->m_proxyFlag == raw.m_classProxyFlag
                && selected->m_wasAProxyFlag
                    == (raw.m_classWasProxy ? 1 : 0)
                && selected->m_entityFlagRaw == raw.m_classEntityFlagRaw
                && selected->m_entityFlag == (raw.m_isEntity ? 1 : 0)
                && selected->m_dwgVersion == raw.m_classDwgVersion
                && selected->m_maintenanceVersion
                    == raw.m_classMaintenanceVersion
                && selected->m_unknown1 == raw.m_classUnknown1
                && selected->m_unknown2 == raw.m_classUnknown2
                && selected->m_instanceCount > 0;
        };
        if (data.dwgReadOutcome.sourceVersion != DRW::AC1018
            || !classMetadataMatches(contentSource->raw,
                                     parsedContent.classNumber)
            || !classMetadataMatches(dataSource->raw,
                                     parsedTable.classNumber))
            return false;
        DwgTableGeometryAc1018Candidate::Result parsedGeometry;
        if (tableGeometry && (!DwgTableGeometryAc1018Candidate::inspect(geometrySource->raw,parsedGeometry)
            || parsedGeometry.parentHandle!=parsedContent.parentHandle)) return false;
        const auto member=[&](std::uint32_t h) {
            return std::find_if(xrecords.records.cbegin(),xrecords.records.cend(),
                [h](const dx_data::VerifiedXRecordSource& row){return row.raw.m_handle==h;});
        };
        const auto root=member(parsedContent.parentHandle);
        if (root==xrecords.records.cend()) return false;
        if(entitySource) {
            if(xrecords.requiresUnchangedTableModel) {
                const DRW_Table* live=nullptr;
                for(const auto& candidate:data.tables)if(candidate.handle==xrecords.selectedTableEntity) {
                    if(live)return false;
                    live=&candidate;
                }
                if(!live || !entitySource->tableModel || !DwgTableModelAc1018Candidate::bounded(*live)
                    || !sameDwgTableModel(*entitySource->tableModel,*live)
                    || (xrecords.requiresUnchangedTableProjection
                        && !hasUnchangedDwgTableProjection(data,*entitySource->tableModel)))return false;
            } else if(entitySource->tableModel) return false;
            DwgTableEntityXDictionaryAc1018Candidate::Result entity;
            if(!DwgTableEntityXDictionaryAc1018Candidate::inspect(entitySource->raw,entity)
                || entity.handle!=xrecords.selectedTableEntity || entity.dictionary!=xrecords.selectedExtensionDictionary)return false;
            if(styleSource) {
                if(data.tableStylesCaptureFailed)return false;
                const DRW_TableStyle* live=nullptr;
                for(const auto& candidate:data.tableStyles)if(candidate.handle==xrecords.selectedTableStyle) {
                    if(live)return false;
                    live=&candidate;
                }
                DwgTableStyleAc1018Candidate::Result style;
                if(!live || !DwgTableStyleAc1018Candidate::inspect(styleSource->raw,*live,style)
                    || entity.style!=style.handle || style.tableReactor!=entity.handle)return false;
                if(styleDictionarySource) {
                    const auto* dictionary=dynamic_cast<const DRW_Dictionary*>(styleDictionarySource->typedBaseline.get());
                    DwgTableStyleExtensionDictionaryAc1018Candidate::Result observed;
                    if(!dictionary || !DwgTableStyleExtensionDictionaryAc1018Candidate::inspect(styleDictionarySource->raw,*dictionary,observed)
                        || style.xdictionary!=observed.handle
                        || !DwgTableStyleExtensionDictionaryAc1018Candidate::matchesSelected(observed,style.handle,
                            xrecords.selectedStyleXRecord,xrecords.selectedCellStyleMap))return false;
                    if(mapSource) {
                        if(data.cellStyleMapsCaptureFailed)return false;
                        const DRW_CellStyleMap* liveMap=nullptr;
                        for(const auto& candidate:data.cellStyleMaps)if(candidate.handle==xrecords.selectedCellStyleMap) {
                            if(liveMap)return false;
                            liveMap=&candidate;
                        }
                        DwgCellStyleMapAc1018Candidate::Result map;
                        if(!liveMap || !DwgCellStyleMapAc1018Candidate::inspect(mapSource->raw,*liveMap,map)
                            || map.handle!=observed.cellStyleMap || map.owner!=observed.handle)return false;
                    }
                    if(xrecords.requiresVerifiedStyleXRecord) {
                        const auto selected=member(observed.roundtrip);
                        if(selected==xrecords.records.cend() || selected==root)return false;
                        const auto* model=dynamic_cast<const DRW_XRecord*>(selected->typedBaseline.get());
                        DwgTableStyleRoundtripXRecordAc1018Candidate::Result proof;
                        if(!model || !DwgTableStyleRoundtripXRecordAc1018Candidate::inspect(selected->raw,*model,proof)
                            || proof.handle!=observed.roundtrip || proof.owner!=observed.handle || proof.reactor!=observed.handle)return false;
                    }
                }
            }
        }
        if(dictionarySource) {
            const auto* dict=dynamic_cast<const DRW_Dictionary*>(dictionarySource->typedBaseline.get());
            const auto* rootModel=dynamic_cast<const DRW_XRecord*>(root->typedBaseline.get());
            DwgTableExtensionDictionaryAc1018Candidate::Result observed;
            if(!dict || !rootModel || !DwgTableExtensionDictionaryAc1018Candidate::inspect(dictionarySource->raw,*dict,observed)
                || observed.owner!=xrecords.selectedTableEntity || observed.root!=root->raw.m_handle
                || rootModel->parentHandle!=dictionarySource->raw.m_handle
                || rootModel->reactorHandles.size()!=1u || rootModel->reactorHandles[0]!=dictionarySource->raw.m_handle)return false;
        }
        if (xrecords.requiresTableRoundtripRoot) {
            if (!geometrySource) return false;
            const auto* model=dynamic_cast<const DRW_XRecord*>(root->typedBaseline.get());
            DwgTableRoundtripXRecordAc1018Candidate::Result observed;
            if (!model || !DwgTableRoundtripXRecordAc1018Candidate::inspect(root->raw,*model,observed)
                || observed.references[0].groupCode!=360 || observed.references[0].target!=tableContent
                || observed.references[1].groupCode!=361 || observed.references[1].target!=tableGeometry
                || observed.references[2].groupCode!=360 || observed.references[2].target!=dataTable) return false;
        }
        for (const auto child:parsedTable.ownedChildren) {
            const auto found=member(child);
            if (found==xrecords.records.cend() || found==root) return false;
            const auto* model=dynamic_cast<const DRW_XRecord*>(found->typedBaseline.get());
            if (!model || model->parentHandle!=dataTable) return false;
            if (xrecords.requiresTableRoundtripChildren) {
                DwgTableChildXRecordAc1018Candidate::Result observed;
                if (parsedTable.ownedChildren.size()!=9u
                    || !DwgTableChildXRecordAc1018Candidate::inspect(found->raw,*model,observed)
                    || observed.handle!=child || observed.owner!=dataTable) return false;
            }
        }
        content=std::move(parsedContent);table=std::move(parsedTable);
        if(geometry)*geometry=std::move(parsedGeometry);
        return true;
    } catch (...) {content={};table={};if(geometry)*geometry={};return false;}
}

bool dx_iface::readVerifiedTableCandidates(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t tableContent,
        std::uint32_t dataTable,DwgTableContentAc1018Candidate::Result& content,
        DwgDataTableAc1018Candidate::Result& table) noexcept {
    content={};table={};
    if (!data.m_verifiedXRecordSource || !data.m_verifiedTableCandidateSource
        || !data.m_verifiedXRecordSource->requiresTableCandidates
        || !verifiedXRecordSelectionMatches(*data.m_verifiedXRecordSource,xrecords)) return false;
    return validateVerifiedTableCandidates(data,*data.m_verifiedXRecordSource,
        *data.m_verifiedTableCandidateSource,tableContent,dataTable,0u,content,table,nullptr);
}

bool dx_iface::readVerifiedTableCandidates(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t tableContent,
        std::uint32_t dataTable,std::uint32_t tableGeometry,
        DwgTableContentAc1018Candidate::Result& content,
        DwgDataTableAc1018Candidate::Result& table,
        DwgTableGeometryAc1018Candidate::Result& geometry) noexcept {
    content={};table={};geometry={};
    if (!tableGeometry || !data.m_verifiedXRecordSource || !data.m_verifiedTableCandidateSource
        || !data.m_verifiedXRecordSource->requiresTableCandidates
        || !verifiedXRecordSelectionMatches(*data.m_verifiedXRecordSource,xrecords)) return false;
    return validateVerifiedTableCandidates(data,*data.m_verifiedXRecordSource,
        *data.m_verifiedTableCandidateSource,tableContent,dataTable,tableGeometry,content,table,&geometry);
}

bool dx_iface::readVerifiedTableRoundtripCandidates(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t tableContent,
        std::uint32_t dataTable,std::uint32_t tableGeometry,
        DwgTableContentAc1018Candidate::Result& content,
        DwgDataTableAc1018Candidate::Result& table,
        DwgTableGeometryAc1018Candidate::Result& geometry,
        DwgTableRoundtripXRecordAc1018Candidate::Result& root) noexcept {
    content={};table={};geometry={};root={};
    if (!data.m_verifiedXRecordSource || !data.m_verifiedXRecordSource->requiresTableRoundtripRoot
        || !readVerifiedTableCandidates(data,xrecords,tableContent,dataTable,tableGeometry,content,table,geometry)) return false;
    const auto& rows=data.m_verifiedXRecordSource->records;
    const auto found=std::find_if(rows.cbegin(),rows.cend(),[&](const dx_data::VerifiedXRecordSource& row) {
        return row.raw.m_handle==content.parentHandle;
    });
    const auto* model=found==rows.cend()?nullptr:dynamic_cast<const DRW_XRecord*>(found->typedBaseline.get());
    if (!model || !DwgTableRoundtripXRecordAc1018Candidate::inspect(found->raw,*model,root)) {
        content={};table={};geometry={};root={};return false;
    }
    return true;
}

bool dx_iface::projectVerifiedTableRoundtripReferences(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t tableContent,
        std::uint32_t dataTable,std::uint32_t tableGeometry,
        const std::array<std::uint32_t,3>& mappedTargets,
        std::vector<DRW_Variant>& projectedEntries,
        DwgTableRoundtripXRecordAc1018Candidate::Result& root) noexcept {
    root={};
    try {
        DwgTableContentAc1018Candidate::Result content;
        DwgDataTableAc1018Candidate::Result table;
        DwgTableGeometryAc1018Candidate::Result geometry;
        DwgTableRoundtripXRecordAc1018Candidate::Result source;
        if (!readVerifiedTableRoundtripCandidates(data,xrecords,tableContent,dataTable,
                tableGeometry,content,table,geometry,source)) return false;

        const auto& rows=data.m_verifiedXRecordSource->records;
        const auto found=std::find_if(rows.cbegin(),rows.cend(),[&](const dx_data::VerifiedXRecordSource& row) {
            return row.raw.m_handle==source.handle;
        });
        const auto* model=found==rows.cend()?nullptr:dynamic_cast<const DRW_XRecord*>(found->typedBaseline.get());
        if (!model) return false;

        std::vector<DRW_Variant> candidate;
        DwgTableRoundtripXRecordAc1018Candidate::Result inspected;
        if (!DwgTableRoundtripXRecordAc1018Candidate::projectReferences(
                found->raw,*model,mappedTargets,candidate,inspected)
            || inspected.handle!=source.handle || inspected.owner!=source.owner) return false;
        for (std::size_t i=0;i<source.references.size();++i) {
            if (inspected.references[i].groupCode!=source.references[i].groupCode
                || inspected.references[i].target!=source.references[i].target
                || inspected.references[i].startBit!=source.references[i].startBit
                || inspected.references[i].endBit!=source.references[i].endBit) return false;
        }
        projectedEntries.swap(candidate);
        root=inspected;
        return true;
    } catch (...) {root={};return false;}
}

bool dx_iface::readVerifiedTableRoundtripChildren(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t tableContent,
        std::uint32_t dataTable,std::uint32_t tableGeometry,
        DwgTableContentAc1018Candidate::Result& content,
        DwgDataTableAc1018Candidate::Result& table,
        DwgTableGeometryAc1018Candidate::Result& geometry,
        DwgTableRoundtripXRecordAc1018Candidate::Result& root,
        std::array<DwgTableChildXRecordAc1018Candidate::Result,9>& children) noexcept {
    content={};table={};geometry={};root={};children={};
    if (!data.m_verifiedXRecordSource || !data.m_verifiedXRecordSource->requiresTableRoundtripChildren
        || !readVerifiedTableRoundtripCandidates(data,xrecords,tableContent,dataTable,tableGeometry,content,table,geometry,root))return false;
    const auto fail=[&]() noexcept {content={};table={};geometry={};root={};children={};return false;};
    try {
        const auto& rows=data.m_verifiedXRecordSource->records;
        if(table.ownedChildren.size()!=children.size())return fail();
        for(std::size_t i=0;i<children.size();++i) {
            const auto found=std::find_if(rows.cbegin(),rows.cend(),[&](const dx_data::VerifiedXRecordSource& row) {
                return row.raw.m_handle==table.ownedChildren[i];
            });
            const auto* model=found==rows.cend()?nullptr:dynamic_cast<const DRW_XRecord*>(found->typedBaseline.get());
            if (!model || !DwgTableChildXRecordAc1018Candidate::inspect(found->raw,*model,children[i]))return fail();
        }
        return true;
    } catch(...) {return fail();}
}

bool dx_iface::readVerifiedTableExtensionDictionary(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t contentHandle,
        std::uint32_t tableHandle,std::uint32_t geometryHandle,std::uint32_t entity,
        std::uint32_t dictionary,DwgTableExtensionDictionaryAc1018Candidate::Result& result) noexcept {
    result={};
    if(!data.m_verifiedXRecordSource || !data.m_verifiedTableCandidateSource
        || data.m_verifiedXRecordSource->selectedExtensionDictionary!=dictionary
        || data.m_verifiedXRecordSource->selectedTableEntity!=entity || !dictionary || !entity)return false;
    DwgTableContentAc1018Candidate::Result content;DwgDataTableAc1018Candidate::Result table;
    DwgTableGeometryAc1018Candidate::Result geometry;DwgTableRoundtripXRecordAc1018Candidate::Result root;
    std::array<DwgTableChildXRecordAc1018Candidate::Result,9> children;
    if(!readVerifiedTableRoundtripChildren(data,xrecords,contentHandle,tableHandle,geometryHandle,content,table,geometry,root,children))return false;
    for(const auto& row:data.m_verifiedTableCandidateSource->records) {
        if(row.kind!=dx_data::VerifiedTableCandidateSource::Kind::ExtensionDictionary)continue;
        const auto* model=dynamic_cast<const DRW_Dictionary*>(row.typedBaseline.get());
        return model && DwgTableExtensionDictionaryAc1018Candidate::inspect(row.raw,*model,result);
    }
    return false;
}

bool dx_iface::readVerifiedTableReciprocalSource(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t content,
        std::uint32_t table,std::uint32_t geometry,std::uint32_t entity,std::uint32_t dictionary,
        DwgTableEntityXDictionaryAc1018Candidate::Result& result) noexcept {
    result={};
    if(!data.m_verifiedXRecordSource || !data.m_verifiedXRecordSource->requiresReciprocalTableSource
        || !data.m_verifiedTableCandidateSource)return false;
    DwgTableExtensionDictionaryAc1018Candidate::Result dict;
    if(!readVerifiedTableExtensionDictionary(data,xrecords,content,table,geometry,entity,dictionary,dict))return false;
    for(const auto& row:data.m_verifiedTableCandidateSource->records)if(row.kind==dx_data::VerifiedTableCandidateSource::Kind::TableEntity)
        return DwgTableEntityXDictionaryAc1018Candidate::inspect(row.raw,result);
    return false;
}

bool dx_iface::hasUnchangedVerifiedTableModelSource(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t content,
        std::uint32_t table,std::uint32_t geometry,std::uint32_t entity,std::uint32_t dictionary) noexcept {
    if(!data.m_verifiedXRecordSource || !data.m_verifiedXRecordSource->requiresUnchangedTableModel)return false;
    DwgTableEntityXDictionaryAc1018Candidate::Result result;
    return readVerifiedTableReciprocalSource(data,xrecords,content,table,geometry,entity,dictionary,result);
}

bool dx_iface::readVerifiedTableStyleSource(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t content,std::uint32_t table,
        std::uint32_t geometry,std::uint32_t entity,std::uint32_t dictionary,std::uint32_t styleHandle,
        DwgTableStyleAc1018Candidate::Result& result) noexcept {
    result={};
    if(!data.m_verifiedXRecordSource || !data.m_verifiedTableCandidateSource || !styleHandle
        || data.m_verifiedXRecordSource->selectedTableStyle!=styleHandle)return false;
    DwgTableEntityXDictionaryAc1018Candidate::Result entityResult;
    if(!readVerifiedTableReciprocalSource(data,xrecords,content,table,geometry,entity,dictionary,entityResult))return false;
    const DRW_TableStyle* model=nullptr;
    for(const auto& candidate:data.tableStyles)if(candidate.handle==styleHandle){if(model)return false;model=&candidate;}
    if(!model)return false;
    for(const auto& row:data.m_verifiedTableCandidateSource->records)
        if(row.kind==dx_data::VerifiedTableCandidateSource::Kind::TableStyle)
            return DwgTableStyleAc1018Candidate::inspect(row.raw,*model,result);
    return false;
}

bool dx_iface::hasUnchangedVerifiedTableProjectionSource(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t content,
        std::uint32_t table,std::uint32_t geometry,std::uint32_t entity,std::uint32_t dictionary) noexcept {
    return data.m_verifiedXRecordSource && data.m_verifiedXRecordSource->requiresUnchangedTableProjection
        && hasUnchangedVerifiedTableModelSource(data,xrecords,content,table,geometry,entity,dictionary);
}

bool dx_iface::hasUnchangedDwgTableProjection(const dx_data& data,const DRW_Table& source) noexcept {
    if(data.typedEntityCaptureFailed || !data.mBlock || data.blocks.size()>TypedEntityCaptureMaxRecords)return false;
    std::size_t remaining=TypedEntityCaptureMaxRecords;
    const DRW_Entity* selected=nullptr;
    const auto inspect=[&](const dx_ifaceBlock* block) {
        if(!block)return true;
        if(block->ent.size()>remaining)return false;
        remaining-=block->ent.size();
        for(const auto* candidate:block->ent)if(candidate && candidate->handle==source.handle) {
            if(selected)return false;
            selected=candidate;
        }
        return true;
    };
    if(!inspect(data.mBlock))return false;
    for(const auto* block:data.blocks)if(!inspect(block))return false;
    return selected && DwgTableProjectionAc1018Candidate::matches(source,*selected);
}

bool dx_iface::readVerifiedTableStyleDictionarySource(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t content,std::uint32_t table,
        std::uint32_t geometry,std::uint32_t entity,std::uint32_t dictionary,std::uint32_t style,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap,
        DwgTableStyleExtensionDictionaryAc1018Candidate::Result& result) noexcept {
    result={};const auto& source=data.m_verifiedXRecordSource;
    if(!source || !data.m_verifiedTableCandidateSource || !styleDictionary
        || source->selectedStyleDictionary!=styleDictionary || source->selectedStyleXRecord!=styleXRecord
        || source->selectedCellStyleMap!=cellStyleMap)return false;
    DwgTableStyleAc1018Candidate::Result styleResult;
    if(!readVerifiedTableStyleSource(data,xrecords,content,table,geometry,entity,dictionary,style,styleResult))return false;
    for(const auto& row:data.m_verifiedTableCandidateSource->records)
        if(row.kind==dx_data::VerifiedTableCandidateSource::Kind::StyleExtensionDictionary) {
            const auto* model=dynamic_cast<const DRW_Dictionary*>(row.typedBaseline.get());
            return model && DwgTableStyleExtensionDictionaryAc1018Candidate::inspect(row.raw,*model,result);
        }
    return false;
}

bool dx_iface::readVerifiedTableStyleXRecordSource(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t content,std::uint32_t table,
        std::uint32_t geometry,std::uint32_t entity,std::uint32_t dictionary,std::uint32_t style,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap,
        DwgTableStyleRoundtripXRecordAc1018Candidate::Result& result) noexcept {
    result={};const auto& source=data.m_verifiedXRecordSource;
    if(!source || !source->requiresVerifiedStyleXRecord || xrecords.size()!=10u
        || std::find(xrecords.cbegin(),xrecords.cend(),styleXRecord)!=xrecords.cend())return false;
    try {
        auto selected=xrecords;selected.push_back(styleXRecord);
        DwgTableStyleExtensionDictionaryAc1018Candidate::Result dictionaryResult;
        if(!readVerifiedTableStyleDictionarySource(data,selected,content,table,geometry,entity,dictionary,style,
            styleDictionary,styleXRecord,cellStyleMap,dictionaryResult))return false;
        for(const auto& row:source->records)if(row.raw.m_handle==styleXRecord) {
            const auto* model=dynamic_cast<const DRW_XRecord*>(row.typedBaseline.get());
            return model && DwgTableStyleRoundtripXRecordAc1018Candidate::inspect(row.raw,*model,result);
        }
        return false;
    } catch(...) {result={};return false;}
}

bool dx_iface::readVerifiedTableCellStyleMapSource(const dx_data& data,
        const std::vector<std::uint32_t>& xrecords,std::uint32_t content,std::uint32_t table,
        std::uint32_t geometry,std::uint32_t entity,std::uint32_t dictionary,std::uint32_t style,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap,
        DwgCellStyleMapAc1018Candidate::Result& result) noexcept {
    result={};const auto& source=data.m_verifiedXRecordSource;
    if(!source || !source->requiresVerifiedCellStyleMap || !data.m_verifiedTableCandidateSource
        || source->selectedCellStyleMap!=cellStyleMap || !cellStyleMap)return false;
    DwgTableStyleRoundtripXRecordAc1018Candidate::Result xrecord;
    if(!readVerifiedTableStyleXRecordSource(data,xrecords,content,table,geometry,entity,dictionary,style,
        styleDictionary,styleXRecord,cellStyleMap,xrecord))return false;
    const DRW_CellStyleMap* model=nullptr;
    for(const auto& candidate:data.cellStyleMaps)if(candidate.handle==cellStyleMap){if(model)return false;model=&candidate;}
    if(!model)return false;
    for(const auto& row:data.m_verifiedTableCandidateSource->records)
        if(row.kind==dx_data::VerifiedTableCandidateSource::Kind::CellStyleMap)
            return DwgCellStyleMapAc1018Candidate::inspect(row.raw,*model,result);
    return false;
}

void dx_iface::finishVerifiedXRecordSource(bool successfulRead) noexcept {
    auto* data = m_verifiedXRecordReadData;
    if (!data) return;
    data->m_verifiedXRecordSource.reset();
    data->m_verifiedTableCandidateSource.reset();
    data->m_verifiedStyleResourceSource.reset();
    data->m_verifiedLTypeResourceSource.reset();
    if (successfulRead && !m_verifiedXRecordFailed
        && m_verifiedStyleControlSelected != 0u
        && m_verifiedStyleRecordSelected != 0u
        && m_verifiedStyleResourcePending.size() == 2u
        && m_verifiedXRecordReadToken
        && data->m_verifiedXRecordImportToken == m_verifiedXRecordReadToken
        && data->importGeneration == m_verifiedXRecordReadGeneration
        && data->dwgReadOutcome.operationSucceeded) {
        const dx_data::VerifiedTableCandidateSource* controlSource = nullptr;
        const dx_data::VerifiedTableCandidateSource* styleSource = nullptr;
        for (const auto& candidate : m_verifiedStyleResourcePending) {
            if (candidate.kind
                    == dx_data::VerifiedTableCandidateSource::Kind::StyleControl
                && candidate.raw.m_handle == m_verifiedStyleControlSelected
                && controlSource == nullptr)
                controlSource = &candidate;
            else if (candidate.kind
                    == dx_data::VerifiedTableCandidateSource::Kind::StyleRecord
                && candidate.raw.m_handle == m_verifiedStyleRecordSelected
                && styleSource == nullptr)
                styleSource = &candidate;
            else {
                controlSource = nullptr;
                styleSource = nullptr;
                break;
            }
        }
        bool complete = controlSource != nullptr && styleSource != nullptr
            && controlSource->raw.m_version == DRW::AC1018
            && controlSource->raw.m_objectType == DRW::DwgStyleControlObjectType
            && controlSource->raw.m_objectOffset != styleSource->raw.m_objectOffset
            && controlSource->ordinal != styleSource->ordinal
            && styleSource->raw.m_version == DRW::AC1018
            && styleSource->raw.m_objectType == DRW::DwgStyleObjectType
            && styleSource->styleModel != nullptr;
        if (complete) {
            dwgBuffer body(controlSource->raw.m_rawBytes.data(),
                           controlSource->raw.m_rawBytes.size(), nullptr);
            DRW_ObjControl control;
            complete = control.parseDwg(
                    DRW::AC1018, &body, controlSource->raw.m_bodyBitSize)
                && body.isGood() && control.handle == m_verifiedStyleControlSelected
                && control.orderedHandleSlots.size() == 1u
                && control.orderedHandleSlots.front()
                    == m_verifiedStyleRecordSelected
                && control.orderedHandleRoles.size() == 1u
                && control.orderedHandleRoles.front() == 2u;
        }
        const DRW_Textstyle* liveStyle = nullptr;
        if (complete) {
            for (const auto& candidate : data->textStyles) {
                if (candidate.handle != m_verifiedStyleRecordSelected)
                    continue;
                if (liveStyle != nullptr) {
                    complete = false;
                    break;
                }
                liveStyle = &candidate;
            }
            complete = complete && liveStyle != nullptr
                && verifiedStyleSourceModelMatches(
                    *styleSource->styleModel, *liveStyle, *data);
        }
        if (complete) {
            try {
                auto bundle = std::make_shared<
                    dx_data::VerifiedStyleResourceSources>();
                bundle->importToken = m_verifiedXRecordReadToken;
                bundle->generation = m_verifiedXRecordReadGeneration;
                bundle->records = std::move(m_verifiedStyleResourcePending);
                data->m_verifiedStyleResourceSource = std::move(bundle);
            } catch (...) {
                data->m_verifiedStyleResourceSource.reset();
            }
        }
    }
    if (successfulRead && !m_verifiedXRecordFailed
        && m_verifiedLTypeControlSelected != 0u
        && m_verifiedLTypeResourcePending.size() == 4u
        && m_verifiedXRecordReadToken
        && data->m_verifiedXRecordImportToken == m_verifiedXRecordReadToken
        && data->importGeneration == m_verifiedXRecordReadGeneration
        && data->dwgReadOutcome.operationSucceeded) {
        try {
            auto bundle = std::make_shared<
                dx_data::VerifiedLTypeResourceSources>();
            bundle->importToken = m_verifiedXRecordReadToken;
            bundle->generation = m_verifiedXRecordReadGeneration;
            bundle->controlHandle = m_verifiedLTypeControlSelected;
            bundle->ordinaryHandle = m_verifiedLTypeOrdinarySelected;
            bundle->byBlockHandle = m_verifiedLTypeByBlockSelected;
            bundle->byLayerHandle = m_verifiedLTypeByLayerSelected;
            bundle->records = std::move(m_verifiedLTypeResourcePending);
            const dx_data::VerifiedTableCandidateSource* control = nullptr;
            const dx_data::VerifiedTableCandidateSource* byBlock = nullptr;
            for (const auto& row : bundle->records) {
                if (row.kind
                        == dx_data::VerifiedTableCandidateSource::Kind::LTypeControl)
                    control = &row;
                else if (row.raw.m_handle == bundle->byBlockHandle)
                    byBlock = &row;
            }
            bool orderValid = false;
            if (control != nullptr && byBlock != nullptr) {
                dwgBuffer body(control->raw.m_rawBytes.data(),
                               control->raw.m_rawBytes.size(), nullptr);
                DRW_ObjControl parsed;
                if (parsed.parseDwg(DRW::AC1018, &body,
                                    control->raw.m_bodyBitSize)
                    && body.isGood() && parsed.handle == bundle->controlHandle
                    && parsed.orderedHandleSlots.size() == 3u
                    && parsed.orderedHandleRoles.size() == 3u
                    && parsed.orderedHandleSlots[0] == bundle->ordinaryHandle
                    && parsed.orderedHandleRoles[0] == 2u
                    && parsed.orderedHandleRoles[1] == 3u
                    && parsed.orderedHandleRoles[2] == 3u) {
                    bundle->normativePhantomOrder =
                        parsed.orderedHandleSlots[1] == bundle->byLayerHandle
                        && parsed.orderedHandleSlots[2] == bundle->byBlockHandle;
                    orderValid = bundle->normativePhantomOrder
                        || (parsed.orderedHandleSlots[1]
                                == bundle->byBlockHandle
                            && parsed.orderedHandleSlots[2]
                                == bundle->byLayerHandle);
                }
            }
            if (orderValid)
                data->m_verifiedLTypeResourceSource = std::move(bundle);
            const auto& source = data->m_verifiedLTypeResourceSource;
            const bool sourceBound = orderValid && source
                && hasUnchangedVerifiedLTypeResourceSource(
                    *data, source->controlHandle, source->ordinaryHandle,
                    source->byBlockHandle, source->byLayerHandle);
            if (!sourceBound)
                data->m_verifiedLTypeResourceSource.reset();
        } catch (...) {
            data->m_verifiedLTypeResourceSource.reset();
        }
    }
    if (successfulRead && !m_verifiedXRecordFailed && !m_verifiedXRecordSelected.empty()
        && m_verifiedXRecordPending.size()==m_verifiedXRecordSelected.size()
        && m_verifiedXRecordReadToken
        && data->m_verifiedXRecordImportToken == m_verifiedXRecordReadToken
        && data->importGeneration == m_verifiedXRecordReadGeneration) {
        bool complete=true;
        for (auto& member:m_verifiedXRecordPending) {
            const auto found = data->m_standardDwgObjectFrames.find(
                {data->importGeneration, member.raw.m_handle});
            if (found==data->m_standardDwgObjectFrames.end()) {complete=false;break;}
            const auto& frame = found->second;
            member.typedBaseline=frame.typedBaseline;
            member.codePage=frame.sourceCodePageId;
            member.codePagePresent=frame.sourceCodePageFieldPresent;
            member.codePageRecognized=frame.sourceCodePageRecognized;
            member.textObserved=frame.textDecodeObserved;
            member.textIssues=frame.textDecodeIssues;
            if (!verifiedXRecordMemberUnchanged(*data,member)) {complete=false;break;}
        }
        if (complete && data->dwgReadOutcome.operationSucceeded
            && !data->m_standardDwgObjectCaptureFailed && !data->m_standardDwgObjectPayloadFailed) {
            try {
                auto bundle=std::make_shared<dx_data::VerifiedXRecordSources>();
                bundle->importToken=m_verifiedXRecordReadToken;
                bundle->generation=m_verifiedXRecordReadGeneration;
                bundle->requiresTableRoundtripRoot=m_verifiedTableRoundtripSelected;
                bundle->requiresTableRoundtripChildren=m_verifiedTableRoundtripChildrenSelected;
                bundle->selectedExtensionDictionary=m_verifiedTableDictionarySelected;
                bundle->selectedTableEntity=m_verifiedTableEntitySelected;
                bundle->requiresReciprocalTableSource=m_verifiedReciprocalTableSelected;
                bundle->requiresUnchangedTableModel=m_verifiedTableModelSelected;
                bundle->requiresUnchangedTableProjection=m_verifiedTableProjectionSelected;
                bundle->selectedTableStyle=m_verifiedTableStyleSelected;
                bundle->selectedStyleDictionary=m_verifiedStyleDictionarySelected;
                bundle->selectedStyleXRecord=m_verifiedStyleXRecordSelected;
                bundle->selectedCellStyleMap=m_verifiedCellStyleMapSelected;
                bundle->requiresVerifiedStyleXRecord=m_verifiedStyleXRecordRequired;
                bundle->requiresVerifiedCellStyleMap=m_verifiedCellStyleMapRequired;
                bundle->requiresTableCandidates=m_verifiedTableContentSelected!=0u || m_verifiedDataTableSelected!=0u
                    || m_verifiedTableGeometrySelected!=0u;
                bundle->records=std::move(m_verifiedXRecordPending);
                std::shared_ptr<const dx_data::VerifiedTableCandidateSources> candidateOwner;
                if (m_verifiedTableContentSelected || m_verifiedDataTableSelected || m_verifiedTableGeometrySelected) {
                    if (!m_verifiedTableContentSelected || !m_verifiedDataTableSelected
                        || m_verifiedTableCandidatePending.size()!=(m_verifiedCellStyleMapRequired?8u:m_verifiedStyleDictionarySelected?7u:m_verifiedTableStyleSelected?6u:m_verifiedReciprocalTableSelected?5u:m_verifiedTableDictionarySelected?4u:m_verifiedTableGeometrySelected?3u:2u)) complete=false;
                    else {
                        auto candidates=std::make_shared<dx_data::VerifiedTableCandidateSources>();
                        candidates->importToken=m_verifiedXRecordReadToken;
                        candidates->generation=m_verifiedXRecordReadGeneration;
                        candidates->records=std::move(m_verifiedTableCandidatePending);
                        for(auto& row:candidates->records)if(row.kind==dx_data::VerifiedTableCandidateSource::Kind::ExtensionDictionary
                            || row.kind==dx_data::VerifiedTableCandidateSource::Kind::StyleExtensionDictionary) {
                            const auto found=data->m_standardDwgObjectFrames.find({data->importGeneration,row.raw.m_handle});
                            if(found==data->m_standardDwgObjectFrames.end()){complete=false;break;}
                            row.typedBaseline=found->second.typedBaseline;
                        }
                        DwgTableContentAc1018Candidate::Result content;
                        DwgDataTableAc1018Candidate::Result table;
                        DwgTableGeometryAc1018Candidate::Result geometry;
                        complete=complete && validateVerifiedTableCandidates(*data,*bundle,*candidates,
                            m_verifiedTableContentSelected,m_verifiedDataTableSelected,m_verifiedTableGeometrySelected,
                            content,table,m_verifiedTableGeometrySelected?&geometry:nullptr);
                        if (complete) candidateOwner=std::move(candidates);
                    }
                }
                if (complete) {
                    // Both nonthrowing shared-owner moves occur after every
                    // member has validated; no callback can observe a prefix.
                    data->m_verifiedTableCandidateSource=std::move(candidateOwner);
                    data->m_verifiedXRecordSource=std::move(bundle);
                }
            } catch (...) {data->m_verifiedXRecordSource.reset();data->m_verifiedTableCandidateSource.reset();}
        }
    }
    m_verifiedXRecordPending.clear();
    m_verifiedXRecordPendingBytes=0u;
    m_verifiedTableCandidatePending.clear();
    m_verifiedTableCandidatePendingBytes=0u;
}

// R13/R14 root and group dictionary EED profile: bind physical values to the
// captured ACAD APPID. Staged table identity and exact output are checked by
// the normal standard-object and generated-root proofs before publication.
bool dx_iface::hasLegacyDictionaryWireSource(
        const dx_data::StandardDwgObjectFrame& frame,
        const DRW_Dictionary& dictionary) const noexcept {
    if (dictionary.extData.empty())
        return dx_legacy_dwg_wire::dictionary(frame.raw, dictionary,
                                               dictionary.parentHandle == 0u);
    if (!cData || !dx_legacy_dwg_wire::supported(cData->sourceVersion)
        || frame.raw.m_version != cData->sourceVersion || frame.generation != cData->importGeneration
        || !cData->hasNamedObjectDictionary || dictionary.handle == 0u
        || frame.appIdDependencies.size() != 1u
        || frame.appIdDependencies.front() == 0u || frame.appIdDependencies.front() == DRW::NoHandle
        || !frame.hasNoObservedTextDecodeIssues() || !frame.sourceCodePageFieldPresent
        || !frame.sourceCodePageRecognized || frame.sourceCodePageId != 30u) return false;
    const bool nod = dictionary.handle == cData->namedObjectDictionary.handle
        && dictionary.parentHandle == 0u;
    if (nod) {
        std::uint32_t group = 0u;
        for (const auto& entry : dictionary.m_entries) {
            if (entry.m_name != "ACAD_GROUP") continue;
            if (group != 0u || entry.m_handle == 0u) return false;
            group = entry.m_handle;
        }
        std::uint32_t groupOwner = DRW::NoHandle;
        if (!group || std::count_if(dictionary.m_entries.begin(), dictionary.m_entries.end(),
                [group](const DRW_Dictionary::Entry& entry) { return entry.m_handle == group; }) != 1
            || !cData->hasCompleteDwgDictionaryEntry(dictionary.handle, "ACAD_GROUP", group)
            || !cData->getCompleteDwgDictionaryOwner(group, groupOwner)
            || groupOwner != dictionary.handle) return false;
    }
    bool mlineOwner = false;
    if (!nod) {
        if (dictionary.handle == cData->namedObjectDictionary.handle
            || dictionary.parentHandle != cData->namedObjectDictionary.handle) return false;
        const bool groupOwner = cData->hasCompleteDwgDictionaryEntry(
            dictionary.parentHandle, "ACAD_GROUP", dictionary.handle);
        mlineOwner = cData->hasCompleteDwgDictionaryEntry(
            dictionary.parentHandle, "ACAD_MLINESTYLE", dictionary.handle);
        if (groupOwner == mlineOwner) return false;
    }
    const auto app = [this, &frame](std::uint32_t handle, const std::string& name) noexcept {
        if (handle != frame.appIdDependencies.front() || name != "ACAD") return false;
        const auto source = cData->m_standardDwgAppIdSources.find({frame.generation, handle});
        if (source == cData->m_standardDwgAppIdSources.end() || !source->second
            || source->second->handle != handle || source->second->name != name || !source->second->hasUnchangedDwgSourceName()
            || source->second->dwgNameDecodeIssues() != 0u
            || !source->second->hasBoundDwgNameProfile(frame.raw.m_version, dwgCodePageName(30u))) return false;
        const DRW_AppId* current = nullptr;
        for (const auto& candidate : cData->appIds) {
            if (candidate.handle != handle) continue;
            if (current) return false;
            current = &candidate;
        }
        return current && current->name == name && current->sameDwgNameSource(*source->second);
    };
    const auto page = [](std::uint16_t be, std::uint16_t le) noexcept {
        return (be == 30u && le == 0x1e00u) || (be == 45u && le == 0x2d00u);
    };
    const auto layer = [this, &frame](std::uint64_t handle, const std::string& name) noexcept {
        if (handle == 0u || handle > (std::numeric_limits<std::uint32_t>::max)()
            || !std::binary_search(frame.layerDependencies.begin(), frame.layerDependencies.end(), handle)) return false;
        const auto id = static_cast<std::uint32_t>(handle);
        const auto source = cData->m_standardDwgLayerSources.find({frame.generation, id});
        if (source == cData->m_standardDwgLayerSources.end() || !source->second
            || source->second->handle != id || source->second->name != name
            || !source->second->hasUnchangedDwgSourceName()
            || source->second->dwgNameDecodeIssues() != 0u
            || !source->second->hasBoundDwgNameProfile(frame.raw.m_version, dwgCodePageName(30u))) return false;
        const DRW_Layer* current = nullptr;
        for (const auto& candidate : cData->layers) {
            if (candidate.handle != id) continue;
            if (current) return false;
            current = &candidate;
        }
        return current && current->name == name && current->sameDwgNameSource(*source->second);
    };
    return dx_legacy_dwg_wire::observeDictionaryEed(frame.raw, dictionary, nod, app, page,
        mlineOwner, m_activeDwgEedLayerByteOrder, layer);
}

static bool r13DictionaryOwnershipMarkersSafe(const dx_data& data) noexcept {
    return data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1012
        || ((!data.hasNamedObjectDictionary
             || dx_legacy_dwg_wire::r13OwnershipMarkerSafe(data.namedObjectDictionary))
            && std::none_of(data.dictionaries.begin(), data.dictionaries.end(),
                [](const DRW_Dictionary& dictionary) {
                    return !dx_legacy_dwg_wire::r13OwnershipMarkerSafe(dictionary);
                }));
}

bool dx_iface::hasUnchangedStandardDwgObjectSources() const noexcept {
    if (cData == nullptr || !r13DictionaryOwnershipMarkersSafe(*cData))
        return false;
    if (cData->m_standardDwgObjectFrames.empty())
        return true; // Fresh authored state has no invented source receipt.
    if (cData->m_standardDwgObjectCaptureFailed || cData->m_standardDwgObjectPayloadFailed)
        return false;
    try {
        std::map<std::uint32_t, const DRW_AppId*> appIds;
        std::map<std::uint32_t, const DRW_Layer*> layers;
        for (const auto& layer : cData->layers) {
            const auto inserted = layers.emplace(layer.handle, &layer);
            if (!inserted.second) inserted.first->second = nullptr;
        }
        for (const auto& app : cData->appIds) {
            const auto inserted = appIds.emplace(app.handle, &app);
            if (!inserted.second) inserted.first->second = nullptr;
        }
        std::map<std::uint32_t, const DRW_TableEntry*> typed;
        for (const auto& source : cData->m_standardDwgObjectFrames) {
            if (!typed.emplace(source.first.second, nullptr).second)
                return false; // Import-generation aliases cannot be disambiguated at output.
        }
        const auto retain = [&typed](const DRW_TableEntry& record) {
            const auto found = typed.find(record.handle);
            if (found == typed.end())
                return true; // Unrelated authored/custom records are outside this proof.
            if (found->second != nullptr)
                return false;
            found->second = &record;
            return true;
        };
        const auto retainGroups = [&]() {
            if (m_standardDwgBorrowedGroups == nullptr)
                return standardDwgSuffix<DRW_Group>(cData->groups, 0u, retain);
            if (m_standardDwgBorrowedGroups->size() != cData->groups.size())
                return false;
            for (const DRW_Group& group : *m_standardDwgBorrowedGroups)
                if (!retain(group))
                    return false;
            return true;
        };
        if (!standardDwgSuffix<DRW_Dictionary>(cData->dictionaries, 0u, retain)
            || !retainGroups()
            || !standardDwgSuffix<DRW_XRecord>(cData->xRecords, 0u, retain)
            || (cData->hasNamedObjectDictionary && !retain(cData->namedObjectDictionary)))
            return false;
        for (const auto& source : cData->m_standardDwgObjectFrames) {
            const auto& frame = source.second;
            const auto found = typed.find(source.first.second);
            if (!frame.payloadMatched || !frame.typedBaseline
                || source.first.first != frame.generation
                || source.first.second != frame.raw.m_handle
                || found == typed.end() || found->second == nullptr
                || !standardDwgModelsEqual(*frame.typedBaseline, *found->second,
                                            frame.raw.m_version, frame.raw.m_objectType))
                return false;
            if (dx_legacy_dwg_wire::supported(frame.raw.m_version)
                && frame.raw.m_objectType == dwgObjType::DICTIONARY
                && (m_standardDwgOutputProofs.count(frame.raw.m_handle) != 0u
                    || (frame.legacyEedWireAtImport && dxfW != nullptr
                        && dxfW->getVersion() == DRW::AC1014))) {
                const auto* dictionary = dynamic_cast<const DRW_Dictionary*>(found->second);
                if (!dictionary || !hasLegacyDictionaryWireSource(frame, *dictionary))
                    return false;
            }
            for (const auto handle : frame.appIdDependencies) {
                const auto original = cData->m_standardDwgAppIdSources.find(
                    {frame.generation, handle});
                if (original == cData->m_standardDwgAppIdSources.end())
                    continue; // permanently unqualified; never refreshed here
                const auto current = appIds.find(handle);
                if (!original->second || current == appIds.end() || !current->second
                    || current->second->name != original->second->name
                    || !current->second->sameDwgNameSource(*original->second))
                    return false;
            }
            for (const auto handle : frame.layerDependencies) {
                if (handle > (std::numeric_limits<std::uint32_t>::max)()) continue;
                const auto original = cData->m_standardDwgLayerSources.find(
                    {frame.generation, static_cast<std::uint32_t>(handle)});
                if (original == cData->m_standardDwgLayerSources.end()) continue;
                const auto current = layers.find(static_cast<std::uint32_t>(handle));
                if (!original->second || current == layers.end() || !current->second
                    || current->second->name != original->second->name
                    || !current->second->sameDwgNameSource(*original->second))
                    return false;
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

// Bind the legacy LAYOUT bodies to the captured class and dictionary graph.
// This is source evidence only; target projection and output are separate.
bool dx_iface::hasBoundLegacyLayoutSources() const noexcept {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || !dx_legacy_dwg_wire::supported(cData->sourceVersion)
        || !cData->hasNamedObjectDictionary || cData->layouts.empty()
        || cData->basicTableCaptureFailed
        || cData->layouts.size() > kMaxAdapterBasicTableRecords
        || cData->m_legacyBlockRecordSourceFailed
        || cData->m_legacyBlockRecordSources.size() != cData->blockRecords.size()
        || !cData->hasCompleteDwgBlockRecordControlMembership()
        || !cData->hasUnchangedDwgClassEvidence()
        || !cData->dwgClassCoverage.m_complete
        || cData->dwgClassCoverage.m_status != DRW_DwgClassCoverageStatus::FinalizedComplete
        || !hasUnchangedStandardDwgObjectSources()) return false;
    try {
        const auto& root = cData->namedObjectDictionary;
        if (!validateNamedObjectRootForExport(*cData, "ACAD_LAYOUT", true)) return false;
        const auto entry = std::find_if(root.m_entries.begin(), root.m_entries.end(),
            [](const DRW_Dictionary::Entry& value) {
                return layoutSymbolKey(value.m_name) == "ACAD_LAYOUT";
            });
        if (entry == root.m_entries.end() || entry->m_handle == 0u) return false;
        const DRW_Dictionary* dictionary = nullptr;
        for (const auto& value : cData->dictionaries) {
            if (value.handle != entry->m_handle) continue;
            if (dictionary != nullptr) return false;
            dictionary = &value;
        }
        if (dictionary == nullptr || dictionary->parentHandle != root.handle
            || dictionary->m_entries.size() != cData->layouts.size()
            || !cData->hasCompleteDwgDictionaryEntry(root.handle,
                                                      entry->m_name.c_str(), dictionary->handle))
            return false;
        const auto wire = [this](const DRW_Dictionary& value) {
            const auto it = cData->m_standardDwgObjectFrames.find(
                {cData->importGeneration, value.handle});
            return it != cData->m_standardDwgObjectFrames.end()
                && it->second.generation == cData->importGeneration
                && it->second.raw.m_version == cData->sourceVersion
                && it->second.publicationSeen && it->second.membershipSeen
                && it->second.sourceProfileBound && it->second.payloadMatched
                && hasLegacyDictionaryWireSource(it->second, value);
        };
        if (!wire(root) || !wire(*dictionary)) return false;
        std::uint32_t layoutClass = 0u;
        for (const auto& row : cData->dwgClassCoverage.m_entries) {
            if (row.m_recordName != "LAYOUT" && row.m_className != "AcDbLayout") continue;
            if (layoutClass != 0u) return false;
            layoutClass = row.m_classNumber;
        }
        if (layoutClass == 0u
            || !dx_legacy_layout_wire::matchesClass(cData->dwgClassCoverage, layoutClass))
            return false;
        std::size_t publishedLayoutFrames = 0u;
        if (layoutClass > std::numeric_limits<std::uint16_t>::max()
            || !cData->legacyClassFrameCount(
                static_cast<std::uint16_t>(layoutClass), publishedLayoutFrames)
            || publishedLayoutFrames != cData->layouts.size())
            return false;
        std::map<std::uint32_t, const DRW_Layout*> layouts;
        std::map<std::uint32_t, const DRW_Block_Record*> records;
        std::set<std::uint32_t> offsets;
        std::set<std::uint64_t> ordinals;
        std::set<std::string> names;
        std::set<std::uint32_t> extensions, extensionXrecords;
        // Bound the total work across all layouts, not just one dictionary.
        constexpr std::size_t maxExtensionXrecords = 32u;
        std::uint32_t xrecordClass = 0u;
        for (const auto& record : cData->blockRecords) {
            const auto source = cData->m_legacyBlockRecordSources.find(record.handle);
            if (!records.emplace(record.handle, &record).second
                || source == cData->m_legacyBlockRecordSources.end()
                || source->second.generation != cData->importGeneration
                || source->second.version != cData->sourceVersion
                || source->second.handle != record.handle
                || source->second.space != DRW_DwgFrameOffsetSpace::PhysicalFile
                || !offsets.insert(source->second.offset).second
                || !ordinals.insert(source->second.ordinal).second) return false;
        }
        for (const auto& layout : cData->layouts) {
            if (layout.parentHandle != dictionary->handle || layout.name.empty()
                || layout.name.size() > 65535u
                || !names.insert(layoutSymbolKey(layout.name)).second
                || !layouts.emplace(layout.handle, &layout).second) return false;
            const auto key = dx_data::StandardDwgFrameKey{cData->importGeneration, layout.handle};
            const auto frame = cData->m_opaqueDwgSourceFrames.find(key);
            dx_legacy_layout_wire::Proof proof;
            if (frame == cData->m_opaqueDwgSourceFrames.end()
                || cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u
                || frame->second.m_version != cData->sourceVersion
                || !dx_legacy_layout_wire::layout(frame->second, layout, &proof)) return false;
            if (proof.sourceClass != layoutClass) return false;
            if (layout.xDictHandle != 0u) {
                const DRW_Dictionary* extension = nullptr;
                for (const auto& candidate : cData->dictionaries) {
                    if (candidate.handle != layout.xDictHandle) continue;
                    if (extension != nullptr) return false;
                    extension = &candidate;
                }
                if (extension == nullptr || !extensions.insert(extension->handle).second
                    || extension->parentHandle != layout.handle
                    || extension->m_entries.size() > maxExtensionXrecords || !extension->extData.empty()
                    || !wire(*extension)) return false;
                for (const auto& entry : extension->m_entries) {
                    const DRW_XRecord* record = nullptr;
                    for (const auto& candidate : cData->xRecords) {
                        if (candidate.handle != entry.m_handle) continue;
                        if (record != nullptr) return false;
                        record = &candidate;
                    }
                    const auto recordKey = dx_data::StandardDwgFrameKey{cData->importGeneration, entry.m_handle};
                    const auto raw = cData->m_opaqueDwgSourceFrames.find(recordKey);
                    if (record == nullptr || extensionXrecords.size() >= maxExtensionXrecords
                        || !extensionXrecords.insert(record->handle).second
                        || record->parentHandle != extension->handle
                        || !cData->hasCompleteDwgDictionaryEntry(extension->handle,
                                                                 entry.m_name.c_str(), record->handle)
                        || raw == cData->m_opaqueDwgSourceFrames.end()
                        || cData->m_opaqueDwgSourceFrameIdentities.count(recordKey) != 1u
                        || raw->second.m_version != cData->sourceVersion
                        || !dx_legacy_dwg_wire::xrecordTextShort(raw->second, *record)) return false;
                    const auto number = static_cast<std::uint32_t>(raw->second.m_objectType);
                    if (xrecordClass != 0u && xrecordClass != number) return false;
                    xrecordClass = number;
                }
            }
        }
        if (!extensionXrecords.empty()) {
            const DRW_DwgClassCoverageEntry* selectedClass = nullptr;
            for (const auto& row : cData->dwgClassCoverage.m_entries) {
                if (row.m_recordName != "XRECORD" && row.m_className != "AcDbXrecord"
                    && row.m_classNumber != xrecordClass) continue;
                if (selectedClass != nullptr) return false;
                selectedClass = &row;
            }
            std::size_t frames = 0u;
            if (selectedClass == nullptr || selectedClass->m_classNumber != xrecordClass
                || selectedClass->m_recordName != "XRECORD" || selectedClass->m_className != "AcDbXrecord"
                || selectedClass->m_state != DRW_DwgClassCoverageState::Published
                || selectedClass->m_reason != DRW_DwgClassCoverageReason::None
                || selectedClass->m_entityFlag != 0 || selectedClass->m_wasAProxyFlag != 0
                || !cData->legacyClassFrameCount(static_cast<std::uint16_t>(xrecordClass), frames)
                || frames != extensionXrecords.size() || cData->xRecords.size() != frames)
                return false;
        }
        std::set<std::uint32_t> members;
        std::set<std::string> memberNames;
        for (const auto& member : dictionary->m_entries) {
            const auto found = layouts.find(member.m_handle);
            if (found == layouts.end() || !members.insert(member.m_handle).second
                || !memberNames.insert(layoutSymbolKey(member.m_name)).second
                || layoutSymbolKey(member.m_name) != layoutSymbolKey(found->second->name)
                || !cData->hasCompleteDwgDictionaryEntry(dictionary->handle,
                                                          member.m_name.c_str(), member.m_handle))
                return false;
        }
        std::map<std::uint32_t, std::uint32_t> associations;
        std::string reason;
        if (!dx_layout_associations::resolve(layouts, records,
                dx_layout_associations::Mode::LegacyDwgForwardOnly, associations, reason))
            return false;
        for (const auto& association : associations) {
            const auto source = cData->m_legacyBlockRecordSources.find(association.first);
            const auto record = records.find(association.first);
            if (source == cData->m_legacyBlockRecordSources.end() || record == records.end()
                || !dx_legacy_block_record_wire::record(source->second.version,
                                                       source->second.body, *record->second))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

// An R13/R14 CLASS row has no trustworthy on-wire instance count. Preserve
// a zero-instance row only when the complete current-generation frame census
// and retained-family observations both prove absence. This is not output or
// native semantic qualification; the legacy layout export guard remains.
bool dx_iface::hasBoundLegacyEmptyClass(const DRW_DwgClassCoverageEntry& row) const noexcept {
    if (cData == nullptr || !hasBoundLegacyLayoutSources()
        || row.m_state != DRW_DwgClassCoverageState::Published
        || row.m_reason != DRW_DwgClassCoverageReason::None
        || row.m_classNumber < 500u || row.m_entityFlag != 0
        || (row.m_wasAProxyFlag != 0 && row.m_wasAProxyFlag != 1)
        || row.m_proxyFlag < 0 || row.m_appName.empty() || row.m_appName.size() > 255u)
        return false;
    const auto printable = [](const std::string& value) {
        return !value.empty() && value.size() <= 255u
            && std::all_of(value.begin(), value.end(),
                [](unsigned char c) { return c >= 32u && c < 127u; });
    };
    if (!printable(row.m_recordName) || !printable(row.m_className) || !printable(row.m_appName))
        return false;
    const bool geo = asciiIdentifierEquals(row.m_recordName, "GEODATA")
        && asciiIdentifierEquals(row.m_className, "ACDBGEODATA");
    const bool raster = asciiIdentifierEquals(row.m_recordName, "RASTERVARIABLES")
        && asciiIdentifierEquals(row.m_className, "ACDBRASTERVARIABLES");
    const bool wipeout = asciiIdentifierEquals(row.m_recordName, "WIPEOUTVARIABLES")
        && asciiIdentifierEquals(row.m_className, "ACDBWIPEOUTVARIABLES");
    if (!geo && !raster && !wipeout) return false;
    const auto generation = cData->importGeneration;
    const auto countCurrent = [generation](const auto& records) {
        std::size_t count = 0u;
        for (auto item = records.lower_bound({generation, 0u});
             item != records.end() && item->first.first == generation; ++item) ++count;
        return count;
    };
    if ((geo && (cData->geoDataCaptureFailed || countCurrent(cData->geoDataObjects) != 0u))
        || (raster && (cData->rasterVariablesCaptureFailed || countCurrent(cData->dwgRasterVariables) != 0u))
        || (wipeout && (cData->wipeoutVariablesCaptureFailed || countCurrent(cData->dwgWipeoutVariables) != 0u)))
        return false;
    const auto matches = [geo, raster, wipeout](const std::string& className,
                                                const std::string& recordName) {
        return (geo && (asciiIdentifierEquals(className, "ACDBGEODATA")
                        || asciiIdentifierEquals(recordName, "GEODATA")
                        || asciiIdentifierEquals(recordName, "ACDBGEODATA")))
            || (raster && (asciiIdentifierEquals(className, "ACDBRASTERVARIABLES")
                           || asciiIdentifierEquals(recordName, "RASTERVARIABLES")
                           || asciiIdentifierEquals(recordName, "ACDBRASTERVARIABLES")))
            || (wipeout && (asciiIdentifierEquals(className, "ACDBWIPEOUTVARIABLES")
                            || asciiIdentifierEquals(recordName, "WIPEOUTVARIABLES")
                            || asciiIdentifierEquals(recordName, "ACDBWIPEOUTVARIABLES")));
    };
    std::size_t frames = 0u;
    return cData->legacyClassFrameCount(row.m_classNumber, frames) && frames == 0u
        && countDwgClassFamilyFrames(cData->m_opaqueDwgSourceFrames, generation, &row, matches) == 0u;
}

// Append only: DXF proxy class IDs depend on their preceding class ordinals.
// A conflict or missing zero-instance proof leaves the caller's list intact.
bool dx_iface::appendLegacyEmptyClasses(std::vector<DRW_Class>& classes) const noexcept {
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DWG
        || !dx_legacy_dwg_wire::supported(cData->sourceVersion) || cData->layouts.empty())
        return true;
    try {
        if (!hasBoundLegacyLayoutSources()) return false;
        auto staged = classes;
        for (const auto& row : cData->dwgClassCoverage.m_entries) {
            const bool family = asciiIdentifierEquals(row.m_recordName, "GEODATA")
                || asciiIdentifierEquals(row.m_recordName, "RASTERVARIABLES")
                || asciiIdentifierEquals(row.m_recordName, "WIPEOUTVARIABLES")
                || asciiIdentifierEquals(row.m_className, "ACDBGEODATA")
                || asciiIdentifierEquals(row.m_className, "ACDBRASTERVARIABLES")
                || asciiIdentifierEquals(row.m_className, "ACDBWIPEOUTVARIABLES");
            if (!family) continue;
            if (!hasBoundLegacyEmptyClass(row)) return false;
            DRW_Class expected;
            expected.recName = row.m_recordName;
            expected.className = row.m_className;
            expected.appName = row.m_appName;
            expected.proxyFlag = row.m_proxyFlag;
            expected.wasaProxyFlag = row.m_wasAProxyFlag;
            expected.entityFlag = row.m_entityFlag;
            expected.instanceCount = 0;
            bool found = false;
            for (const auto& existing : staged) {
                if (!sameAsciiName(existing.recName, expected.recName)
                    && !sameAsciiName(existing.className, expected.className)) continue;
                if (found || existing.recName != expected.recName
                    || existing.className != expected.className || existing.appName != expected.appName
                    || existing.proxyFlag != expected.proxyFlag || existing.wasaProxyFlag != expected.wasaProxyFlag
                    || existing.entityFlag != expected.entityFlag || existing.instanceCount != 0) return false;
                found = true;
            }
            if (!found) staged.push_back(std::move(expected));
        }
        classes.swap(staged);
        return true;
    } catch (...) { return false; }
}

void dx_iface::resetStandardDwgOutputProofs() noexcept {
    std::vector<GeneratedRootOutputProof>().swap(m_generatedRootOutputProofs);
    m_generatedRootOutputBytes = 0u;
    m_generatedRootOutputInspected = m_generatedRootOutputFinalized = m_generatedRootOutputPublished = false;
    m_ac1024EmptyNodChildrenSelected = false;
    std::vector<RasterOutputProof>().swap(m_rasterOutputProofs);
    std::vector<std::uint32_t>().swap(m_rasterDictionaryReferences); m_rasterDictionaryEmitted = 0u;
    m_rasterDictionaryCommonCompared = false;
    m_rasterOutputBytes = 0u;
    m_rasterImageEdges.clear(); m_rasterEntitySectionsInspected = 0u;
    m_rasterOutputInspected = m_rasterOutputFinalized = m_rasterOutputPublished = false;
    m_standardDwgOutputProofs.clear();
    m_standardDwgOutputNameProofs.clear();
    m_standardDwgOutputNameBytes = 0u;
    m_standardDwgOutputNamesInspected = false;
    m_standardDwgOutputObserved = 0u;
    m_standardDwgOutputInspected = false;
    m_standardDwgOutputFinalized = false;
    m_standardDwgOutputPublished = false;
    m_dwgPlotSettingsOutputProofs.clear();
    m_dwgPlotSettingsOutputBytes = 0u;
    m_dwgPlotSettingsOutputInspected = false;
    m_dwgPlotSettingsOutputFinalized = false;
    m_dwgPlotSettingsOutputPublished = false;
    m_standardDwgLayerControlOutputProof = {};
}

bool dx_iface::hasUnchangedDwgPlotSettingsSources() const noexcept {
    if (cData == nullptr)
        return false;
    if (cData->sourceFormat != dx_source_format::DWG
        || !cData->dwgReadOutcome.attempted)
        return true;
    if (cData->m_dwgPlotSettingsSourceCaptureFailed
        || cData->plotSettingsCaptureFailed
        || cData->plotSettingsRetainedRecords < cData->plotSettings.size())
        return false;
    try {
        const std::uint64_t generation = cData->importGeneration;
        std::size_t sourceCount = 0u;
        std::set<std::uint64_t> mapOrdinals;
        std::set<std::pair<DRW_DwgFrameOffsetSpace, std::uint32_t>> locations;
        std::map<std::size_t,
            const dx_data::DwgPlotSettingsSourceFrame*> byCallbackOrdinal;
        for (const auto& row : cData->m_dwgPlotSettingsSources) {
            if (row.first.first != generation)
                continue;
            const auto& source = row.second;
            const auto raw = cData->m_opaqueDwgSourceFrames.find(row.first);
            if (!source.publicationSeen || source.typedBaseline.handle != row.first.second
                || source.typedBaseline.tType != DRW::PLOTSETTINGS
                || source.callbackOrdinal >= cData->plotSettings.size()
                || source.publication.m_handle != row.first.second
        || source.publication.m_version != cData->dwgReadOutcome.sourceVersion
                || !source.publication.m_hasSourceLocation
                || !source.publication.m_classStreamOrdinal.has_value()
                || source.publication.m_recordName != "PLOTSETTINGS"
                || source.publication.m_className != "AcDbPlotSettings"
                || source.publication.m_carrier
                    != DRW_DwgFramePublication::Carrier::TypedAndRaw
                || !mapOrdinals.insert(
                    source.publication.m_sourceMapOrdinal).second
                || !locations.emplace(source.publication.m_sourceOffsetSpace,
                                      source.publication.m_sourceOffset).second
                || raw == cData->m_opaqueDwgSourceFrames.end()
                || cData->m_opaqueDwgSourceFrameIdentities.count(row.first) != 1u)
                return false;
            if (!byCallbackOrdinal.emplace(source.callbackOrdinal,
                                           &source).second)
                return false;

            const DRW_UnsupportedObject& frame = raw->second;
            const auto& publication = source.publication;
            if (frame.m_handle != publication.m_handle
                || frame.m_version != publication.m_version
                || frame.m_objectType != publication.m_encodedType
                || !frame.m_isCustomClass || frame.m_isEntity
                || frame.m_recordName != publication.m_recordName
                || frame.m_className != publication.m_className
                || frame.m_objectOffset != publication.m_sourceOffset
                || frame.m_objectSize != frame.m_rawBytes.size()
                || frame.m_bodyBitSize
                    > static_cast<std::uint64_t>(frame.m_objectSize) * 8u
                || frame.m_commonLinkEvidence
                    != publication.m_commonLinkEvidence
                || frame.m_commonHandleDataValidated
                    != publication.m_commonHandleDataValidated)
                return false;
            if (drwDwgCommonLinkEvidenceValidated(
                    publication.m_commonLinkEvidence)
                && (frame.m_parentHandle != publication.m_parentHandle
                    || frame.m_reactorHandles
                        != publication.m_reactorHandles
                    || frame.m_numReactors != publication.m_numReactors
                    || frame.m_xDictHandle != publication.m_xDictHandle
                    || frame.m_xDictFlag != publication.m_xDictFlag))
                return false;
            ++sourceCount;
        }

        std::size_t checkedCallbacks = 0u;
        std::size_t callbackOrdinal = 0u;
        for (const DRW_PlotSettings& live : cData->plotSettings) {
            const auto source = byCallbackOrdinal.find(callbackOrdinal);
            if (source != byCallbackOrdinal.end()) {
                if (!samePlotSettingsSourceModel(
                        source->second->typedBaseline, live))
                    return false;
                ++checkedCallbacks;
            }
            ++callbackOrdinal;
        }
        if (checkedCallbacks != byCallbackOrdinal.size())
            return false;

        std::size_t rawPlotSettingsCount = 0u;
        for (const auto& row : cData->m_opaqueDwgSourceFrames) {
            if (row.first.first != generation)
                continue;
            if (row.second.m_recordName == "PLOTSETTINGS"
                || row.second.m_className == "AcDbPlotSettings") {
                ++rawPlotSettingsCount;
                if (cData->m_dwgPlotSettingsSources.count(row.first) != 1u)
                    return false;
            }
        }
        return sourceCount == rawPlotSettingsCount;
    } catch (...) {
        return false;
    }
}

namespace {
// Complete R2000 DICTIONARY captures retain common links in the matched typed
// payload when separate raw-tail evidence is absent. Use the same complete
// membership gate when collecting TABLES dependencies and inspecting the
// corresponding staged OBJECTS record.
}
