
bool dx_iface::hasUnchangedXrecordWriteSources() const noexcept {
    if (!m_xrecordWriteSourceOwner) return true; // Direct codec probes have no facade capture.
    if (cData != m_xrecordWriteSourceOwner || cData->sourceFormat != m_xrecordWriteSourceFormat
        || cData->sourceVersion != m_xrecordWriteSourceVersion
        || cData->importGeneration != m_xrecordWriteSourceGeneration || cData->xRecords.size() > kMaxAdapterXRecordRecords
        || cData->dictionaries.size() > kMaxAdapterDictionaryTypedRecords) return false;
    std::size_t next = 0u;
    for (const auto& record : cData->xRecords) {
        if (std::binary_search(m_xrecordWriteDictionaryHandles.begin(),m_xrecordWriteDictionaryHandles.end(),record.handle)) return false;
        if (!std::binary_search(m_xrecordWriteSourceHandles.begin(),m_xrecordWriteSourceHandles.end(),record.handle)) continue;
        if (next >= m_xrecordWriteSources.size()
            || !standardDwgModelsEqual(m_xrecordWriteSources[next++],record,m_xrecordWriteSourceVersion,dwgObjType::XRECORD)) return false;
    }
    if (next != m_xrecordWriteSources.size()) return false;
    next = 0u;
    for (const auto& dictionary : cData->dictionaries) {
        if (std::binary_search(m_xrecordWriteSourceHandles.begin(),m_xrecordWriteSourceHandles.end(),dictionary.handle)) return false;
        if (!std::binary_search(m_xrecordWriteDictionaryHandles.begin(),m_xrecordWriteDictionaryHandles.end(),dictionary.handle)) continue;
        if (next >= m_xrecordWriteDictionaries.size()
            || m_xrecordWriteDictionaries[next].hasCompleteDxfEntries() != dictionary.hasCompleteDxfEntries()
            || !standardDwgModelsEqual(m_xrecordWriteDictionaries[next++],dictionary,m_xrecordWriteSourceVersion,dwgObjType::DICTIONARY)) return false;
    }
    return next == m_xrecordWriteDictionaries.size();
}

bool dx_iface::isDxfXRecordCompatibilityReplaySource(
        const DRW_XRecord& record) const noexcept {
    const auto reject = [&record](const char* reason) {
        std::cerr << "DXF XRECORD compatibility replay refused: handle="
                  << record.handle << " reason=" << reason << '\n';
        return false;
    };
    if (cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DXF
        || cData->sourceVersion < DRW::AC1021
        || cData->sourceVersion != dxfW->getVersion()
        || !cData->dxfReadOutcome.attempted
        || !cData->dxfReadOutcome.operationSucceeded
        || cData->dxfReadOutcome.sourceVersion != cData->sourceVersion
        || cData->dxfXRecordCompatibilitySourceCaptureFailed)
        return reject("source version or parse-time capture");
    const auto& values = record.m_dataEntries.empty()
        ? record.m_values : record.m_dataEntries;
    bool hasCompatibilityCode = false;
    for (const DRW_Variant& value : values) {
        if (!isDxfXRecordDwgCompatibilityCode(value.code()))
            continue;
        if (value.type() != DRW_Variant::INTEGER)
            return reject("compatibility value is not an integer");
        if (value.code() == 1070
            && (value.i_val() < std::numeric_limits<std::int16_t>::min()
                || value.i_val()
                    > std::numeric_limits<std::int16_t>::max()))
            return reject("1070 value is outside Int16 range");
        hasCompatibilityCode = true;
    }
    for (const auto& value : record.m_handleValues)
        if (isDxfXRecordDwgCompatibilityCode(value.first))
            return reject("compatibility group is stored as a handle");
    if (!hasCompatibilityCode)
        return reject("record has no compatibility values");

    const dx_dxfXRecordCompatibilitySource* selected = nullptr;
    std::size_t matches = 0u;
    for (const dx_dxfXRecordCompatibilitySource& source :
         cData->dxfXRecordCompatibilitySources) {
        if (source.generation != cData->importGeneration
            || source.model.handle != record.handle)
            continue;
        selected = &source;
        ++matches;
    }
    if (matches != 1u || selected == nullptr)
        return reject("no unique parse-time source snapshot");
    if (!standardDwgModelsEqual(selected->model, record,
            cData->sourceVersion, dwgObjType::XRECORD))
        return reject("current model differs from parse-time source");
    return true;
}

bool dx_iface::isDxfLayerStateCompatibilityReplaySource(
        const DRW_XRecord& record) const noexcept {
    if (cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DXF
        || cData->sourceVersion != DRW::AC1021
        || cData->sourceVersion != dxfW->getVersion()
        || !cData->dxfReadOutcome.attempted
        || !cData->dxfReadOutcome.operationSucceeded
        || cData->dxfReadOutcome.sourceVersion != cData->sourceVersion
        || cData->dxfXRecordCompatibilitySourceCaptureFailed)
        return false;

    const dx_dxfXRecordCompatibilitySource* selected = nullptr;
    std::size_t sourceMatches = 0u;
    for (const dx_dxfXRecordCompatibilitySource& source :
         cData->dxfXRecordCompatibilitySources) {
        if (source.generation != cData->importGeneration
            || source.model.handle != record.handle)
            continue;
        selected = &source;
        ++sourceMatches;
    }
    if (sourceMatches != 1u || selected == nullptr
        || !standardDwgModelsEqual(selected->model, record,
            cData->sourceVersion, dwgObjType::XRECORD))
        return false;

    const auto& values = record.m_dataEntries.empty()
        ? record.m_values : record.m_dataEntries;
    if (values.size() != 27u)
        return false;
    for (const auto& handleValue : record.m_handleValues)
        if (isDxfXRecordDwgCompatibilityCode(handleValue.first)
            || isDxfXRecordLayerStateCompatibilityCode(handleValue.first))
            return false;
    std::size_t group330Count = 0u, group331Count = 0u, group370Count = 0u;
    const auto parseHandle = [](const DRW_Variant& value,
                                std::uint32_t& handle) noexcept {
        std::uint64_t parsedHandle = 0u;
        if (value.type() == DRW_Variant::STRING) {
            const char* text = value.c_str();
            if (text == nullptr || *text == '\0')
                return false;
            const char* end = text + std::char_traits<char>::length(text);
            const auto parsed = std::from_chars(text, end, parsedHandle, 16);
            if (parsed.ec != std::errc{} || parsed.ptr != end)
                return false;
        } else if (value.type() == DRW_Variant::INTEGER64) {
            const std::int64_t number = value.i64_val();
            if (number < 0)
                return false;
            parsedHandle = static_cast<std::uint64_t>(number);
        } else if (value.type() == DRW_Variant::INTEGER) {
            const int number = value.i_val();
            if (number < 0)
                return false;
            parsedHandle = static_cast<std::uint64_t>(number);
        } else {
            return false;
        }
        if (parsedHandle == 0u || parsedHandle == DRW::NoHandle
            || parsedHandle > std::numeric_limits<std::uint32_t>::max())
            return false;
        handle = static_cast<std::uint32_t>(parsedHandle);
        return true;
    };
    for (const DRW_Variant& value : values) {
        if (isDxfXRecordDwgCompatibilityCode(value.code()))
            return false;
        if (value.code() == 330 || value.code() == 331) {
            std::uint32_t target = 0u;
            if (!parseHandle(value, target))
                return false;
            if (value.code() == 330) {
                std::size_t matches = 0u;
                for (const DRW_Layer& layer : cData->layers)
                    if (layer.handle == target)
                        ++matches;
                if (matches != 1u)
                    return false;
                ++group330Count;
            } else {
                std::size_t matches = 0u;
                for (const DRW_LType& lineType : cData->lineTypes)
                    if (lineType.handle == target)
                        ++matches;
                if (matches != 1u)
                    return false;
                ++group331Count;
            }
        } else if (value.code() == 370) {
            if (value.type() != DRW_Variant::INTEGER || value.i_val() != -3)
                return false;
            ++group370Count;
        }
    }
    if (group330Count != 4u || group331Count != 4u || group370Count != 4u)
        return false;

    std::uint32_t controlHandle = 0u, extensionHandle = 0u;
    if (!cData->getLayerTableControlExtensionDictionary(
            controlHandle, extensionHandle)
        || controlHandle == 0u || extensionHandle == 0u)
        return false;
    const auto uniqueDictionary = [this](std::uint32_t handle)
            -> const DRW_Dictionary* {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (dictionary.handle != handle)
                continue;
            if (result != nullptr)
                return nullptr;
            result = &dictionary;
        }
        return result;
    };
    const DRW_Dictionary* extension = uniqueDictionary(extensionHandle);
    if (extension == nullptr || extension->parentHandle != controlHandle
        || extension->m_entries.size() != 2u)
        return false;
    const DRW_Dictionary::Entry* statesEntry = nullptr;
    const DRW_Dictionary::Entry* filtersEntry = nullptr;
    for (const DRW_Dictionary::Entry& entry : extension->m_entries) {
        if (entry.m_name == "ACAD_LAYERSTATES")
            statesEntry = &entry;
        else if (entry.m_name == "ACAD_LAYERFILTERS")
            filtersEntry = &entry;
        else
            return false;
    }
    if (statesEntry == nullptr || filtersEntry == nullptr)
        return false;
    const DRW_Dictionary* states = uniqueDictionary(statesEntry->m_handle);
    const DRW_Dictionary* filters = uniqueDictionary(filtersEntry->m_handle);
    return states != nullptr && filters != nullptr
        && states->parentHandle == extensionHandle
        && states->reactorHandles.size() == 1u
        && states->reactorHandles.front() == extensionHandle
        && states->hardOwner == 0 && states->m_entries.size() == 1u
        && states->m_entries.front().m_name == "ACAD_VIEWS_default"
        && states->m_entries.front().m_handle == record.handle
        && record.parentHandle == states->handle
        && filters->parentHandle == extensionHandle
        && filters->reactorHandles.size() == 1u
        && filters->reactorHandles.front() == extensionHandle
        && filters->hardOwner == 0 && filters->m_entries.empty();
}

