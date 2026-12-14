
bool dx_iface::usesAc1024DefaultLayersProfile() const noexcept {
    return cData && hasStrictDxfExportLease(cData)
        && cData->sourceFormat == dx_source_format::DWG
        && cData->sourceVersion == DRW::AC1024
        && !cData->layers.empty()
        && cData->layers.size() <= kMaxAc1024LayerSourceRecords
        && m_extensionMaterialSources.size() == 3u
        && m_dwgDictionaryDefaultOutputSources.size() == 1u;
}

bool dx_iface::validateAc1024DefaultLayer(const DRW_Layer& layer,
                                         std::uint32_t& plot) const noexcept {
    plot = 0u;
    if (!usesAc1024DefaultLayersProfile() || !cData
        || !hasCompleteAc1024LayerSourceEvidence(*cData)
        || !hasCompleteAc1024DefaultMaterialSourceEvidence(*cData)
        || !hasUnchangedExtensionMaterialSources()
        || !hasUnchangedDwgDictionaryDefaultOutputSources()) return false;
    try {
        const auto& proof = m_dwgDictionaryDefaultOutputSources.begin()->second;
        if (!proof.ac1024OneReactorWireProof
            && (proof.dictionary.reactorCount() != 0 || !proof.dictionary.reactorHandles.empty()
                || proof.placeholder.reactorCount() != 0 || !proof.placeholder.reactorHandles.empty()))
            return false;
        const DRW_Material* global = nullptr;
        for (const auto& material : m_extensionMaterialSources) {
            if (material.m_name != "Global") continue;
            if (global != nullptr) return false;
            global = &material;
        }
        if (global == nullptr || layer.plotStyleHandle.code != 5u
            || layer.plotStyleHandle.ref != proof.placeholder.handle
            || layer.plotStyleHandle.ref64 != layer.plotStyleHandle.ref
            || layer.materialHandle.code != 5u || layer.materialHandle.ref != global->handle
            || layer.materialHandle.ref64 != layer.materialHandle.ref
            || layer.handlePlotS != DRW::toHexStr(layer.plotStyleHandle.ref)
            || layer.handleMaterialS != DRW::toHexStr(layer.materialHandle.ref)) return false;
        plot = proof.placeholder.handle;
        return plot != 0u && plot != DRW::NoHandle;
    } catch (...) { return false; }
}

