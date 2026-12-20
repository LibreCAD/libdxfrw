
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

bool dx_iface::mapDwgLayerStateOutputHandle(
        std::uint32_t input, std::uint32_t& output) {
    const auto& source = m_dwgLayerStateOutputSource;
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
        const auto mapHandle = [this](std::uint32_t input,
                                      std::uint32_t& output) {
            return mapDwgLayerStateOutputHandle(input, output);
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

namespace {

// A named profile requires exactly the model layout and every paper layout
// in the same drawing. The AC1021 tablet uses the smaller NOD profile.
struct LayoutWitness {
    struct Sheet {
        std::uint32_t handle;
        const char* name;
    };
    DRW::Version version;
    bool expandedNod;
    std::size_t count;
    Sheet sheets[7];
};

const LayoutWitness* layoutWitness(const dx_data& data) {
    static constexpr LayoutWitness witnesses[] = {
        {DRW::AC1021, true, 3u,
            {{0x22u, "Model"}, {0x102u, "ISO A4 Size"}, {0x108u, "Letter Size"}}},
        {DRW::AC1021, true, 3u,
            {{0x22u, "Model"}, {0x6E6u, "AutoCAD Color Index"}, {0x1DBDu, "True Color"}}},
        {DRW::AC1021, true, 3u,
            {{0x22u, "Model"}, {0x18Eu, "ANSI A Plot"}, {0x194u, "ISO A4 Plot"}}},
        {DRW::AC1021, true, 7u,
            {{0x22u, "Model"}, {0x2BDu, "Fill Patterns"}, {0x2C5u, "Grayscales"},
             {0x2CDu, "Screening 100%"}, {0x2D4u, "Screening 25%"},
             {0x2DBu, "Screening 50%"}, {0x2E2u, "Screening 75%"}}},
        {DRW::AC1021, false, 3u,
            {{0x22u, "Model"}, {0x1B18u, "ISO A2 Plot"}, {0x2B16u, "ANSI C Plot"}}},
        {DRW::AC1024, false, 3u,
            {{0x22u, "Model"}, {0x59u, "Layout1"}, {0x5Eu, "Layout2"}}}
    };
    const auto present = [&](const LayoutWitness::Sheet& sheet) {
        return std::count_if(data.layouts.begin(), data.layouts.end(), [&](const DRW_Layout& layout) {
            return layout.handle == sheet.handle && layout.name == sheet.name;
        }) == 1;
    };
    for (const auto& witness : witnesses)
        if (data.sourceVersion == witness.version && data.layouts.size() == witness.count
            && std::all_of(witness.sheets, witness.sheets + witness.count, present))
            return &witness;
    return nullptr;
}

const DRW_Dictionary::Entry* uniqueLayoutRootEntry(
        const DRW_Dictionary& nod, std::string_view name) {
    const DRW_Dictionary::Entry* found = nullptr;
    for (const auto& entry : nod.m_entries) {
        if (entry.m_name != name)
            continue;
        if (found)
            return nullptr;
        found = &entry;
    }
    return found;
}

bool validLayoutDictionary(const DRW_Dictionary& dictionary, std::uint32_t parent, bool hardOwner) {
    return dictionary.parentHandle == parent && dictionary.hardOwner == (hardOwner ? 1 : 0)
        && dictionary.cloning == 1 && !dictionary.countCap && dictionary.hasCompleteDwgEntries()
        && dictionary.appData.empty() && dictionary.extData.empty()
        && !dictionary.hasDataStorageBinaryData() && dictionary.pendingAppIdResolutions.empty()
        && dictionary.pendingLayerRefResolutions.empty();
}

bool completeLayoutNod(const dx_data& data, const DRW_Dictionary& nod,
                       const std::vector<const char*>& names) {
    if (nod.m_entries.size() != names.size()
        || nod.parentHandle != 0u || nod.hardOwner != 0 || nod.cloning != 1 || nod.countCap
        || nod.flags != 0 || nod.xDictHandle != 0u || !nod.reactorHandles.empty()
        || !nod.appData.empty() || !nod.extData.empty() || nod.hasDataStorageBinaryData()
        || nod.hasDwgCommonLinkTail() || !nod.pendingAppIdResolutions.empty()
        || !nod.pendingLayerRefResolutions.empty())
        return false;
    for (const auto* name : names)
        if (!uniqueLayoutRootEntry(nod, name))
            return false;
    std::set<std::uint32_t> targets;
    for (const auto& entry : nod.m_entries) {
        const auto* dictionary = uniqueDwgSourceRecord(data.dictionaries, entry.m_handle);
        const auto* withDefault = uniqueDwgSourceRecord(data.dictionaryWithDefaults, entry.m_handle);
        if (!entry.m_handle || entry.m_handle == DRW::NoHandle
            || !targets.insert(entry.m_handle).second || ((dictionary != nullptr) == (withDefault != nullptr)))
            return false;
        if (dictionary) {
            if (dictionary->parentHandle != nod.handle || dictionary->countCap
                || !dictionary->hasCompleteDwgEntries())
                return false;
        } else if (withDefault->parentHandle != nod.handle || withDefault->countCap
                   || !withDefault->hasCompleteDwgEntries() || !withDefault->m_defaultEntryHandle
                   || withDefault->m_defaultEntryHandle == DRW::NoHandle) {
            return false;
        }
    }
    std::size_t bytes = 0u, items = 0u;
    return estimateDictionaryTypedBytes(nod, bytes, items)
        && bytes <= kMaxAdapterDictionaryTypedRetainedBytes && items <= kMaxAdapterDictionaryTypedEntries;
}

bool layoutFrameMatches(const DRW_Layout& layout, const DRW_UnsupportedObject* frame,
                        DRW::Version version, std::uint32_t owner, bool debug) {
    const bool identity = frame && frame->m_objectType == 82 && frame->m_handle == layout.handle
        && !frame->m_isEntity && frame->m_version == version && !frame->m_hasDataStorage;
    // The AC1015/AC1018 LAYOUT callbacks lack common-link validation. Bind
    // their parent and reactor through the typed parser and rooted dictionary
    // (ODA §20.4.84). Later versions also require validated frame evidence.
    const bool legacy = version == DRW::AC1015 || version == DRW::AC1018;
    if (identity && (legacy
        ? frame->m_parentHandle == 0u && !frame->m_commonHandleDataValidated
            && frame->m_commonLinkEvidence == DRW_DwgCommonLinkEvidence::Unknown
            && layout.parentHandle == owner && layout.reactorCount() == 1
            && layout.reactorHandles == std::vector<std::uint32_t>{owner}
        : frame->m_parentHandle == layout.parentHandle
            && drwDwgCommonLinkEvidenceValidated(frame->m_commonLinkEvidence)))
        return true;
    if (debug)
        std::cerr << "LAYOUT source callback detail: handle="
                  << std::hex << layout.handle << std::dec
                  << " found=" << (frame != nullptr) << " identity=" << identity
                  << " frame-type=" << (frame ? frame->m_objectType : -1)
                  << " frame-handle=" << (frame ? frame->m_handle : 0u)
                  << " frame-version=" << (frame ? frame->m_version : DRW::UNKNOWNV)
                  << " frame-parent=" << (frame ? frame->m_parentHandle : 0u)
                  << " common-validated=" << (frame && frame->m_commonHandleDataValidated)
                  << " common-evidence=" << (frame ? static_cast<int>(frame->m_commonLinkEvidence) : -1)
                  << " typed-parent=" << layout.parentHandle << " reactors=" << layout.reactorCount() << '\n';
    return false;
}

bool layoutDependenciesMatch(const DRW_Layout& layout, const DRW_Block_Record* blockRecord,
                             const DRW_Dictionary* extension, bool validatedTail, bool debug) {
    if (blockRecord && blockRecord->layoutHandle == layout.handle
        && (layout.xDictHandle == 0u) == (extension == nullptr)
        && (!extension || (validLayoutDictionary(*extension, layout.handle, true)
            && !extension->m_entries.empty() && extension->m_entries.size() <= 2u
            && extension->hasDwgCommonLinkTail() == validatedTail)))
        return true;
    if (debug) {
        std::cerr << "LAYOUT owner/dependency shape: layout="
                  << std::hex << layout.handle << std::dec << " name=" << layout.name
                  << " block-ref=" << layout.paperSpaceBlockRecordHandle.ref
                  << " block-found=" << (blockRecord != nullptr)
                  << " block-layout=" << (blockRecord ? blockRecord->layoutHandle : 0u)
                  << " extension=" << std::hex << layout.xDictHandle << std::dec
                  << " extension-found=" << (extension != nullptr);
        if (extension)
            std::cerr << " parent=" << std::hex << extension->parentHandle << std::dec
                      << " hard-owner=" << extension->hardOwner << " cloning=" << extension->cloning
                      << " capped=" << extension->countCap.has_value()
                      << " entries=" << extension->m_entries.size()
                      << " app-data=" << extension->appData.size() << " ext-data=" << extension->extData.size()
                      << " data-storage=" << extension->hasDataStorageBinaryData()
                      << " common-tail=" << extension->hasDwgCommonLinkTail()
                      << " pending-app/layer=" << extension->pendingAppIdResolutions.size()
                      << '/' << extension->pendingLayerRefResolutions.size();
        std::cerr << '\n';
    }
    return false;
}
} // namespace

void dx_iface::clearDwgLayoutOutput() {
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
}

void dx_iface::stageDwgLayoutNodProfile(
        const DRW_Dictionary& nod, bool expandedNod,
        bool debug, std::map<std::uint32_t, DwgNodDictionaryOutputSource>& selectedNodDictionaries,
        bool& completeNodProfile) {
    const bool ac1018Profile = cData->sourceVersion == DRW::AC1018;
    const bool ac1021Profile = cData->sourceVersion == DRW::AC1021;
    if (!ac1018Profile && !ac1021Profile && cData->sourceVersion != DRW::AC1015)
        return;
    const std::vector<const char*> emptyRootNames = expandedNod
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
    for (const char* name : emptyRootNames) {
        const auto* entry = uniqueLayoutRootEntry(nod, name);
        if (!entry)
            break;
        const auto* dictionary = uniqueDwgSourceRecord(cData->dictionaries, entry->m_handle);
        const auto key = std::make_pair(cData->importGeneration, entry->m_handle);
        if (cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u)
            break;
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
        if (!dictionary || !validLayoutDictionary(*dictionary, nod.handle, false)
            || !dictionary->m_entries.empty() || dictionary->hasDwgCommonLinkTail()
            || dictionary->reactorHandles != std::vector<std::uint32_t>{nod.handle}
            || !frame || frame->m_objectType != 42 || frame->m_handle != entry->m_handle
            || frame->m_isEntity || frame->m_version != cData->sourceVersion || frame->m_hasDataStorage)
            break;
        DwgNodDictionaryOutputSource snapshot;
        snapshot.model = *dictionary;
        snapshot.nodEntry = *entry;
        if (!selectedNodDictionaries.emplace(dictionary->handle, std::move(snapshot)).second)
            break;
    }
    if (selectedNodDictionaries.size() != emptyRootNames.size())
        selectedNodDictionaries.clear();

    // A complete root also requires unique typed owners for every key.
    const std::vector<const char*> expectedNodNames = expandedNod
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
    completeNodProfile = selectedNodDictionaries.size() == emptyRootNames.size()
        && cData->m_opaqueDwgSourceFrameIdentities.count({cData->importGeneration, nod.handle}) == 1u
        && completeLayoutNod(*cData, nod, expectedNodNames);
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
            const auto* dictionary = uniqueDwgSourceRecord(cData->dictionaries, entry.m_handle);
            const auto* dictionaryWithDefault =
                uniqueDwgSourceRecord(cData->dictionaryWithDefaults, entry.m_handle);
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

const DRW_XRecord* dx_iface::boundAerialLayoutThumbnail(const DRW_Dictionary& extension) const {
    if (extension.handle != 0x301u || extension.m_entries.size() != 1u
        || !extension.reactorHandles.empty() || !extension.hasDwgCommonLinkTail())
        return nullptr;
    const auto& edge = extension.m_entries.front();
    if (edge.m_name != "ADSK_XREC_LAYOUTTHUMBNAIL" || edge.m_handle != 0x302u
        || edge.m_dxfHandleCode != DRW_Dictionary::Entry::DxfHandleCode::Unspecified)
        return nullptr;
    const auto* thumbnail = uniqueDwgSourceRecord(cData->xRecords, edge.m_handle);
    if (!thumbnail || thumbnail->tType != DRW::XRECORD || thumbnail->parentHandle != extension.handle
        || thumbnail->reactorHandles != std::vector<std::uint32_t>{extension.handle}
        || thumbnail->m_rawDataValid || !thumbnail->m_handleValues.empty()
        || thumbnail->m_dataEntries.size() != 1073u || thumbnail->m_values.size() != 1073u)
        return nullptr;
    const auto sourceFrameMatches = [this](std::uint32_t handle, int type, const DRW_TableEntry& model) {
        const auto frame = cData->m_standardDwgObjectFrames.find({cData->importGeneration, handle});
        if (frame == cData->m_standardDwgObjectFrames.end())
            return false;
        const auto& proof = frame->second;
        return proof.generation == cData->importGeneration && proof.publicationSeen
            && proof.payloadMatched && !proof.opaquePayload && proof.typedBaseline
            && proof.raw.m_handle == handle && proof.raw.m_objectType == type
            && !proof.raw.m_isEntity && proof.raw.m_version == cData->sourceVersion
            && drwDwgCommonLinkEvidenceValidated(proof.raw.m_commonLinkEvidence)
            && standardDwgModelsEqual(*proof.typedBaseline, model, cData->sourceVersion, type);
    };
    return sourceFrameMatches(extension.handle, dwgObjType::DICTIONARY, extension)
        && sourceFrameMatches(thumbnail->handle, dwgObjType::XRECORD, *thumbnail) ? thumbnail : nullptr;
}

bool dx_iface::stageDwgLayoutSourceProfiles(
        const DRW_Dictionary* layoutDictionary,
        const std::vector<const char*>& expected,
        bool ac1024AerialProfile, bool debug,
        std::map<std::uint32_t, DwgLayoutOutputSource>& selected,
        std::set<std::string>& selectedNames,
        std::vector<std::uint32_t>& stagedLayoutExtensionDictionaries,
        std::vector<std::uint32_t>& stagedLayoutExtensionXRecords) {
    const auto skip = [debug](const char* stage) {
        if (debug)
            std::cerr << "LAYOUT DWG source profile skipped: " << stage
                      << '\n';
        return true;
    };
    const bool ac1018Profile = cData->sourceVersion == DRW::AC1018;
    for (const DRW_Layout& layout : cData->layouts) {
        const auto expectedLayout = std::find_if(expected.begin(), expected.end(),
            [&layout](const auto& item) {
                return layout.name == item;
            });
        if (expectedLayout == expected.end()
            || selected.count(layout.handle) != 0u
            || !selectedNames.insert(layout.name).second)
            return !skip("unique source-version LAYOUT identities");
        if (layout.parentHandle != layoutDictionary->handle)
            return !skip("LAYOUT owner dictionary role");
        if (layout.plotViewHandle.ref != 0u
            || layout.shadePlotHandle.ref != 0u
            || layout.baseUcsHandle.ref != 0u
            || layout.namedUcsHandle.ref != 0u)
            return !skip("unqualified LAYOUT plot/UCS references");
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
            return !skip("unqualified LAYOUT common data or EED shape");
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
            return !skip("LAYOUT viewport-list shape");
        }
        const auto frame = cData->m_opaqueDwgSourceFrames.find({cData->importGeneration, layout.handle});
        if (!layoutFrameMatches(layout,
                frame == cData->m_opaqueDwgSourceFrames.end() ? nullptr : &frame->second,
                cData->sourceVersion, layoutDictionary->handle, debug))
            return !skip("physical type-82 source callback frame");
        if (std::count_if(layoutDictionary->m_entries.begin(), layoutDictionary->m_entries.end(),
                [&layout](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == layout.name && entry.m_handle == layout.handle;
                }) != 1)
            return !skip("unique layout dictionary membership");
        const auto* blockRecord = uniqueDwgSourceRecord(cData->blockRecords,
            layout.paperSpaceBlockRecordHandle.ref);
        const auto* extension = uniqueDwgSourceRecord(cData->dictionaries, layout.xDictHandle);
        if (!layoutDependenciesMatch(layout, blockRecord, extension, cData->sourceVersion > DRW::AC1018, debug))
            return !skip("BLOCK_RECORD backlink or extension dictionary shape");
        std::vector<std::uint32_t> extensionXRecordHandles;
        std::vector<DRW_XRecord> extensionXRecordModels;
        if (extension != nullptr) {
            const auto* thumbnail = ac1024AerialProfile && layout.handle == 0x22u
                ? boundAerialLayoutThumbnail(*extension) : nullptr;
            if (thumbnail) {
                stagedLayoutExtensionDictionaries.push_back(extension->handle);
                stagedLayoutExtensionXRecords.push_back(thumbnail->handle);
            }
            if (!thumbnail
                && std::find(m_extensionDictionaryHandles.begin(),
                             m_extensionDictionaryHandles.end(),
                             extension->handle)
                    == m_extensionDictionaryHandles.end())
                return !skip("LAYOUT extension dictionary closure");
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
                    return !skip("LAYOUT extension key/target profile");
                const DRW_XRecord* child =
                    uniqueDwgSourceRecord(cData->xRecords, childEntry.m_handle);
                if (child == nullptr
                    || child->parentHandle != extension->handle
                    || (!thumbnail
                        && std::find(m_extensionXRecordHandles.begin(),
                                     m_extensionXRecordHandles.end(),
                                     child->handle)
                            == m_extensionXRecordHandles.end()))
                    return !skip("LAYOUT extension XRECORD dependency");
                extensionXRecordHandles.push_back(child->handle);
                extensionXRecordModels.push_back(*child);
            }
        }
        for (const std::uint32_t viewport : layout.viewportHandles) {
            if (viewport == 0u || viewport == DRW::NoHandle)
                return !skip("invalid layout viewport-list handle");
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
            return !skip("two unique physical layout identities");
    }
    return true;
}

bool dx_iface::prepareDwgLayouts(DRW::Version version, bool debug) noexcept {
    clearDwgLayoutOutput();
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
    if (version != (ac1021Profile ? DRW::AC1021 : DRW::AC1024)
        && !(cData->sourceVersion == DRW::AC1015 && version == DRW::AC1015))
        return skip("target is outside the exact source-version DXF profile");

    const bool ac1015Profile = cData->sourceVersion == DRW::AC1015;
    const bool ac1018Profile = cData->sourceVersion == DRW::AC1018;
    const auto* witness = layoutWitness(*cData);
    const auto expectedLayoutCount = witness ? witness->count : (ac1018Profile ? 3u : 2u);
    if (cData->layouts.size() != expectedLayoutCount
        || !cData->hasNamedObjectDictionary
        || cData->namedObjectDictionary.handle == 0u
        || cData->namedObjectDictionary.handle == DRW::NoHandle
        || cData->namedObjectDictionary.countCap
        || !cData->namedObjectDictionary.hasCompleteDwgEntries())
        return skip("NOD and source-version LAYOUT profile preconditions");
    const auto& nod = cData->namedObjectDictionary;
    const auto* rootEntry = uniqueLayoutRootEntry(nod, "ACAD_LAYOUT");
    if (!rootEntry)
        return skip("unique ACAD_LAYOUT NOD entry");
    const auto* layoutDictionary = uniqueDwgSourceRecord(cData->dictionaries, rootEntry->m_handle);
    const bool expectedLayoutDictionaryCommonTail = cData->sourceVersion > DRW::AC1018;
    if (!layoutDictionary || !layoutDictionary->handle || layoutDictionary->handle == DRW::NoHandle
        || !validLayoutDictionary(*layoutDictionary, nod.handle, false)
        || layoutDictionary->m_entries.size() != expectedLayoutCount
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

    std::map<std::uint32_t, DwgLayoutOutputSource> selected;
    std::map<std::uint32_t, DwgNodDictionaryOutputSource>
        selectedNodDictionaries;
    std::set<std::string> selectedNames;
    std::vector<std::uint32_t> stagedLayoutExtensionDictionaries;
    std::vector<std::uint32_t> stagedLayoutExtensionXRecords;
    bool completeNodProfile = false;
    try {
        std::vector<const char*> expected;
        if (witness) {
            for (std::size_t i = 0; i < witness->count; ++i)
                expected.push_back(witness->sheets[i].name);
        } else {
            expected = {"Model", "Layout1", ac1018Profile ? "Layout2" : ac1015Profile ? "Layout1"
                : ac1021Profile ? "dwgmodels.com" : "Architectural Title Block"};
        }
        stageDwgLayoutNodProfile(nod, witness && witness->expandedNod, debug,
                                 selectedNodDictionaries, completeNodProfile);
        if (!stageDwgLayoutSourceProfiles(layoutDictionary, expected,
                witness && witness->version == DRW::AC1024, debug, selected, selectedNames,
                stagedLayoutExtensionDictionaries, stagedLayoutExtensionXRecords))
            return true;
        // Every selected name is unique and belongs to the witnessed list.
        // Only the fallback AC1021 pair has a mandatory alternative paper name.
        if (selected.size() != expectedLayoutCount || selectedNames.size() != expectedLayoutCount
            || !selectedNames.count("Model")
            || (ac1021Profile && !witness && !selectedNames.count("dwgmodels.com")))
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
    clearDwgLayoutOutput();
    return true;
}