bool dx_iface::prepareDxfMaterialSources(DRW::Version version,bool binary) {
    if (!cData || cData->sourceFormat != dx_source_format::DXF) return true;
    // Sparse bodies require exact immutable source and graph reconciliation;
    // unsupported sparse profiles remain refused by the body reconciler.
    m_dxfMaterialWriteRequired = true;
    if (cData->materials.empty() && cData->rawMaterialObjects.empty()) return true;
    if (cData->m_materialBodyBaselines.size()!=cData->rawMaterialObjects.size()) return false;
    if (cData->materials.size() > kMaxAdapterMaterialRecords
        || cData->rawMaterialObjects.size() > kMaxAdapterMaterialRecords) return false;
    std::size_t bytes = 0u, groups = 0u;
    // Reserve a conservative logical allowance before copying either the live
    // or immutable body: decoded models, escaped text, canonical fields, slot
    // maps and the output overlay coexist. This is not an RSS measurement.
    for (const auto& raw : cData->rawMaterialObjects) {
        std::size_t retained = 0u, baselineBytes=0u;
        const auto baseline=cData->m_materialBodyBaselines.find(raw.handle);
        if (raw.groups.size() > kMaxAdapterMaterialRawGroups - groups
            || !estimateRawDxfObjectBytes(raw, retained)
            || baseline==cData->m_materialBodyBaselines.end()||!baseline->second
            || !estimateRawDxfObjectBytes(*baseline->second,baselineBytes)
            || !addAssociativeRetainedBytes(baselineBytes,retained)
            || retained > (kMaxAdapterMaterialRetainedBytes - bytes)/64u) return false;
        groups += raw.groups.size(); bytes += 64u*retained;
        for (const auto& value : raw.groups)
            if (value.type() != DRW_Variant::STRING && value.type() != DRW_Variant::INTEGER
                && value.type() != DRW_Variant::INTEGER64 && value.type() != DRW_Variant::DOUBLE) return false;
    }
    for (const auto& material : cData->materials) {
        std::size_t retained = 0u;
        if (!estimateMaterialTypedBytes(material, retained)
            || retained > (kMaxAdapterMaterialRetainedBytes - bytes)/64u) return false;
        bytes += 64u*retained;
    }
    if (cData->dictionaries.size() > kMaxAdapterDictionaryTypedRecords
        || cData->namedObjectDictionary.m_entries.size() > DRW_Dictionary::kMaxEntries) return false;
    // Bound the candidate dictionary/name copies before configure normalizes
    // keys or copies its selected dictionary. No admission relies on stale
    // caller-editable capture byte counters.
    std::size_t dictionaryBytes = 0u, slots = 0u;
    if (!estimateDictionaryTypedBytes(cData->namedObjectDictionary, dictionaryBytes, slots)
        || dictionaryBytes > kMaxAdapterMaterialRetainedBytes - bytes) return false;
    for (const auto& dictionary : cData->dictionaries) {
        std::size_t retained = 0u;
        if (dictionary.m_entries.size() > DRW_Dictionary::kMaxEntries
            || !estimateDictionaryTypedBytes(dictionary, retained, slots)
            || retained > kMaxAdapterMaterialRetainedBytes - bytes - dictionaryBytes) return false;
        dictionaryBytes += retained;
    }
    try {
        std::unordered_map<std::uint32_t, const DRW_Material*> typed;
        for (const auto& material : cData->materials) typed.emplace(material.handle, &material);
        std::map<std::uint32_t,UTF8STRING> names;
        m_dxfMaterialWriteSources.reserve(cData->rawMaterialObjects.size());
        for (const auto& raw : cData->rawMaterialObjects) {
            const auto found = typed.find(raw.handle);
            if (found == typed.end()) return false;
            const auto& material = *found->second;
            unsigned depth = 0u, reactors = 0u, extensions = 0u;
            std::size_t links = 0u;
            std::string_view application;
            for (const auto& group : raw.groups) {
                if (group.code() == 100 && depth == 0u) break;
                if (group.code() == 102) {
                    if (group.type() != DRW_Variant::STRING || !group.c_str()) return false;
                    const std::string_view marker(group.c_str());
                    if (!marker.empty() && marker.front() == '{') {
                        if (depth++ == 0u) {
                            application = marker.substr(1); links = 0u;
                            if (application == "ACAD_REACTORS" && ++reactors != 1u) return false;
                            if (application == "ACAD_XDICTIONARY" && ++extensions != 1u) return false;
                        } else if (application == "ACAD_REACTORS" || application == "ACAD_XDICTIONARY") return false;
                    } else if (marker == "}" && depth) {
                        if (--depth == 0u && ((application == "ACAD_REACTORS" && links != material.reactorHandles.size())
                            || (application == "ACAD_XDICTIONARY" && links != 1u))) return false;
                    } else return false;
                } else if (depth && (application == "ACAD_REACTORS" || application == "ACAD_XDICTIONARY")) {
                    std::uint64_t handle = 0u;
                    if (depth != 1u || !dx_standard_output::handleValue(group, handle)) return false;
                    if (application == "ACAD_REACTORS") {
                        if (group.code() != 330 || links >= material.reactorHandles.size()
                            || handle != material.reactorHandles[links++]) return false;
                    } else if (group.code() != 360 || links++ || !material.xDictHandle || handle != material.xDictHandle) return false;
                }
            }
            if (depth || (!reactors && !material.reactorHandles.empty()) || (!extensions && material.xDictHandle)) return false;
            const auto baseline=cData->m_materialBodyBaselines.find(raw.handle);
            if(baseline==cData->m_materialBodyBaselines.end()||!baseline->second
                ||baseline->second->m_version!=version||material.hasDwgRawData())return false;
            DxfMaterialWriteSource plan;plan.baseline=baseline->second;plan.raw=raw;plan.common=material;
            if(!dx_material_body::reconcile(*plan.baseline,raw,material,plan.output,plan.outputName,binary,
                [](const DRW_Material& original,const DRW_Material& current,DRW::Version sourceVersion) {
                    return standardDwgCommonEqual(original,current,sourceVersion);
                }))return false;
            if(!names.emplace(raw.handle,plan.outputName).second)return false;
            m_dxfMaterialWriteSources.push_back(std::move(plan));
        }
        std::vector<std::pair<std::string, std::string>> roots;
        std::vector<std::uint32_t> handles;
        std::string failure;
        if (!configureDxfMaterialDictionary(*cData, version, m_dxfMaterialWriteDictionaries,
                roots, handles, failure, &names)) return false;
        for (const auto& dictionary : m_dxfMaterialWriteDictionaries) {
            std::size_t retained = 0u, slots = 0u;
            if (!estimateDictionaryTypedBytes(dictionary, retained, slots)
                || retained > kMaxAdapterMaterialRetainedBytes - bytes) return false;
            bytes += retained;
        }
        m_dxfMaterialWriteReceipt = cData->materialImport;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::writeDxfMaterialSource(std::uint32_t handle) {
    if(!dxfW||!hasUnchangedDxfMaterialSources())return false;
    for(auto& source:m_dxfMaterialWriteSources)if(source.raw.handle==handle)
        return dxfW->writeRawDxfObject(&source.output);
    return false;
}

namespace {
constexpr std::array<int,5> scaleBodyCodes{{70,300,140,141,290}};
constexpr std::size_t noScaleSlot = (std::numeric_limits<std::size_t>::max)();

bool chargeNamedResourceBytes(std::size_t& bytes,std::size_t amount) noexcept {
    if (bytes>kMaxAdapterRawNamedResourceRetainedBytes
        || amount>(kMaxAdapterRawNamedResourceRetainedBytes-bytes)/64u) return false;
    bytes+=64u*amount; return true;
}

// Common output proof for named resource bodies. Each family owns its grammar
// and semantic projection; dictionary/key/handle admission is shared once.
template<class State,class Sources,class Visitor>
bool inspectNamedResourceOutput(dxfRW& writer,const dxfRW::DxfObjectsWriteView& view,
        const State& state,const Sources& sources,std::string_view family,Visitor&& visit) {
    if (view.version!=state.version || view.binary!=state.binary
        || (view.version>=DRW::AC1021 ? std::string_view("UTF-8") : view.codePage)!=state.codePage) return false;
    std::map<std::uint32_t,const typename Sources::mapped_type*> expected;
    for (const auto& row:sources)
        if (!expected.emplace(writer.remapHandle(row.first),&row.second).second) return false;
    std::map<std::uint32_t,const DRW_Dictionary*> owners;
    for (const auto& row:sources) {
        const auto owner=state.dictionaries.find(row.second.raw.parentHandle);
        if (owner==state.dictionaries.end()) return false;
        owners.emplace(writer.remapHandle(owner->first),&owner->second);
    }
    const auto map=[&writer,&state,family](std::uint32_t key,std::uint32_t& actual) {
        actual=writer.remapHandle(key);
        const auto* context=writer.getWritingContext();
        if (!context || context->ambiguousSourceHandles.count(key)) return false;
        // A dictionary's parent can be a successfully emitted table row.
        // remapHandle alone only knows structural/block replacements.
        bool bound=actual!=key;
        if (family=="MLEADERSTYLE" && state.owner!=nullptr) {
            const DRW_Block_Record* sourceBlockRecord=nullptr;
            for (const DRW_Block_Record& record:state.owner->blockRecords) {
                if (record.handle!=key) continue;
                if (sourceBlockRecord!=nullptr) return false;
                sourceBlockRecord=&record;
            }
            if (sourceBlockRecord!=nullptr) {
                const std::string blockNameKey =
                    layoutSymbolKey(sourceBlockRecord->name);
                if (blockNameKey == "*MODEL_SPACE")
                    actual=DRW::DxfModelSpaceBlockRecordHandle;
                else if (blockNameKey == "*PAPER_SPACE")
                    actual=DRW::DxfPaperSpaceBlockRecordHandle;
                else
                    actual=writer.getBlockRecordHandleToWrite(
                        sourceBlockRecord->name);
                if (actual==0u || actual==DRW::NoHandle) return false;
                bound=true;
            }
        }
        for (const auto* aliases:{&context->sourceHandleToWrittenTableMap,
                &context->sourceHandleToWrittenObjectMap,&context->sourceHandleToMintedMap}) {
            const auto found=aliases->find(key);
            if (found==aliases->end()) continue;
            if (bound && actual!=found->second) return false;
            actual=found->second; bound=true;
        }
        return key==0u || (actual!=0u && actual!=DRW::NoHandle);
    };
    std::unordered_set<std::uint32_t> seen,seenOwners; bool namesMatch=true;
    const bool good=dx_standard_output::inspectSelected(view,[&](std::string_view name,std::uint32_t handle) {
        if ((expected.count(handle) && !asciiIdentifierEquals(name,family))
            || (owners.count(handle) && !asciiIdentifierEquals(name,"DICTIONARY"))) namesMatch=false;
        return expected.count(handle)!=0u || owners.count(handle)!=0u;
    },[&](const auto& shape,std::string_view body) {
        if (owners.count(shape.handle)) {
            if (!seenOwners.insert(shape.handle).second) return false;
            const auto& source=*owners.at(shape.handle);
            dx_standard_output::Decoder decoder(view);
            return decoder.decodeRecord<DRW_Dictionary>(body,[&](const auto& actual) {
                std::uint32_t parent=0u;
                if (!map(source.parentHandle,parent) || actual.parentHandle!=parent
                    || actual.hardOwner!=source.hardOwner || actual.cloning!=source.cloning) return false;
                std::unordered_map<UTF8STRING,const DRW_Dictionary::Entry*> entries;
                for (const auto& entry:actual.m_entries)
                    if (!entries.emplace(entry.m_name,&entry).second) return false;
                std::size_t bindings=0u;
                for (const auto& entry:source.m_entries) if (sources.count(entry.m_handle)) {
                    const auto found=entries.find(entry.m_name);
                    using Role=DRW_Dictionary::Entry::DxfHandleCode;
                    const auto role=entry.m_dxfHandleCode==Role::Unspecified
                        ? (source.hardOwner ? Role::HardOwner : Role::SoftOwner) : entry.m_dxfHandleCode;
                    if (found==entries.end() || found->second->m_handle!=writer.remapHandle(entry.m_handle)
                        || found->second->m_dxfHandleCode!=role) return false;
                    ++bindings;
                }
                return bindings!=0u;
            });
        }
        if (!seen.insert(shape.handle).second) return false;
        const auto& source=*expected.at(shape.handle);
        return dx_standard_output::rawScalarTransportEqual(
                   source.output.groups,body,view,map,false,
                   DRW::kMaxDxfBinaryPayloadBytes,false,
                   dx_standard_output::RawHandleTransport::ObjectScopes)
            && visit(source,body);
    });
    return good && namesMatch && seen.size()==expected.size() && seenOwners.size()==owners.size();
}

bool scaleFieldsEqual(const DRW_Scale& a, const DRW_Scale& b) noexcept {
    return a.flag == b.flag && a.name == b.name
        && retainedDoubleEqual(a.paperUnits,b.paperUnits)
        && retainedDoubleEqual(a.drawingUnits,b.drawingUnits)
        && a.isUnitScale == b.isUnitScale;
}

// Exact staged SCALE field and handle-role transport, shared by the existing
// output inspector and source-bound dependency-view controls.
template <class Mapper>
bool scaleRawTransportEqual(const DRW_Scale& model, std::string_view body,
        const dxfRW::DxfObjectsWriteView& view, Mapper& map) {
    if (model.reactorHandles.size() != 1u) return false;
    DRW_RawDxfObject expected;
    expected.groups.emplace_back(5, proxyHandleString(model.handle));
    expected.groups.emplace_back(102, "{ACAD_REACTORS");
    expected.groups.emplace_back(330, proxyHandleString(model.reactorHandles.front()));
    expected.groups.emplace_back(102, "}");
    expected.groups.emplace_back(330, proxyHandleString(model.parentHandle));
    expected.groups.emplace_back(100, "AcDbScale");
    expected.groups.emplace_back(70, static_cast<std::int32_t>(model.flag));
    expected.groups.emplace_back(300, model.name);
    expected.groups.emplace_back(140, model.paperUnits);
    expected.groups.emplace_back(141, model.drawingUnits);
    expected.groups.emplace_back(290, model.isUnitScale ? 1 : 0);
    return dx_standard_output::rawScalarTransportEqual(expected.groups, body,
        view, map, false, DRW::kMaxDxfBinaryPayloadBytes, false,
        dx_standard_output::RawHandleTransport::ObjectScopes);
}

// Known roles belong only to AcDbScale, not application payloads, another
// subclass or XDATA. Validate physical widths before the owning parser can
// narrow a short or collapse a Boolean. Unknown fields retain their order.
bool scaleBodySlots(const DRW_RawDxfObject& raw,
        std::array<std::size_t,5>& slots, std::size_t& bodyEnd) {
    slots.fill(noScaleSlot);
    bodyEnd=raw.groups.size();
    unsigned depth=0u, markers=0u;
    bool body=false, xdata=false;
    for (std::size_t i=0u;i<raw.groups.size();++i) {
        const auto& field=raw.groups[i]; const int code=field.code();
        if (code==102) {
            if (field.type()!=DRW_Variant::STRING || !field.content.s) return false;
            if (*field.content.s=="}") { if (!depth) return false; --depth; }
            else if (!field.content.s->empty() && field.content.s->front()=='{') {
                if (++depth>DRW::kMaxDxfApplicationGroupNesting) return false;
            } else return false;
            continue;
        }
        if (depth) continue;
        if (code>=1000) { if (!xdata) bodyEnd=(std::min)(bodyEnd,i); xdata=true; body=false; continue; }
        if (xdata) return false;
        if (code==100) {
            if (field.type()!=DRW_Variant::STRING || !field.content.s) return false;
            if (body) bodyEnd=(std::min)(bodyEnd,i);
            body=*field.content.s=="AcDbScale";
            if (body && ++markers!=1u) return false;
            continue;
        }
        const auto found=std::find(scaleBodyCodes.begin(),scaleBodyCodes.end(),code);
        if (found==scaleBodyCodes.end()) continue;
        const auto role=static_cast<std::size_t>(found-scaleBodyCodes.begin());
        if (!body || slots[role]!=noScaleSlot) return false;
        slots[role]=i;
        if (code==300) {
            if (field.type()!=DRW_Variant::STRING || !field.content.s) return false;
        } else if (code==140 || code==141) {
            if (field.type()!=DRW_Variant::DOUBLE || !std::isfinite(field.d_val())
                || field.d_val()<=0.0) return false;
        } else {
            if (field.type()!=DRW_Variant::INTEGER) return false;
            const auto n=field.i_val();
            if (code==290 ? n<0 || n>1 : n<INT16_MIN || n>UINT16_MAX) return false;
        }
    }
    return depth==0u && markers==1u;
}

template<class Context> bool decodeScaleBody(const DRW_RawDxfObject& raw,
        const Context& context, DRW_Scale& result,
        std::array<std::size_t,5>& slots, std::size_t& bodyEnd) {
    if (!scaleBodySlots(raw,slots,bodyEnd)
        || !dx_material_body::decodeRecord(raw,result,!raw.hasRawValues,
            context.codePage,context.encoding,context.policy,context.compatibility)) return false;
    // A base-parser field in an extension must not masquerade as a body edit.
    // Compare its interpretation with only the physically admitted body roles.
    DRW_RawDxfObject selected; selected.m_version=raw.m_version;
    selected.hasRawValues=raw.hasRawValues;
    for (const auto slot:slots) if (slot!=noScaleSlot) selected.groups.push_back(raw.groups[slot]);
    DRW_Scale payload;
    return dx_material_body::decodeRecord(selected,payload,!raw.hasRawValues,
            context.codePage,context.encoding,context.policy,context.compatibility)
        && scaleFieldsEqual(result,payload);
}
} // namespace

bool dx_iface::prepareDwgDictionaryVars(DRW::Version version, bool binary,
                                       bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "DICTIONARYVAR DWG source snapshot rejected: "
                      << reason << '\n';
        return false;
    };
    m_dwgDictionaryVarOutputSources.clear();
    m_dwgDictionaryVarOutputDictionaries.clear();
    m_dwgDictionaryVarOutputOwner = nullptr;
    m_dwgDictionaryVarOutputGeneration = 0u;
    m_dwgDictionaryVarOutputVersion = DRW::UNKNOWNV;
    m_dwgDictionaryVarTargetVersion = DRW::UNKNOWNV;
    m_dwgDictionaryVarOutputBinary = false;
    m_dwgDictionaryVarsInspected = false;
    m_dwgDictionaryVarOutputBytes = 0u;
    if (cData == nullptr)
        return reject("no source container");
    if (cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1014
            && cData->sourceVersion != DRW::AC1018
            && cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024))
        return true;
    if (cData->dictionaryVars.empty()
        && m_extensionDictionaryVarHandles.empty())
        return true;
    const DRW::Version expectedTargetVersion =
        cData->sourceVersion == DRW::AC1014 ? DRW::AC1014
            : cData->sourceVersion == DRW::AC1021 ? DRW::AC1021 : DRW::AC1024;
    if (debug)
        std::cerr << "DICTIONARYVAR source gate details: source-version="
                  << static_cast<int>(cData->sourceVersion)
                  << " requested-version=" << static_cast<int>(version)
                  << " expected-version="
                  << static_cast<int>(expectedTargetVersion)
                  << " one-import="
                  << cData->hasSingleSuccessfulNamedResourceImport()
                  << " has-nod=" << cData->hasNamedObjectDictionary
                  << " records=" << cData->dictionaryVars.size()
                  << " selected=" << m_extensionDictionaryVarHandles.size()
                  << '\n';
    if (version != expectedTargetVersion
        || !cData->hasSingleSuccessfulNamedResourceImport()
        || !cData->hasNamedObjectDictionary
        || cData->dictionaryVars.empty()
        || m_extensionDictionaryVarHandles.size()
            != cData->dictionaryVars.size())
        return reject("version, import receipt, root, or selected-count gate");

    try {
        const DRW_Dictionary& nod = cData->namedObjectDictionary;
        if (nod.handle == 0u || nod.handle == DRW::NoHandle
            || !nod.hasCompleteDwgEntries())
            return reject("NOD handle or complete membership is invalid");
        const DRW_Dictionary::Entry* rootEntry = nullptr;
        const char* variableRootName = cData->sourceVersion == DRW::AC1014
            ? "ACDBVARIABLEDICTIONARY" : "AcDbVariableDictionary";
        for (const DRW_Dictionary::Entry& entry : nod.m_entries) {
            if (entry.m_name != variableRootName)
                continue;
            if (rootEntry != nullptr)
                return reject("AcDbVariableDictionary NOD key is duplicated");
            rootEntry = &entry;
        }
        if (rootEntry == nullptr || rootEntry->m_handle == 0u
            || rootEntry->m_handle == DRW::NoHandle)
            return reject("AcDbVariableDictionary NOD target is invalid");

        const DRW_Dictionary* owner = nullptr;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (dictionary.handle != rootEntry->m_handle)
                continue;
            if (owner != nullptr)
                return reject("AcDbVariableDictionary owner handle is ambiguous");
            owner = &dictionary;
        }
        if (owner == nullptr || owner->parentHandle != nod.handle
            || owner->flags != 0 || !owner->hasCompleteDwgEntries()
            || owner->hasDataStorageBinaryData()
            || !owner->pendingAppIdResolutions.empty()
            || !owner->pendingLayerRefResolutions.empty())
            return reject("AcDbVariableDictionary owner or entry profile is incomplete");

        const DRW_Dictionary::Entry* customRoot = nullptr;
        if (cData->sourceVersion == DRW::AC1024) {
            for (const DRW_Dictionary::Entry& entry : nod.m_entries) {
                if (entry.m_name != "EZDXF_META")
                    continue;
                if (customRoot != nullptr)
                    return reject("EZDXF_META NOD key is duplicated");
                customRoot = &entry;
            }
        }
        const DRW_Dictionary* customOwner = nullptr;
        if (customRoot != nullptr) {
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != customRoot->m_handle)
                    continue;
                if (customOwner != nullptr)
                    return reject("EZDXF_META owner handle is ambiguous");
                customOwner = &dictionary;
            }
            if (customOwner == nullptr || customOwner->handle == 0u
                || customOwner->handle == DRW::NoHandle
                || customOwner->handle == owner->handle
                || customOwner->parentHandle != nod.handle
                || customOwner->flags != 0 || customOwner->hardOwner != 1
                || customOwner->cloning != 1
                || !customOwner->hasCompleteDwgEntries()
                || customOwner->m_entries.size() != 2u
                || customOwner->reactorCount() != 0u
                || !customOwner->reactorHandles.empty()
                || customOwner->xDictHandle != 0u
                || customOwner->hasDataStorageBinaryData()
                || !customOwner->extData.empty() || !customOwner->appData.empty()
                || !customOwner->pendingAppIdResolutions.empty()
                || !customOwner->pendingLayerRefResolutions.empty())
                return reject("EZDXF_META owner is outside the witnessed profile");
            std::set<UTF8STRING> keys;
            for (const DRW_Dictionary::Entry& entry : customOwner->m_entries)
                keys.insert(entry.m_name);
            if (keys != std::set<UTF8STRING>{"CREATED_BY_EZDXF", "WRITTEN_BY_EZDXF"})
                return reject("EZDXF_META keys are outside the witnessed profile");
        }
        if (owner->m_entries.size()
                + (customOwner == nullptr ? 0u : customOwner->m_entries.size())
            != cData->dictionaryVars.size())
            return reject("rooted variable dictionary entry count is incomplete");
        for (const DRW_Dictionary::Entry& entry : nod.m_entries)
            if ((entry.m_handle == owner->handle
                    && entry.m_name != variableRootName)
                || (customOwner != nullptr && entry.m_handle == customOwner->handle
                    && entry.m_name != "EZDXF_META"))
                return reject("variable dictionary target is aliased from the NOD");

        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionDictionaryVarHandles.size());
        for (const std::uint32_t handle : m_extensionDictionaryVarHandles)
            if (handle == 0u || handle == DRW::NoHandle
                || !selected.insert(handle).second)
                return reject("selected DICTIONARYVAR handles are invalid or duplicated");

        std::unordered_set<std::uint32_t> ownerTargets;
        std::unordered_set<UTF8STRING> ownerKeys;
        std::unordered_map<std::uint32_t, std::uint32_t> targetOwners;
        ownerTargets.reserve(owner->m_entries.size());
        ownerKeys.reserve(owner->m_entries.size());
        for (const DRW_Dictionary::Entry& entry : owner->m_entries) {
            if (entry.m_handle == 0u || entry.m_handle == DRW::NoHandle
                || entry.m_name.empty()
                || !ownerTargets.insert(entry.m_handle).second
                || !ownerKeys.insert(entry.m_name).second)
                return reject("owner keys or target identities are invalid");
            targetOwners.emplace(entry.m_handle, owner->handle);
        }
        if (customOwner != nullptr)
            for (const DRW_Dictionary::Entry& entry : customOwner->m_entries) {
                if (entry.m_handle == 0u || entry.m_handle == DRW::NoHandle
                    || !ownerTargets.insert(entry.m_handle).second)
                    return reject("custom owner target identities are invalid or duplicated");
                targetOwners.emplace(entry.m_handle, customOwner->handle);
            }

        std::size_t retainedBytes = 0u;
        for (const DRW_DictionaryVar& value : cData->dictionaryVars) {
            if (selected.erase(value.handle) != 1u
                || !ownerTargets.count(value.handle)
                || targetOwners.at(value.handle) != value.parentHandle)
                return reject("source identity is not selected by the rooted owner graph");
            const bool custom = customOwner != nullptr
                && value.parentHandle == customOwner->handle;
            if (value.tType != DRW::DICTIONARYVAR
                || (!custom && value.parentHandle != owner->handle)
                || !value.hasDwgCommonLinkTail()
                || (custom && (value.reactorCount() != 0
                    || !value.reactorHandles.empty() || value.m_schema != 0))
                || (!custom && (value.reactorCount() != 1
                    || value.reactorHandles.size() != 1u
                    || value.reactorHandles.front() != owner->handle))
                || value.xDictHandle != 0u
                || value.hasDataStorageBinaryData()
                || !value.appData.empty() || !value.extData.empty()
                || !value.pendingAppIdResolutions.empty()
                || !value.pendingLayerRefResolutions.empty()
                || value.m_schema < 0 || value.m_schema > 255)
                return reject("source record common links or typed fields are outside the admitted profile");
            std::size_t estimated = 0u;
            if (!estimateNamedResourceTypedBytes(value, estimated)
                || estimated > kMaxAdapterNamedResourceTypedRetainedBytes
                    - retainedBytes
                || !m_dwgDictionaryVarOutputSources.emplace(
                    value.handle,
                    DwgDictionaryVarOutputSource{value}).second)
                return reject("typed source snapshot exceeds bounds or aliases");
            retainedBytes += estimated;
        }
        for (const auto& source : m_dwgDictionaryVarOutputSources)
            ownerTargets.erase(source.first);
        if (!selected.empty() || !ownerTargets.empty())
            return reject("rooted owner set is not exactly the selected source set");
        std::size_t dictionaryItems = 0u;
        std::vector<const DRW_Dictionary*> sourceDictionaries{&nod, owner};
        if (customOwner != nullptr)
            sourceDictionaries.push_back(customOwner);
        for (const DRW_Dictionary* dictionary : sourceDictionaries) {
            std::size_t estimated = 0u, items = 0u;
            if (!estimateDictionaryTypedBytes(*dictionary, estimated, items)
                || estimated > kMaxAdapterNamedResourceTypedRetainedBytes
                    - retainedBytes
                || items > kMaxAdapterNamedResourceTypedRecords
                    - dictionaryItems
                || !m_dwgDictionaryVarOutputDictionaries.emplace(
                    dictionary->handle, *dictionary).second)
                return reject("NOD/owner dictionary snapshot exceeds bounds or aliases");
            retainedBytes += estimated;
            dictionaryItems += items;
        }
        if (m_dwgDictionaryVarOutputSources.size()
                != cData->dictionaryVars.size()
            || m_dwgDictionaryVarOutputDictionaries.size() != sourceDictionaries.size()
            || dictionaryItems > kMaxAdapterNamedResourceTypedRecords)
            return reject("source or dictionary snapshot set is incomplete");
        m_dwgDictionaryVarOutputOwner = cData;
        m_dwgDictionaryVarOutputGeneration = cData->importGeneration;
        m_dwgDictionaryVarOutputVersion = cData->sourceVersion;
        m_dwgDictionaryVarTargetVersion = version;
        m_dwgDictionaryVarOutputBinary = binary;
        m_dwgDictionaryVarOutputBytes = retainedBytes;
        return hasUnchangedDwgDictionaryVars()
            || reject("source changed while DICTIONARYVAR snapshot was prepared");
    } catch (...) {
        m_dwgDictionaryVarOutputSources.clear();
        m_dwgDictionaryVarOutputDictionaries.clear();
        m_dwgDictionaryVarOutputOwner = nullptr;
        m_dwgDictionaryVarOutputBytes = 0u;
        return reject("allocation or source validation exception");
    }
}

