
bool dx_iface::finalizeDwgLayerStateOutputDependencies() const noexcept {
    if (!hasUnchangedDwgLayerStateOutputSource()) return false;
    if (!m_dwgLayerStateOutputPrepared) return true;
    if (!m_dwgLayerStateOutputInspected) return false;
    const auto& source = m_dwgLayerStateOutputSource;
    if (!source.nestedDictionary) return true;
    if (!dxfW || !cData || !source.nestedRecord || !m_dwgLayerStateAppIdTableInspected
        || !m_dwgLayerStateNestedInspected || !m_dwgScalesInspected || !hasUnchangedDwgScales()) return false;
    try {
    const auto app = dxfW->dxfWriteEmittedSourceTableHandle(0x12u);
    const auto root = dxfW->remapHandle(source.extensionDictionary.handle);
    const auto states = dxfW->remapHandle(source.layerStatesDictionary.handle);
    const auto dictionary = dxfW->remapHandle(source.nestedDictionary->handle);
    const auto record = dxfW->remapHandle(source.nestedRecord->handle);
    const auto parent = dxfW->remapHandle(source.layerStateRecord.handle);
    const auto scale = std::find_if(cData->scales.begin(), cData->scales.end(),
        [&source](const DRW_Scale& value) { return value.handle == source.nestedScaleHandle; });
    if (!app || app == DRW::NoHandle
        || !dxfW->dxfWriteSourceObjectHasIdentity(source.extensionDictionary.handle, root,
                                                   "DICTIONARY", "OBJECTS", 2u)
        || !dxfW->dxfWriteSourceObjectHasIdentity(source.layerStatesDictionary.handle, states,
                                                   "DICTIONARY", "OBJECTS", root)
        || !dxfW->dxfWriteSourceObjectHasIdentity(source.layerStateRecord.handle, parent,
                                                   "XRECORD", "OBJECTS", states)) return false;
    for (const auto& companion : source.layerStateCompanionDictionaries)
        if (!dxfW->dxfWriteSourceObjectHasIdentity(companion.handle, dxfW->remapHandle(companion.handle),
                                                   "DICTIONARY", "OBJECTS", root)) return false;
    return app && app != DRW::NoHandle
        && dxfW->dxfWriteSourceTableHasIdentity(0x12u, app, "APPID", 9u)
        && dxfW->dxfWriteSourceObjectHasIdentity(source.nestedDictionary->handle, dictionary,
                                                 "DICTIONARY", "OBJECTS", parent)
        && dxfW->dxfWriteSourceObjectHasIdentity(source.nestedRecord->handle, record,
                                                 "XRECORD", "OBJECTS", dictionary)
        && scale != cData->scales.end()
        && dxfW->dxfWriteSourceObjectHasIdentity(scale->parentHandle, dxfW->remapHandle(scale->parentHandle),
                                                 "DICTIONARY", "OBJECTS", dxfW->remapHandle(cData->namedObjectDictionary.handle))
        && dxfW->dxfWriteSourceObjectHasIdentity(scale->handle, dxfW->remapHandle(scale->handle),
                                                 "SCALE", "OBJECTS", dxfW->remapHandle(scale->parentHandle));
    } catch (...) { return false; }
}