bool dx_iface::inspectAc1024DefaultLayersOutput(const dxfRW::DxfTablesWriteView& view) noexcept {
    if (!usesAc1024DefaultLayersProfile()) return true;
    if (!cData || !dxfW || view.version != DRW::AC1024
        || m_ac1024DefaultLayersInspected) return false;
    try {
        struct Expected { std::uint32_t material; std::uint32_t plot; bool seen; };
        std::map<std::uint32_t, Expected> expected;
        for (const DRW_Layer& layer : cData->layers) {
            std::uint32_t plot = 0u;
            if (!validateAc1024DefaultLayer(layer, plot)) return false;
            const auto row = dxfW->dxfWriteEmittedSourceTableHandle(layer.handle);
            const auto material = dxfW->remapHandle(layer.materialHandle.ref);
            const auto plotTarget = dxfW->remapHandle(plot);
            if (!row || !material || material == DRW::NoHandle
                || !plotTarget || plotTarget == DRW::NoHandle
                || !expected.emplace(row, Expected{material, plotTarget, false}).second)
                return false;
        }
        const bool inspected = dx_standard_output::inspectSelected(view,
            [](std::string_view name, std::uint32_t) { return name == "LAYER"; },
            [&](const auto& shape, std::string_view body) {
                auto row = expected.find(shape.handle);
                if (row == expected.end() || row->second.seen) return false;
                dx_standard_output::RecordCursor cursor(body, view);
                cursor.setRecordContext(shape.name);
                dx_standard_output::RecordCursor::Token token;
                unsigned depth = 0u, materialCount = 0u, plotCount = 0u;
                bool layerSubclass = false, xdata = false;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (token.code == 102) {
                        if (token.text == "}") { if (!depth) return false; --depth; }
                        else if (!token.text.empty() && token.text.front() == '{') ++depth;
                        else return false;
                        continue;
                    }
                    if (depth) continue;
                    if (token.code >= 1000) { xdata = true; continue; }
                    if (xdata) return false;
                    if (token.code == 100) layerSubclass = token.text == "AcDbLayerTableRecord";
                    if (token.code != 347 && token.code != 390) continue;
                    std::uint32_t actual = 0u;
                    const auto parsed = std::from_chars(token.text.data(),
                        token.text.data() + token.text.size(), actual, 16);
                    if (!layerSubclass || token.text.empty() || parsed.ec != std::errc{}
                        || parsed.ptr != token.text.data() + token.text.size()) return false;
                    if (token.code == 347) {
                        if (++materialCount != 1u || actual != row->second.material) return false;
                    } else if (++plotCount != 1u || actual != row->second.plot) return false;
                }
                row->second.seen = true;
                return depth == 0u && materialCount == 1u && plotCount == 1u;
            });
        if (!inspected || std::any_of(expected.begin(), expected.end(),
                [](const auto& item) { return !item.second.seen; })) return false;
        m_ac1024DefaultLayersInspected = true;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::finalizeAc1024DefaultLayersOutput() const noexcept {
    if (!usesAc1024DefaultLayersProfile()) return true;
    if (!m_ac1024DefaultLayersInspected || !dxfW || !cData
        || !m_dxfMaterialWriteInspected
        || !m_dwgDictionaryDefaultOutputInspected) return false;
    for (const DRW_Layer& layer : cData->layers) {
        std::uint32_t plot = 0u;
        if (!validateAc1024DefaultLayer(layer, plot)) return false;
        const auto material = std::find_if(m_extensionMaterialSources.begin(),
            m_extensionMaterialSources.end(), [](const DRW_Material& item) {
                return item.m_name == "Global";
            });
        if (material == m_extensionMaterialSources.end()) return false;
        const auto emittedPlot = dxfW->remapHandle(plot);
        const auto emittedMaterial = dxfW->remapHandle(material->handle);
        if (!dxfW->dxfWriteSourceObjectHasIdentity(material->handle, emittedMaterial,
                "MATERIAL", "OBJECTS", dxfW->remapHandle(material->parentHandle))
            || !dxfW->dxfWriteRecordHasIdentity(emittedPlot, "ACDBPLACEHOLDER", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(emittedPlot,
                dxfW->remapHandle(m_dwgDictionaryDefaultOutputSources.begin()->second.dictionary.handle)))
            return false;
    }
    return true;
}

bool dx_iface::usesAc1027DefaultLayerProfile() const noexcept {
    return cData && cData->sourceFormat == dx_source_format::DWG
        && cData->sourceVersion == DRW::AC1027
        && m_extensionMaterialSources.size() == 3u
        && m_dwgDictionaryDefaultOutputSources.size() == 1u;
}

bool dx_iface::validateAc1027DefaultLayer(const DRW_Layer& layer,
                                           std::uint32_t& plot) const noexcept {
    plot = 0u;
    if (!usesAc1027DefaultLayerProfile() || !cData || cData->layers.size() != 1u
        || layer.name != "0" || layer.handle == 0u || layer.handle == DRW::NoHandle)
        return false;
    try {
        const auto& publication = cData->m_ac1027LayerPublication;
        const auto& source = cData->m_ac1027DefaultLayerSource;
        if (!source || cData->m_ac1027DefaultLayerDuplicate
            || cData->m_ac1027DefaultLayerGeneration != cData->importGeneration
            || !publication.valid || publication.duplicate
            || publication.generation != cData->importGeneration
            || publication.handle != layer.handle || source->m_raw.m_handle != layer.handle
            || publication.offset != source->m_sourceOffset
            || source->m_raw.m_objectOffset != source->m_sourceOffset
            || source->m_raw.m_objectSize != source->m_raw.m_rawBytes.size()
            || publication.ordinal != source->m_sourceMapOrdinal
            || publication.space != source->m_sourceOffsetSpace
            || (publication.space != DRW_DwgFrameOffsetSpace::PhysicalFile
                && publication.space != DRW_DwgFrameOffsetSpace::DecodedBuffer)) return false;
        const auto original = cData->m_standardDwgLayerSources.find(
            {cData->importGeneration, layer.handle});
        if (original == cData->m_standardDwgLayerSources.end() || !original->second
            || !layerSourceEqual(layer, *original->second, DRW::AC1027)
            || !hasUnchangedExtensionMaterialSources()
            || !hasUnchangedDwgDictionaryDefaultOutputSources()) return false;
        const auto& proof = m_dwgDictionaryDefaultOutputSources.begin()->second;
        const DRW_Material* global = nullptr;
        for (const auto& material : m_extensionMaterialSources) {
            if (material.m_name != "Global") continue;
            if (global != nullptr) return false;
            global = &material;
        }
        if (!global || !dx_ac1027_layer_wire::matches(source->m_raw, layer,
                proof.placeholder.handle, global->handle)
            || layer.plotStyleHandle.code != 5u
            || layer.plotStyleHandle.ref != proof.placeholder.handle
            || layer.plotStyleHandle.ref64 != layer.plotStyleHandle.ref
            || layer.materialHandle.code != 5u || layer.materialHandle.ref != global->handle
            || layer.materialHandle.ref64 != layer.materialHandle.ref
            || layer.handlePlotS != DRW::toHexStr(layer.plotStyleHandle.ref)
            || layer.handleMaterialS != DRW::toHexStr(layer.materialHandle.ref)) return false;
        plot = proof.placeholder.handle;
        return plot != 0u && plot != DRW::NoHandle;
    } catch (...) { return false; }
}

bool dx_iface::inspectAc1027DefaultLayerOutput(const dxfRW::DxfTablesWriteView& view) noexcept {
    if (!usesAc1027DefaultLayerProfile()) return true;
    if (!cData || !dxfW || view.version != DRW::AC1027
        || m_ac1027DefaultLayerInspected || cData->layers.size() != 1u) return false;
    try {
        const DRW_Layer& layer = cData->layers.front();
        std::uint32_t plot = 0u;
        if (!validateAc1027DefaultLayer(layer, plot)) return false;
        const auto expectedLayer = dxfW->dxfWriteEmittedSourceTableHandle(layer.handle);
        const auto expectedPlot = dxfW->remapHandle(plot);
        const auto expectedMaterial = dxfW->remapHandle(layer.materialHandle.ref);
        if (!expectedLayer || !expectedPlot || expectedPlot == DRW::NoHandle
            || !expectedMaterial || expectedMaterial == DRW::NoHandle) return false;
        std::size_t rows = 0u;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [](std::string_view name, std::uint32_t) { return name == "LAYER"; },
            [&](const auto& shape, std::string_view body) {
                if (++rows != 1u || shape.handle != expectedLayer) return false;
                dx_standard_output::RecordCursor cursor(body, view);
                cursor.setRecordContext(shape.name);
                dx_standard_output::RecordCursor::Token token;
                unsigned depth = 0u, materialCount = 0u, plotCount = 0u;
                bool layerSubclass = false, xdata = false;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (token.code == 102) {
                        if (token.text == "}") { if (!depth) return false; --depth; }
                        else if (!token.text.empty() && token.text.front() == '{') ++depth;
                        else return false;
                        continue;
                    }
                    if (depth) continue;
                    if (token.code >= 1000) { xdata = true; continue; }
                    if (xdata) return false;
                    if (token.code == 100) layerSubclass = token.text == "AcDbLayerTableRecord";
                    if (token.code != 347 && token.code != 390) continue;
                    std::uint32_t actual = 0u;
                    const auto parsed = std::from_chars(token.text.data(), token.text.data()+token.text.size(), actual, 16);
                    if (!layerSubclass || token.text.empty() || parsed.ec != std::errc{}
                        || parsed.ptr != token.text.data()+token.text.size()) return false;
                    if (token.code == 347) { if (++materialCount != 1u || actual != expectedMaterial) return false; }
                    else { if (++plotCount != 1u || actual != expectedPlot) return false; }
                }
                return depth == 0u && materialCount == 1u && plotCount == 1u;
            });
        if (!inspected || rows != 1u) return false;
        m_ac1027DefaultLayerInspected = true;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::finalizeAc1027DefaultLayerOutput() const noexcept {
    if (!usesAc1027DefaultLayerProfile()) return true;
    if (!m_ac1027DefaultLayerInspected || !dxfW || !cData || cData->layers.size() != 1u
        || !m_dxfMaterialWriteInspected || !m_dwgDictionaryDefaultOutputInspected) return false;
    std::uint32_t plot = 0u;
    const auto& layer = cData->layers.front();
    if (!validateAc1027DefaultLayer(layer, plot)) return false;
    const auto& material = *std::find_if(m_extensionMaterialSources.begin(), m_extensionMaterialSources.end(),
        [](const DRW_Material& item) { return item.m_name == "Global"; });
    const auto emittedPlot = dxfW->remapHandle(plot);
    const auto emittedMaterial = dxfW->remapHandle(material.handle);
    return dxfW->dxfWriteSourceObjectHasIdentity(material.handle, emittedMaterial,
               "MATERIAL", "OBJECTS", dxfW->remapHandle(material.parentHandle))
        && dxfW->dxfWriteRecordHasIdentity(emittedPlot, "ACDBPLACEHOLDER", "OBJECTS")
        && dxfW->dxfWriteRecordHasOwner(emittedPlot,
               dxfW->remapHandle(m_dwgDictionaryDefaultOutputSources.begin()->second.dictionary.handle));
}


bool dx_iface::validateAc1027HeaderMaterial(std::uint32_t& target) const noexcept {
    target = 0u;
    if (!usesAc1027DefaultLayerProfile() || !cData || cData->m_ac1027HeaderMaterialDuplicate
        || cData->m_ac1027HeaderMaterialGeneration != cData->importGeneration
        || !cData->m_ac1027HeaderMaterialSource) return false;
    const auto& source = *cData->m_ac1027HeaderMaterialSource;
    if (source.code != 5u || source.size == 0u || source.size > 4u
        || source.ref == 0u || source.ref == DRW::NoHandle || source.ref64 != source.ref
        || (source.ref64 >> (source.size * 8u)) != 0u)
        return false;
    std::uint32_t existing = 0u; bool present = false;
    if (!cData->headerC.getDxfMaterialReferenceHandle(existing, present) || present) return false;
    const DRW_Material* byLayer = nullptr;
    for (const auto& material : m_extensionMaterialSources) {
        if (material.m_name != "ByLayer") continue;
        if (byLayer) return false;
        byLayer = &material;
    }
    if (!byLayer || source.ref != byLayer->handle) return false;
    target = source.ref;
    return true;
}

bool dx_iface::validateAc1024HeaderMaterial(std::uint32_t& target) const noexcept {
    target = 0u;
    if (!cData || cData->m_ac1024HeaderMaterialDuplicate
        || cData->m_ac1024HeaderMaterialGeneration != cData->importGeneration
        || !cData->m_ac1024HeaderMaterialSource || !cData->m_ac1024HeaderMaterialBaseline
        || !hasUnchangedExtensionMaterialSources()) return false;
    if (usesAc1024DefaultLayersProfile()) {
        if (!hasCompleteAc1024DefaultMaterialSourceEvidence(*cData)
            || !hasUnchangedDwgDictionaryDefaultOutputSources()) return false;
    } else if (!hasStrictDxfExportLease(cData)
               || !hasQualifiedAc1024MechanicalGlobalTileSources(*cData)) return false;
    const auto& source = *cData->m_ac1024HeaderMaterialSource;
    const auto& baseline = *cData->m_ac1024HeaderMaterialBaseline;
    if (source.code != baseline.code || source.rawCode != baseline.rawCode
        || source.size != baseline.size || source.ref != baseline.ref
        || source.ref64 != baseline.ref64) return false;
    if (source.code != DRW::DwgHardPointer || source.rawCode != DRW::DwgHardPointer
        || source.size == 0u || source.size > 4u || source.ref == 0u
        || source.ref == DRW::NoHandle || source.ref64 != source.ref
        || (source.ref64 >> (source.size * 8u)) != 0u) return false;
    std::uint32_t existing = 0u; bool present = false;
    if (!cData->headerC.getDxfMaterialReferenceHandle(existing, present) || present) return false;
    const auto matches = std::count_if(m_extensionMaterialSources.begin(), m_extensionMaterialSources.end(),
        [&source](const DRW_Material& material) { return material.handle == source.ref; });
    if (matches != 1) return false;
    target = source.ref;
    return true;
}

namespace {
bool repeatMaterialSource(const DRW_RawDxfObject& raw) noexcept {
    // Complete group-code sequence of the selected three canonical bodies.
    static constexpr int codes[]={5,102,330,102,330,100,1,2,70,40,71,41,91,42,72,3,73,74,75,43,43,43,43,43,43,43,43,43,43,43,43,43,43,43,43,44,76,45,46,77,4,78,79,170,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,48,171,6,172,173,174,49,49,49,49,49,49,49,49,49,49,49,49,49,49,49,49,140,141,175,7,176,177,178,142,142,142,142,142,142,142,142,142,142,142,142,142,142,142,142,143,179,8,270,271,272,144,144,144,144,144,144,144,144,144,144,144,144,144,144,144,144,145,146,273,9,274,275,276,147,147,147,147,147,147,147,147,147,147,147,147,147,147,147,147,94};
    if(raw.name!="MATERIAL" || raw.groups.size()!=sizeof(codes)/sizeof(codes[0]))return false;
    for(std::size_t i=0u;i<raw.groups.size();++i)if(raw.groups[i].code()!=codes[i])return false;
    return true;
}
bool repeatDictionarySource(const DRW_RawDxfObject& raw,const DRW_Dictionary& model,
                            bool allowOmittedHardOwner=false) noexcept {
    try {
        const bool omitted=allowOmittedHardOwner
            && raw.groups.size()==4u+2u*model.m_entries.size();
        if(raw.name!="DICTIONARY" || raw.handle!=model.handle || raw.parentHandle!=model.parentHandle
            || model.hardOwner<0 || model.hardOwner>1
            || (!allowOmittedHardOwner && model.hardOwner!=0)
            || (omitted && model.hardOwner!=0) || model.cloning!=1
            || !model.extData.empty() || !model.appData.empty()
            || !model.reactorHandles.empty() || model.xDictHandle
            || (!omitted && raw.groups.size()!=5u+2u*model.m_entries.size())) return false;
        std::size_t i=0;
        auto number=[&](int code,std::uint64_t expected){if(i>=raw.groups.size()||raw.groups[i].code()!=code)return false;std::uint64_t value=0;return dx_standard_output::handleValue(raw.groups[i++],value)&&value==expected;};
        auto text=[&](int code,std::string_view expected){if(i>=raw.groups.size()||raw.groups[i].code()!=code)return false;return dx_attdef_source::text(raw.groups[i++])==expected;};
        auto integer=[&](int code,int expected){if(i>=raw.groups.size()||raw.groups[i].code()!=code||raw.groups[i].type()!=DRW_Variant::INTEGER)return false;return raw.groups[i++].i_val()==expected;};
        if(!number(5,model.handle)||!number(330,model.parentHandle)||!text(100,"AcDbDictionary")
            ||(!omitted&&!integer(280,model.hardOwner))||!integer(281,1))return false;
        for(const auto& entry:model.m_entries) {
            const int role=static_cast<int>(entry.m_dxfHandleCode);
            if ((role!=350 && (!allowOmittedHardOwner || role!=360))
                ||!text(3,entry.m_name)||!number(role,entry.m_handle))return false;
        }
        return i==raw.groups.size();
    } catch (...) { return false; }
}
}

namespace {
bool legacyPlotHandle(const dx_standard_output::RecordCursor::Token& token, int code, std::uint32_t expected) {
    if(token.code!=code || token.text.empty() || token.text.size()>8u)return false;
    std::uint32_t value=0u;const auto p=std::from_chars(token.text.data(),token.text.data()+token.text.size(),value,16);
    return p.ec==std::errc{} && p.ptr==token.text.data()+token.text.size() && value==expected;
}
bool legacyPlotInt(const dx_standard_output::RecordCursor::Token& token,int code,int expected,bool binary) {
    if(token.code!=code)return false;
    if(binary) {
        if(token.text.size()==1u)return static_cast<unsigned char>(token.text[0])==expected;
        if(token.text.size()!=2u)return false;
        const auto bits=static_cast<unsigned char>(token.text[0]) | (static_cast<unsigned char>(token.text[1])<<8u);
        return (bits>=0x8000 ? bits-0x10000 : bits)==expected;
    }
    auto value=token.text;while(!value.empty() && value.front()==' ')value.remove_prefix(1u);
    while(!value.empty() && value.back()==' ')value.remove_suffix(1u);
    int parsed=0;const auto p=std::from_chars(value.data(),value.data()+value.size(),parsed);
    return !value.empty() && p.ec==std::errc{} && p.ptr==value.data()+value.size() && parsed==expected;
}
}

bool dx_iface::hasLegacyNullPlotLayerProfile(const dx_data& data) noexcept {
    if(data.sourceFormat!=dx_source_format::DXF
        ||data.sourceVersion<DRW::AC1015||data.sourceVersion>DRW::AC1032||data.layers.size()!=2u)return false;
    const auto report=plotStyleSourceReport(data);
    if(!report.legacyLayerInventoryMatched||!report.legacyLiveLayerInventoryMatched||!report.legacyLayerReferencesMatched)return false;
    try {
        unsigned zero=0u;std::set<UTF8STRING> names;
        for(const auto& layer:data.layers) {
            std::uint32_t plot=0u;bool present=false;
            if(!layer.handle||layer.handle==DRW::NoHandle||layer.parentHandle!=2u||layer.name.empty()
                ||!names.insert(layer.name).second||!std::all_of(layer.name.begin(),layer.name.end(),[](unsigned char c) {
                    return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-';
                })||layer.flags!=64||layer.color!=7||layer.color24>=0||!layer.colorName.empty()
                ||layer.lineType!="CONTINUOUS"||!layer.plotF||DRW_LW_Conv::lineWidth2dxfInt(layer.lWeight)!=-3
                ||!layer.getDxfPlotStyleHandle(plot,present)||!present||plot!=0u)return false;
            if(layer.name=="0") {if(layer.handle!=0x10u)return false;++zero;}
        }
        return zero==1u;
    } catch (...) {return false;}
}

bool dx_iface::hasUnchangedLegacyPlot() const noexcept {
    const auto& state=m_dxfLayerMaterialState;
    if(!state.legacyPlotCrossVersion)return true;
    if(!cData || cData!=state.owner || cData->importGeneration!=state.generation || cData->sourceFormat!=dx_source_format::DXF
        ||state.defaultPlotDictionarySource!=0xEu ||state.defaultPlotPlaceholderSource!=0xFu
        ||cData->sourceVersion<DRW::AC1015 ||cData->sourceVersion>DRW::AC1032
        ||state.legacyPlotTargetVersion<DRW::AC1015 ||state.legacyPlotTargetVersion>DRW::AC1032
        ||state.legacyPlotTargetVersion==cData->sourceVersion)return false;
    const auto r=plotStyleSourceReport(*cData);
    return r.originalSourcesMatched&&r.legacyClassRowsMatched&&r.legacyLiveClassesMatched
        &&r.legacyBodiesMatched&&r.legacyLiveBodiesMatched
        &&(state.legacyMultipleNullLayers?hasLegacyNullPlotLayerProfile(*cData):r.legacyLayerMatched&&r.legacyLiveLayerMatched);
}

bool dx_iface::inspectLegacyNullPlotLayers(const dxfRW::DxfTablesWriteView& view,
        const std::map<std::uint32_t,UTF8STRING>& expected) noexcept {
    if(view.version<DRW::AC1015||view.version>DRW::AC1032||expected.size()!=2u)return false;
    try {
        std::set<UTF8STRING> names;
        for(const auto& row:expected) {
            if(!row.first||row.first==DRW::NoHandle||row.second.empty()||!names.insert(row.second).second
                ||!std::all_of(row.second.begin(),row.second.end(),[](unsigned char c){return c>=0x20u&&c<=0x7eu;}))return false;
        }
        if(names.count("0")!=1u)return false;
        std::set<std::uint32_t> seen;
        const bool good=dx_standard_output::inspectSelected(view,[](std::string_view name,std::uint32_t){return name=="LAYER";},
            [&](const auto& shape,std::string_view body) {
                const auto match=expected.find(shape.handle);
                if(match==expected.end()||!seen.insert(shape.handle).second)return false;
                dx_standard_output::RecordCursor c(body,view);dx_standard_output::RecordCursor::Token t;unsigned n=0u;
                c.setRecordContext(shape.name);
                while(!c.done()) {
                    if(!c.next(t))return false;
                    switch(n++) {
                    case 0:if(!legacyPlotHandle(t,5,shape.handle))return false;break;
                    case 1:if(!legacyPlotHandle(t,330,2u))return false;break;
                    case 2:if(t.code!=100||t.text!="AcDbSymbolTableRecord")return false;break;
                    case 3:if(t.code!=100||t.text!="AcDbLayerTableRecord")return false;break;
                    case 4:if(t.code!=2||t.text!=match->second)return false;break;
                    case 5:if(!legacyPlotInt(t,70,64,view.binary))return false;break;
                    case 6:if(!legacyPlotInt(t,62,7,view.binary))return false;break;
                    case 7:if(t.code!=6||t.text!="CONTINUOUS")return false;break;
                    case 8:if(!legacyPlotInt(t,290,1,view.binary))return false;break;
                    case 9:if(!legacyPlotInt(t,370,-3,view.binary))return false;break;
                    case 10:if(!legacyPlotHandle(t,390,0u))return false;break;
                    default:return false;
                    }
                }
                return n==11u;
            });
        return good&&seen.size()==expected.size();
    } catch (...) {return false;}
}

bool dx_iface::inspectLegacyPlotTables(const dxfRW::DxfTablesWriteView& view) noexcept {
    auto& state=m_dxfLayerMaterialState;if(!state.legacyPlotCrossVersion)return true;
    if(!hasUnchangedLegacyPlot()||!dxfW||state.legacyTablesInspected||view.version!=state.legacyPlotTargetVersion)return false;
    try {
        if(state.legacyMultipleNullLayers) {
            std::map<std::uint32_t,UTF8STRING> rows;
            for(const auto& layer:cData->layers) {
                const auto handle=dxfW->dxfWriteEmittedSourceTableHandle(layer.handle);
                if(!handle||!rows.emplace(handle,layer.name).second)return false;
            }
            if(!inspectLegacyNullPlotLayers(view,rows))return false;
            state.legacyTablesInspected=true;return true;
        }
        const auto target=dxfW->remapHandle(0xFu);if(!target||target==DRW::NoHandle)return false;
        unsigned layers=0u;
        const bool good=dx_standard_output::inspectSelected(view,[](std::string_view name,std::uint32_t){return name=="LAYER";},
            [&](const auto& shape,std::string_view body) {
                if(++layers!=1u||shape.handle!=0x10u)return false;
                dx_standard_output::RecordCursor c(body,view);dx_standard_output::RecordCursor::Token t;unsigned n=0u;
                c.setRecordContext(shape.name);
                while(!c.done()) {
                    if(!c.next(t))return false;
                    switch(n++) {
                    case 0:if(!legacyPlotHandle(t,5,0x10u))return false;break;
                    case 1:if(!legacyPlotHandle(t,330,2u))return false;break;
                    case 2:if(t.code!=100||t.text!="AcDbSymbolTableRecord")return false;break;
                    case 3:if(t.code!=100||t.text!="AcDbLayerTableRecord")return false;break;
                    case 4:if(t.code!=2||t.text!="0")return false;break;
                    case 5:if(!legacyPlotInt(t,70,0,view.binary))return false;break;
                    case 6:if(!legacyPlotInt(t,62,7,view.binary))return false;break;
                    case 7:if(t.code!=6||t.text!="CONTINUOUS")return false;break;
                    case 8:if(!legacyPlotInt(t,290,1,view.binary))return false;break;
                    case 9:if(!legacyPlotInt(t,370,-3,view.binary))return false;break;
                    case 10:if(!legacyPlotHandle(t,390,target))return false;break;
                    default:return false;
                    }
                }
                return n==11u;
            });
        if(!good||layers!=1u)return false;
        state.legacyTablesInspected=true;
        return true;
    } catch (...) {return false;}
}

bool dx_iface::inspectLegacyPlotObjects(const dxfRW::DxfObjectsWriteView& view) noexcept {
    auto& state=m_dxfLayerMaterialState;if(!state.legacyPlotCrossVersion)return true;
    if(!hasUnchangedLegacyPlot()||!dxfW||state.legacyObjectsInspected||view.version!=state.legacyPlotTargetVersion)return false;
    try {
        const auto root=dxfW->remapHandle(0xCu), dict=dxfW->remapHandle(0xEu), place=dxfW->remapHandle(0xFu);
        if(!root||!dict||!place||root==dict||root==place||dict==place)return false;
        unsigned roots=0u,dicts=0u,places=0u;bool names=true;
        const bool good=dx_standard_output::inspectSelected(view,[&](std::string_view name,std::uint32_t h) {
            if(h==root && name!="DICTIONARY")names=false;
            if(h==dict && name!="ACDBDICTIONARYWDFLT")names=false;
            if(h==place && name!="ACDBPLACEHOLDER")names=false;
            return h==root||h==dict||h==place;
        },[&](const auto& shape,std::string_view body) {
            dx_standard_output::RecordCursor c(body,view);dx_standard_output::RecordCursor::Token t;unsigned n=0u;
            c.setRecordContext(shape.name);
            if(shape.handle==root) {
                if(++roots!=1u)return false;
                std::string_view key;unsigned owner=0u,edge=0u;
                while(!c.done()) {
                    if(!c.next(t)||t.code==102||t.code>=1000)return false;
                    if(t.code==330){if(++owner!=1u||!legacyPlotHandle(t,330,0u))return false;}
                    else if(t.code==3){if(!key.empty())return false;key=t.text;}
                    else if(t.code==350){if(key.empty())return false;if(key=="ACAD_PLOTSTYLENAME") {if(++edge!=1u||!legacyPlotHandle(t,350,dict))return false;}key={};}
                    else if(t.code!=5&&t.code!=100&&t.code!=280&&t.code!=281)return false;
                }
                return key.empty()&&owner==1u&&edge==1u;
            }
            if(shape.handle==dict) {
                if(++dicts!=1u)return false;
                while(!c.done()) {
                    if(!c.next(t))return false;
                    switch(n++) {
                    case 0:if(!legacyPlotHandle(t,5,dict))return false;break;
                    case 1:if(!legacyPlotHandle(t,330,root))return false;break;
                    case 2:if(t.code!=100||t.text!="AcDbDictionary")return false;break;
                    case 3:if(!legacyPlotInt(t,281,1,view.binary))return false;break;
                    case 4:if(t.code!=3||t.text!="Normal")return false;break;
                    case 5:if(!legacyPlotHandle(t,350,place))return false;break;
                    case 6:if(t.code!=100||t.text!="AcDbDictionaryWithDefault")return false;break;
                    case 7:if(!legacyPlotHandle(t,340,place))return false;break;
                    default:return false;
                    }
                }
                return n==8u;
            }
            if(shape.handle==place) {
                if(++places!=1u)return false;
                while(!c.done()) {
                    if(!c.next(t))return false;
                    if(n==0u&&!legacyPlotHandle(t,5,place))return false;
                    if(n==1u&&!legacyPlotHandle(t,330,dict))return false;
                    if(++n>2u)return false;
                }
                return n==2u;
            }
            return false;
        });
        if(!good||!names||roots!=1u||dicts!=1u||places!=1u)return false;
        state.legacyObjectsInspected=true;return true;
    } catch (...) {return false;}
}

bool dx_iface::finalizeLegacyPlot() const noexcept {
    const auto& state=m_dxfLayerMaterialState;if(!state.legacyPlotCrossVersion)return true;
    if(!hasUnchangedLegacyPlot()||!dxfW||!state.legacyTablesInspected||!state.legacyObjectsInspected)return false;
    try {
        const auto root=dxfW->remapHandle(0xCu), dict=dxfW->remapHandle(0xEu), place=dxfW->remapHandle(0xFu);
        DRW_Class dictionaryClass,placeholderClass;
        if(!dxfRW::dxfClassForRecordName("ACDBDICTIONARYWDFLT",dictionaryClass)
            ||!dxfRW::dxfClassForRecordName("ACDBPLACEHOLDER",placeholderClass))return false;
        dictionaryClass.instanceCount=1;placeholderClass.instanceCount=1;
        if(state.legacyMultipleNullLayers)for(const auto& layer:cData->layers) {
            const auto emitted=dxfW->dxfWriteEmittedSourceTableHandle(layer.handle);
            if(!emitted||!dxfW->dxfWriteSourceTableHasIdentity(layer.handle,emitted,"LAYER",2u))return false;
        }
        return dxfW->dxfWriteClassMatches(dictionaryClass)&&dxfW->dxfWriteClassMatches(placeholderClass)
            &&dxfW->dxfWriteSourceObjectHasIdentity(0xEu,dict,"ACDBDICTIONARYWDFLT","OBJECTS",root)
            &&dxfW->dxfWriteSourceObjectHasIdentity(0xFu,place,"ACDBPLACEHOLDER","OBJECTS",dict)
            &&dxfW->dxfWriteRecordHandleCount(root)==1u&&dxfW->dxfWriteRecordHandleCount(dict)==1u
            &&dxfW->dxfWriteRecordHandleCount(place)==1u
            &&dxfW->dxfWriteRecordHasIdentity(0x10u,"LAYER","TABLES")&&dxfW->dxfWriteRecordHasOwner(0x10u,2u);
    } catch (...) {return false;}
}

bool dx_iface::hasUnchangedDxfWideProjection(bool inspectOutput) const noexcept {
    if (!cData) return false;
    if (!cData->m_dxfWideProjection) return !cData->m_dxfWideProjectionRequired;
    try {
        const auto& proof=*cData->m_dxfWideProjection;
        const auto& frozen=proof.normalized;
        if(proof.owner!=cData || proof.generation!=cData->importGeneration
            ||cData->sourceFormat!=dx_source_format::DXF || cData->sourceVersion!=DRW::AC1027
            ||!m_dxfLayerMaterialState.auditedDefaultPlotSource) return false;
        if(frozen.chains.empty() || frozen.chains.size()!=frozen.source.chains.size())return false;
        if(!inspectOutput) {
            dx_wide_dictionary_source::Normalized rebuilt;
            if(!dx_wide_dictionary_source::normalize(proof.original,"","",rebuilt)
                ||rebuilt.bytes!=frozen.bytes || rebuilt.root!=frozen.root
                ||rebuilt.handSeed!=frozen.handSeed || rebuilt.source.binary!=frozen.source.binary
                ||rebuilt.source.crossEncodingSafe!=frozen.source.crossEncodingSafe
                ||rebuilt.source.root!=frozen.source.root || rebuilt.chains.size()!=frozen.chains.size()
                ||rebuilt.source.chains.size()!=frozen.source.chains.size())return false;
            for(std::size_t i=0;i<frozen.chains.size();++i) {
                const auto& a=rebuilt.source.chains[i];const auto& b=frozen.source.chains[i];
                if(a.dictionaryKey!=b.dictionaryKey || a.recordKey!=b.recordKey
                    ||a.dictionary!=b.dictionary || a.record!=b.record || a.references.size()!=b.references.size()
                    ||a.rootEntry.code!=b.rootEntry.code || a.dictionaryEntry.code!=b.dictionaryEntry.code
                    ||rebuilt.chains[i].dictionary!=frozen.chains[i].dictionary
                    ||rebuilt.chains[i].record!=frozen.chains[i].record
                    ||rebuilt.chains[i].references!=frozen.chains[i].references)return false;
                for(std::size_t n=0;n<a.references.size();++n)
                    if(a.references[n].field.code!=b.references[n].field.code
                        ||a.references[n].value!=b.references[n].value)return false;
            }
        }
        if(!cData->hasNamedObjectDictionary || cData->namedObjectDictionary.handle!=frozen.root)return false;
        if(inspectOutput && (!dxfW || !m_dxfLayerMaterialState.plotObjectsInspected))return false;
        for(std::size_t i=0;i<frozen.chains.size();++i) {
            const auto& source=frozen.source.chains[i];const auto& alias=frozen.chains[i];
            unsigned roots=0u;
            for(const auto& entry:cData->namedObjectDictionary.m_entries)
                if(entry.m_name==source.dictionaryKey) {
                    if(++roots!=1u || entry.m_handle!=alias.dictionary
                        ||static_cast<int>(entry.m_dxfHandleCode)!=source.rootEntry.code)return false;
                }
            if(roots!=1u)return false;
            const DRW_Dictionary* dictionary=nullptr;
            for(const auto& item:cData->dictionaries)if(item.handle==alias.dictionary) {
                if(dictionary)return false;
                dictionary=&item;
            }
            if(!dictionary || dictionary->parentHandle!=frozen.root)return false;
            unsigned entries=0u;
            for(const auto& entry:dictionary->m_entries)if(entry.m_name==source.recordKey) {
                if(++entries!=1u || entry.m_handle!=alias.record
                    ||static_cast<int>(entry.m_dxfHandleCode)!=source.dictionaryEntry.code)return false;
            }
            if(entries!=1u)return false;
            const DRW_XRecord* record=nullptr;
            for(const auto& item:cData->xRecords)if(item.handle==alias.record) {
                if(record)return false;
                record=&item;
            }
            if(!record || record->parentHandle!=alias.dictionary)return false;
            if(source.references.empty() || source.references.size()!=alias.references.size())return false;
            std::size_t references=0u;
            for(const auto& item:record->m_dataEntries)if(item.code()>=320 && item.code()<=369) {
                std::uint64_t value=0u;
                if(references>=source.references.size() || item.code()!=source.references[references].field.code
                    || !dx_standard_output::handleValue(item,value)
                    ||value!=alias.references[references])return false;
                ++references;
            }
            if(references!=source.references.size())return false;
            if(inspectOutput) {
                const auto root=dxfW->remapHandle(frozen.root);
                const auto child=dxfW->remapHandle(alias.dictionary);
                const auto xrecord=dxfW->remapHandle(alias.record);
                if(!root||!child||!xrecord
                    ||dxfW->dxfWriteRecordHandleCount(root)!=1u
                    ||dxfW->dxfWriteRecordHandleCount(child)!=1u
                    ||dxfW->dxfWriteRecordHandleCount(xrecord)!=1u
                    ||!dxfW->dxfWriteRecordHasIdentity(root,"DICTIONARY","OBJECTS")
                    ||!dxfW->dxfWriteRecordHasIdentity(child,"DICTIONARY","OBJECTS")
                    ||!dxfW->dxfWriteRecordHasOwner(child,root)
                    ||!dxfW->dxfWriteRecordHasIdentity(xrecord,"XRECORD","OBJECTS")
                    ||!dxfW->dxfWriteRecordHasOwner(xrecord,child))return false;
            }
        }
        return true;
    }catch(...){return false;}
}

bool dx_iface::hasUnchangedDxfAuditedDefaultPlot() const noexcept {
    const auto& state=m_dxfLayerMaterialState;
    try {
        if (!state.auditedDefaultPlotSource || !state.plotActive
            || !state.defaultPlotSourceActive || !state.active || !cData
            || cData!=state.owner || cData->sourceFormat!=dx_source_format::DXF
            || cData->sourceVersion!=DRW::AC1027 || state.version!=DRW::AC1027
            || cData->importGeneration!=state.generation
            || cData->layers.size()<2u || cData->layers.size()>64u
            || cData->layers.size()!=state.rows.size()
            || cData->dictionaries.size()>64u
            || cData->dictionaryWithDefaults.size()!=1u
            || cData->rawDictionaryWithDefaults.size()!=1u
            || cData->rawPlaceholders.size()!=1u || !cData->placeholders.empty()
            || !cData->hasSingleSuccessfulDictionaryDefaultImport()
            || !hasUnchangedDxfMaterialSources() || !hasUnchangedDxfLayerMaterials()) return false;
        const auto& capture=cData->m_tableDxfSource;
        const auto plot=plotStyleSourceReport(*cData);
        const auto resources=resourceOriginReport(*cData);
        const auto& audit=capture.plotSourceAudit;
        if (!plot.originalSourcesMatched || resources.state!=ResourceOriginState::OriginsBound
            || !audit || !audit->root || !audit->root->input
            || !audit->root->originBound || !audit->root->bodyMatched
            || !audit->root->stateComplete || !audit->root->input->model
            || !audit->root->input->raw || audit->records.size()!=2u
            || audit->namedTargets!=1u || audit->plotTargets.size()!=1u
            || audit->dictionary!=state.plotOwner || audit->defaultTarget!=state.plotTarget
            || !audit->plotTargets.count(state.plotTarget)
            || state.plotOwner!=state.defaultPlotDictionarySource
            || state.plotTarget!=state.defaultPlotPlaceholderSource
            || !state.plotTarget || state.plotTarget==DRW::NoHandle) return false;
        const auto* root=dynamic_cast<const DRW_Dictionary*>(audit->root->input->model.get());
        if (!root || root->parentHandle || root->m_entries.empty() || root->m_entries.size()>16u
            || !cData->hasNamedObjectDictionary
            || !repeatDictionarySource(*audit->root->input->raw,*root,true)
            || !mlineDictionaryKeysEqual(*root,cData->namedObjectDictionary,{},DRW::AC1027)) return false;
        std::unordered_set<std::uint32_t> targets;
        unsigned plotRoots=0u;
        std::size_t childEntries=0u;
        for (const auto& entry:root->m_entries) {
            if (!entry.m_handle || entry.m_handle==DRW::NoHandle
                || !targets.insert(entry.m_handle).second) return false;
            if (entry.m_name=="ACAD_PLOTSTYLENAME") {
                if (entry.m_handle!=state.plotOwner || ++plotRoots!=1u) return false;
                continue;
            }
            const auto original=capture.structuralAudits.find(entry.m_handle);
            if (original==capture.structuralAudits.end() || !original->second
                || !original->second->input || !original->second->input->model
                || !original->second->input->raw
                || !original->second->originBound || !original->second->bodyMatched
                || !original->second->stateComplete) return false;
            const auto* source=dynamic_cast<const DRW_Dictionary*>(original->second->input->model.get());
            const DRW_Dictionary* live=nullptr;
            for (const auto& dictionary:cData->dictionaries) if (dictionary.handle==entry.m_handle) {
                if (live) return false;
                live=&dictionary;
            }
            if (!source || !live || source->parentHandle!=root->handle
                || source->m_entries.size()>256u-childEntries
                || !repeatDictionarySource(*original->second->input->raw,*source,true)
                || !mlineDictionaryKeysEqual(*source,*live,{},DRW::AC1027)) return false;
            childEntries+=source->m_entries.size();
        }
        if (plotRoots!=1u) return false;
        const auto dictionary=audit->records.find(state.plotOwner);
        const auto placeholder=audit->records.find(state.plotTarget);
        if (dictionary==audit->records.end() || placeholder==audit->records.end()
            || !dictionary->second || !placeholder->second
            || !dictionary->second->input || !placeholder->second->input
            || !dictionary->second->input->model || !dictionary->second->input->raw
            || !placeholder->second->input->raw) return false;
        const auto& sourceDictionary=*dictionary->second->input->model;
        const auto& rawDictionary=*dictionary->second->input->raw;
        const auto& rawPlaceholder=*placeholder->second->input->raw;
        const auto number=[](const DRW_Variant& group,int code,std::uint32_t expected) {
            std::uint64_t value=0u;
            return group.code()==code && dx_standard_output::handleValue(group,value) && value==expected;
        };
        const auto text=[](const DRW_Variant& group,int code,std::string_view expected) {
            return group.code()==code && group.type()==DRW_Variant::STRING
                && group.c_str()!=nullptr && std::string_view(group.c_str())==expected;
        };
        if (sourceDictionary.handle!=state.plotOwner || sourceDictionary.parentHandle!=root->handle
            || state.plotOwner==root->handle || state.plotTarget==root->handle
            || state.plotOwner==state.plotTarget
            || sourceDictionary.hardOwner!=0 || sourceDictionary.cloning!=1
            || sourceDictionary.m_entries.size()!=1u || sourceDictionary.m_entries.front().m_name!="Normal"
            || sourceDictionary.m_entries.front().m_handle!=state.plotTarget
            || sourceDictionary.m_entries.front().m_dxfHandleCode!=DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            || sourceDictionary.m_defaultEntryHandle!=state.plotTarget
            || !sourceDictionary.hasCompleteDxfPayload() || !sourceDictionary.extData.empty()
            || !sourceDictionary.appData.empty() || !sourceDictionary.reactorHandles.empty()
            || sourceDictionary.xDictHandle || rawDictionary.name!="ACDBDICTIONARYWDFLT"
            || rawDictionary.groups.size()!=8u || rawPlaceholder.name!="ACDBPLACEHOLDER"
            || rawPlaceholder.groups.size()!=2u || rawPlaceholder.handle!=state.plotTarget
            || rawPlaceholder.parentHandle!=state.plotOwner
            || !number(rawDictionary.groups[0],5,state.plotOwner)
            || !number(rawDictionary.groups[1],330,root->handle)
            || !text(rawDictionary.groups[2],100,"AcDbDictionary")
            || rawDictionary.groups[3].code()!=281
            || rawDictionary.groups[3].type()!=DRW_Variant::INTEGER
            || rawDictionary.groups[3].i_val()!=1
            || !text(rawDictionary.groups[4],3,"Normal")
            || !number(rawDictionary.groups[5],350,state.plotTarget)
            || !text(rawDictionary.groups[6],100,"AcDbDictionaryWithDefault")
            || !number(rawDictionary.groups[7],340,state.plotTarget)
            || !number(rawPlaceholder.groups[0],5,state.plotTarget)
            || !number(rawPlaceholder.groups[1],330,state.plotOwner)
            || !plotSourceModelsEqual(sourceDictionary,cData->dictionaryWithDefaults.front(),DRW::AC1027)
            || !retainedRawDxfObjectsEqual(rawDictionary,cData->rawDictionaryWithDefaults.front())
            || !retainedRawDxfObjectsEqual(rawPlaceholder,cData->rawPlaceholders.front())) return false;
        std::unordered_set<std::uint32_t> layerHandles;
        for (const auto& layer:cData->layers) {
            if (!layer.handle || layer.handle==DRW::NoHandle
                || !layerHandles.insert(layer.handle).second) return false;
            const auto found=capture.resourceOriginAudits.find(layer.handle);
            if (found==capture.resourceOriginAudits.end() || !found->second || !found->second->input
                || !found->second->originBound || !found->second->bodyMatched || !found->second->stateComplete) return false;
            const auto* source=dynamic_cast<const DRW_Layer*>(found->second->input->sourceModel.get());
            std::uint32_t target=0u;bool present=false;
            if (!source || !layerSourceEqual(*source,layer,DRW::AC1027)
                || !layer.getDxfPlotStyleHandle(target,present) || !present || target!=state.plotTarget) return false;
        }
        return true;
    } catch (...) {return false;}
}

bool dx_iface::prepareDxfLayerPlot(DRW::Version version, bool strict) noexcept {
    auto& state = m_dxfLayerMaterialState;
    if (!strict || !cData) return true;
    if (cData->sourceFormat == dx_source_format::DWG) {
        // AC1021 DWG stores the default plot style as a real handle to the
        // Normal placeholder. Bind only that already-qualified physical
        // dictionary/default pair so LAYER group 390 reaches the emitted
        // placeholder instead of being mistaken for an unrelated style.
        if (cData->sourceVersion == DRW::AC1021
            && version == DRW::AC1021
            && m_dwgDictionaryDefaultOutputSources.size() == 1u
            && hasUnchangedDwgDictionaryDefaultOutputSources()) {
            const auto& proof =
                m_dwgDictionaryDefaultOutputSources.begin()->second;
            bool referencesDefault = false;
            for (const DRW_Layer& layer : cData->layers) {
                std::uint32_t target = 0u;
                bool present = false;
                if (!layer.getDxfPlotStyleHandle(target, present))
                    return false;
                referencesDefault = referencesDefault
                    || (present && target == proof.placeholder.handle);
            }
            if (referencesDefault) {
                state.defaultPlotSourceActive = true;
                state.defaultPlotDictionarySource =
                    proof.dictionary.handle;
                state.defaultPlotPlaceholderSource =
                    proof.placeholder.handle;
            }
        }
        return true;
    }
    if (cData->sourceFormat != dx_source_format::DXF) return true;
    try {
        // Admit the exact generated, source-bound default plot graph only to
        // the checked target versions. Unrelated drawings keep their path.
        if (cData->sourceVersion>=DRW::AC1015 && cData->sourceVersion<=DRW::AC1032
            &&version>=DRW::AC1015 && version<=DRW::AC1032 && version!=cData->sourceVersion) {
            const auto source=plotStyleSourceReport(*cData);
            const bool hasPlotGraph=source.records || !cData->dictionaryWithDefaults.empty()
                || !cData->rawDictionaryWithDefaults.empty() || !cData->rawPlaceholders.empty()
                || !cData->placeholders.empty() || (cData->hasNamedObjectDictionary
                    &&std::any_of(cData->namedObjectDictionary.m_entries.begin(),cData->namedObjectDictionary.m_entries.end(),
                        [](const auto& entry){return asciiIdentifierEquals(entry.m_name,"ACAD_PLOTSTYLENAME");}));
            if(hasPlotGraph) {
                const bool multipleNullLayers=cData->sourceVersion>=DRW::AC1015&&cData->sourceVersion<=DRW::AC1032
                    &&version>=DRW::AC1015&&version<=DRW::AC1032&&version!=cData->sourceVersion
                    &&hasLegacyNullPlotLayerProfile(*cData);
                if(!source.originalSourcesMatched || !source.legacyClassRowsMatched || !source.legacyLiveClassesMatched
                    || !source.legacyBodiesMatched || !source.legacyLiveBodiesMatched
                    || (!multipleNullLayers&&(!source.legacyLayerMatched || !source.legacyLiveLayerMatched)))
                    return false;
                state.legacyPlotCrossVersion=true;state.legacyMultipleNullLayers=multipleNullLayers;
                state.legacyPlotTargetVersion=version;state.defaultPlotSourceActive=true;
                state.defaultPlotDictionarySource=0xEu;state.defaultPlotPlaceholderSource=0xFu;return true;
            }
        }
        // A layer group-390 value of F is the DXF null/default plot-style
        // reference. If every imported layer uses that value, preserve the
        // references as an exact default-only source profile. The associated
        // ACAD_PLOTSTYLENAME DICTIONARYWDFLT and placeholder must still close
        // through the NOD and agree on both its named and default target.
        // This bypasses only the explicit per-layer plot-style source audit;
        // it does not waive the generic dictionary graph or output bindings.
        const auto hasExactDefaultOnlyPlotStyleGraph = [&]() {
            if (cData->sourceVersion != DRW::AC1021
                || version != DRW::AC1021 || cData->layers.empty()
                || !cData->hasNamedObjectDictionary
                || cData->dictionaryWithDefaults.size() != 1u
                || cData->rawDictionaryWithDefaults.size() != 1u
                || cData->rawPlaceholders.size() != 1u
                || !cData->placeholders.empty()
                || !cData->hasSingleSuccessfulDictionaryDefaultImport()
                || m_extensionDictionaryWithDefaultHandles.size() != 1u
                || m_extensionPlaceholderHandles.size() != 1u)
                return false;
            for (const DRW_Layer& layer : cData->layers) {
                std::uint32_t target = 0u;
                const std::string& text = layer.handlePlotS;
                const auto parsed = std::from_chars(
                    text.data(), text.data() + text.size(), target, 16);
                if (text.empty() || parsed.ec != std::errc{}
                    || parsed.ptr != text.data() + text.size()
                    || target != 0xFu)
                    return false;
            }
            const DRW_Dictionary::Entry* rootEntry = nullptr;
            std::size_t rootMatches = 0u;
            for (const DRW_Dictionary::Entry& entry :
                 cData->namedObjectDictionary.m_entries) {
                if (!asciiIdentifierEquals(
                        entry.m_name, "ACAD_PLOTSTYLENAME"))
                    continue;
                rootEntry = &entry;
                ++rootMatches;
            }
            const DRW_DictionaryWithDefault& dictionary =
                cData->dictionaryWithDefaults.front();
            const DRW_RawDxfObject& rawDictionary =
                cData->rawDictionaryWithDefaults.front();
            const DRW_RawDxfObject& rawPlaceholder =
                cData->rawPlaceholders.front();
            const auto rawString = [](const DRW_Variant& group, int code,
                                      std::string_view expected) {
                return group.code() == code
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr
                    && std::string_view(group.c_str()) == expected;
            };
            const auto rawInteger = [](const DRW_Variant& group, int code,
                                       std::int32_t expected) {
                return group.code() == code
                    && group.type() == DRW_Variant::INTEGER
                    && group.i_val() == expected;
            };
            const auto rawHandle = [](const DRW_Variant& group, int code,
                                      std::uint32_t expected) {
                if (group.code() != code
                    || group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr)
                    return false;
                const std::string_view text(group.c_str());
                std::uint32_t parsedHandle = 0u;
                const auto parsed = std::from_chars(
                    text.data(), text.data() + text.size(), parsedHandle, 16);
                return !text.empty() && parsed.ec == std::errc{}
                    && parsed.ptr == text.data() + text.size()
                    && parsedHandle == expected;
            };
            // This selected AC1021 source profile may retain its single
            // source-bound NOD reactor. Keep the application group exact and
            // normalize only its three framing groups before checking the
            // typed DICTIONARYWDFLT payload below.
            const bool hasNodReactor =
                (rawDictionary.groups.size() == 11u
                 || rawDictionary.groups.size() == 12u)
                && rawString(rawDictionary.groups[1], 102,
                             "{ACAD_REACTORS")
                && rawHandle(rawDictionary.groups[2], 330,
                             cData->namedObjectDictionary.handle)
                && rawString(rawDictionary.groups[3], 102, "}")
                && dictionary.reactorHandles
                    == std::vector<std::uint32_t>{
                        cData->namedObjectDictionary.handle};
            const std::size_t reactorFramingGroups =
                hasNodReactor ? 3u : 0u;
            const std::size_t normalizedGroupCount =
                rawDictionary.groups.size() - reactorFramingGroups;
            const auto rawGroup = [&](std::size_t index)
                    -> const DRW_Variant& {
                return rawDictionary.groups[
                    index + (hasNodReactor && index != 0u
                                 ? reactorFramingGroups : 0u)];
            };
            const auto hasExactNodReactorAppData = [&]() {
                if (!hasNodReactor)
                    return dictionary.appData.empty();
                if (dictionary.appData.size() != 1u)
                    return false;
                const auto& group = dictionary.appData.front();
                if (group.size() != 3u)
                    return false;
                auto field = group.begin();
                // parseDxfGroups stores the application-group opener without
                // its leading brace; the raw object preserves the brace.
                if (!rawString(*field, 102, "ACAD_REACTORS"))
                    return false;
                ++field;
                if (!rawHandle(*field, 330,
                               cData->namedObjectDictionary.handle))
                    return false;
                ++field;
                return rawString(*field, 102, "}");
            };
            // Only normalize group 280 when the imported value is exactly the
            // default soft-owner value and every other source field is covered
            // by the typed writer. Unknown groups, XDATA and xdicts remain
            // outside this adapter profile.
            // The typed writer omits group 280 when hardOwner is its default
            // zero. Accept that form as well as an explicit zero, while still
            // requiring the exact remaining source projection.
            const bool explicitHardOwner = normalizedGroupCount == 9u;
            const std::size_t shift = explicitHardOwner ? 1u : 0u;
            const bool conformantTypedProjection =
                (normalizedGroupCount == 8u || explicitHardOwner)
                && (!hasNodReactor
                    ? (rawDictionary.groups.size() == 8u
                       || rawDictionary.groups.size() == 9u)
                    : (rawDictionary.groups.size() == 11u
                       || rawDictionary.groups.size() == 12u))
                && rawHandle(rawGroup(0u), 5, dictionary.handle)
                && rawHandle(rawGroup(1u), 330,
                             cData->namedObjectDictionary.handle)
                && rawString(rawGroup(2u), 100, "AcDbDictionary")
                && (!explicitHardOwner
                    || rawInteger(rawGroup(3u), 280, 0))
                && rawInteger(rawGroup(3u + shift), 281,
                              dictionary.cloning)
                && rawString(rawGroup(4u + shift), 3, "Normal")
                && rawHandle(rawGroup(5u + shift), 350, 0xFu)
                && rawString(rawGroup(6u + shift), 100,
                             "AcDbDictionaryWithDefault")
                && rawHandle(rawGroup(7u + shift), 340, 0xFu)
                && dictionary.hardOwner == 0
                && dictionary.extData.empty()
                && hasExactNodReactorAppData()
                && (hasNodReactor || dictionary.reactorHandles.empty())
                && dictionary.xDictHandle == 0u;
            if (rootMatches != 1u || rootEntry == nullptr
                || rootEntry->m_handle != dictionary.handle
                || dictionary.handle == 0u
                || dictionary.handle == DRW::NoHandle
                || dictionary.parentHandle
                    != cData->namedObjectDictionary.handle
                || !dictionary.hasCompleteDxfPayload()
                || !conformantTypedProjection
                || m_extensionDictionaryWithDefaultHandles.front()
                    != dictionary.handle
                || m_extensionPlaceholderHandles.front() != 0xFu
                || dictionary.m_defaultEntryHandle != 0xFu
                || dictionary.m_entries.size() != 1u
                || dictionary.m_entries.front().m_name != "Normal"
                || dictionary.m_entries.front().m_handle != 0xFu
                || (hasNodReactor
                    && (dictionary.reactorHandles.size() != 1u
                        || dictionary.reactorHandles.front()
                            != cData->namedObjectDictionary.handle))
                || (!asciiIdentifierEquals(
                        rawDictionary.name, "DICTIONARYWDFLT")
                    && !asciiIdentifierEquals(
                        rawDictionary.name, "ACDBDICTIONARYWDFLT"))
                || rawDictionary.handle != dictionary.handle
                || rawDictionary.parentHandle
                    != cData->namedObjectDictionary.handle
                || rawPlaceholder.name != "ACDBPLACEHOLDER"
                || rawPlaceholder.handle != 0xFu
                || rawPlaceholder.parentHandle != dictionary.handle)
                return false;
            state.defaultPlotSourceActive = true;
            state.defaultPlotDictionarySource = dictionary.handle;
            state.defaultPlotPlaceholderSource = rawPlaceholder.handle;
            return true;
        };
        if (hasExactDefaultOnlyPlotStyleGraph())
            return true;

        // Do not let an AC1021 source that resembles the default-only graph
        // fall through to the generic raw-object path when a field or edge is
        // outside the profile above. That would bypass the explicit source
        // graph contract and could silently retain a nonconformant record.
        if (cData->sourceVersion == DRW::AC1021
            && version == DRW::AC1021) {
            bool referencesDefault = false;
            for (const DRW_Layer& layer : cData->layers) {
                std::uint32_t target = 0u;
                const std::string& text = layer.handlePlotS;
                const auto parsed = std::from_chars(
                    text.data(), text.data() + text.size(), target, 16);
                if (!text.empty() && parsed.ec == std::errc{}
                    && parsed.ptr == text.data() + text.size()
                    && target == 0xFu) {
                    referencesDefault = true;
                    break;
                }
            }
            bool hasPlotStyleRoot = false;
            for (const DRW_Dictionary::Entry& entry :
                 cData->namedObjectDictionary.m_entries) {
                if (asciiIdentifierEquals(
                        entry.m_name, "ACAD_PLOTSTYLENAME")) {
                    hasPlotStyleRoot = true;
                    break;
                }
            }
            const bool hasPlotStyleGraph =
                !cData->dictionaryWithDefaults.empty()
                || !cData->rawDictionaryWithDefaults.empty()
                || !cData->rawPlaceholders.empty() || hasPlotStyleRoot;
            if (referencesDefault && hasPlotStyleGraph)
                return false;
        }

        // Multiple AC1027 layers may share one source-bound default plot
        // placeholder. Admit only the exact immutable graph checked below;
        // the existing staged TABLES/OBJECTS and finalization checks remain
        // mandatory for every selected row and target.
        if (cData->sourceVersion==DRW::AC1027 && version==DRW::AC1027
            && cData->layers.size()>1u && state.active
            && !cData->rawDictionaryWithDefaults.empty()) {
            bool referenced=false;
            for (const auto& layer:cData->layers) {
                std::uint32_t target=0u;bool present=false;
                if (!layer.getDxfPlotStyleHandle(target,present)) return false;
                referenced=referenced||(present && target!=0u);
            }
            if (referenced) {
                const auto& audit=cData->m_tableDxfSource.plotSourceAudit;
                if (!audit || !audit->dictionary || !audit->defaultTarget) return false;
                state.plotActive=true;
                state.auditedDefaultPlotSource=true;
                state.plotOwner=audit->dictionary;
                state.plotTarget=audit->defaultTarget;
                state.defaultPlotSourceActive=true;
                state.defaultPlotDictionarySource=audit->dictionary;
                state.defaultPlotPlaceholderSource=audit->defaultTarget;
                return hasUnchangedDxfAuditedDefaultPlot();
            }
        }

        std::uint32_t selected = 0u; unsigned relevant = 0u;
        for (const auto& layer : cData->layers) {
            if (layer.handlePlotS.empty()) continue;
            std::uint32_t target = 0u;
            const auto& text = layer.handlePlotS;
            const auto parsed = std::from_chars(text.data(), text.data() + text.size(), target, 16);
            if (text.size() > 8u || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
                return false;
            // An explicit null handle is preserved by the LAYER writer and
            // does not name a plot-style object that needs graph closure.
            if (target == 0u) continue;
            if (target == 0xFu && (!state.active || cData->rawDictionaryWithDefaults.empty())) continue;
            selected = target; ++relevant;
        }
        if (!relevant) return true;
        if (relevant != 1u || cData->layers.size() != 1u || !state.active
            || cData->sourceVersion != DRW::AC1027 || version != DRW::AC1027) return false;
        const auto& audit = cData->m_tableDxfSource.plotSourceAudit;
        if (!audit || audit->defaultTarget != selected || !audit->dictionary) return false;
        state.plotActive = true; state.plotTarget = selected; state.plotOwner = audit->dictionary;
        return hasUnchangedDxfLayerPlot();
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedDxfLayerPlot() const noexcept {
    const auto& state = m_dxfLayerMaterialState;
    if (!state.plotActive) return true;
    if (state.auditedDefaultPlotSource) return hasUnchangedDxfAuditedDefaultPlot();
    try {
        if (!cData || cData != state.owner || cData->sourceFormat != dx_source_format::DXF
            || cData->sourceVersion != DRW::AC1027 || cData->importGeneration != state.generation
            || cData->layers.size() != 1u || cData->dictionaryWithDefaults.size() != 1u
            || cData->rawDictionaryWithDefaults.size() != 1u || cData->rawPlaceholders.size() != 1u)
            return false;
        const auto& capture = cData->m_tableDxfSource;
        if(m_dxfMaterialWriteSources.size()!=3u)return false;
        for(const auto& material:m_dxfMaterialWriteSources) {
            if(!material.baseline || !repeatMaterialSource(material.raw)
                || !retainedRawDxfObjectsEqual(material.raw,*material.baseline))return false;
            DRW_Material original;
            if(!dx_material_body::decode(*material.baseline,original,!material.baseline->hasRawValues)
                ||!dxfMaterial::sameState(original,material.common)
                ||!standardDwgCommonEqual(original,material.common,DRW::AC1027))return false;
        }
        if (!capture.repeatClassValid || capture.repeatClassCount!=3u
            || !std::all_of(capture.repeatClassSeen.begin(),capture.repeatClassSeen.end(),[](bool x){return x;})
            || cData->dxfClasses.size()!=3u) return false;
        const char* classNames[]={"MATERIAL","ACDBDICTIONARYWDFLT","ACDBPLACEHOLDER"};
        const int classCounts[]={3,1,1};
        for(unsigned i=0;i<3u;++i) {
            const DRW_Class* live=nullptr;
            for(const auto& cls:cData->dxfClasses) if(cls.recName==classNames[i]) {if(live)return false;live=&cls;}
            DRW_Class canonical;
            if(!live || !dxfRW::dxfClassForRecordName(classNames[i],canonical)
                ||live->className!=canonical.className||live->appName!=canonical.appName
                ||live->proxyFlag!=canonical.proxyFlag||live->entityFlag!=canonical.entityFlag
                ||live->wasaProxyFlag!=0||live->instanceCount!=classCounts[i])return false;
        }
        const auto plot = plotStyleSourceReport(*cData);
        const auto resources = resourceOriginReport(*cData);
        const auto& a = capture.plotSourceAudit;
        if (!plot.originalSourcesMatched || resources.state != ResourceOriginState::OriginsBound
            || !a || !a->root || !a->root->input || !a->root->input->model
            || a->dictionary != state.plotOwner || a->defaultTarget != state.plotTarget
            || a->plotTargets.size() != 1u || !a->plotTargets.count(state.plotTarget)) return false;
        const auto& layer = cData->layers.front();
        const auto layerAudit = capture.resourceOriginAudits.find(layer.handle);
        if (layerAudit == capture.resourceOriginAudits.end() || !layerAudit->second || !layerAudit->second->input
            || !layerAudit->second->originBound || !layerAudit->second->bodyMatched || !layerAudit->second->stateComplete)
            return false;
        const auto* originalLayer = dynamic_cast<const DRW_Layer*>(layerAudit->second->input->sourceModel.get());
        if (!originalLayer || !layerSourceEqual(*originalLayer, layer, DRW::AC1027)) return false;
        std::uint32_t target=0u; const auto& text=layer.handlePlotS;
        const auto parsed=std::from_chars(text.data(), text.data()+text.size(), target, 16);
        if (parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size() || target!=state.plotTarget) return false;
        const auto dictionary = a->records.find(state.plotOwner), placeholder = a->records.find(state.plotTarget);
        if (dictionary==a->records.end() || placeholder==a->records.end() || !dictionary->second || !placeholder->second
            || !dictionary->second->input || !placeholder->second->input || !dictionary->second->input->model
            || !dictionary->second->input->raw || !placeholder->second->input->raw) return false;
        const auto& liveDict=cData->dictionaryWithDefaults.front();
        if(dictionary->second->input->raw->name!="ACDBDICTIONARYWDFLT"
            || std::any_of(dictionary->second->input->raw->groups.begin(),dictionary->second->input->raw->groups.end(),
                [](const DRW_Variant& group){return group.code()==280;}))return false;
        if (!plotSourceModelsEqual(*dictionary->second->input->model,liveDict,DRW::AC1027)
            || !retainedRawDxfObjectsEqual(*dictionary->second->input->raw,cData->rawDictionaryWithDefaults.front())
            || !retainedRawDxfObjectsEqual(*placeholder->second->input->raw,cData->rawPlaceholders.front())) return false;
        const auto* root=dynamic_cast<const DRW_Dictionary*>(a->root->input->model.get());
        if (!root || !a->root->input->raw || !repeatDictionarySource(*a->root->input->raw,*root)
            || !cData->hasNamedObjectDictionary || root->parentHandle || root->m_entries.size()!=3u
            || !mlineDictionaryKeysEqual(*root,cData->namedObjectDictionary,{},DRW::AC1027)) return false;
        std::uint32_t group=0u,materials=0u; unsigned foundPlot=0u;
        for(const auto& entry:root->m_entries) {
            if(entry.m_name=="ACAD_GROUP"&&!group)group=entry.m_handle;
            else if(entry.m_name=="ACAD_MATERIAL"&&!materials)materials=entry.m_handle;
            else if(entry.m_name=="ACAD_PLOTSTYLENAME"&&entry.m_handle==state.plotOwner)++foundPlot;
            else return false;
        }
        if(!group || !materials || foundPlot!=1u || group==materials || group==state.plotOwner || materials==state.plotOwner)return false;
        for(auto handle:{group,materials}) {
            const auto source=capture.structuralAudits.find(handle);
            if(source==capture.structuralAudits.end()||!source->second||!source->second->input
                ||!source->second->input->model||!source->second->input->raw
                ||!source->second->originBound||!source->second->bodyMatched||!source->second->stateComplete) return false;
            const auto* original=dynamic_cast<const DRW_Dictionary*>(source->second->input->model.get());
            if(!original || original->parentHandle!=root->handle || !repeatDictionarySource(*source->second->input->raw,*original)
                ||original->m_entries.size()!=(handle==group?0u:3u))return false;
            const DRW_Dictionary* live=nullptr;
            for(const auto& item:cData->dictionaries)if(item.handle==handle){if(live)return false;live=&item;}
            if(!live||!mlineDictionaryKeysEqual(*original,*live,{},DRW::AC1027))return false;
        }
        return true;
    } catch (...) { return false; }
}

#line 1 "dwg2dxf/dx_iface/part_36.inc"
/******************************************************************************
**  dwg2dxf - Program to convert dwg/dxf to dxf(ascii & binary)              **
**                                                                           **
**  Copyright (C) 2015 José F. Soriano, rallazz@gmail.com                    **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include <iostream>
#include <algorithm>
#include <charconv>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include "../dx_iface.h"
#include "../dx_partial_dwg_integrity.h"
#include "intern/dwgreader.h"
#include "intern/dwg_table_model.h"
#include "../dwg_table_projection_ac1018_candidate.h"
#include "../dx_ac1024_byblock_material_wire.h"
#include "../dx_ac1024_material_eed_wire.h"
#include "../dx_ac1024_aerial_appid_wire.h"
#include "../dx_ac1024_aerial_tile_wire.h"
#include "../dx_ac1024_mechanical_tile_wire.h"
#include "../dx_ac1024_aerial_fbxasset_wire.h"
#include "../dx_ac1024_aerial_advmaterial_wire.h"
#include "../dx_ac1014_dictionaryvar_wire.h"
#include "../dx_legacy_mlinestyle_wire.h"
#include "../dx_ac1021_dictionaryvar_wire.h"
#include "../dx_ac1024_dictionaryvar_wire.h"
#include "../dx_current_tablestyle_reference.h"
#include "../dx_ac1024_mentalray_wire.h"
#include "../dx_ac1024_mleaderstyle_wire.h"
#include "../dx_ac1024_mlinestyle_wire.h"
#include "../dx_ac1024_renderglobal_wire.h"
#include "../dx_ac1024_tablestyle_wire.h"
#include "../dx_ac1024_visualstyle_wire.h"
#include "../dx_ac1027_plotstyle_wire.h"
#include "../dx_ac1027_material_wire.h"
#include "../dx_ac1027_layer_wire.h"
#include "../dx_wide_dictionary_source.h"
#include "../dx_raster_dwg_wire.h"
#include "../dx_layerstates_dwg_wire.h"
#include "../dx_mline_dictionary_source_live.h"
#include "../dx_sunstudy_dxf_profile.h"
#include "../dx_mline_layer_source_live.h"
#include "intern/dwg_ac1024_oda_line_source.h"
#include "../dx_mline_ltype_source_live.h"
#include "../dx_legacy_blockref_source_relation.h"
#include "../dx_layout_associations.h"
#include "../dx_legacy_layout_wire.h"
#include "../dx_legacy_block_record_wire.h"
#include "../dx_standard_output.h"
#include "../dx_material_body.h"
#include "../dx_legacy_identity_join.h"
#include "../dx_legacy_attribute_compound_join.h"
#include "../dx_raster_output.h"
#include "../dx_symbol_output.h"
#include "../dx_symbol_name_key.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/drw_dbg.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/sabheader.h"
#include "intern/dwgreader.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfmleadercolor.h"
bool dx_iface::inspectDxfLayerPlotObjects(const dxfRW::DxfObjectsWriteView& view) noexcept {
    auto& state=m_dxfLayerMaterialState;
    if(!state.plotActive)return true;
    if(!hasUnchangedDxfLayerPlot()||state.plotObjectsInspected||!dxfW||!cData
       ||view.version!=DRW::AC1027)return false;
    try {
        const auto root=dxfW->remapHandle(cData->namedObjectDictionary.handle);
        const auto dictionary=dxfW->remapHandle(state.plotOwner);
        const auto target=dxfW->remapHandle(state.plotTarget);
        if(!root||!dictionary||!target||root==dictionary||root==target||dictionary==target)return false;
        if (state.auditedDefaultPlotSource) {
            if (view.bytes.size()>8u*1024u*1024u
                || view.compatibilityProfile != dxfW->dxfCompatibilityProfile()
                || !hasUnchangedXrecordWriteSources()) return false;
            const auto& capture=cData->m_tableDxfSource;
            if (!capture.identityInput || !capture.identityInput->source
                || !capture.identityAudit) return false;
            const auto& physical=capture.identityInput->source->records;
            std::vector<dxfRW::DxfDictionaryOutputExpectation> entries;
            std::map<std::uint32_t,const DRW_XRecord*> xrecords;
            std::map<std::uint32_t,std::string> leaves;
            std::map<std::uint32_t,const DRW_TableEntry*> leafModels;
            std::unordered_set<std::uint32_t> wanted;
            for (const auto& rootEntry:cData->namedObjectDictionary.m_entries) {
                if (rootEntry.m_handle==state.plotOwner) continue;
                for (const auto& childDictionary:cData->dictionaries)
                    if (childDictionary.handle==rootEntry.m_handle)
                        for (const auto& child:childDictionary.m_entries)
                            if (!wanted.insert(child.m_handle).second) return false;
            }
            struct LeafModel { const DRW_TableEntry* value; std::string_view type; };
            std::unordered_map<std::uint32_t,LeafModel> models;
            const auto collect=[&](const auto& values,std::string_view type) {
                for (const auto& value:values)
                    if (wanted.count(value.handle)
                        && !models.emplace(value.handle,LeafModel{&value,type}).second) return false;
                return true;
            };
            if (!collect(cData->layouts,"LAYOUT") || !collect(cData->materials,"MATERIAL")
                || !collect(cData->mLeaderStyles,"MLEADERSTYLE")
                || !collect(cData->mLineStyles,"MLINESTYLE")
                || !collect(cData->dictionaryVars,"DICTIONARYVAR")
                || !collect(cData->xRecords,"XRECORD")) return false;
            std::unordered_map<std::uint32_t,const DRW_XRecord*> frozenXrecords;
            for (const auto& value:m_xrecordWriteSources)
                if (wanted.count(value.handle)
                    && !frozenXrecords.emplace(value.handle,&value).second) return false;
            const auto rootCount = cData->namedObjectDictionary.m_entries.size();
            entries.reserve(rootCount);
            std::vector<dx_standard_output::DictionaryOutputView> dictionaries;
            std::vector<std::vector<dxfRW::DxfDictionaryOutputExpectation>> childEntries;
            dictionaries.reserve(rootCount);
            // The plan borrows these list objects, at most one per root entry.
            childEntries.reserve(rootCount);
            for (const auto& entry:cData->namedObjectDictionary.m_entries) {
                const auto emitted=dxfW->remapHandle(entry.m_handle);
                const char* type=entry.m_handle==state.plotOwner
                    ? "ACDBDICTIONARYWDFLT" : "DICTIONARY";
                if (!emitted || emitted==DRW::NoHandle
                    || dxfW->dxfWriteRecordHandleCount(emitted)!=1u
                    || !dxfW->dxfWriteRecordHasIdentity(emitted,type,"OBJECTS")
                    || !dxfW->dxfWriteRecordHasOwner(emitted,root)) return false;
                entries.push_back({entry.m_name,emitted,static_cast<int>(entry.m_dxfHandleCode)});
                if (entry.m_handle==state.plotOwner) continue;
                const DRW_Dictionary* source=nullptr;
                for (const auto& candidate:cData->dictionaries)
                    if (candidate.handle==entry.m_handle) {
                        if (source) return false;
                        source=&candidate;
                    }
                if (!source) return false;
                childEntries.emplace_back();
                auto& children = childEntries.back();
                children.reserve(source->m_entries.size());
                for (const auto& child:source->m_entries) {
                    const auto identity=capture.identityAudit->identities.find(child.m_handle);
                    const auto childTarget=dxfW->remapHandle(child.m_handle);
                    if (identity==capture.identityAudit->identities.end()
                        || identity->second>=physical.size() || !childTarget
                        || childTarget==DRW::NoHandle) return false;
                    const auto& record=physical[identity->second];
                    if (record.kind!=DRW_DxfIdentitySource::Kind::Object
                        || (record.name!="LAYOUT" && record.name!="MATERIAL"
                            && record.name!="MLEADERSTYLE" && record.name!="MLINESTYLE"
                            && record.name!="DICTIONARYVAR" && record.name!="XRECORD")
                        || dxfW->dxfWriteRecordHandleCount(childTarget)!=1u
                        || !dxfW->dxfWriteRecordHasIdentity(childTarget,record.name,"OBJECTS")
                        || !dxfW->dxfWriteRecordHasOwner(childTarget,emitted)) return false;
                    if (!leaves.emplace(childTarget,record.name).second) return false;
                    const auto model=models.find(child.m_handle);
                    if (model==models.end() || model->second.type!=record.name
                        || model->second.value->xDictHandle
                        || !model->second.value->extData.empty()
                        || model->second.value->reactorHandles.size()>1u
                        || (!model->second.value->reactorHandles.empty()
                            && model->second.value->reactorHandles.front()!=source->handle)
                        || !leafModels.emplace(childTarget,model->second.value).second) return false;
                    if (record.name=="XRECORD") {
                        const auto found=frozenXrecords.find(child.m_handle);
                        if (found==frozenXrecords.end()
                            || !xrecords.emplace(childTarget,found->second).second) return false;
                    }
                    children.push_back({child.m_name,childTarget,static_cast<int>(child.m_dxfHandleCode)});
                }
                dictionaries.push_back({emitted, root, source->hardOwner, source->cloning, children});
            }
            dictionaries.push_back({root, 0u, cData->namedObjectDictionary.hardOwner,
                                    cData->namedObjectDictionary.cloning, entries});
            const std::vector<const DRW_RawDxfObject*> raw{
                &cData->rawDictionaryWithDefaults.front(),&cData->rawPlaceholders.front()};
            if (dxfW->dxfWriteRecordHandleCount(root)!=1u
                || dxfW->dxfWriteRecordHandleCount(target)!=1u
                || !dxfW->dxfWriteRecordHasIdentity(root,"DICTIONARY","OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(root,0u)
                || !dxfW->dxfWriteRecordHasIdentity(target,"ACDBPLACEHOLDER","OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(target,dictionary)
                || !dx_standard_output::inspectDictionaries(view, dictionaries.data(), dictionaries.size())
                || !dxfW->inspectDxfRawObjectRecords(view,raw)) return false;
            dx_standard_output::Decoder decoder(view);
            std::size_t inspected=0u,inspectedLeaves=0u;
            auto map=[this](std::uint32_t source,std::uint32_t& emitted) {
                emitted=source?dxfW->remapHandle(source):0u;
                return !source || (emitted && emitted!=DRW::NoHandle);
            };
            if (!decoder.good() || !dx_standard_output::inspectSelected(view,
                [&](std::string_view name,std::uint32_t handle) {
                    const auto found=leaves.find(handle);
                    return found!=leaves.end() && found->second==name;
                },[&](const auto& shape,std::string_view body) {
                    dx_standard_output::RecordCursor cursor(body,view);
                    cursor.setRecordContext(shape.name);
                    dx_standard_output::RecordCursor::Token token;
                    const auto model=leafModels.find(shape.handle);
                    if (model==leafModels.end()) return false;
                    bool reactorGroup=false, reactorSeen=false;
                    std::size_t reactorCount=0u;
                    while (!cursor.done()) {
                        if (!cursor.next(token) || token.code==1001) return false;
                        if (token.code==102) {
                            if (token.text=="{ACAD_REACTORS" && !reactorGroup && !reactorSeen) {
                                reactorGroup=true;reactorSeen=true;
                            } else if (token.text=="}" && reactorGroup) reactorGroup=false;
                            else return false;
                        } else if (reactorGroup) {
                            std::uint32_t emitted=0u,expected=0u;
                            if (token.code!=330 || reactorCount>=model->second->reactorHandles.size()
                                || !parsePlotSettingsHexHandle(token.text,emitted)
                                || !map(model->second->reactorHandles[reactorCount++],expected)
                                || emitted!=expected || dxfW->dxfWriteRecordHandleCount(emitted)!=1u)
                                return false;
                        }
                    }
                    if (reactorGroup || reactorCount!=model->second->reactorHandles.size()
                        || reactorSeen!=(reactorCount!=0u)) return false;
                    ++inspectedLeaves;
                    const auto found=xrecords.find(shape.handle);
                    if (found==xrecords.end()) return true;
                    if (!shape.valid) return false;
                    std::vector<std::uint32_t> references;
                    const bool equal=decoder.decodeRecord<DRW_XRecord>(body,[&](const auto& actual) {
                        return dx_standard_output::equal(*found->second,actual,map,references);
                    });
                    if (!equal) return false;
                    for (const auto reference:references)
                        if (reference && dxfW->dxfWriteRecordHandleCount(reference)!=1u) return false;
                    ++inspected;return true;
                }) || inspected!=xrecords.size() || inspectedLeaves!=leaves.size()) return false;
            state.plotObjectsInspected=true;
            return true;
        }
        unsigned rootRows=0,dictRows=0,placeRows=0;
        const bool good=dx_standard_output::inspectSelected(view,
          [](std::string_view name,std::uint32_t){return name=="DICTIONARY"||name=="ACDBDICTIONARYWDFLT"||name=="ACDBPLACEHOLDER";},
          [&](const auto& shape,std::string_view body){
            if(shape.handle!=root&&shape.handle!=dictionary&&shape.handle!=target)return true;
            if((shape.handle==root&&++rootRows!=1u)||(shape.handle==dictionary&&++dictRows!=1u)
                ||(shape.handle==target&&++placeRows!=1u))return false;
            dx_standard_output::RecordCursor cursor(body,view);dx_standard_output::RecordCursor::Token token;
            cursor.setRecordContext(shape.name);
            unsigned ownerCount=0u,entryCount=0u,defaultCount=0u;std::string_view name;
            std::array<bool,3> rootEntries{{false,false,false}};
            while(!cursor.done()) {
                if(!cursor.next(token))return false;
                if(token.code==102 || token.code>=1000)return false;
                if(token.code==3){if(!name.empty())return false;name=token.text;continue;}
                if(token.code!=330&&token.code!=350&&token.code!=340)continue;
                std::uint32_t value=0;const auto parsed=std::from_chars(token.text.data(),token.text.data()+token.text.size(),value,16);
                if(token.text.empty()||parsed.ec!=std::errc{}||parsed.ptr!=token.text.data()+token.text.size())return false;
                if(token.code==330){if(++ownerCount!=1u||value!=(shape.handle==root?0u:shape.handle==dictionary?root:dictionary))return false;}
                else if(token.code==350) {
                    if(name.empty())return false;
                    if(shape.handle==root) {
                        const auto& source=cData->namedObjectDictionary.m_entries;
                        std::size_t index=0u;while(index<source.size()&&source[index].m_name!=name)++index;
                        if(index>=3u||rootEntries[index]||value!=dxfW->remapHandle(source[index].m_handle))return false;
                        rootEntries[index]=true;++entryCount;
                    } else if(shape.handle==dictionary) {
                        if(name!="Normal"||value!=target||++entryCount!=1u)return false;
                    } else return false;
                    name={};
                } else {if(shape.handle!=dictionary||value!=target||++defaultCount!=1u)return false;}
            }
            if(!name.empty()||ownerCount!=1u)return false;
            if(shape.handle==root)return entryCount==3u&&defaultCount==0u
                &&std::all_of(rootEntries.begin(),rootEntries.end(),[](bool x){return x;});
            if(shape.handle==dictionary)return entryCount==1u&&defaultCount==1u;
            return entryCount==0u&&defaultCount==0u;
          });
        if(!good||rootRows!=1u||dictRows!=1u||placeRows!=1u)return false;
        state.plotObjectsInspected=true;return true;
    }catch(...){return false;}
}