bool dx_iface::hasUnchangedDwgDictionaryVars() const noexcept {
    const DRW::Version sourceVersion = cData != nullptr
        ? cData->sourceVersion : DRW::UNKNOWNV;
    if (m_dwgDictionaryVarOutputSources.empty())
        return m_dwgDictionaryVarOutputOwner == nullptr
            && m_dwgDictionaryVarOutputDictionaries.empty()
            && m_dwgDictionaryVarOutputBytes == 0u;
    if (cData == nullptr || m_dwgDictionaryVarOutputOwner != cData
        || m_dwgDictionaryVarOutputGeneration != cData->importGeneration
        || (sourceVersion != DRW::AC1014
            && sourceVersion != DRW::AC1018
            && sourceVersion != DRW::AC1021
            && sourceVersion != DRW::AC1024)
        || m_dwgDictionaryVarOutputVersion != sourceVersion
        || m_dwgDictionaryVarTargetVersion
            != (sourceVersion == DRW::AC1014 ? DRW::AC1014
                : sourceVersion == DRW::AC1021 ? DRW::AC1021 : DRW::AC1024)
        || m_dwgDictionaryVarOutputBytes
            > kMaxAdapterNamedResourceTypedRetainedBytes
        || cData->sourceFormat != dx_source_format::DWG
        || !cData->hasSingleSuccessfulNamedResourceImport()
        || !cData->hasNamedObjectDictionary
        || cData->dictionaryVars.size()
            != m_dwgDictionaryVarOutputSources.size()
        || m_extensionDictionaryVarHandles.size()
            != m_dwgDictionaryVarOutputSources.size()
        || (m_dwgDictionaryVarOutputDictionaries.size() != 2u
            && (sourceVersion != DRW::AC1024
                || m_dwgDictionaryVarOutputDictionaries.size() != 3u)))
        return false;
    try {
        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionDictionaryVarHandles.size());
        for (const std::uint32_t handle : m_extensionDictionaryVarHandles)
            if (!selected.insert(handle).second
                || m_dwgDictionaryVarOutputSources.count(handle) != 1u)
                return false;
        std::unordered_set<std::uint32_t> observed;
        observed.reserve(cData->dictionaryVars.size());
        for (const DRW_DictionaryVar& current : cData->dictionaryVars) {
            const auto source = m_dwgDictionaryVarOutputSources.find(
                current.handle);
            if (source == m_dwgDictionaryVarOutputSources.end()
                || !observed.insert(current.handle).second
                || !standardDwgCommonEqual(source->second.model, current,
                                            sourceVersion)
                || source->second.model.m_schema != current.m_schema
                || source->second.model.m_value != current.m_value)
                return false;
        }
        const auto dictionaryUnchanged = [this, sourceVersion](
                const DRW_Dictionary& current) {
            const auto source = m_dwgDictionaryVarOutputDictionaries.find(
                current.handle);
            return source != m_dwgDictionaryVarOutputDictionaries.end()
                && standardDwgModelsEqual(source->second, current,
                    sourceVersion, dwgObjType::DICTIONARY);
        };
        if (observed.size() != m_dwgDictionaryVarOutputSources.size()
            || selected.size() != m_dwgDictionaryVarOutputSources.size()
            || !dictionaryUnchanged(cData->namedObjectDictionary))
            return false;
        std::size_t foundDictionaries = 1u;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (m_dwgDictionaryVarOutputDictionaries.count(
                    dictionary.handle) == 0u)
                continue;
            if (!dictionaryUnchanged(dictionary))
                return false;
            ++foundDictionaries;
        }
        if (foundDictionaries != m_dwgDictionaryVarOutputDictionaries.size())
            return false;

        if (sourceVersion == DRW::AC1014) {
            if (m_dwgDictionaryVarOutputDictionaries.size() != 2u
                || m_dwgDictionaryVarOutputSources.size() != 1u
                || cData->dwgReadOutcome.opaqueSourceCaptureFailed
                || !cData->hasCompleteDwgDictionaryEntry(
                    0xcu, "ACDBVARIABLEDICTIONARY", 0x22u)
                || !cData->hasCompleteDwgDictionaryEntry(0x22u, "DIMADEC", 0x23u))
                return false;
            const auto nod = m_dwgDictionaryVarOutputDictionaries.find(0xcu);
            const auto owner = m_dwgDictionaryVarOutputDictionaries.find(0x22u);
            const auto variable = m_dwgDictionaryVarOutputSources.find(0x23u);
            if (nod == m_dwgDictionaryVarOutputDictionaries.end()
                || owner == m_dwgDictionaryVarOutputDictionaries.end()
                || variable == m_dwgDictionaryVarOutputSources.end())
                return false;
            const auto generation = cData->importGeneration;
            const dx_data::StandardDwgFrameKey nodKey{generation, 0xcu};
            const dx_data::StandardDwgFrameKey ownerKey{generation, 0x22u};
            const dx_data::StandardDwgFrameKey variableKey{generation, 0x23u};
            const auto nodFrame = cData->m_standardDwgObjectFrames.find(nodKey);
            const auto ownerFrame = cData->m_standardDwgObjectFrames.find(ownerKey);
            const auto variableFrame = cData->m_opaqueDwgSourceFrames.find(variableKey);
            if (nodFrame == cData->m_standardDwgObjectFrames.end()
                || ownerFrame == cData->m_standardDwgObjectFrames.end()
                || variableFrame == cData->m_opaqueDwgSourceFrames.end()
                || cData->m_opaqueDwgSourceFrameIdentities.count(nodKey) != 1u
                || cData->m_opaqueDwgSourceFrameIdentities.count(ownerKey) != 1u
                || cData->m_opaqueDwgSourceFrameIdentities.count(variableKey) != 1u
                || !nodFrame->second.typedBaseline || !ownerFrame->second.typedBaseline
                || !nodFrame->second.payloadMatched || !ownerFrame->second.payloadMatched
                || !standardDwgModelsEqual(*nodFrame->second.typedBaseline, nod->second,
                                           sourceVersion, dwgObjType::DICTIONARY)
                || !standardDwgModelsEqual(*ownerFrame->second.typedBaseline, owner->second,
                                           sourceVersion, dwgObjType::DICTIONARY))
                return false;
            return dx_ac1014_dictionaryvar_wire::dictionary(nodFrame->second.raw,
                                                            nod->second, true)
                && dx_ac1014_dictionaryvar_wire::dictionary(ownerFrame->second.raw,
                                                            owner->second, false)
                && dx_ac1014_dictionaryvar_wire::variable(variableFrame->second,
                                                          variable->second.model);
        }

        // Only the exact witnessed AC1024 variable dictionary uses this wire
        // proof. Select it from the frozen typed graph so changing or removing
        // retained bytes during the transaction cannot bypass the recheck.
        const auto owner = m_dwgDictionaryVarOutputDictionaries.find(0x66u);
        if (sourceVersion != DRW::AC1024 || cData->namedObjectDictionary.handle != 0xCu
            || m_dwgDictionaryVarOutputDictionaries.size() != 2u
            || m_dwgDictionaryVarOutputSources.size() != 7u
            || owner == m_dwgDictionaryVarOutputDictionaries.end()
            || !dx_ac1024_dictionaryvar_wire::matchesProfile(owner->second)
            || !std::all_of(m_dwgDictionaryVarOutputSources.begin(),
                m_dwgDictionaryVarOutputSources.end(), [](const auto& item) {
                    return dx_ac1024_dictionaryvar_wire::matchesProfile(item.second.model);
                }))
            return true;

        const auto generation = cData->importGeneration;
        const dx_data::StandardDwgFrameKey ownerKey{generation, owner->first};
        dx_dwgDictionaryCloningSource cloning;
        if (cData->dwgReadOutcome.opaqueSourceCaptureFailed
            || !cData->hasCompleteDwgDictionaryEntry(0xCu, "AcDbVariableDictionary", owner->first)
            || !cData->getDwgDictionaryCloningSource(owner->first, cloning)
            || !cloning.currentValueMatchesBaseline
            || cData->m_opaqueDwgSourceFrameIdentities.count(ownerKey) != 1u)
            return false;

        const auto& frame = cData->m_standardDwgObjectFrames.at(ownerKey);
        if (!standardDwgModelsEqual(*frame.typedBaseline, owner->second,
                                   sourceVersion, dwgObjType::DICTIONARY)
            || !dx_ac1024_dictionaryvar_wire::observeRoot(frame.raw, owner->second))
            return false;
        for (const auto& entry : owner->second.m_entries) {
            const dx_data::StandardDwgFrameKey key{generation, entry.m_handle};
            const auto raw = cData->m_opaqueDwgSourceFrames.find(key);
            const auto value = m_dwgDictionaryVarOutputSources.find(entry.m_handle);
            if (!cData->hasCompleteDwgDictionaryEntry(owner->first, entry.m_name.c_str(), entry.m_handle)
                || cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u
                || raw == cData->m_opaqueDwgSourceFrames.end()
                || value == m_dwgDictionaryVarOutputSources.end()
                || !dx_ac1024_dictionaryvar_wire::observeVariable(raw->second, value->second.model))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

// CTABLESTYLE stores a name, not a handle. In complete DWG exports, bind
// that name to one selected, staged TABLESTYLE and its rooted dictionary.
// The existing dictionary-variable and TABLESTYLE output inspectors prove
// their actual serialized fields and identities independently.
bool dx_iface::hasClosedDwgCurrentTableStyle() const noexcept {
    if (m_dwgDictionaryVarOutputSources.empty()) return true;
    if (!cData || !hasUnchangedDwgDictionaryVars()) return false;
    try {
        const auto nod = m_dwgDictionaryVarOutputDictionaries.find(
            cData->namedObjectDictionary.handle);
        if (nod == m_dwgDictionaryVarOutputDictionaries.end()) return false;
        const DRW_Dictionary::Entry* variableRoot = nullptr;
        for (const auto& entry : nod->second.m_entries) {
            if (layoutSymbolKey(entry.m_name) != "ACDBVARIABLEDICTIONARY") continue;
            if (variableRoot) return false;
            variableRoot = &entry;
        }
        if (!variableRoot) return false;
        const auto owner = m_dwgDictionaryVarOutputDictionaries.find(variableRoot->m_handle);
        if (owner == m_dwgDictionaryVarOutputDictionaries.end()) return false;
        const DRW_Dictionary::Entry* currentEntry = nullptr;
        for (const auto& entry : owner->second.m_entries) {
            if (layoutSymbolKey(entry.m_name) != "CTABLESTYLE") continue;
            if (currentEntry) return false;
            currentEntry = &entry;
        }
        if (!currentEntry) return true;
        const auto variable = m_dwgDictionaryVarOutputSources.find(currentEntry->m_handle);
        if (variable == m_dwgDictionaryVarOutputSources.end()
            || variable->second.model.parentHandle != owner->first
            || variable->second.model.m_value.empty()
            || m_dwgTableStyleDictionarySources.size() != 1u
            || m_dwgTableStyleOutputSources.empty()
            || !hasUnchangedDwgTableStyleOutputSources()) return false;
        const auto& dictionary = m_dwgTableStyleDictionarySources.begin()->second;
        return dx_current_tablestyle_reference::resolves(
            variable->second.model.m_value, dictionary, m_dwgTableStyleOutputSources);
    } catch (...) { return false; }
}

bool dx_iface::prepareDwgScales(DRW::Version version,
                                bool binary, bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "SCALE DWG source snapshot rejected: " << reason
                      << '\n';
        return false;
    };
    const auto rejectScale = [debug](std::uint32_t handle,
                                     const char* reason) {
        if (debug)
            std::cerr << "SCALE DWG source snapshot rejected at handle "
                      << proxyHandleString(handle) << ": " << reason
                      << '\n';
        return false;
    };
    m_dwgScaleOutputSources.clear();
    m_dwgScaleOutputDictionaries.clear();
    m_dwgScaleOutputOwner = nullptr;
    m_dwgScaleOutputGeneration = 0u;
    m_dwgScaleOutputVersion = DRW::UNKNOWNV;
    m_dwgScaleTargetVersion = DRW::UNKNOWNV;
    m_dwgScaleOutputBinary = false;
    m_dwgScalesInspected = false;
    m_dwgScaleOutputBytes = 0u;
    if (cData == nullptr)
        return reject("no source container");
    if (cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024))
        return true;
    if (cData->scales.empty() && m_extensionScaleHandles.empty())
        return true;
    if (version != cData->sourceVersion
        || !cData->hasSingleSuccessfulNamedResourceImport()
        || !cData->hasNamedObjectDictionary
        || !validateNamedObjectRootForExport(
            *cData, "ACAD_SCALELIST", true)
        || cData->scales.empty()
        || m_extensionScaleHandles.size() != cData->scales.size()) {
        if (debug)
            std::cerr << "SCALE DWG source snapshot gate: target="
                      << static_cast<int>(version) << " source="
                      << static_cast<int>(cData->sourceVersion)
                      << " receipt="
                      << cData->hasSingleSuccessfulNamedResourceImport()
                      << " NOD=" << cData->hasNamedObjectDictionary
                      << " root=" << validateNamedObjectRootForExport(
                             *cData, "ACAD_SCALELIST", true)
                      << " scales=" << cData->scales.size()
                      << " selected=" << m_extensionScaleHandles.size()
                      << '\n';
        return reject("version, import receipt, root, or selected-count gate");
    }

    try {
        const std::uint32_t nodHandle =
            cData->namedObjectDictionary.handle;
        if (nodHandle == 0u || nodHandle == DRW::NoHandle
            || !cData->namedObjectDictionary.hasCompleteDwgEntries())
            return reject("NOD handle or complete membership is invalid");
        const DRW_Dictionary::Entry* rootEntry = nullptr;
        for (const DRW_Dictionary::Entry& entry :
             cData->namedObjectDictionary.m_entries) {
            if (!asciiIdentifierEquals(entry.m_name, "ACAD_SCALELIST"))
                continue;
            if (rootEntry != nullptr)
                return reject("ACAD_SCALELIST NOD root is duplicated");
            rootEntry = &entry;
        }
        if (rootEntry == nullptr || rootEntry->m_handle == 0u
            || rootEntry->m_handle == DRW::NoHandle)
            return reject("ACAD_SCALELIST NOD root target is invalid");
        const DRW_Dictionary* scaleDictionary = nullptr;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (dictionary.handle != rootEntry->m_handle)
                continue;
            if (scaleDictionary != nullptr)
                return reject("ACAD_SCALELIST dictionary handle is ambiguous");
            scaleDictionary = &dictionary;
        }
        if (scaleDictionary == nullptr)
            return reject("ACAD_SCALELIST dictionary is missing");
        if (scaleDictionary->parentHandle != nodHandle)
            return reject("ACAD_SCALELIST dictionary parent is not the NOD");
        if (scaleDictionary->flags != 0)
            return reject("ACAD_SCALELIST dictionary flags are unsupported");
        if (scaleDictionary->countCap)
            return reject("ACAD_SCALELIST dictionary has a capped entry count");
        if (!scaleDictionary->hasCompleteDwgEntries())
            return reject("ACAD_SCALELIST dictionary membership is incomplete");
        if (scaleDictionary->hasDataStorageBinaryData())
            return reject("ACAD_SCALELIST dictionary has DataStorage payload");
        if (!scaleDictionary->hasDwgCommonLinkTail())
            return reject("ACAD_SCALELIST dictionary common links were not validated");
        if (scaleDictionary->xDictHandle != 0u)
            return reject("ACAD_SCALELIST dictionary has an extension dictionary");
        if (!scaleDictionary->appData.empty())
            return reject("ACAD_SCALELIST dictionary has application data");
        if (!scaleDictionary->extData.empty())
            return reject("ACAD_SCALELIST dictionary has extended data");
        if (!scaleDictionary->pendingAppIdResolutions.empty())
            return reject("ACAD_SCALELIST dictionary has unresolved APPID references");
        if (!scaleDictionary->pendingLayerRefResolutions.empty())
            return reject("ACAD_SCALELIST dictionary has unresolved LAYER references");
        if (scaleDictionary->m_entries.size() != cData->scales.size())
            return reject("ACAD_SCALELIST entry count differs from typed SCALE count");

        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionScaleHandles.size());
        for (std::uint32_t handle : m_extensionScaleHandles)
            if (handle == 0u || handle == DRW::NoHandle
                || !selected.insert(handle).second)
                return reject("selected SCALE handles are invalid or duplicated");

        std::unordered_map<std::uint32_t, const DRW_Dictionary::Entry*>
            entriesByHandle;
        std::unordered_set<UTF8STRING> entryNames;
        entriesByHandle.reserve(scaleDictionary->m_entries.size());
        entryNames.reserve(scaleDictionary->m_entries.size());
        for (const DRW_Dictionary::Entry& entry :
             scaleDictionary->m_entries) {
            if (entry.m_handle == 0u || entry.m_handle == DRW::NoHandle
                || entry.m_name.empty()
                || !entriesByHandle.emplace(entry.m_handle, &entry).second
                || !entryNames.insert(entry.m_name).second)
                return reject("ACAD_SCALELIST entries are invalid or aliased");
        }

        std::size_t retainedBytes = 0u;
        for (const DRW_Scale& scale : cData->scales) {
            const auto entry = entriesByHandle.find(scale.handle);
            if (selected.erase(scale.handle) != 1u)
                return rejectScale(scale.handle,
                    "identity is not selected by the rooted output graph");
            if (entry == entriesByHandle.end())
                return rejectScale(scale.handle,
                    "source identity is absent from ACAD_SCALELIST membership");
            if (scale.tType != DRW::SCALE
                || scale.parentHandle != scaleDictionary->handle)
                return rejectScale(scale.handle,
                    "record type or owner dictionary does not match");
            if (scale.reactorCount() != 1u
                || scale.reactorHandles.size() != 1u
                || scale.reactorHandles.front() != scaleDictionary->handle)
                return rejectScale(scale.handle,
                    "reactor is not the unique ACAD_SCALELIST owner");
            if (scale.xDictHandle != 0u || scale.flags != 0
                || scale.extensionDictionaryFlag() != 1u
                || scale.hasDataStorageBinaryData()
                || scale.hasDwgCommonLinkTail()
                || !scale.appData.empty() || !scale.extData.empty()
                || !scale.pendingAppIdResolutions.empty()
                || !scale.pendingLayerRefResolutions.empty())
                return rejectScale(scale.handle,
                    "common metadata is outside the admitted writer profile");
            if (scale.flag > static_cast<std::uint16_t>(INT16_MAX))
                return rejectScale(scale.handle,
                    "flag is outside the signed DXF short profile");
            if (scale.name.empty() || !std::isfinite(scale.paperUnits)
                || !std::isfinite(scale.drawingUnits)
                || scale.paperUnits <= 0.0 || scale.drawingUnits <= 0.0)
                return rejectScale(scale.handle,
                    "name or unit fields are outside the admitted profile");
            std::size_t estimated = 0u;
            if (!estimateNamedResourceTypedBytes(scale, estimated)
                || !addAssociativeRetainedBytes(
                    sizeof(std::pair<const std::uint32_t,
                                     DwgScaleOutputSource>)
                        + 4u * sizeof(void*), estimated)
                || estimated > kMaxAdapterNamedResourceTypedRetainedBytes
                    - retainedBytes
                || !m_dwgScaleOutputSources.emplace(
                    scale.handle, DwgScaleOutputSource{scale}).second)
                return reject("SCALE source snapshot exceeds bounds or aliases");
            retainedBytes += estimated;
        }
        if (!selected.empty()
            || m_dwgScaleOutputSources.size() != cData->scales.size())
            return reject("SCALE source set is not completely rooted");

        std::size_t dictionaryItems = 0u;
        for (const DRW_Dictionary* dictionary :
             {static_cast<const DRW_Dictionary*>(
                  &cData->namedObjectDictionary),
              scaleDictionary}) {
            std::size_t estimated = 0u, items = 0u;
            if (!estimateDictionaryTypedBytes(
                    *dictionary, estimated, items)
                || !addAssociativeRetainedBytes(
                    sizeof(std::pair<const std::uint32_t,
                                     DRW_Dictionary>)
                        + 4u * sizeof(void*), estimated)
                || estimated > kMaxAdapterNamedResourceTypedRetainedBytes
                    - retainedBytes
                || items > kMaxAdapterNamedResourceTypedRecords
                    - dictionaryItems
                || !m_dwgScaleOutputDictionaries.emplace(
                    dictionary->handle, *dictionary).second)
                return reject("SCALE dictionary snapshot exceeds bounds or aliases");
            retainedBytes += estimated;
            dictionaryItems += items;
        }
        if (m_dwgScaleOutputDictionaries.size() != 2u
            || dictionaryItems > kMaxAdapterNamedResourceTypedRecords)
            return reject("NOD and SCALE dictionary snapshot set is incomplete");
        m_dwgScaleOutputOwner = cData;
        m_dwgScaleOutputGeneration = cData->importGeneration;
        m_dwgScaleOutputVersion = cData->sourceVersion;
        m_dwgScaleTargetVersion = version;
        m_dwgScaleOutputBinary = binary;
        m_dwgScaleOutputBytes = retainedBytes;
        return hasUnchangedDwgScales()
            || reject("source changed while SCALE output snapshot was prepared");
    } catch (...) {
        m_dwgScaleOutputSources.clear();
        m_dwgScaleOutputDictionaries.clear();
        m_dwgScaleOutputOwner = nullptr;
        m_dwgScaleOutputBytes = 0u;
        return reject("allocation or source validation exception");
    }
}