bool dx_iface::inspectDwgLayerStateOutput(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dwgLayerStateOutputInspected = false;
    if (!m_dwgLayerStateOutputPrepared)
        return true;
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "LayerStates DWG staged output rejected: " << reason
                      << '\n';
        return false;
    };
    const bool compatibleTarget =
        m_dwgLayerStateOutputSourceVersion == DRW::AC1024
            ? view.version == DRW::AC1024
        : m_dwgLayerStateOutputSourceVersion == DRW::AC1021
            && (view.version == DRW::AC1021
                || view.version == DRW::AC1024);
    if (cData == nullptr || dxfW == nullptr
        || view.version != dxfW->getVersion() || !compatibleTarget
        || !hasUnchangedDwgLayerStateOutputSource())
        return reject("source snapshot or output version");
    const bool threeRoot = m_dwgLayerStateOutputSource.nestedDictionary.has_value();
    if (threeRoot && (!m_dwgLayerStateAppIdTableInspected || !m_dwgScalesInspected
        || !hasUnchangedDwgScales() || !inspectDwgLayerStateNestedObjects(view)))
        return reject("AC1024 three-root staged dependencies are not yet qualified");
    const auto& tableProof = m_standardDwgLayerControlOutputProof;
    const auto& source = m_dwgLayerStateOutputSource;
    if (!tableProof.inspected || !tableProof.matched
        || tableProof.generation != m_dwgLayerStateOutputGeneration
        || tableProof.sourceControl != source.layerControlHandle
        || tableProof.sourceDictionary != source.extensionDictionary.handle
        || tableProof.emittedTable != 2u)
        return reject("LAYER_CONTROL to emitted LAYER TABLE proof");
    try {
        const auto mapHandle = [this, &source](std::uint32_t input,
                                               std::uint32_t& output) {
            output = 0u;
            if (input == 0u)
                return true;
            if (input == source.layerControlHandle) {
                output = 2u;
                return true;
            }
            if (source.nestedScaleHandle && input == source.nestedScaleHandle) {
                const auto scale = std::find_if(cData->scales.begin(), cData->scales.end(),
                    [input](const DRW_Scale& value) { return value.handle == input; });
                const auto* context = dxfW->getWritingContext();
                if (scale == cData->scales.end() || context == nullptr
                    || context->ambiguousSourceHandles.count(input) != 0u
                    || context->ambiguousSourceHandles.count(scale->parentHandle) != 0u) return false;
                output = dxfW->remapHandle(input);
                const auto owner = dxfW->remapHandle(scale->parentHandle);
                return output && output != DRW::NoHandle && owner && owner != DRW::NoHandle
                    && dxfW->dxfWriteRecordHandleCount(output) == 1u
                    && dxfW->dxfWriteRecordHasIdentity(output, "SCALE", "OBJECTS")
                    && dxfW->dxfWriteRecordHasOwner(output, owner);
            }
            const auto* context = dxfW->getWritingContext();
            if (input == DRW::NoHandle || context == nullptr)
                return false;
            const DRW_XRecord& record = source.layerStateRecord;
            const bool isSelectedPayloadReference = std::any_of(
                record.m_handleValues.begin(), record.m_handleValues.end(),
                [input](const auto& reference) {
                    return reference.second == input
                        && (reference.first == 330 || reference.first == 331);
                });
            if (isSelectedPayloadReference) {
                // A payload group 330/331 supplies a typed table-reference
                // role. Resolve this selected LayerStates XRECORD through its
                // witnessed LAYER/LTYPE table binding, including when the
                // source table identity needs remapping.
                if (input == record.handle || input == record.parentHandle
                    || input == source.layerControlHandle
                    || input == source.extensionDictionary.handle
                    || input == source.layerStatesDictionary.handle
                    || input == record.xDictHandle
                    || std::find(record.reactorHandles.begin(),
                        record.reactorHandles.end(), input)
                        != record.reactorHandles.end()
                    || std::any_of(
                        source.layerStateCompanionDictionaries.begin(),
                        source.layerStateCompanionDictionaries.end(),
                        [input](const DRW_Dictionary& dictionary) {
                            return dictionary.handle == input;
                        }))
                    return false;
                bool roleFound = false;
                std::uint32_t roleOutput = 0u;
                for (const auto& reference : record.m_handleValues) {
                    if (reference.second != input)
                        continue;
                    std::uint32_t emitted = 0u;
                    if (reference.first == 330) {
                        const auto layer = std::find_if(
                            cData->layers.begin(), cData->layers.end(),
                            [input](const DRW_Layer& candidate) {
                                return candidate.handle == input;
                            });
                        if (layer == cData->layers.end()
                            || layer->parentHandle
                                != source.layerControlHandle
                            || std::count_if(cData->layers.begin(),
                                cData->layers.end(), [input](
                                    const DRW_Layer& candidate) {
                                    return candidate.handle == input;
                                }) != 1u)
                            return false;
                        emitted = dxfW->dxfWriteEmittedSourceTableHandle(input);
                        if (dxfW->dxfWriteRecordHandleCount(emitted) != 1u
                            || !dxfW->dxfWriteRecordHasIdentity(
                                emitted, "LAYER", "TABLES"))
                            return false;
                    } else if (reference.first == 331) {
                        const auto lineType = std::find_if(
                            cData->lineTypes.begin(), cData->lineTypes.end(),
                            [input](const DRW_LType& candidate) {
                                return candidate.handle == input;
                            });
                        if (lineType == cData->lineTypes.end()
                            || std::count_if(cData->lineTypes.begin(),
                                cData->lineTypes.end(), [input](
                                    const DRW_LType& candidate) {
                                    return candidate.handle == input;
                                }) != 1u)
                            return false;
                        emitted = dxfW->dxfWriteSourceLinetypeTargetHandle(
                            input);
                        if (emitted == 0u || emitted == DRW::NoHandle
                            || dxfW->dxfWriteRecordHandleCount(emitted) != 1u
                            || !dxfW->dxfWriteRecordHasIdentity(
                                emitted, "LTYPE", "TABLES"))
                            return false;
                    } else {
                        return false;
                    }
                    if (roleFound && roleOutput != emitted)
                        return false;
                    roleFound = true;
                    roleOutput = emitted;
                }
                if (!roleFound || roleOutput == 0u
                    || roleOutput == DRW::NoHandle)
                    return false;
                output = roleOutput;
                return true;
            }
            if (context->ambiguousSourceHandles.count(input) != 0u)
                return false;
            output = dxfW->remapHandle(input);
            return output != 0u && output != DRW::NoHandle;
        };
        std::uint32_t emittedExtension = 0u;
        std::uint32_t emittedStates = 0u;
        std::uint32_t emittedLayerStateRecord = 0u;
        if (!mapHandle(source.extensionDictionary.handle, emittedExtension)
            || !mapHandle(source.layerStatesDictionary.handle, emittedStates)
            || (source.hasLayerStateRecord
                && !mapHandle(source.layerStateRecord.handle,
                              emittedLayerStateRecord))
            || emittedExtension == emittedStates
            || dxfW->dxfWriteRecordHandleCount(2u) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(2u, "TABLE", "TABLES")
            || !dxfW->dxfWriteRecordHasOwner(2u, 0u)
            || dxfW->dxfWriteRecordHandleCount(emittedExtension) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedExtension, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(emittedExtension, 2u)
            || dxfW->dxfWriteRecordHandleCount(emittedStates) != 1u
            || !dxfW->dxfWriteRecordHasIdentity(
                emittedStates, "DICTIONARY", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(
                emittedStates, emittedExtension)
            || (source.hasLayerStateRecord
                && (emittedLayerStateRecord == 0u
                    || emittedLayerStateRecord == emittedStates
                    || emittedLayerStateRecord == emittedExtension
                    || dxfW->dxfWriteRecordHandleCount(
                        emittedLayerStateRecord) != 1u
                    || !dxfW->dxfWriteRecordHasIdentity(
                        emittedLayerStateRecord, "XRECORD", "OBJECTS")
                    || !dxfW->dxfWriteRecordHasOwner(
                        emittedLayerStateRecord, emittedStates))))
            return reject("dictionary identities or owner roles");

        std::map<std::uint32_t, const DRW_Dictionary*>
            expectedDictionaries;
        expectedDictionaries.emplace(
            emittedExtension, &source.extensionDictionary);
        expectedDictionaries.emplace(emittedStates,
                                     &source.layerStatesDictionary);
        std::map<std::uint32_t, const DRW_XRecord*> expectedXrecords;
        if (source.hasLayerStateRecord
            && !expectedXrecords.emplace(
                emittedLayerStateRecord, &source.layerStateRecord).second)
            return reject("LayerStates XRECORD identity is duplicated");
        if (threeRoot) {
            std::uint32_t emittedNestedDictionary = 0u, emittedNestedRecord = 0u;
            if (!source.nestedRecord
                || !mapHandle(source.nestedDictionary->handle, emittedNestedDictionary)
                || !mapHandle(source.nestedRecord->handle, emittedNestedRecord)
                || dxfW->dxfWriteRecordHandleCount(emittedNestedDictionary) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(emittedNestedDictionary, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emittedNestedDictionary, emittedLayerStateRecord)
                || dxfW->dxfWriteRecordHandleCount(emittedNestedRecord) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(emittedNestedRecord, "XRECORD", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emittedNestedRecord, emittedNestedDictionary)
                || !expectedDictionaries.emplace(emittedNestedDictionary, &*source.nestedDictionary).second
                || !expectedXrecords.emplace(emittedNestedRecord, &*source.nestedRecord).second)
                return reject("nested LayerStates identities or owner roles");
        }
        for (const DRW_Dictionary& companion :
             source.layerStateCompanionDictionaries) {
            std::uint32_t emittedCompanion = 0u;
            if (!mapHandle(companion.handle, emittedCompanion)
                || emittedCompanion == emittedExtension
                || emittedCompanion == emittedStates
                || dxfW->dxfWriteRecordHandleCount(emittedCompanion) != 1u
                || !dxfW->dxfWriteRecordHasIdentity(
                    emittedCompanion, "DICTIONARY", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(
                    emittedCompanion, emittedExtension)
                || !expectedDictionaries.emplace(
                    emittedCompanion, &companion).second)
                return reject("LayerStates companion dictionary identity or owner role");
        }

        std::set<std::uint32_t> seen;
        std::set<std::uint32_t> seenXrecords;
        std::string_view selectedName;
        bool bodyMismatch = false;
        const bool inspected = dx_standard_output::inspectSelected(
            view,
            [&selectedName, &expectedDictionaries, &expectedXrecords](
                    std::string_view name, std::uint32_t handle) {
                selectedName = name;
                return (name == "DICTIONARY"
                        && expectedDictionaries.count(handle) == 1u)
                    || (name == "XRECORD"
                        && expectedXrecords.count(handle) == 1u);
            },
            [&](const auto& shape, std::string_view body) {
                dx_standard_output::Decoder decoder(view);
                if (selectedName == "XRECORD") {
                    const auto expected = expectedXrecords.find(shape.handle);
                    if (expected == expectedXrecords.end()
                        || !seenXrecords.insert(shape.handle).second)
                        return false;
                    std::vector<std::uint32_t> references;
                    const bool decoded = decoder.decodeRecord<DRW_XRecord>(
                        body, [&](const DRW_XRecord& actual) {
                            const bool equal = actual.handle == shape.handle
                                && dx_standard_output::equal(
                                    *expected->second, actual, mapHandle,
                                    references,
                                    dx_standard_output::NoLayerReferences{},
                                    true);
                            if (!equal && debug)
                                std::cerr << "LayerStates XRECORD staged body mismatch: source="
                                          << expected->second->handle
                                          << " emitted=" << shape.handle
                                          << " values="
                                          << expected->second->m_dataEntries.size()
                                          << '/' << actual.m_dataEntries.size()
                                          << " handles="
                                          << expected->second->m_handleValues.size()
                                          << '/' << actual.m_handleValues.size()
                                          << '\n';
                            return equal;
                        });
                    if (!decoded)
                        bodyMismatch = true;
                    if (decoded && source.hasLayerStateRecord
                        && expected->second->handle == source.layerStateRecord.handle) {
                        for (const auto& reference :
                             source.layerStateRecord.m_handleValues) {
                            const std::uint32_t sourceTarget = reference.second;
                            std::uint32_t emittedTarget = 0u;
                            if (reference.first == 330) {
                                const auto layer = std::find_if(
                                    cData->layers.begin(), cData->layers.end(),
                                    [sourceTarget](const DRW_Layer& candidate) {
                                        return candidate.handle == sourceTarget;
                                    });
                                const std::size_t layerCount =
                                    std::count_if(cData->layers.begin(),
                                        cData->layers.end(),
                                        [sourceTarget](const DRW_Layer& candidate) {
                                            return candidate.handle == sourceTarget;
                                        });
                                if (layer == cData->layers.end())
                                    continue;
                                if (layerCount != 1u
                                    || layer->parentHandle
                                        != source.layerControlHandle
                                    || !mapHandle(sourceTarget, emittedTarget)
                                    || dxfW->dxfWriteEmittedSourceTableHandle(
                                        sourceTarget) != emittedTarget
                                    || dxfW->dxfWriteRecordHandleCount(
                                        emittedTarget) != 1u
                                    || !dxfW->dxfWriteRecordHasIdentity(
                                        emittedTarget, "LAYER", "TABLES"))
                                    return false;
                            } else if (reference.first == 331) {
                                const auto lineType = std::find_if(
                                    cData->lineTypes.begin(),
                                    cData->lineTypes.end(),
                                    [sourceTarget](const DRW_LType& candidate) {
                                        return candidate.handle == sourceTarget;
                                    });
                                const std::size_t lineTypeCount =
                                    std::count_if(cData->lineTypes.begin(),
                                        cData->lineTypes.end(),
                                        [sourceTarget](const DRW_LType& candidate) {
                                            return candidate.handle == sourceTarget;
                                        });
                                if (lineType == cData->lineTypes.end())
                                    continue;
                                const std::uint32_t registeredTarget =
                                    dxfW->dxfWriteSourceLinetypeTargetHandle(
                                        sourceTarget);
                                if (lineTypeCount != 1u
                                    || !mapHandle(sourceTarget, emittedTarget)
                                    || registeredTarget != emittedTarget
                                    || dxfW->dxfWriteRecordHandleCount(
                                        emittedTarget) != 1u
                                    || !dxfW->dxfWriteRecordHasIdentity(
                                        emittedTarget, "LTYPE", "TABLES"))
                                    return false;
                            }
                        }
                    }
                    for (const std::uint32_t reference : references)
                        if (reference == 0u || reference == DRW::NoHandle
                            || dxfW->dxfWriteRecordHandleCount(reference) != 1u)
                            return false;
                    return decoded;
                }
                if (selectedName != "DICTIONARY"
                    || !seen.insert(shape.handle).second)
                    return false;
                const auto expectedEntry = expectedDictionaries.find(
                    shape.handle);
                if (expectedEntry == expectedDictionaries.end())
                    return false;
                const DRW_Dictionary* expected = expectedEntry->second;
                const bool decoded = decoder.decodeRecord<DRW_Dictionary>(
                    body, [&](const DRW_Dictionary& actual) {
                        std::vector<std::uint32_t> references;
                        const bool equal = dx_standard_output::equal(
                            *expected, actual, mapHandle, references);
                        if (!equal) {
                            bodyMismatch = true;
                            if (debug)
                                std::cerr << "LayerStates DICTIONARY body mismatch: source="
                                          << expected->handle << " actual="
                                          << actual.handle << " owner="
                                          << actual.parentHandle << " entries="
                                          << actual.m_entries.size() << " expectedEntries="
                                          << expected->m_entries.size() << " reactors="
                                          << actual.reactorHandles.size()
                                          << " expected-owner=" << expected->parentHandle
                                          << " expected-hard/cloning="
                                          << expected->hardOwner << '/'
                                          << expected->cloning << " actual-hard/cloning="
                                          << actual.hardOwner << '/'
                                          << actual.cloning << " flags="
                                          << expected->flags << '/' << actual.flags
                                          << " names=" << expected->name.size() << '/'
                                          << actual.name.size() << " xdict="
                                          << expected->xDictHandle << '/'
                                          << actual.xDictHandle << " app/eed="
                                          << expected->appData.size() << '/'
                                          << actual.appData.size() << '/'
                                          << expected->extData.size() << '/'
                                          << actual.extData.size() << " entries="
                                          << (expected->m_entries.empty() ? "-"
                                              : expected->m_entries.front().m_name)
                                          << ':'
                                          << (expected->m_entries.empty() ? 0u
                                              : expected->m_entries.front().m_handle)
                                          << ':'
                                          << (expected->m_entries.empty() ? 0
                                              : static_cast<int>(expected->m_entries.front().m_dxfHandleCode))
                                          << "/"
                                          << (actual.m_entries.empty() ? "-"
                                              : actual.m_entries.front().m_name)
                                          << ':'
                                          << (actual.m_entries.empty() ? 0u
                                              : actual.m_entries.front().m_handle)
                                          << ':'
                                          << (actual.m_entries.empty() ? 0
                                              : static_cast<int>(actual.m_entries.front().m_dxfHandleCode))
                                          << '\n';
                        }
                        return equal;
                    });
                if (!decoded && debug)
                    std::cerr << "LayerStates DICTIONARY decode mismatch: selected="
                              << selectedName << " shape=" << shape.handle
                              << " expected=" << expected->handle
                              << " body-bytes=" << body.size() << '\n';
                return decoded;
            });
        if (!inspected || seen.size() != expectedDictionaries.size()
            || seenXrecords.size() != expectedXrecords.size()) {
            if (debug)
                std::cerr << "LayerStates staged scan detail: inspected="
                          << inspected << " seen=" << seen.size()
                          << " expected=" << expectedDictionaries.size()
                          << " xrecords=" << seenXrecords.size() << '/'
                          << expectedXrecords.size()
                          << " bodyMismatch=" << bodyMismatch
                          << " emitted=" << emittedExtension << '/'
                          << emittedStates << '/' << emittedLayerStateRecord
                          << '\n';
            return reject("complete staged dictionary bodies or entry roles");
        }
        if (!recordOpaqueDwgOutputQualification(
                source.extensionDictionary.handle)
            || !recordOpaqueDwgOutputQualification(
                source.layerStatesDictionary.handle))
            return reject("callback identity qualification staging");
        for (const DRW_Dictionary& companion :
             source.layerStateCompanionDictionaries)
            if (!recordOpaqueDwgOutputQualification(companion.handle))
                return reject("companion dictionary identity qualification staging");
        if (source.hasLayerStateRecord
            && !recordOpaqueDwgOutputQualification(
                source.layerStateRecord.handle))
            return reject("LayerStates XRECORD identity qualification staging");
        if (threeRoot && (!recordOpaqueDwgOutputQualification(source.nestedDictionary->handle)
            || !recordOpaqueDwgOutputQualification(source.nestedRecord->handle)))
            return reject("nested LayerStates identity qualification staging");
        m_dwgLayerStateOutputInspected = true;
        return true;
    } catch (...) {
        return reject("exception during staged dictionary decoding");
    }
}

bool dx_iface::prepareDwgLayouts(DRW::Version version, bool debug) noexcept {
    m_dwgLayoutOutputSources.clear();
    m_dwgNodDictionaryOutputSources.clear();
    m_dwgLayoutOutputDictionary = DRW_Dictionary{};
    m_dwgLayoutOutputNod = DRW_Dictionary{};
    m_dwgLayoutOutputNodComplete = false;
    m_dwgLayoutOutputNodHandle = 0u;
    m_dwgLayoutOutputNodHardOwner = 0;
    m_dwgLayoutOutputNodEntry = {};
    m_dwgLayoutOutputOwner = nullptr;
    m_dwgLayoutOutputGeneration = 0u;
    m_dwgLayoutOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgLayoutsObjectsInspected = false;
    m_dwgLayoutBlocksInspected = false;
    const auto skip = [debug](const char* stage) {
        if (debug)
            std::cerr << "LAYOUT DWG source profile skipped: " << stage
                      << '\n';
        return true;
    };
    if (cData == nullptr)
        return false;
    if (cData->sourceFormat != dx_source_format::DWG
        || (cData->sourceVersion != DRW::AC1015
            && cData->sourceVersion != DRW::AC1018
            && cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024))
        return true;
    const bool ac1021Profile = cData->sourceVersion == DRW::AC1021;
    const auto hasLayoutIdentity = [this](std::uint32_t handle,
                                           const char* name) {
        return std::count_if(cData->layouts.begin(), cData->layouts.end(),
            [handle, name](const DRW_Layout& layout) {
                return layout.handle == handle && layout.name == name;
            }) == 1u;
    };
    const bool ac1021LineweightsProfile = ac1021Profile
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x102u, "ISO A4 Size")
        && hasLayoutIdentity(0x108u, "Letter Size");
    const bool ac1021ColorwhProfile = ac1021Profile
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x6E6u, "AutoCAD Color Index")
        && hasLayoutIdentity(0x1DBDu, "True Color");
    const bool ac1021TrueTypeProfile = ac1021Profile
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x18Eu, "ANSI A Plot")
        && hasLayoutIdentity(0x194u, "ISO A4 Plot");
    const bool ac1021PlotScreeningProfile = ac1021Profile
        && cData->layouts.size() == 7u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x2BDu, "Fill Patterns")
        && hasLayoutIdentity(0x2C5u, "Grayscales")
        && hasLayoutIdentity(0x2CDu, "Screening 100%")
        && hasLayoutIdentity(0x2D4u, "Screening 25%")
        && hasLayoutIdentity(0x2DBu, "Screening 50%")
        && hasLayoutIdentity(0x2E2u, "Screening 75%");
    const bool ac1021TabletProfile = ac1021Profile
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x1B18u, "ISO A2 Plot")
        && hasLayoutIdentity(0x2B16u, "ANSI C Plot");
    const bool ac1024AerialProfile = cData->sourceVersion == DRW::AC1024
        && cData->layouts.size() == 3u
        && hasLayoutIdentity(0x22u, "Model")
        && hasLayoutIdentity(0x59u, "Layout1")
        && hasLayoutIdentity(0x5Eu, "Layout2");
    if (version != (ac1021Profile ? DRW::AC1021 : DRW::AC1024)
        && !(cData->sourceVersion == DRW::AC1015 && version == DRW::AC1015))
        return skip("target is outside the exact source-version DXF profile");

    // Admit the witnessed AC1015/AC1021/AC1024 two-layout or AC1018
    // three-layout profiles. Each route requires a rooted ACAD_LAYOUT
    // dictionary, reciprocal BLOCK_RECORD edges, and bounded dependencies.
    const bool ac1015Profile = cData->sourceVersion == DRW::AC1015;
    const bool ac1018Profile = cData->sourceVersion == DRW::AC1018;
    const std::size_t expectedLayoutCount = ac1021PlotScreeningProfile ? 7u
        :
        (ac1018Profile || ac1024AerialProfile || ac1021LineweightsProfile
            || ac1021TabletProfile || ac1021ColorwhProfile
            || ac1021TrueTypeProfile) ? 3u : 2u;
    if (cData->layouts.size() != expectedLayoutCount
        || !cData->hasNamedObjectDictionary
        || cData->namedObjectDictionary.handle == 0u
        || cData->namedObjectDictionary.handle == DRW::NoHandle
        || cData->namedObjectDictionary.countCap
        || !cData->namedObjectDictionary.hasCompleteDwgEntries())
        return skip("NOD and source-version LAYOUT profile preconditions");
    const auto findDictionary = [this](std::uint32_t handle)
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
    const auto findDictionaryWithDefault = [this](std::uint32_t handle)
            -> const DRW_DictionaryWithDefault* {
        const DRW_DictionaryWithDefault* result = nullptr;
        for (const DRW_DictionaryWithDefault& dictionary :
             cData->dictionaryWithDefaults) {
            if (dictionary.handle != handle)
                continue;
            if (result != nullptr)
                return nullptr;
            result = &dictionary;
        }
        return result;
    };
    const auto findBlockRecord = [this](std::uint32_t handle)
            -> const DRW_Block_Record* {
        const DRW_Block_Record* result = nullptr;
        for (const DRW_Block_Record& record : cData->blockRecords) {
            if (record.handle != handle)
                continue;
            if (result != nullptr)
                return nullptr;
            result = &record;
        }
        return result;
    };
    const auto findXRecord = [this](std::uint32_t handle)
            -> const DRW_XRecord* {
        const DRW_XRecord* result = nullptr;
        for (const DRW_XRecord& record : cData->xRecords) {
            if (record.handle != handle)
                continue;
            if (result != nullptr)
                return nullptr;
            result = &record;
        }
        return result;
    };
    const DRW_Dictionary& nod = cData->namedObjectDictionary;
    const auto rootEntry = std::find_if(nod.m_entries.begin(), nod.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_LAYOUT";
        });
    if (rootEntry == nod.m_entries.end()
        || std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYOUT";
            }) != 1u)
        return skip("unique ACAD_LAYOUT NOD entry");
    const DRW_Dictionary* layoutDictionary =
        findDictionary(rootEntry->m_handle);
    const bool expectedLayoutDictionaryCommonTail =
        cData->sourceVersion > DRW::AC1018;
    if (layoutDictionary == nullptr || layoutDictionary->handle == 0u
        || layoutDictionary->handle == DRW::NoHandle
        || layoutDictionary->parentHandle != nod.handle
        || layoutDictionary->hardOwner != 0 || layoutDictionary->cloning != 1
        || layoutDictionary->countCap
        || !layoutDictionary->hasCompleteDwgEntries()
        || layoutDictionary->m_entries.size() != expectedLayoutCount
        || !layoutDictionary->appData.empty()
        || !layoutDictionary->extData.empty()
        || layoutDictionary->hasDataStorageBinaryData()
        || !layoutDictionary->pendingAppIdResolutions.empty()
        || !layoutDictionary->pendingLayerRefResolutions.empty()
        || layoutDictionary->reactorHandles
            != std::vector<std::uint32_t>{nod.handle})
        return skip("ACAD_LAYOUT dictionary source role/shape");
    // DICTIONARY parsing marks this tail validated only after the versioned
    // common links and counted entry handles have been bounded and role
    // checked. AC1015/AC1018 use the legacy unmarked path; AC1021/AC1024
    // require the validated R2007+ marker.
    if (layoutDictionary->hasDwgCommonLinkTail()
            != expectedLayoutDictionaryCommonTail)
        return skip("ACAD_LAYOUT dictionary common-link validation state");

    const std::vector<const char*> expected = ac1021LineweightsProfile
        ? std::vector<const char*>{
            "Model", "ISO A4 Size", "Letter Size"}
        : ac1021ColorwhProfile
        ? std::vector<const char*>{
            "Model", "AutoCAD Color Index", "True Color"}
        : ac1021TrueTypeProfile
        ? std::vector<const char*>{
            "Model", "ANSI A Plot", "ISO A4 Plot"}
        : ac1021PlotScreeningProfile
        ? std::vector<const char*>{
            "Model", "Fill Patterns", "Grayscales", "Screening 100%",
            "Screening 25%", "Screening 50%", "Screening 75%"}
        : ac1021TabletProfile
        ? std::vector<const char*>{
            "Model", "ISO A2 Plot", "ANSI C Plot"}
        : ac1024AerialProfile
        ? std::vector<const char*>{"Model", "Layout1", "Layout2"}
        : std::vector<const char*>{
            "Model", "Layout1",
            ac1018Profile ? "Layout2"
                          : ac1015Profile ? "Layout1"
                          : ac1021Profile ? "dwgmodels.com"
                                          : "Architectural Title Block"};
    std::map<std::uint32_t, DwgLayoutOutputSource> selected;
    std::map<std::uint32_t, DwgNodDictionaryOutputSource>
        selectedNodDictionaries;
    std::set<std::string> selectedNames;
    std::vector<std::uint32_t> stagedLayoutExtensionDictionaries;
    std::vector<std::uint32_t> stagedLayoutExtensionXRecords;
    bool completeNodProfile = false;
    try {
        if (ac1018Profile || ac1015Profile || ac1021Profile) {
            const std::vector<const char*> emptyRootNames =
                (ac1021LineweightsProfile || ac1021ColorwhProfile
                    || ac1021TrueTypeProfile
                    || ac1021PlotScreeningProfile)
                ? std::vector<const char*>{
                    "ACAD_GROUP", "ACAD_PLOTSETTINGS", "ACAD_COLOR"}
                : ac1021Profile
                ? std::vector<const char*>{"ACAD_PLOTSETTINGS"}
                : ac1018Profile
                ? std::vector<const char*>{
                    "ACAD_GROUP", "ACAD_PLOTSETTINGS",
                    "ACAD_MATERIAL", "ACAD_COLOR"}
                : std::vector<const char*>{
                    "ACAD_GROUP", "ACAD_PLOTSETTINGS"};
            bool emptyRootProfile = true;
            for (const char* name : emptyRootNames) {
                const auto entry = std::find_if(
                    nod.m_entries.begin(), nod.m_entries.end(),
                    [name](const DRW_Dictionary::Entry& candidate) {
                        return candidate.m_name == name;
                    });
                if (entry == nod.m_entries.end()
                    || std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
                        [name](const DRW_Dictionary::Entry& candidate) {
                            return candidate.m_name == name;
                        }) != 1u) {
                    emptyRootProfile = false;
                    break;
                }
                const DRW_Dictionary* dictionary = findDictionary(
                    entry->m_handle);
                const auto key = std::make_pair(
                    cData->importGeneration, entry->m_handle);
                if (cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u) {
                    emptyRootProfile = false;
                    break;
                }
                const DRW_UnsupportedObject* frame = nullptr;
                const auto opaqueFrame = cData->m_opaqueDwgSourceFrames.find(key);
                if (opaqueFrame != cData->m_opaqueDwgSourceFrames.end()) {
                    frame = &opaqueFrame->second;
                } else {
                    const auto standardFrame =
                        cData->m_standardDwgObjectFrames.find(key);
                    if (standardFrame != cData->m_standardDwgObjectFrames.end())
                        frame = &standardFrame->second.raw;
                }
                if (dictionary == nullptr
                    || dictionary->handle != entry->m_handle
                    || dictionary->parentHandle != nod.handle
                    || dictionary->hardOwner != 0
                    || dictionary->cloning != 1 || dictionary->countCap
                    || !dictionary->hasCompleteDwgEntries()
                    || !dictionary->m_entries.empty()
                    || !dictionary->appData.empty()
                    || !dictionary->extData.empty()
                    || dictionary->hasDataStorageBinaryData()
                    || dictionary->hasDwgCommonLinkTail()
                    || !dictionary->pendingAppIdResolutions.empty()
                    || !dictionary->pendingLayerRefResolutions.empty()
                    || dictionary->reactorHandles
                        != std::vector<std::uint32_t>{nod.handle}
                    || frame == nullptr || frame->m_objectType != 42
                    || frame->m_handle != entry->m_handle
                    || frame->m_isEntity
                    || frame->m_version != cData->sourceVersion
                    || frame->m_hasDataStorage) {
                    emptyRootProfile = false;
                    break;
                }
                DwgNodDictionaryOutputSource snapshot;
                snapshot.model = *dictionary;
                snapshot.nodEntry = *entry;
                if (!selectedNodDictionaries.emplace(
                        dictionary->handle, std::move(snapshot)).second) {
                    emptyRootProfile = false;
                    break;
                }
            }
            if (!emptyRootProfile)
                selectedNodDictionaries.clear();

            // Admit complete physical NODs only for the observed AC1015
            // five-key and AC1018 nine-key graphs. Empty-root child proofs
            // cover the bounded empty dictionaries; every other NOD edge
            // must resolve to one typed DICTIONARY/DICTIONARYWDFLT owned by
            // this NOD. Staged inspection checks the emitted graph against
            // this frozen source model.
            const std::vector<const char*> expectedNodNames =
                (ac1021LineweightsProfile || ac1021ColorwhProfile
                    || ac1021TrueTypeProfile
                    || ac1021PlotScreeningProfile)
                ? std::vector<const char*>{
                    "ACAD_COLOR", "ACAD_GROUP", "ACAD_LAYOUT",
                    "ACAD_MATERIAL", "ACAD_MLINESTYLE",
                    "ACAD_PLOTSETTINGS", "ACAD_PLOTSTYLENAME",
                    "ACAD_TABLESTYLE", "ACAD_VISUALSTYLE",
                    "AcDbVariableDictionary", "ASE_INDEX_DICTIONARY"}
                : ac1018Profile
                ? std::vector<const char*>{
                    "ACAD_COLOR", "ACAD_GROUP", "ACAD_LAYOUT",
                    "ACAD_MATERIAL", "ACAD_MLINESTYLE",
                    "ACAD_PLOTSETTINGS", "ACAD_PLOTSTYLENAME",
                    "ACAD_TABLESTYLE", "AcDbVariableDictionary"}
                : std::vector<const char*>{
                    "ACAD_GROUP", "ACAD_LAYOUT", "ACAD_MLINESTYLE",
                    "ACAD_PLOTSETTINGS", "ACAD_PLOTSTYLENAME"};
            if (selectedNodDictionaries.size() == emptyRootNames.size()
                && nod.m_entries.size() == expectedNodNames.size()
                && nod.parentHandle == 0u && nod.hardOwner == 0
                && nod.cloning == 1 && !nod.countCap
                && nod.flags == 0 && nod.xDictHandle == 0u
                && nod.reactorHandles.empty() && nod.appData.empty()
                && nod.extData.empty() && !nod.hasDataStorageBinaryData()
                && !nod.hasDwgCommonLinkTail()
                && nod.pendingAppIdResolutions.empty()
                && nod.pendingLayerRefResolutions.empty()
                && cData->m_opaqueDwgSourceFrameIdentities.count(
                       {cData->importGeneration, nod.handle}) == 1u) {
                std::set<std::string> names;
                std::set<std::uint32_t> targets;
                completeNodProfile = true;
                for (const char* expectedName : expectedNodNames) {
                    if (std::count_if(nod.m_entries.begin(), nod.m_entries.end(),
                            [expectedName](const DRW_Dictionary::Entry& entry) {
                                return entry.m_name == expectedName;
                            }) != 1u) {
                        completeNodProfile = false;
                        break;
                    }
                }
                for (const DRW_Dictionary::Entry& entry : nod.m_entries) {
                    if (!completeNodProfile)
                        break;
                    const auto dictionary = findDictionary(entry.m_handle);
                    const auto dictionaryWithDefault =
                        findDictionaryWithDefault(entry.m_handle);
                    if (!names.insert(entry.m_name).second
                        || entry.m_handle == 0u
                        || entry.m_handle == DRW::NoHandle
                        || !targets.insert(entry.m_handle).second
                        || ((dictionary != nullptr)
                            == (dictionaryWithDefault != nullptr))) {
                        completeNodProfile = false;
                        break;
                    }
                    if (dictionary != nullptr) {
                        if (dictionary->parentHandle != nod.handle
                            || dictionary->countCap
                            || !dictionary->hasCompleteDwgEntries()) {
                            completeNodProfile = false;
                            break;
                        }
                    } else if (dictionaryWithDefault->parentHandle != nod.handle
                        || dictionaryWithDefault->countCap
                        || !dictionaryWithDefault->hasCompleteDwgEntries()
                        || dictionaryWithDefault->m_defaultEntryHandle == 0u
                        || dictionaryWithDefault->m_defaultEntryHandle
                            == DRW::NoHandle) {
                        completeNodProfile = false;
                        break;
                    }
                }
                std::size_t nodBytes = 0u, nodItems = 0u;
                if (completeNodProfile
                    && (!estimateDictionaryTypedBytes(nod, nodBytes, nodItems)
                        || nodBytes > kMaxAdapterDictionaryTypedRetainedBytes
                        || nodItems > kMaxAdapterDictionaryTypedEntries))
                    completeNodProfile = false;
            }
            if (!completeNodProfile && debug) {
                std::cerr << "LAYOUT complete source-version NOD profile skipped: entries="
                          << nod.m_entries.size() << " selected-empty-roots="
                          << selectedNodDictionaries.size() << " owner="
                          << nod.parentHandle << " hard/cloning="
                          << nod.hardOwner << '/' << nod.cloning
                          << " flags=" << nod.flags << " xdict="
                          << nod.xDictHandle << " reactors/app/eed="
                          << nod.reactorHandles.size() << '/'
                          << nod.appData.size() << '/' << nod.extData.size()
                          << " storage/tail="
                          << nod.hasDataStorageBinaryData() << '/'
                          << nod.hasDwgCommonLinkTail() << " frame="
                          << cData->m_opaqueDwgSourceFrameIdentities.count(
                                 {cData->importGeneration, nod.handle})
                          << '\n';
                for (const DRW_Dictionary::Entry& entry : nod.m_entries) {
                    const auto* dictionary = findDictionary(entry.m_handle);
                    const auto* dictionaryWithDefault =
                        findDictionaryWithDefault(entry.m_handle);
                    std::cerr << "  NOD entry '" << entry.m_name << "' -> 0x"
                              << std::hex << entry.m_handle << std::dec
                              << " typed-dictionary=" << (dictionary != nullptr)
                              << " typed-default="
                              << (dictionaryWithDefault != nullptr)
                              << " owner="
                              << (dictionary != nullptr
                                      ? dictionary->parentHandle
                                      : dictionaryWithDefault != nullptr
                                          ? dictionaryWithDefault->parentHandle
                                          : 0u)
                              << '\n';
                }
            }
        }
        for (const DRW_Layout& layout : cData->layouts) {
            const auto expectedLayout = std::find_if(expected.begin(), expected.end(),
                [&layout](const auto& item) {
                    return layout.name == item;
                });
            if (expectedLayout == expected.end()
                || selected.count(layout.handle) != 0u
                || !selectedNames.insert(layout.name).second)
                return skip("unique source-version LAYOUT identities");
            if (layout.parentHandle != layoutDictionary->handle)
                return skip("LAYOUT owner dictionary role");
            if (layout.plotViewHandle.ref != 0u
                || layout.shadePlotHandle.ref != 0u
                || layout.baseUcsHandle.ref != 0u
                || layout.namedUcsHandle.ref != 0u)
                return skip("unqualified LAYOUT plot/UCS references");
            if (layout.hasDataStorageBinaryData()
                || layout.hasDwgCommonLinkTail()
                || !layout.appData.empty()
                || (ac1018Profile && !layout.extData.empty())
                || (!ac1018Profile && !layout.extData.empty()
                    && layout.extData.size() != 6u)) {
                if (debug)
                    std::cerr << "LAYOUT common/EED shape: handle="
                              << std::hex << layout.handle << std::dec
                              << " name=" << layout.name
                              << " data-storage="
                              << layout.hasDataStorageBinaryData()
                              << " common-tail="
                              << layout.hasDwgCommonLinkTail()
                              << " app-data=" << layout.appData.size()
                              << " ext-data=" << layout.extData.size()
                              << '\n';
                return skip("unqualified LAYOUT common data or EED shape");
            }
            if (layout.viewportCount < 0
                || layout.viewportCount > DRW_Layout::kMaxViewportCount
                || layout.viewportCount
                    != static_cast<std::int32_t>(layout.viewportHandles.size())) {
                if (debug)
                    std::cerr << "LAYOUT viewport shape: handle="
                              << std::hex << layout.handle << std::dec
                              << " name=" << layout.name
                              << " count=" << layout.viewportCount
                              << " handles=" << layout.viewportHandles.size()
                              << '\n';
                return skip("LAYOUT viewport-list shape");
            }
            const auto frame = cData->m_opaqueDwgSourceFrames.find(
                {cData->importGeneration, layout.handle});
            const bool frameIdentityMatches =
                frame != cData->m_opaqueDwgSourceFrames.end()
                && frame->second.m_objectType == 82
                && frame->second.m_handle == layout.handle
                && !frame->second.m_isEntity
                && frame->second.m_version == cData->sourceVersion
                && !frame->second.m_hasDataStorage;
            // LAYOUT stores its common parent/reactor handles in the object
            // handle stream after the typed body (ODA §20.4.84). The AC1015
            // and AC1018 raw callback frames have no validated common-link
            // fields; bind those roles from the independently checked typed
            // parser result and rooted dictionary instead. Keep the AC1024
            // frame common-link evidence requirement unchanged.
            const bool frameCommonMatches = frameIdentityMatches
                && ((ac1015Profile || ac1018Profile)
                    ? frame->second.m_parentHandle == 0u
                        && !frame->second.m_commonHandleDataValidated
                        && frame->second.m_commonLinkEvidence
                            == DRW_DwgCommonLinkEvidence::Unknown
                        && layout.parentHandle == layoutDictionary->handle
                        && layout.reactorCount() == 1
                        && layout.reactorHandles
                            == std::vector<std::uint32_t>{
                                layoutDictionary->handle}
                    : frame->second.m_parentHandle == layout.parentHandle
                        && drwDwgCommonLinkEvidenceValidated(
                            frame->second.m_commonLinkEvidence));
            if (!frameIdentityMatches || !frameCommonMatches) {
                if (debug)
                    std::cerr << "LAYOUT source callback detail: handle="
                              << std::hex << layout.handle << std::dec
                              << " found="
                              << (frame != cData->m_opaqueDwgSourceFrames.end())
                              << " identity=" << frameIdentityMatches
                              << " frame-type="
                              << (frame == cData->m_opaqueDwgSourceFrames.end()
                                      ? -1 : frame->second.m_objectType)
                              << " frame-handle="
                              << (frame == cData->m_opaqueDwgSourceFrames.end()
                                      ? 0u : frame->second.m_handle)
                              << " frame-version="
                              << (frame == cData->m_opaqueDwgSourceFrames.end()
                                      ? DRW::UNKNOWNV : frame->second.m_version)
                              << " frame-parent="
                              << (frame == cData->m_opaqueDwgSourceFrames.end()
                                      ? 0u : frame->second.m_parentHandle)
                              << " common-validated="
                              << (frame != cData->m_opaqueDwgSourceFrames.end()
                                  && frame->second.m_commonHandleDataValidated)
                              << " common-evidence="
                              << (frame == cData->m_opaqueDwgSourceFrames.end()
                                      ? -1 : static_cast<int>(
                                          frame->second.m_commonLinkEvidence))
                              << " typed-parent=" << layout.parentHandle
                              << " reactors=" << layout.reactorCount()
                              << '\n';
                return skip("physical type-82 source callback frame");
            }
            const auto dictionaryEntry = std::find_if(
                layoutDictionary->m_entries.begin(),
                layoutDictionary->m_entries.end(),
                [&layout](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == layout.name
                        && entry.m_handle == layout.handle;
                });
            if (dictionaryEntry == layoutDictionary->m_entries.end()
                || std::count_if(layoutDictionary->m_entries.begin(),
                    layoutDictionary->m_entries.end(),
                    [&layout](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == layout.name
                            && entry.m_handle == layout.handle;
                    }) != 1u)
                return skip("unique layout dictionary membership");
            const DRW_Block_Record* blockRecord = findBlockRecord(
                layout.paperSpaceBlockRecordHandle.ref);
            const DRW_Dictionary* extension =
                findDictionary(layout.xDictHandle);
            if (blockRecord == nullptr
                || blockRecord->layoutHandle != layout.handle
                || ((layout.xDictHandle == 0u) != (extension == nullptr))
                || (extension != nullptr
                    && (extension->parentHandle != layout.handle
                        || extension->hardOwner != 1
                        || extension->cloning != 1
                        || extension->countCap
                        || !extension->hasCompleteDwgEntries()
                        || extension->m_entries.empty()
                        || extension->m_entries.size() > 2u
                        || !extension->appData.empty()
                        || !extension->extData.empty()
                        || extension->hasDataStorageBinaryData()
                        || extension->hasDwgCommonLinkTail()
                            != expectedLayoutDictionaryCommonTail
                        || !extension->pendingAppIdResolutions.empty()
                        || !extension->pendingLayerRefResolutions.empty()))) {
                if (debug) {
                    std::cerr << "LAYOUT owner/dependency shape: layout="
                              << std::hex << layout.handle << std::dec
                              << " name=" << layout.name
                              << " block-ref="
                              << layout.paperSpaceBlockRecordHandle.ref
                              << " block-found=" << (blockRecord != nullptr)
                              << " block-layout="
                              << (blockRecord == nullptr
                                      ? 0u : blockRecord->layoutHandle)
                              << " extension=" << std::hex
                              << layout.xDictHandle << std::dec
                              << " extension-found=" << (extension != nullptr);
                    if (extension != nullptr)
                        std::cerr << " parent=" << std::hex
                                  << extension->parentHandle << std::dec
                                  << " hard-owner=" << extension->hardOwner
                                  << " cloning=" << extension->cloning
                                  << " capped="
                                  << extension->countCap.has_value()
                                  << " entries=" << extension->m_entries.size()
                                  << " app-data=" << extension->appData.size()
                                  << " ext-data=" << extension->extData.size()
                                  << " data-storage="
                                  << extension->hasDataStorageBinaryData()
                                  << " common-tail="
                                  << extension->hasDwgCommonLinkTail()
                                  << " pending-app/layer="
                                  << extension->pendingAppIdResolutions.size()
                                  << '/' << extension->pendingLayerRefResolutions.size();
                    std::cerr << '\n';
                }
                return skip("BLOCK_RECORD backlink or extension dictionary shape");
            }
            std::vector<std::uint32_t> extensionXRecordHandles;
            std::vector<DRW_XRecord> extensionXRecordModels;
            if (extension != nullptr) {
                bool sourceBoundAerialExtension = false;
                if (ac1024AerialProfile && layout.handle == 0x22u
                    && extension->handle == 0x301u) {
                    const auto sourceFrameMatches = [this](
                            std::uint32_t handle, int objectType,
                            const DRW_TableEntry& model) {
                        const auto frame =
                            cData->m_standardDwgObjectFrames.find(
                                {cData->importGeneration, handle});
                        return frame
                                != cData->m_standardDwgObjectFrames.end()
                            && frame->second.generation
                                == cData->importGeneration
                            && frame->second.publicationSeen
                            && frame->second.payloadMatched
                            && !frame->second.opaquePayload
                            && frame->second.typedBaseline != nullptr
                            && frame->second.raw.m_handle == handle
                            && frame->second.raw.m_objectType == objectType
                            && !frame->second.raw.m_isEntity
                            && frame->second.raw.m_version
                                == cData->sourceVersion
                            && drwDwgCommonLinkEvidenceValidated(
                                frame->second.raw.m_commonLinkEvidence)
                            && standardDwgModelsEqual(
                                *frame->second.typedBaseline, model,
                                cData->sourceVersion, objectType);
                    };
                    const DRW_Dictionary::Entry* thumbnailEdge =
                        extension->m_entries.size() == 1u
                        ? &extension->m_entries.front() : nullptr;
                    const DRW_XRecord* thumbnail = thumbnailEdge == nullptr
                        || thumbnailEdge->m_name
                            != "ADSK_XREC_LAYOUTTHUMBNAIL"
                        || thumbnailEdge->m_handle != 0x302u
                        || thumbnailEdge->m_dxfHandleCode
                            != DRW_Dictionary::Entry::DxfHandleCode::Unspecified
                        ? nullptr : findXRecord(thumbnailEdge->m_handle);
                    sourceBoundAerialExtension =
                        extension->parentHandle == layout.handle
                        && extension->hardOwner == 1
                        && extension->cloning == 1
                        && !extension->countCap
                        && extension->hasCompleteDwgEntries()
                        && extension->reactorHandles.empty()
                        && extension->appData.empty()
                        && extension->extData.empty()
                        && !extension->hasDataStorageBinaryData()
                        && extension->hasDwgCommonLinkTail()
                        && extension->pendingAppIdResolutions.empty()
                        && extension->pendingLayerRefResolutions.empty()
                        && thumbnail != nullptr
                        && thumbnail->tType == DRW::XRECORD
                        && thumbnail->parentHandle == extension->handle
                        && thumbnail->reactorHandles
                            == std::vector<std::uint32_t>{extension->handle}
                        && !thumbnail->m_rawDataValid
                        && thumbnail->m_handleValues.empty()
                        && thumbnail->m_dataEntries.size() == 1073u
                        && thumbnail->m_values.size() == 1073u
                        && sourceFrameMatches(
                            extension->handle, dwgObjType::DICTIONARY,
                            *extension)
                        && sourceFrameMatches(
                            thumbnail->handle, dwgObjType::XRECORD,
                            *thumbnail);
                    if (sourceBoundAerialExtension) {
                        stagedLayoutExtensionDictionaries.push_back(
                            extension->handle);
                        stagedLayoutExtensionXRecords.push_back(
                            thumbnail->handle);
                    }
                }
                if (!sourceBoundAerialExtension
                    && std::find(m_extensionDictionaryHandles.begin(),
                                 m_extensionDictionaryHandles.end(),
                                 extension->handle)
                        == m_extensionDictionaryHandles.end())
                    return skip("LAYOUT extension dictionary closure");
                std::set<std::string> childNames;
                std::set<std::uint32_t> childHandles;
                extensionXRecordHandles.reserve(extension->m_entries.size());
                extensionXRecordModels.reserve(extension->m_entries.size());
                for (const DRW_Dictionary::Entry& childEntry :
                     extension->m_entries) {
                    if ((childEntry.m_name != "ADSK_XREC_LAYOUTTHUMBNAIL"
                            && childEntry.m_name
                                != "ImpressionDefaultExportArea")
                        || !childNames.insert(childEntry.m_name).second
                        || !childHandles.insert(childEntry.m_handle).second)
                        return skip("LAYOUT extension key/target profile");
                    const DRW_XRecord* child =
                        findXRecord(childEntry.m_handle);
                    if (child == nullptr
                        || child->parentHandle != extension->handle
                        || (!sourceBoundAerialExtension
                            && std::find(m_extensionXRecordHandles.begin(),
                                         m_extensionXRecordHandles.end(),
                                         child->handle)
                                == m_extensionXRecordHandles.end()))
                        return skip("LAYOUT extension XRECORD dependency");
                    extensionXRecordHandles.push_back(child->handle);
                    extensionXRecordModels.push_back(*child);
                }
            }
            for (const std::uint32_t viewport : layout.viewportHandles) {
                if (viewport == 0u || viewport == DRW::NoHandle)
                    return skip("invalid layout viewport-list handle");
            }
            DwgLayoutOutputSource snapshot;
            snapshot.model = layout;
            snapshot.blockRecord = *blockRecord;
            if (extension != nullptr)
                snapshot.extensionDictionary = *extension;
            snapshot.extensionXRecordHandles =
                std::move(extensionXRecordHandles);
            snapshot.extensionXRecordModels =
                std::move(extensionXRecordModels);
            if (!selected.emplace(layout.handle, std::move(snapshot)).second)
                return skip("two unique physical layout identities");
        }
        const bool expectedPaperLayouts = ac1021PlotScreeningProfile
            ? selectedNames.count("Fill Patterns") == 1u
                && selectedNames.count("Grayscales") == 1u
                && selectedNames.count("Screening 100%") == 1u
                && selectedNames.count("Screening 25%") == 1u
                && selectedNames.count("Screening 50%") == 1u
                && selectedNames.count("Screening 75%") == 1u
            : ac1021TrueTypeProfile
            ? selectedNames.count("ANSI A Plot") == 1u
                && selectedNames.count("ISO A4 Plot") == 1u
            : ac1021LineweightsProfile
            ? selectedNames.count("ISO A4 Size") == 1u
                && selectedNames.count("Letter Size") == 1u
            : ac1021ColorwhProfile
            ? selectedNames.count("AutoCAD Color Index") == 1u
                && selectedNames.count("True Color") == 1u
            : ac1021TabletProfile
            ? selectedNames.count("ISO A2 Plot") == 1u
                && selectedNames.count("ANSI C Plot") == 1u
            : ac1024AerialProfile
            ? selectedNames.count("Layout1") == 1u
                && selectedNames.count("Layout2") == 1u
            : ac1018Profile
            ? selectedNames.count("Layout1") == 1u
                && selectedNames.count("Layout2") == 1u
            : ac1021Profile
                ? selectedNames.count("dwgmodels.com") == 1u
            : selectedNames.count("Layout1") == 1u
                || selectedNames.count("Architectural Title Block") == 1u;
        if (selected.size() != expectedLayoutCount
            || selectedNames.size() != expectedLayoutCount
            || selectedNames.count("Model") != 1u
            || !expectedPaperLayouts)
            return skip("not every witnessed layout identity was selected");
        std::vector<std::uint32_t> extensionDictionaryHandles =
            m_extensionDictionaryHandles;
        std::vector<std::uint32_t> extensionXRecordHandles =
            m_extensionXRecordHandles;
        const auto appendUnique = [](std::vector<std::uint32_t>& handles,
                                     std::uint32_t handle) {
            if (std::find(handles.begin(), handles.end(), handle)
                == handles.end())
                handles.push_back(handle);
        };
        for (const std::uint32_t handle :
                stagedLayoutExtensionDictionaries)
            appendUnique(extensionDictionaryHandles, handle);
        for (const std::uint32_t handle : stagedLayoutExtensionXRecords)
            appendUnique(extensionXRecordHandles, handle);
        m_dwgLayoutOutputSources = std::move(selected);
        m_dwgNodDictionaryOutputSources =
            std::move(selectedNodDictionaries);
        m_dwgLayoutOutputDictionary = *layoutDictionary;
        if (completeNodProfile) {
            m_dwgLayoutOutputNod = nod;
            m_dwgLayoutOutputNodComplete = true;
        }
        m_dwgLayoutOutputNodHandle = nod.handle;
        m_dwgLayoutOutputNodHardOwner = nod.hardOwner;
        m_dwgLayoutOutputNodEntry = *rootEntry;
        m_dwgLayoutOutputOwner = cData;
        m_dwgLayoutOutputGeneration = cData->importGeneration;
        m_dwgLayoutOutputSourceVersion = cData->sourceVersion;
        if (hasUnchangedDwgLayoutOutputSources(debug)) {
            m_extensionDictionaryHandles = std::move(extensionDictionaryHandles);
            m_extensionXRecordHandles = std::move(extensionXRecordHandles);
            return true;
        }
        if (debug)
            std::cerr << "LAYOUT DWG source profile skipped: snapshot changed during capture\n";
    } catch (...) {
        // The candidate remains unqualified if a bounded source copy cannot
        // be completed; callers continue through their existing route.
    }
    m_dwgLayoutOutputSources.clear();
    m_dwgNodDictionaryOutputSources.clear();
    m_dwgLayoutOutputDictionary = DRW_Dictionary{};
    m_dwgLayoutOutputNod = DRW_Dictionary{};
    m_dwgLayoutOutputNodComplete = false;
    m_dwgLayoutOutputNodHandle = 0u;
    m_dwgLayoutOutputNodHardOwner = 0;
    m_dwgLayoutOutputNodEntry = {};
    m_dwgLayoutOutputOwner = nullptr;
    m_dwgLayoutOutputGeneration = 0u;
    m_dwgLayoutOutputSourceVersion = DRW::UNKNOWNV;
    return true;
}