bool dx_iface::hasUnchangedDwgScales() const noexcept {
    if (m_dwgScaleOutputSources.empty())
        return m_dwgScaleOutputOwner == nullptr
            && m_dwgScaleOutputDictionaries.empty()
            && m_dwgScaleOutputBytes == 0u;
    if (cData == nullptr || m_dwgScaleOutputOwner != cData
        || m_dwgScaleOutputGeneration != cData->importGeneration
        || m_dwgScaleOutputVersion != cData->sourceVersion
        || m_dwgScaleTargetVersion != cData->sourceVersion
        || m_dwgScaleOutputBytes
            > kMaxAdapterNamedResourceTypedRetainedBytes
        || cData->sourceFormat != dx_source_format::DWG
        || !cData->hasSingleSuccessfulNamedResourceImport()
        || !cData->hasNamedObjectDictionary
        || cData->scales.size() != m_dwgScaleOutputSources.size()
        || m_extensionScaleHandles.size()
            != m_dwgScaleOutputSources.size()
        || m_dwgScaleOutputDictionaries.size() != 2u)
        return false;
    try {
        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionScaleHandles.size());
        for (std::uint32_t handle : m_extensionScaleHandles)
            if (!selected.insert(handle).second
                || m_dwgScaleOutputSources.count(handle) != 1u)
                return false;

        std::unordered_set<std::uint32_t> currentScaleHandles;
        currentScaleHandles.reserve(cData->scales.size());
        for (const DRW_Scale& current : cData->scales) {
            const auto source = m_dwgScaleOutputSources.find(current.handle);
            if (source == m_dwgScaleOutputSources.end()
                || !currentScaleHandles.insert(current.handle).second
                || !standardDwgCommonEqual(
                    source->second.model, current, cData->sourceVersion)
                || !scaleFieldsEqual(source->second.model, current))
                return false;
        }
        if (currentScaleHandles.size() != m_dwgScaleOutputSources.size())
            return false;

        const auto dictionaryUnchanged =
            [this](const DRW_Dictionary& current) {
                const auto source = m_dwgScaleOutputDictionaries.find(
                    current.handle);
                return source != m_dwgScaleOutputDictionaries.end()
                    && standardDwgModelsEqual(
                        source->second, current, cData->sourceVersion,
                        dwgObjType::DICTIONARY);
            };
        if (!dictionaryUnchanged(cData->namedObjectDictionary))
            return false;
        std::size_t foundDictionaries = 1u;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (m_dwgScaleOutputDictionaries.count(dictionary.handle) == 0u)
                continue;
            if (!dictionaryUnchanged(dictionary))
                return false;
            ++foundDictionaries;
        }
        return foundDictionaries == m_dwgScaleOutputDictionaries.size();
    } catch (...) {
        return false;
    }
}
