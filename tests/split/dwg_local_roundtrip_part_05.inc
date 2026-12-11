namespace {
void populateLocalAcshPrimitiveGraph(
        dx_data& source, std::uint32_t modelerHandle,
        std::uint32_t historyHandle, std::uint32_t graphHandle,
        std::uint32_t boxHandle, std::uint32_t materialHandle,
        bool torus, int torusMutation, int cmcMutation) {
    source.dwgClassCoverage.m_status =
        DRW_DwgClassCoverageStatus::FinalizedComplete;
    source.dwgClassCoverage.m_complete = true;
    const std::array<std::tuple<std::uint16_t, const char*, const char*>, 3>
        classes{{
            {521u, "ACSH_HISTORY_CLASS", "AcDbShHistory"},
            {520u, "ACAD_EVALUATION_GRAPH", "AcDbEvalGraph"},
            {static_cast<std::uint16_t>(torus ? 519u : 546u),
             torus ? "ACSH_TORUS_CLASS" : "ACSH_BOX_CLASS",
             torus ? "AcDbShTorus" : "AcDbShBox"}}};
    for (const auto& cls : classes) {
        DRW_DwgClassCoverageEntry entry;
        entry.m_classNumber = std::get<0>(cls);
        entry.m_recordName = std::get<1>(cls);
        entry.m_className = std::get<2>(cls);
        entry.m_entityFlagRaw = 0x1F3u;
        entry.m_state = DRW_DwgClassCoverageState::Published;
        source.dwgClassCoverage.m_entries.push_back(std::move(entry));
    }

    const auto completePrefix = [](
        DRW_AcShHistoryObject& object,
        DRW_AssociativePrefixStatus::Kind kind) {
        DRW_AssociativePrefixStatus status;
        status.m_kind = kind;
        status.m_status = DRW_AssociativePrefixStatus::ParseStatus::Complete;
        object.m_prefixStatuses.push_back(std::move(status));
    };
    DRW_AcShHistoryObject history("ACSH_HISTORY_CLASS");
    history.handle = historyHandle;
    history.parentHandle = modelerHandle;
    history.m_major = 33u;
    history.m_minor = 329u;
    history.m_historyNodeId = 1u;
    history.m_ownerHandle = graphHandle;
    completePrefix(history,
                   DRW_AssociativePrefixStatus::Kind::AcDbShHistoryNode);
    source.acshHistoryObjects.push_back(history);

    DRW_EvaluationGraph graph;
    graph.handle = graphHandle;
    graph.parentHandle = historyHandle;
    graph.m_value96 = 1;
    graph.m_value97 = 1;
    DRW_EvaluationGraphNode graphNode;
    graphNode.m_index = 0;
    graphNode.m_flags = 32;
    graphNode.m_nextNodeIndex = 1;
    graphNode.m_expressionHandle = boxHandle;
    graphNode.m_data1 = -1;
    graphNode.m_data2 = -1;
    graphNode.m_data3 = -1;
    graphNode.m_data4 = -1;
    graph.m_nodes.push_back(graphNode);
    source.evaluationGraphs.push_back(graph);

    DRW_AcShHistoryObject box(torus ? "ACSH_TORUS_CLASS"
                                    : "ACSH_BOX_CLASS");
    box.handle = boxHandle;
    box.parentHandle = graphHandle;
    box.m_evalExprPrefix.m_id = 1;
    box.m_evalExprPrefix.m_value98 = 33;
    box.m_evalExprPrefix.m_value99 = 329;
    box.m_evalExprPrefix.m_complete = true;
    completePrefix(box, DRW_AssociativePrefixStatus::Kind::AcDbEvalExpr);
    box.m_historyNodePrefix.m_major = 33;
    box.m_historyNodePrefix.m_minor = 329;
    for (std::size_t index = 0; index < 4u; ++index)
        box.m_historyNodePrefix.m_transform[index * 5u] = 1.0;
    box.m_historyNodePrefix.m_colorIndex = torusMutation == 2 ? 2u : 256u;
    if (torusMutation == 2) {
        box.m_historyNodePrefix.m_hasColorCmcMetadata = true;
        box.m_historyNodePrefix.m_colorMethod = 0xC3u;
        box.m_historyNodePrefix.m_colorIndexRaw = 0u;
        box.m_historyNodePrefix.m_colorIndexIsReserved = true;
    }
    box.m_historyNodePrefix.m_nodeValue = torus ? 0 : 3;
    box.m_historyNodePrefix.m_handle = torus
        ? (torusMutation == 1 ? materialHandle : 0u) : materialHandle;
    box.m_historyNodePrefix.m_complete = true;
    if (cmcMutation != 0) {
        auto& color = box.m_historyNodePrefix;
        color.m_hasColorCmcMetadata = true;
        color.m_colorMethod = cmcMutation == 1 ? 0xC5u : 0xC0u;
        color.m_colorIndex = cmcMutation == 1 ? 7u : 256u;
        color.m_colorFlags = cmcMutation == 2 ? 0x80u : 0u;
        color.m_colorIndexRaw = cmcMutation == 3 ? 1u : 0u;
        color.m_colorIndexIsReserved = cmcMutation == 3;
    }
    completePrefix(box,
                   DRW_AssociativePrefixStatus::Kind::AcDbShHistoryNode);
    box.m_major = 33u;
    box.m_minor = 329u;
    box.m_shapeParams = torus ? std::vector<double>{19.0, 2.789983459616414}
                              : std::vector<double>{5.0, 5.0, 5.0};
    completePrefix(box, DRW_AssociativePrefixStatus::Kind::AcShActionBody);
    source.acshHistoryObjects.push_back(box);

    if (!torus) {
        DRW_Dictionary materialDictionary;
        materialDictionary.handle = 0x72u;
        materialDictionary.parentHandle = 0xCu;
        materialDictionary.cloning = 1;
        materialDictionary.m_entries = {
            {"ByLayer", materialHandle}, {"ByBlock", 0x97u},
            {"Global", 0x98u}};
        source.dictionaries.push_back(materialDictionary);
        for (const auto& materialInfo : {
                 std::pair<std::uint32_t, const char*>{materialHandle, "ByLayer"},
                 {0x97u, "ByBlock"}, {0x98u, "Global"}}) {
            DRW_Material material;
            material.handle = materialInfo.first;
            material.parentHandle = materialDictionary.handle;
            material.m_name = materialInfo.second;
            source.materials.push_back(std::move(material));
        }
    }

}

bool runDxfTypedAcdsPrimitiveRoundTrip(
    bool binary, const std::filesystem::path& directory, bool keepOutput,
    int cmcMutation = 0, bool historylessCompanion = false,
    DRW::Version targetVersion = DRW::AC1027, bool torus = false,
    int torusMutation = 0, bool explicitNullPlotStyle = false) {
    if (targetVersion != DRW::AC1027 && targetVersion != DRW::AC1032) return false;
    const std::filesystem::path output = directory /
        (std::string("libdxfrw-ac1027-typed-acds-")
         + (torus ? "torus-" : "box-")
         + (binary ? "binary" : "ascii")
         + (targetVersion == DRW::AC1032 ? "-AC1032" : "")
         + (historylessCompanion ? "-historyless-companion" : "")
         + (cmcMutation == 0 ? "" : "-cmc-refusal-"
            + std::to_string(cmcMutation)) + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    constexpr std::uint32_t modelerHandle = 0xFC20u;
    constexpr std::uint32_t historyHandle = 0xFC21u;
    constexpr std::uint32_t graphHandle = 0xFC22u;
    constexpr std::uint32_t boxHandle = 0xFC23u;
    constexpr std::uint32_t materialHandle = 0x96u;
    const std::vector<std::uint8_t> payload = makeLocalSabCarrierToken(0x21u);

    dx_data source;
    if (explicitNullPlotStyle) {
        // Keep the ACDS/MATERIAL graph test independent of the separate
        // strict replay profile for a nonzero default plot-style reference.
        DRW_Layer layer;
        layer.name = "0";
        layer.handlePlotS = "0";
        source.layers.push_back(layer);
    }
    auto* modeler = new DRW_ModelerGeometry(DRW::E3DSOLID);
    modeler->handle = modelerHandle;
    modeler->m_modelerVersion = 2;
    modeler->m_dwgSourceVersion = targetVersion;
    setLocallyAuthoredModelerShell(*modeler);
    modeler->m_hasModelerData = true;
    modeler->m_historyHandle = historyHandle;
    modeler->setHasDataStorageBinaryData(true);
    modeler->hasDataStorageRecord = true;
    modeler->dataStorageHandle = modelerHandle;
    modeler->dataStorageHandleKey = "FC20";
    modeler->dataStorageSchemaIndex = 5u;
    modeler->dataStorageData = payload;
    source.mBlock->ent.push_back(modeler);
    source.dataStorageSections.push_back(
        makeLocalAcadSharpDataStorageSection(modelerHandle, payload));
    source.dataStorageSections.front().m_version = targetVersion;
    DRW_ModelerGeometry* companion = nullptr;
    std::vector<std::uint8_t> companionPayload = payload;
    companionPayload.back() ^= 1u;
    if (historylessCompanion) {
        companion = new DRW_ModelerGeometry(*modeler);
        companion->handle = 0xFC24u;
        companion->m_historyHandle = 0u;
        companion->dataStorageHandle = companion->handle;
        companion->dataStorageHandleKey = "FC24";
        companion->dataStorageData = companionPayload;
        source.mBlock->ent.push_back(companion);
        const auto second = makeLocalAcadSharpDataStorageSection(companion->handle, companionPayload);
        source.dataStorageSections.front().records.push_back(second.records.front());
    }

    populateLocalAcshPrimitiveGraph(source, modelerHandle, historyHandle,
        graphHandle, boxHandle, materialHandle, torus, torusMutation,
        cmcMutation);

    const auto verifyCompanion = [&](const dx_data& data) {
        if (data.rawDxfSections.size() != 1u || data.evaluationGraphs.size() != 1u) return false;
        std::vector<LocalAcdsRecordPayload> records;
        if (!collectAcdsRecordPayloads(data.rawDxfSections.front(), "ASM_Data", records)
            || records.size() != 2u) return false;
        unsigned solids = 0u, historyless = 0u, historic = 0u;
        std::unordered_set<std::string> keys;
        for (const auto* entity : data.mBlock->ent) {
            if (!entity || entity->eType != DRW::E3DSOLID) continue;
            const auto* solid = static_cast<const DRW_ModelerGeometry*>(entity);
            ++solids;
            char key[16]{}; std::snprintf(key, sizeof(key), "%X", solid->handle);
            if (!keys.insert(key).second) return false;
            const bool bare = solid->m_historyHandle == 0u;
            if (bare) ++historyless;
            else { if (solid->m_historyHandle != historyHandle) return false; ++historic; }
            const auto& expected = bare ? companionPayload : payload;
            if (std::count_if(records.begin(), records.end(), [&](const LocalAcdsRecordPayload& record) {
                    return record.first == key && record.second == expected;
                }) != 1) return false;
        }
        return solids == 2u && historyless == 1u && historic == 1u;
    };
    dx_iface exporter;
    if (historylessCompanion) {
        // A missing reference must not hide the existing typed history graph;
        // a historyless neighbor must not acquire one or admit BODY geometry.
        for (unsigned fault = 0u; fault != 5u; ++fault) {
            if (fault == 0u) modeler->m_historyHandle = 0u;
            if (fault == 1u) companion->m_historyHandle = 0xDEADu;
            if (fault == 2u) companion->eType = DRW::BODY;
            if (fault == 3u) {
                auto unused = source.acshHistoryObjects.front(); unused.handle = 0xFC25u;
                source.acshHistoryObjects.push_back(std::move(unused));
            }
            if (fault == 4u) {
                auto unused = source.evaluationGraphs.front(); unused.handle = 0xFC25u;
                source.evaluationGraphs.push_back(std::move(unused));
            }
            const std::string sentinel = "preserve mixed typed history destination";
            { std::ofstream out(output, std::ios::binary | std::ios::trunc); out << sentinel; if (!out) return false; }
            const bool refused = !exporter.fileExport(output.string(), targetVersion, binary, &source, false);
            std::ifstream in(output, std::ios::binary);
            const std::string retained(std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{});
            in.close();
            modeler->m_historyHandle = historyHandle;
            companion->m_historyHandle = 0u; companion->eType = DRW::E3DSOLID;
            if (fault == 3u) source.acshHistoryObjects.pop_back();
            if (fault == 4u) source.evaluationGraphs.pop_back();
            if (!refused || retained != sentinel) return false;
            if (!exporter.fileExport(output.string(), targetVersion, binary, &source, false)) return false;
            dx_data retry; dx_iface retryReader;
            if (!retryReader.fileImport(output.string(), &retry, false)
                || retry.rawDxfSections.size() != 1u || retry.evaluationGraphs.size() != 1u) return false;
            if (!verifyCompanion(retry)) return false;
        }
    }
    constexpr const char* refusalSentinel = "ACSH-CMC-REFUSAL-SENTINEL";
    if (cmcMutation != 0) {
        std::ofstream sentinel(output, std::ios::binary | std::ios::trunc);
        if (!sentinel)
            return false;
        sentinel << refusalSentinel;
        if (!sentinel)
            return false;
    }
    if (torusMutation == 1) {
        constexpr const char* refusalSentinel =
            "ACSH-TORUS-REFUSAL-SENTINEL";
        { std::ofstream out(output, std::ios::binary | std::ios::trunc);
          out << refusalSentinel; if (!out) return false; }
        const bool invalidAccepted = exporter.fileExport(
            output.string(), targetVersion, binary, &source, false);
        std::ifstream retainedInput(output, std::ios::binary);
        const std::string retained{
            std::istreambuf_iterator<char>(retainedInput),
            std::istreambuf_iterator<char>()};
        retainedInput.close();
        if (invalidAccepted || retained != refusalSentinel)
            return false;
        source.acshHistoryObjects.back().m_historyNodePrefix.m_handle = 0u;
    }
    const bool exported = exporter.fileExport(
        output.string(), targetVersion, binary, &source, false);
    if (cmcMutation != 0) {
        std::ifstream retainedInput(output, std::ios::binary);
        const std::string retained(
            (std::istreambuf_iterator<char>(retainedInput)),
            std::istreambuf_iterator<char>());
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return !exported && retained == refusalSentinel;
    }
    if (!exported) {
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }

    class RawCaptureIface final : public dx_iface {
    public:
        std::vector<DRW_RawDxfObject> objects;
        void addRawDxfObject(const DRW_RawDxfObject& object) override {
            objects.push_back(object);
            dx_iface::addRawDxfObject(object);
        }
    };
    dx_data imported;
    RawCaptureIface importer;
    const bool readOk = importer.fileImport(output.string(), &imported, false);
    const auto findRaw = [&importer](const char* name, std::uint32_t handle)
        -> const DRW_RawDxfObject* {
        const DRW_RawDxfObject* found = nullptr;
        for (const DRW_RawDxfObject& object : importer.objects) {
            if (object.name != name || object.handle != handle)
                continue;
            if (found != nullptr)
                return nullptr;
            found = &object;
        }
        return found;
    };
    const auto hasInt = [](const DRW_RawDxfObject* object, int code,
                           std::int32_t expected) {
        return object != nullptr
            && std::any_of(object->groups.begin(), object->groups.end(),
                           [code, expected](const DRW_Variant& group) {
                               return group.code() == code
                                   && group.type() == DRW_Variant::INTEGER
                                   && group.i_val() == expected;
                           });
    };
    const auto hasString = [](const DRW_RawDxfObject* object, int code,
                              const std::string& expected) {
        return object != nullptr
            && std::any_of(object->groups.begin(), object->groups.end(),
                           [code, &expected](const DRW_Variant& group) {
                               return group.code() == code
                                   && group.type() == DRW_Variant::STRING
                                   && group.c_str() != nullptr
                                   && expected == group.c_str();
                           });
    };
    const DRW_RawDxfObject* historyRaw =
        findRaw("ACSH_HISTORY_CLASS", historyHandle);
    const DRW_RawDxfObject* boxRaw =
        findRaw(torus ? "ACSH_TORUS_CLASS" : "ACSH_BOX_CLASS", boxHandle);
    const DRW_EvaluationGraph* importedGraph = nullptr;
    for (const DRW_EvaluationGraph& value : imported.evaluationGraphs) {
        if (value.handle == graphHandle)
            importedGraph = &value;
    }
    std::vector<std::pair<std::string, int>> expectedClasses{
        {"ACSH_HISTORY_CLASS", 1}, {"ACAD_EVALUATION_GRAPH", 1},
        {torus ? "ACSH_TORUS_CLASS" : "ACSH_BOX_CLASS", 1}};
    if (!torus)
        expectedClasses.emplace_back("MATERIAL", 3);
    expectedClasses.emplace_back("ACDBDICTIONARYWDFLT", 1);
    expectedClasses.emplace_back("ACDBPLACEHOLDER", 1);
    bool classesMatch = imported.dxfClasses.size() == expectedClasses.size();
    if (classesMatch) {
        for (std::size_t index = 0; index < expectedClasses.size(); ++index) {
            const DRW_Class& value = imported.dxfClasses[index];
            if (value.recName != expectedClasses[index].first
                || value.instanceCount != expectedClasses[index].second
                || value.wasaProxyFlag != 0) {
                classesMatch = false;
                break;
            }
        }
    }
    std::string acdsOwnerHandle;
    std::vector<std::uint8_t> acdsPayload;
    std::uint32_t importedModelerHandle = 0;
    for (const DRW_Entity* entity : imported.mBlock->ent) {
        if (entity != nullptr && entity->handle != 0
            && entity->eType == DRW::E3DSOLID) {
            importedModelerHandle = entity->handle;
            break;
        }
    }
    char expectedModelerHandle[9] = {};
    std::snprintf(expectedModelerHandle, sizeof(expectedModelerHandle), "%X",
                  importedModelerHandle);
    const bool acdsPayloadMatches = imported.rawDxfSections.size() == 1u
        && findAcdsRecordPayload(imported.rawDxfSections.front(), "ASM_Data",
                                 acdsOwnerHandle, acdsPayload)
        && importedModelerHandle != 0
        && acdsOwnerHandle == expectedModelerHandle && acdsPayload == payload;
    std::vector<std::string> boxSubclasses;
    std::vector<double> boxTransform;
    std::vector<double> boxDimensions;
    bool inBoxShape = false;
    if (boxRaw != nullptr) {
        for (const DRW_Variant& group : boxRaw->groups) {
            if (group.code() == 100
                && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr) {
                boxSubclasses.emplace_back(group.c_str());
                inBoxShape = std::strcmp(group.c_str(), "AcDbShBox") == 0
                    || std::strcmp(group.c_str(), "AcDbShTorus") == 0;
            } else if (group.code() >= 40 && group.code() <= 55
                       && group.type() == DRW_Variant::DOUBLE
                       && !inBoxShape) {
                boxTransform.push_back(group.d_val());
            } else if (group.code() >= 40
                       && group.code() <= (torus ? 41 : 42)
                       && group.type() == DRW_Variant::DOUBLE
                       && inBoxShape) {
                boxDimensions.push_back(group.d_val());
            }
        }
    }
    const std::vector<std::string> expectedBoxSubclasses{
        "AcDbEvalExpr", "AcDbShHistoryNode", "AcDbShPrimitive",
        torus ? "AcDbShTorus" : "AcDbShBox"};
    const std::vector<double> expectedBoxTransform{
        1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0};
    bool result = readOk && historyRaw != nullptr && boxRaw != nullptr
        && hasInt(historyRaw, 90, 33) && hasInt(historyRaw, 91, 329)
        && hasInt(historyRaw, 92, 1) && hasInt(historyRaw, 280, 0)
        && hasInt(historyRaw, 281, 0)
        && hasString(historyRaw, 330, expectedModelerHandle)
        && hasString(historyRaw, 360, "FC22")
        && hasInt(boxRaw, 90, 1) && hasInt(boxRaw, 91, 329)
        && hasInt(boxRaw, 92, torus ? 0 : 3)
        && hasInt(boxRaw, 62, torusMutation == 2 ? 2 : 256)
        && hasString(boxRaw, 330, "FC22")
        && boxSubclasses == expectedBoxSubclasses
        && boxTransform == expectedBoxTransform
        && boxDimensions == (torus
            ? std::vector<double>({19.0, 2.789983459616414})
            : std::vector<double>({5.0, 5.0, 5.0}))
        && std::any_of(boxRaw->groups.begin(), boxRaw->groups.end(),
                       [torus](const DRW_Variant& group) {
                           return group.code() == 347
                               && group.type() == DRW_Variant::STRING
                               && group.c_str() != nullptr
                               && std::strcmp(group.c_str(),
                                   torus ? "0" : "96") == 0;
                       })
        && importedGraph != nullptr && importedGraph->m_value96 == 1
        && importedGraph->m_value97 == 1
        && importedGraph->m_nodes.size() == 1u
        && importedGraph->m_nodes.front().m_index == 0
        && importedGraph->m_nodes.front().m_flags == 32
        && importedGraph->m_nodes.front().m_nextNodeIndex == 1
        && importedGraph->m_nodes.front().m_expressionHandle == boxHandle
        && importedGraph->m_nodes.front().m_data1 == -1
        && importedGraph->m_nodes.front().m_data2 == -1
        && importedGraph->m_nodes.front().m_data3 == -1
        && importedGraph->m_nodes.front().m_data4 == -1
        && classesMatch && imported.materials.size() == (torus ? 0u : 3u)
        && imported.rawDxfSections.size() == 1u
        && imported.rawDxfSections.front().m_name == "ACDSDATA"
        && acdsPayloadMatches;
    if (historylessCompanion) {
        const bool initialCompanion = verifyCompanion(imported);
        const auto replayPath = std::filesystem::path(output.string() + ".replay.dxf");
        // Actual imported raw history must retain the full reciprocal graph,
        // not merely admit its owner's numeric handle to pass an inventory.
        const std::string replaySentinel = "preserve unresolved raw ACSH graph";
        { std::ofstream out(replayPath, std::ios::binary | std::ios::trunc); out << replaySentinel; if (!out) return false; }
        dx_iface replay;
        const bool replayExported = result && initialCompanion
            && replay.fileExport(replayPath.string(), targetVersion, !binary, &imported, false);
        std::ifstream retainedInput(replayPath, std::ios::binary);
        const std::string retained(std::istreambuf_iterator<char>{retainedInput}, std::istreambuf_iterator<char>{});
        retainedInput.close();
        dx_data reparsed; RawCaptureIface replayReader;
        const bool replayRead = replayExported && replayReader.fileImport(replayPath.string(), &reparsed, false);
        if (!replayExported) {
            const auto& receipt = imported.acdsHistoryDxfImport;
            std::cerr << "Raw history captured=" << imported.rawAcdsHistoryObjects.size()
                << " callbacks=" << receipt.callbacks << " history=" << receipt.historyCallbacks
                << " successful=" << receipt.successful << " failed=" << receipt.failed << '\n';
            for (const auto& raw : imported.rawAcdsHistoryObjects) {
                std::cerr << raw.name << " handle=" << raw.handle << " owner=" << raw.parentHandle << " groups=" << raw.groups.size() << ':';
                for (const auto& field : raw.groups) std::cerr << ' ' << field.code();
                std::cerr << '\n';
            }
        }
        if (!result || !initialCompanion || !replayRead)
            std::cerr << "Mixed typed history proof: base=" << result << " companion=" << initialCompanion
                << " history-reexport=" << replayExported << " sentinel=" << (retained == replaySentinel) << '\n';
        result = result && initialCompanion && replayRead && verifyCompanion(reparsed)
            && replayReader.objects.size() >= 3u;
        if (!keepOutput) std::filesystem::remove(replayPath, ec);
    }
    if (!result) {
        std::cerr << "Typed ACDS " << (torus ? "TORUS" : "BOX")
                  << " round-trip ("
                  << (binary ? "binary" : "ASCII") << "): read=" << readOk
                  << " history=" << (historyRaw != nullptr)
                  << " box=" << (boxRaw != nullptr)
                  << " graph=" << (importedGraph != nullptr)
                  << " classes=" << classesMatch
                  << " materials=" << imported.materials.size()
                  << " sections=" << imported.rawDxfSections.size()
                  << " acdsPayload=" << acdsPayloadMatches
                  << " payloadOwner=" << acdsOwnerHandle
                  << " modeler=" << expectedModelerHandle
                  << " payloadBytes=" << acdsPayload.size() << '\n';
        if (!classesMatch) {
            for (const DRW_Class& value : imported.dxfClasses)
                std::cerr << "  CLASS " << value.recName << " count="
                          << value.instanceCount << " proxy="
                          << value.wasaProxyFlag << '\n';
        }
    }
    if (!keepOutput)
        std::filesystem::remove(output, ec);
    return result;
}

bool acdsRawScalarWireControls(bool material = false) {
    std::vector<DRW_Variant> source{{5, std::string("708")}, {330, std::string("700")},
        {100, std::string("AcDbShHistory")}, {90, 33}, {40, 1.5}, {347, std::string("96")}};
    std::vector<DRW_Variant> literal{{5, std::string("901")}, {330, std::string("902")},
        {100, std::string("AcDbShHistory")}, {90, 33}, {40, 1.5}, {347, std::string("903")}};
    if (material) {
        source = {{5, std::string("708")}, {330, std::string("700")}, {100, std::string("AcDbMaterial")},
            {90, std::int64_t(4294967295LL)}, {91, std::int64_t(2147483648LL)}, {92, std::int64_t(0xFEDCBA98LL)}};
        literal = source; literal[0] = DRW_Variant(5, "901"); literal[1] = DRW_Variant(330, "902");
    }
    unsigned rejected = 0u;
    for (auto version : {DRW::AC1027, DRW::AC1032}) for (bool binary : {false, true}) {
        const auto encode = [&](const std::vector<DRW_Variant>& fields) {
            // Author literal physical fields without any library serializer.
            std::string out;
            const auto number = [&](std::uint64_t value, unsigned bytes) {
                for (unsigned i = 0; i != bytes; ++i) out.push_back(static_cast<char>(value >> (8u * i)));
            };
            for (const auto& field : fields) {
                if (binary) number(static_cast<unsigned>(field.code()), 2u);
                else out += std::to_string(field.code()) + "\n";
                if (field.type() == DRW_Variant::STRING) {
                    out += *field.content.s; out.push_back(binary ? '\0' : '\n');
                } else if (field.type() == DRW_Variant::INTEGER) {
                    if (binary) number(static_cast<std::uint32_t>(field.i_val()), 4u);
                    else out += std::to_string(field.i_val()) + "\n";
                } else if (field.type() == DRW_Variant::INTEGER64) {
                    if (binary) number(static_cast<std::uint64_t>(field.i64_val()), 4u);
                    else if (field.code() == 90 && field.i64_val() == 4294967295LL) out += "-1\n";
                    else if (field.code() == 91 && field.i64_val() == 2147483648LL) out += "-2147483648\n";
                    else out += std::to_string(field.i64_val()) + "\n";
                } else if (field.type() == DRW_Variant::DOUBLE) {
                    if (binary) { const double value = field.d_val(); std::uint64_t bits = 0u;
                        std::memcpy(&bits, &value, sizeof(bits)); number(bits, 8u); }
                    else out += field.d_val() == 1.5 ? "1.5\n" : "2.5\n";
                }
            }
            return out;
        };
        const auto check = [&](const std::string& bytes) {
            const dxfRW::DxfObjectsWriteView view{bytes, version, binary, "UTF-8", dxfRW::DxfCompatibilityProfile::StandaloneSafe};
            return dx_standard_output::rawScalarTransportEqual(source, bytes, view,
                [](std::uint32_t key, std::uint32_t& actual) {
                    actual = key == 0x708u ? 0x901u : key == 0x700u ? 0x902u : key == 0x96u ? 0x903u : 0u;
                    return actual != 0u;
                }, material);
        };
        if (!check(encode(literal))) return false;
        for (unsigned fault = 1u; fault != 13u; ++fault) {
            auto changed = literal;
            if (fault == 1u) changed[0] = DRW_Variant(5, "999");
            if (fault == 2u) changed[1] = DRW_Variant(330, "999");
            if (fault == 3u) changed[5] = DRW_Variant(347, "999");
            if (fault == 4u) changed[5] = DRW_Variant(340, "903");
            if (fault == 5u) changed[2] = DRW_Variant(100, "WrongSubclass");
            if (fault == 6u) changed[3] = DRW_Variant(90, 34);
            if (fault == 7u) changed[4] = DRW_Variant(40, 2.5);
            if (fault == 8u) changed.pop_back();
            if (fault == 9u) changed.push_back(changed.back());
            if (fault == 10u) std::swap(changed[3], changed[4]);
            if (fault == 12u) changed[5] = DRW_Variant(347, "100000903");
            auto bytes = encode(changed);
            if (fault == 11u) bytes.resize(bytes.size() - (binary ? 1u : 2u));
            if (check(bytes) || !check(encode(literal))) return false;
            ++rejected;
        }
    }
    std::cout << "Raw scalar wire positives=4 corruption-restoration-pairs=" << rejected << '\n';
    return true;
}

bool acdsHistoryDxfReplayFaults(const std::filesystem::path& keepDirectory = {}, bool strict = false) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = keepDirectory.empty()
        ? std::filesystem::temp_directory_path() / ("libdxfrw-acsh-replay-" + std::to_string(nonce)) : keepDirectory;
    std::error_code ec;
    if (!std::filesystem::create_directory(directory, ec)
        && (ec || keepDirectory.empty() || !std::filesystem::is_directory(directory)
            || !std::filesystem::is_empty(directory))) return false;
    struct Cleanup { std::filesystem::path path; bool active; ~Cleanup() {
        if (active) { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
    } } cleanup{directory, keepDirectory.empty()};
    unsigned refusals = 0u, retries = 0u, late = 0u;
    for (const auto version : {DRW::AC1027, DRW::AC1032}) for (bool binary : {false, true}) {
        if (!runDxfTypedAcdsPrimitiveRoundTrip(binary, directory, true, 0, true,
                                               version, false, 0, strict)) return false;
        const auto input = directory / (std::string("libdxfrw-ac1027-typed-acds-box-")
            + (binary ? "binary" : "ascii") + (version == DRW::AC1032 ? "-AC1032" : "") + "-historyless-companion.dxf");
        dx_data source; dx_iface reader;
        if (!reader.fileImport(input.string(), &source, false) || source.rawAcdsHistoryObjects.size() != 3u) return false;
        if (strict) {
            std::uint32_t plotStyle = DRW::NoHandle;
            bool present = false;
            if (source.layers.size() != 1u || source.layers.front().name != "0"
                || !source.layers.front().getDxfPlotStyleHandle(plotStyle, present)
                || !present || plotStyle != 0u) return false;
        }
        const auto raw = source.rawAcdsHistoryObjects;
        const auto graphs = source.evaluationGraphs;
        const auto shells = source.acshHistoryObjects;
        const auto classes = source.dxfClasses;
        const auto materials = source.materials;
        const auto rawMaterials = source.rawMaterialObjects;
        const auto dictionaries = source.dictionaries;
        const auto nod = source.namedObjectDictionary;
        const auto materialReceipt = source.materialImport;
        const auto xrecords = source.xRecords;
        const auto receipt = source.acdsHistoryDxfImport;
        const auto generation = source.importGeneration;
        const auto rawIndex = [&](const char* name) {
            for (std::size_t i = 0u; i != raw.size(); ++i) if (raw[i].name == name) return i;
            return raw.size();
        };
        const auto h = rawIndex("ACSH_HISTORY_CLASS"), b = rawIndex("ACSH_BOX_CLASS"), g = rawIndex("ACAD_EVALUATION_GRAPH");
        if (h == raw.size() || b == raw.size() || g == raw.size()) return false;
        const auto restore = [&]() {
            source.rawAcdsHistoryObjects = raw; source.evaluationGraphs = graphs;
            source.acshHistoryObjects = shells; source.dxfClasses = classes; source.materials = materials;
            source.rawMaterialObjects = rawMaterials; source.dictionaries = dictionaries;
            source.namedObjectDictionary = nod; source.materialImport = materialReceipt;
            source.xRecords = xrecords;
            source.acdsHistoryDxfImport = receipt; source.importGeneration = generation;
            source.sourceVersion = version; source.sourceFormat = dx_source_format::DXF;
        };
        const auto verify = [&](const std::filesystem::path& output) {
            dx_data actual; dx_iface importer;
            if (!importer.fileImport(output.string(), &actual, false)
                || actual.rawAcdsHistoryObjects.size() != raw.size() || actual.evaluationGraphs.size() != 1u
                || actual.rawDxfSections.size() != 1u || actual.dxfClasses.size() != classes.size()) return false;
            if (strict) {
                if (!actual.hasNamedObjectDictionary || actual.materials.size() != materials.size()
                    || actual.rawMaterialObjects.size() != rawMaterials.size()) return false;
                std::uint32_t plotStyle = DRW::NoHandle;
                bool present = false;
                if (actual.layers.size() != 1u || actual.layers.front().name != "0"
                    || !actual.layers.front().getDxfPlotStyleHandle(plotStyle, present)
                    || !present || plotStyle != 0u) return false;
                const DRW_Dictionary* dictionary = nullptr;
                unsigned roots = 0u;
                for (const auto& entry : actual.namedObjectDictionary.m_entries)
                    if (entry.m_name == "ACAD_MATERIAL") {
                        ++roots;
                        for (const auto& candidate : actual.dictionaries) if (candidate.handle == entry.m_handle) {
                            if (dictionary) return false; dictionary = &candidate;
                        }
                    }
                if (roots != 1u || !dictionary || dictionary->parentHandle != actual.namedObjectDictionary.handle
                    || dictionary->m_entries.size() != materials.size()) return false;
                for (const auto& entry : dictionary->m_entries) {
                    const DRW_Material* typed = nullptr; const DRW_RawDxfObject* carrier = nullptr;
                    for (const auto& row : actual.materials) if (row.handle == entry.m_handle) { if (typed) return false; typed = &row; }
                    for (const auto& row : actual.rawMaterialObjects) if (row.handle == entry.m_handle) { if (carrier) return false; carrier = &row; }
                    if (!typed || !carrier || typed->m_name != entry.m_name
                        || typed->parentHandle != dictionary->handle || carrier->parentHandle != dictionary->handle) return false;
                    const auto original = std::find_if(rawMaterials.begin(), rawMaterials.end(),
                        [&](const auto& row) { return row.handle == entry.m_handle; });
                    if (original == rawMaterials.end() || carrier->groups.size() != original->groups.size()) return false;
                    for (std::size_t i = 0u; i != original->groups.size(); ++i) {
                        const auto& a = original->groups[i]; const auto& b = carrier->groups[i];
                        if (a.code() != b.code() || a.type() != b.type()) return false;
                        if (a.code() == 330) {
                            if (!b.c_str() || std::stoul(b.c_str(), nullptr, 16) != dictionary->handle) return false;
                        } else if (a.type() != DRW_Variant::STRING || !a.c_str() || !b.c_str()
                            || std::string(a.c_str()) != b.c_str()) return false;
                    }
                }
            }
            std::uint32_t actualModeler = 0u; unsigned solids = 0u, bare = 0u;
            for (const auto* entity : actual.mBlock->ent) if (entity && entity->eType == DRW::E3DSOLID) {
                ++solids; const auto* solid = static_cast<const DRW_ModelerGeometry*>(entity);
                if (solid->m_historyHandle == raw[h].handle) actualModeler = solid->handle;
                else if (solid->m_historyHandle == 0u) ++bare; else return false;
            }
            if (solids != 2u || bare != 1u || actualModeler == 0u) return false;
            for (const auto& expected : raw) {
                const DRW_RawDxfObject* found = nullptr;
                for (const auto& row : actual.rawAcdsHistoryObjects) if (row.handle == expected.handle) {
                    if (found) return false; found = &row;
                }
                if (!found || found->name != expected.name || found->groups.size() != expected.groups.size()) return false;
                for (std::size_t i = 0u; i != expected.groups.size(); ++i) {
                    const auto& a = expected.groups[i]; const auto& v = found->groups[i];
                    if (a.code() != v.code() || a.type() != v.type()) return false;
                    if (a.type() == DRW_Variant::STRING) {
                        if (!a.content.s || !v.content.s) return false;
                        if (isDxfHandleCode(a.code())) {
                            auto value = static_cast<std::uint32_t>(std::stoul(*a.content.s, nullptr, 16));
                            if (value == raw[h].parentHandle) value = actualModeler;
                            if (static_cast<std::uint32_t>(std::stoul(*v.content.s, nullptr, 16)) != value) return false;
                        } else if (*a.content.s != *v.content.s) return false;
                    } else if (a.type() == DRW_Variant::INTEGER) {
                        if (a.i_val() != v.i_val()) return false;
                    } else if (a.type() == DRW_Variant::DOUBLE) {
                        if (a.d_val() != v.d_val()) return false;
                    } else return false;
                }
            }
            std::vector<LocalAcdsRecordPayload> expectedPayloads, actualPayloads;
            if (!collectAcdsRecordPayloads(source.rawDxfSections.front(), "ASM_Data", expectedPayloads)
                || !collectAcdsRecordPayloads(actual.rawDxfSections.front(), "ASM_Data", actualPayloads)
                || expectedPayloads.size() != 2u || actualPayloads.size() != 2u) return false;
            // Match bytes to the solid's history role, not just a global count.
            for (const auto* entity : source.mBlock->ent) if (entity && entity->eType == DRW::E3DSOLID) {
                const auto* solid = static_cast<const DRW_ModelerGeometry*>(entity);
                char sourceKey[16]{}; std::snprintf(sourceKey, sizeof(sourceKey), "%X", solid->handle);
                const auto old = std::find_if(expectedPayloads.begin(), expectedPayloads.end(), [&](const auto& row) { return row.first == sourceKey; });
                if (old == expectedPayloads.end()) return false;
                bool match = false;
                for (const auto* emitted : actual.mBlock->ent) if (emitted && emitted->eType == DRW::E3DSOLID
                    && static_cast<const DRW_ModelerGeometry*>(emitted)->m_historyHandle == solid->m_historyHandle) {
                    char key[16]{}; std::snprintf(key, sizeof(key), "%X", emitted->handle);
                    match = std::any_of(actualPayloads.begin(), actualPayloads.end(), [&](const auto& row) {
                        return row.first == key && row.second == old->second;
                    });
                }
                if (!match) return false;
            }
            return true;
        };
        const auto output = directory / (std::string(version == DRW::AC1027 ? "AC1027-" : "AC1032-")
            + (binary ? "retry-ascii.dxf" : "retry-binary.dxf"));
        const std::string sentinel = "preserve raw history destination";
        const auto save = [&]() { std::ofstream out(output, std::ios::binary | std::ios::trunc); out << sentinel; return bool(out); };
        const auto preserved = [&]() { std::ifstream in(output, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}) == sentinel; };
        const auto mutate = [&](unsigned fault) {
            auto& rows = source.rawAcdsHistoryObjects;
            switch (fault) {
            case 0: source.acdsHistoryDxfImport.successful = false; break;
            case 1: ++source.importGeneration; break;
            case 2: ++source.acdsHistoryDxfImport.generation; break;
            case 3: rows[h].parentHandle = 0xDEADu; break;
            case 4: rows[h].groups[1] = DRW_Variant(330, "DEAD"); break;
            case 5: rows[b].groups[27] = DRW_Variant(340, "96"); break;
            case 6: rows[g].groups[8] = DRW_Variant(360, "DEAD"); break;
            case 7: source.evaluationGraphs.front().parentHandle = 0xDEADu; break;
            case 8: source.evaluationGraphs.front().m_nodes.front().m_expressionHandle = 0xDEADu; break;
            case 9: rows.push_back(rows.front()); ++source.acdsHistoryDxfImport.callbacks; break;
            case 10: source.acshHistoryObjects.front().parentHandle = 0xDEADu; break;
            case 11: rows[h].groups[0] = DRW_Variant(5, "DEAD"); break;
            case 12: rows[b].groups.emplace_back(102, "{ACAD_REACTORS"); break;
            case 13: for (auto& cls : source.dxfClasses) if (cls.recName == "ACSH_HISTORY_CLASS") --cls.instanceCount; break;
            case 14: for (auto& material : source.materials) if (material.handle == 0x96u) material.handle = 0xDEADu; break;
            case 15: source.acshHistoryObjects.front().m_major = 1u; break;
            case 16: source.acdsHistoryDxfImport.failed = true; break;
            case 17: source.acdsHistoryDxfImport.historyCallbacks = 0u; break;
            case 18: source.sourceVersion = DRW::AC1024; break;
            case 19: source.sourceFormat = dx_source_format::DWG; break;
            case 20: source.evaluationGraphs.front().m_nodes.push_back(source.evaluationGraphs.front().m_nodes.front()); break;
            case 21: rows[b].name = "ACSH_BREP_CLASS"; break;
            case 22: rows[b].groups[32] = DRW_Variant(40, 9.0); break;
            case 23: source.dxfClasses.front().appName = "changed after admission"; break;
            case 24: ++source.acdsHistoryDxfImport.bytes; break;
            case 25: for (auto& dictionary : source.dictionaries) if (dictionary.handle == 0x72u) dictionary.m_entries.front().m_handle = 0xDEADu; break;
            case 26: source.materials.front().parentHandle = 0xDEADu; break;
            case 27: source.rawMaterialObjects.front().groups[1] = DRW_Variant(330, "DEAD"); break;
            case 28: source.materials.push_back(source.materials.front()); break;
            case 29: { DRW_XRecord collision; collision.handle = source.materials.front().handle; source.xRecords.push_back(collision); break; }
            case 30: source.namedObjectDictionary.m_entries.push_back(source.namedObjectDictionary.m_entries.back()); break;
            case 31: for (auto& dictionary : source.dictionaries) if (dictionary.handle == 0x72u) dictionary.m_entries.front().m_name = "changed"; break;
            case 32: ++source.materialImport.rawGroupCount; break;
            case 33: source.rawMaterialObjects.front().groups[3] = DRW_Variant(1, "late material name"); break;
            case 34: source.rawMaterialObjects.pop_back(); break;
            case 35: for (auto& dictionary : source.dictionaries) if (dictionary.handle == 0x72u) dictionary.parentHandle = 0xDEADu; break;
            case 36: source.materials.front().xDictHandle = 0xDEADu; break;
            case 37: source.materials.front().reactorHandles.push_back(0x72u); break;
            }
        };
        dx_iface exporter;
        for (unsigned fault = 0u; fault != 22u; ++fault) {
            mutate(fault);
            if (!save()) return false;
            const bool refused = !exporter.fileExport(output.string(), version, !binary, &source, false, strict) && preserved();
            restore();
            if (!refused || !exporter.fileExport(output.string(), version, !binary, &source, false, strict) || !verify(output)) {
                std::cerr << "Raw ACSH preflight retry failed fault=" << fault << " binary=" << binary << '\n'; return false;
            }
            ++refusals; ++retries;
        }
        if (strict) for (unsigned fault : {25u,26u,27u,28u,29u,30u,31u,34u,35u,36u,37u}) {
            mutate(fault);
            if (!save()) return false;
            const bool refused = !exporter.fileExport(output.string(), version, !binary, &source, false, true) && preserved();
            restore();
            if (!refused || !exporter.fileExport(output.string(), version, !binary, &source, false, true) || !verify(output)) {
                std::cerr << "Strict MATERIAL preflight retry failed fault=" << fault << '\n'; return false;
            }
            ++refusals; ++retries;
        }
        class Late final : public dx_iface {
        public:
            std::function<void()> edit; bool afterObjects = false, fired = false;
            void writeEntities() override { dx_iface::writeEntities(); if (!afterObjects && edit) { fired = true; edit(); } }
            void writeObjects() override { dx_iface::writeObjects(); if (afterObjects && edit) { fired = true; edit(); } }
        } callback;
        if (strict && version == DRW::AC1027 && !binary) {
            // A rejected NUL lexeme can still own a large string allocation.
            // Its full size must be charged before snapshotting or callbacks.
            std::string hidden(64u * 1024u * 1024u, 'x'); hidden.front() = '\0';
            source.rawMaterialObjects.front().groups[3] = DRW_Variant(1, hidden);
            callback.edit = []() {}; callback.fired = false;
            if (!save()) return false;
            const bool refused = !callback.fileExport(output.string(), version, !binary, &source, false, true)
                && !callback.fired && preserved();
            restore();
            if (!refused || !callback.fileExport(output.string(), version, !binary, &source, false, true)
                || !callback.fired || !verify(output)) return false;
            callback.edit = {}; ++refusals; ++retries;
        }
        for (bool after : {false, true}) for (unsigned fault : {1u, 3u, 5u, 7u, 8u, 10u, 13u, 15u, 17u, 19u, 22u, 23u, 24u}) {
            callback.afterObjects = after; callback.fired = false; callback.edit = [&]() { mutate(fault); };
            if (!save()) return false;
            const bool refused = !callback.fileExport(output.string(), version, !binary, &source, false, strict)
                && callback.fired && preserved();
            restore(); callback.edit = {};
            if (!refused || !callback.fileExport(output.string(), version, !binary, &source, false, strict) || !verify(output)) {
                std::cerr << "Raw ACSH late retry failed fault=" << fault << " afterObjects=" << after << '\n'; return false;
            }
            ++late; ++retries;
        }
        if (strict) for (bool after : {false, true}) for (unsigned fault : {25u,26u,27u,28u,30u,31u,32u,33u,34u,35u,36u,37u}) {
            callback.afterObjects = after; callback.fired = false; callback.edit = [&]() { mutate(fault); };
            if (!save()) return false;
            const bool refused = !callback.fileExport(output.string(), version, !binary, &source, false, true)
                && callback.fired && preserved();
            restore(); callback.edit = {};
            if (!refused || !callback.fileExport(output.string(), version, !binary, &source, false, true) || !verify(output)) {
                std::cerr << "Strict MATERIAL late retry failed fault=" << fault << " afterObjects=" << after << '\n'; return false;
            }
            ++late; ++retries;
        }
    }
    std::cout << "Raw ACSH reexport preflight-refusals=" << refusals << " late-refusals=" << late
        << " restored-readbacks=" << retries << '\n';
    return true;
}

const DRW_Variant* findDynamicDxfGroup(
        const DRW_RawDxfObject& raw, const std::string& subclass, int code,
        std::size_t occurrence = 0) {
    std::string currentSubclass;
    for (const DRW_Variant& group : raw.groups) {
        if (group.code() == 100 && group.type() == DRW_Variant::STRING) {
            currentSubclass = group.c_str();
            continue;
        }
        if (currentSubclass == subclass && group.code() == code) {
            if (occurrence == 0)
                return &group;
            --occurrence;
        }
    }
    return nullptr;
}

bool dynamicDxfIntegerEquals(const DRW_RawDxfObject& raw,
                             const std::string& subclass, int code,
                             std::int64_t expected) {
    const DRW_Variant* group = findDynamicDxfGroup(raw, subclass, code);
    if (group == nullptr)
        return false;
    if (group->type() == DRW_Variant::INTEGER)
        return group->i_val() == expected;
    return group->type() == DRW_Variant::INTEGER64
        && group->i64_val() == expected;
}

bool dynamicDxfDoubleEquals(const DRW_RawDxfObject& raw,
                            const std::string& subclass, int code,
                            double expected) {
    const DRW_Variant* group = findDynamicDxfGroup(raw, subclass, code);
    if (group == nullptr || group->type() != DRW_Variant::DOUBLE)
        return false;
    const double actual = group->d_val();
    const double tolerance = std::max(1.0, std::abs(expected)) * 1e-12;
    return std::abs(actual - expected) <= tolerance;
}

bool sameEvaluationGraph(const DRW_EvaluationGraph& left,
                         const DRW_EvaluationGraph& right) {
    if (left.handle != right.handle
        || left.parentHandle != right.parentHandle
        || left.m_value96 != right.m_value96
        || left.m_value97 != right.m_value97
        || left.m_nodes.size() != right.m_nodes.size()
        || left.m_edges.size() != right.m_edges.size())
        return false;
    for (std::size_t i = 0; i < left.m_nodes.size(); ++i) {
        const DRW_EvaluationGraphNode& a = left.m_nodes[i];
        const DRW_EvaluationGraphNode& b = right.m_nodes[i];
        if (a.m_index != b.m_index || a.m_flags != b.m_flags
            || a.m_nextNodeIndex != b.m_nextNodeIndex
            || a.m_expressionHandle != b.m_expressionHandle
            || a.m_data1 != b.m_data1 || a.m_data2 != b.m_data2
            || a.m_data3 != b.m_data3 || a.m_data4 != b.m_data4)
            return false;
    }
    for (std::size_t i = 0; i < left.m_edges.size(); ++i) {
        const DRW_EvaluationGraphEdge& a = left.m_edges[i];
        const DRW_EvaluationGraphEdge& b = right.m_edges[i];
        if (a.m_value92 != b.m_value92 || a.m_value93 != b.m_value93
            || a.m_value94 != b.m_value94
            || a.m_value91a != b.m_value91a
            || a.m_value91b != b.m_value91b
            || a.m_value92a != b.m_value92a
            || a.m_value92b != b.m_value92b
            || a.m_value92c != b.m_value92c
            || a.m_value92d != b.m_value92d
            || a.m_value92e != b.m_value92e)
            return false;
    }
    return true;
}

struct DxfAsciiPair {
    std::string codeText;
    std::string valueText;
    int code = -1;
};

std::string trimAsciiWhitespace(std::string value) {
    const std::size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    const std::size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1u);
}

bool readDxfAsciiPairs(const std::filesystem::path& path,
                       std::vector<DxfAsciiPair>& pairs) {
    std::ifstream input(path);
    if (!input)
        return false;
    std::string codeText;
    std::string valueText;
    while (std::getline(input, codeText)) {
        if (!std::getline(input, valueText))
            return false;
        const std::string trimmedCode = trimAsciiWhitespace(codeText);
        std::size_t parsed = 0;
        int code = -1;
        try {
            code = std::stoi(trimmedCode, &parsed);
        } catch (...) {
            return false;
        }
        if (parsed != trimmedCode.size())
            return false;
        pairs.push_back({codeText, valueText, code});
    }
    return input.eof();
}

bool appendDxfSection(const std::vector<DxfAsciiPair>& pairs,
                      const std::string& sectionName,
                      std::ostringstream& output) {
    for (std::size_t start = 0; start + 1u < pairs.size(); ++start) {
        if (pairs[start].code != 0
            || trimAsciiWhitespace(pairs[start].valueText) != "SECTION"
            || pairs[start + 1u].code != 2
            || trimAsciiWhitespace(pairs[start + 1u].valueText)
                != sectionName)
            continue;
        for (std::size_t index = start; index < pairs.size(); ++index) {
            output << pairs[index].codeText << '\n'
                   << pairs[index].valueText << '\n';
            if (pairs[index].code == 0
                && trimAsciiWhitespace(pairs[index].valueText) == "ENDSEC")
                return true;
        }
        return false;
    }
    return false;
}

bool appendSelectedDxfObjects(
        const std::vector<DxfAsciiPair>& pairs,
        const std::unordered_set<std::uint32_t>& selectedHandles,
        std::ostringstream& output) {
    for (std::size_t start = 0; start + 1u < pairs.size(); ++start) {
        if (pairs[start].code != 0
            || trimAsciiWhitespace(pairs[start].valueText) != "SECTION"
            || pairs[start + 1u].code != 2
            || trimAsciiWhitespace(pairs[start + 1u].valueText) != "OBJECTS")
            continue;
        output << pairs[start].codeText << '\n' << pairs[start].valueText
               << '\n' << pairs[start + 1u].codeText << '\n'
               << pairs[start + 1u].valueText << '\n';
        std::vector<DxfAsciiPair> record;
        const auto emitSelectedRecord = [&]() {
            std::uint32_t handle = 0;
            bool hasHandle = false;
            for (const DxfAsciiPair& pair : record) {
                if (pair.code != 5)
                    continue;
                const std::string text = trimAsciiWhitespace(pair.valueText);
                try {
                    std::size_t parsed = 0;
                    const unsigned long value = std::stoul(text, &parsed, 16);
                    if (parsed == text.size()
                        && value <= std::numeric_limits<std::uint32_t>::max()) {
                        handle = static_cast<std::uint32_t>(value);
                        hasHandle = true;
                    }
                } catch (...) {
                    return false;
                }
                break;
            }
            if (hasHandle && selectedHandles.count(handle) != 0) {
                for (const DxfAsciiPair& pair : record)
                    output << pair.codeText << '\n' << pair.valueText << '\n';
            }
            record.clear();
            return true;
        };
        for (std::size_t index = start + 2u; index < pairs.size(); ++index) {
            if (pairs[index].code == 0
                && trimAsciiWhitespace(pairs[index].valueText) == "ENDSEC") {
                if (!emitSelectedRecord())
                    return false;
                output << pairs[index].codeText << '\n'
                       << pairs[index].valueText << '\n';
                return true;
            }
            if (pairs[index].code == 0 && !record.empty()
                && !emitSelectedRecord())
                return false;
            record.push_back(pairs[index]);
        }
        return false;
    }
    return false;
}

bool buildDynamicBlockOracleDxf(
        const std::filesystem::path& path,
        const std::unordered_set<std::uint32_t>& selectedHandles,
        std::string& output) {
    std::vector<DxfAsciiPair> pairs;
    if (!readDxfAsciiPairs(path, pairs))
        return false;
    std::ostringstream projected;
    if (!appendDxfSection(pairs, "HEADER", projected)
        || !appendDxfSection(pairs, "CLASSES", projected)
        || !appendSelectedDxfObjects(pairs, selectedHandles, projected))
        return false;
    projected << "  0\nEOF\n";
    output = projected.str();
    return true;
}

bool runDynamicBlockTypedDxfPairQualification(
        const std::filesystem::path& dwgPath,
        const std::filesystem::path& dxfPath) {
    if (!std::filesystem::is_regular_file(dwgPath)
        || !std::filesystem::is_regular_file(dxfPath))
        return false;

    class DwgCaptureIface final : public dx_iface {
    public:
        std::vector<DRW_DynamicBlockObject> dynamicObjects;
        std::vector<DRW_DwgFramePublication> frames;
        void addDynamicBlockObject(
                const DRW_DynamicBlockObject& data) override {
            dynamicObjects.push_back(data);
        }
        void addDwgFramePublication(
                const DRW_DwgFramePublication& frame) override {
            frames.push_back(frame);
        }
    } dwgIface;
    dx_data dwgData;
    dwgIface.cData = &dwgData;
    dwgRW dwgReader(dwgPath.string().c_str());
    if (!dwgReader.read(&dwgIface, false)
        || dwgReader.getVersion() != DRW::AC1027) {
        std::cerr << "dynamic-block DWG read/version failed\n";
        return false;
    }

    class DxfCaptureIface final : public dx_iface {
    public:
        std::vector<DRW_RawDxfObject> dynamicRecords;
        void addRawDxfObject(const DRW_RawDxfObject& data) override {
            if (DRW_DynamicBlockObject::isDynamicBlockRecName(data.name))
                dynamicRecords.push_back(data);
            dx_iface::addRawDxfObject(data);
        }
    } dxfIface;
    dx_data dxfData;
    dxfIface.cData = &dxfData;
    dxfRW dxfReader(dxfPath.string().c_str());

    std::unordered_map<std::uint32_t, const DRW_DynamicBlockObject*> dwgByHandle;
    for (const DRW_DynamicBlockObject& object : dwgIface.dynamicObjects) {
        if (object.handle == 0
            || !dwgByHandle.emplace(object.handle, &object).second) {
            std::cerr << "duplicate/null DWG dynamic-block handle\n";
            return false;
        }
    }
    const DRW_EvaluationGraph* sourceDynamicGraph = nullptr;
    std::size_t graphCandidates = 0;
    for (const DRW_EvaluationGraph& graph : dwgData.evaluationGraphs) {
        if (graph.m_nodes.size() != 12u || graph.m_edges.size() != 10u)
            continue;
        const bool allTargetsDynamic = std::all_of(
            graph.m_nodes.begin(), graph.m_nodes.end(),
            [&dwgByHandle](const DRW_EvaluationGraphNode& node) {
                return dwgByHandle.count(node.m_expressionHandle) == 1u;
            });
        if (allTargetsDynamic) {
            sourceDynamicGraph = &graph;
            ++graphCandidates;
        }
    }
    if (graphCandidates != 1u || sourceDynamicGraph == nullptr) {
        std::cerr << "expected one 12-node/10-edge dynamic-block graph; found "
                  << graphCandidates << '\n';
        return false;
    }

    std::unordered_set<std::uint32_t> selectedHandles{
        sourceDynamicGraph->handle};
    for (const DRW_EvaluationGraphNode& node : sourceDynamicGraph->m_nodes)
        selectedHandles.insert(node.m_expressionHandle);
    std::string dxfProjection;
    if (!buildDynamicBlockOracleDxf(dxfPath, selectedHandles,
                                    dxfProjection)) {
        std::cerr << "failed to isolate ODA HEADER/CLASSES and witnessed "
                     "OBJECTS records\n";
        return false;
    }
    const bool dxfReadOk = dxfReader.readAscii(
        &dxfIface, false, dxfProjection);
    if (!dxfReadOk) {
        const DRW_OperationDiagnostic diagnostic =
            dxfReader.getLastDiagnostic();
        std::cerr << "dynamic-block ODA projection read/version failed: read="
                  << dxfReadOk << " version="
                  << static_cast<int>(dxfReader.getVersion()) << " error="
                  << static_cast<int>(dxfReader.getError()) << " phase="
                  << static_cast<int>(diagnostic.phase) << " code="
                  << diagnostic.code << " message=" << diagnostic.message
                  << '\n';
        return false;
    }
    std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> dxfByHandle;
    for (const DRW_RawDxfObject& object : dxfIface.dynamicRecords) {
        if (object.handle == 0
            || !dxfByHandle.emplace(object.handle, &object).second) {
            std::cerr << "duplicate/null ODA DXF dynamic-block handle\n";
            return false;
        }
    }

    const DRW_EvaluationGraph* odaDynamicGraph = nullptr;
    for (const DRW_EvaluationGraph& graph : dxfData.evaluationGraphs) {
        if (graph.handle == sourceDynamicGraph->handle) {
            if (odaDynamicGraph != nullptr)
                return false;
            odaDynamicGraph = &graph;
        }
    }
    const bool graphMatches = odaDynamicGraph != nullptr
        && sameEvaluationGraph(*sourceDynamicGraph, *odaDynamicGraph);
    if (!graphMatches) {
        std::cerr << "dynamic-block EvaluationGraph differs at handle "
                  << std::hex << sourceDynamicGraph->handle << std::dec << '\n';
        return false;
    }

    std::size_t commonFieldsCompared = 0;
    std::size_t selector40ValueMismatches = 0;
    std::unordered_map<std::string, std::size_t> targetClassCounts;
    bool targetStructureMatches = true;
    for (const DRW_EvaluationGraphNode &node : sourceDynamicGraph->m_nodes) {
      const DRW_DynamicBlockObject &source =
          *dwgByHandle.at(node.m_expressionHandle);
      const auto dxfIt = dxfByHandle.find(source.handle);
      if (dxfIt == dxfByHandle.end()) {
        targetStructureMatches = false;
        std::cerr << "missing ODA DXF target " << std::hex << source.handle
                  << std::dec << " (" << source.m_recordName << ")\n";
        continue;
      }
      const DRW_RawDxfObject &raw = *dxfIt->second;
      ++targetClassCounts[source.m_recordName];
      const bool identityMatches = raw.name == source.m_recordName &&
                                   raw.parentHandle == source.parentHandle;
      const bool evalFieldsMatch =
          source.m_evalExprParsed &&
          dynamicDxfIntegerEquals(raw, "AcDbEvalExpr", 90, source.m_nodeId) &&
          dynamicDxfIntegerEquals(raw, "AcDbEvalExpr", 98, source.m_major) &&
          dynamicDxfIntegerEquals(raw, "AcDbEvalExpr", 99, source.m_minor) &&
          (source.m_valueCode == -9999
               ? findDynamicDxfGroup(raw, "AcDbEvalExpr", 70) == nullptr
               : dynamicDxfIntegerEquals(raw, "AcDbEvalExpr", 70,
                                         source.m_valueCode));
      const bool evalValueMatches =
          source.m_valueCode != 40 ||
          (source.m_hasValueDouble &&
           dynamicDxfDoubleEquals(raw, "AcDbEvalExpr", 140,
                                  source.m_valueDouble));
      bool typedFieldsMatch = identityMatches && evalFieldsMatch;
      commonFieldsCompared +=
          evalFieldsMatch ? 3u + (source.m_valueCode == -9999 ? 0u : 1u) : 0u;
      commonFieldsCompared +=
          evalValueMatches && source.m_valueCode == 40 ? 1u : 0u;
      if (source.m_valueCode == 40 && !evalValueMatches) {
        ++selector40ValueMismatches;
        const DRW_Variant *dxfValue =
            findDynamicDxfGroup(raw, "AcDbEvalExpr", 140);
        std::cout.flush();
        std::cerr << "dynamic EvalExpr selector-40 value differs @" << std::hex
                  << source.handle << std::dec
                  << " DWG=" << source.m_valueDouble << " DXF140=";
        if (dxfValue != nullptr && dxfValue->type() == DRW_Variant::DOUBLE)
          std::cerr << dxfValue->d_val();
        else
          std::cerr << "<absent-or-nondouble>";
        std::cerr << '\n';
      }
      if (source.m_elementParsed) {
        typedFieldsMatch =
            typedFieldsMatch &&
            findDynamicDxfGroup(raw, "AcDbBlockElement", 300) != nullptr &&
            findDynamicDxfGroup(raw, "AcDbBlockElement", 300)->type() ==
                DRW_Variant::STRING &&
            findDynamicDxfGroup(raw, "AcDbBlockElement", 300)->c_str() ==
                source.m_elementName &&
            dynamicDxfIntegerEquals(raw, "AcDbBlockElement", 98,
                                    source.m_elementMajor) &&
            dynamicDxfIntegerEquals(raw, "AcDbBlockElement", 99,
                                    source.m_elementMinor) &&
            dynamicDxfIntegerEquals(raw, "AcDbBlockElement", 1071,
                                    source.m_eed1071);
        commonFieldsCompared += typedFieldsMatch ? 4u : 0u;
      }
      if (source.m_kind ==
          DRW_DynamicBlockObject::Kind::GripLocationComponent) {
        const DRW_Variant *gripExpr =
            findDynamicDxfGroup(raw, "AcDbBlockGripExpr", 300);
        const bool gripFieldsMatch =
            source.m_bodyFullyDecoded &&
            dynamicDxfIntegerEquals(raw, "AcDbBlockGripExpr", 91,
                                    source.m_gripType) &&
            gripExpr != nullptr && gripExpr->type() == DRW_Variant::STRING &&
            gripExpr->c_str() == source.m_gripExpr;
        typedFieldsMatch = typedFieldsMatch && gripFieldsMatch;
        commonFieldsCompared += gripFieldsMatch ? 2u : 0u;
      }
      if (!typedFieldsMatch) {
        targetStructureMatches = false;
        std::cout.flush();
        std::cerr << "typed common-field mismatch " << source.m_recordName
                  << '@' << std::hex << source.handle << std::dec
                  << " owner=" << std::hex << source.parentHandle << std::dec
                  << " eval=" << source.m_evalExprParsed
                  << " node/major/minor=" << source.m_nodeId << '/'
                  << source.m_major << '/' << source.m_minor
                  << " valueCode=" << source.m_valueCode
                  << " hasValueDouble=" << source.m_hasValueDouble
                  << " valueDouble=" << source.m_valueDouble
                  << " bodyFullyDecoded=" << source.m_bodyFullyDecoded << '\n';
      }
      const DRW_Variant *valueSelector =
          findDynamicDxfGroup(raw, "AcDbEvalExpr", 70);
      std::cout << "  " << source.m_recordName << '@' << std::hex
                << source.handle << std::dec
                << " valueCode=" << source.m_valueCode << " dxf70=";
      if (valueSelector != nullptr &&
          valueSelector->type() == DRW_Variant::INTEGER)
        std::cout << valueSelector->i_val();
      else
        std::cout << "<absent>";
      std::cout << " bodyFullyDecoded=" << source.m_bodyFullyDecoded << '\n';
    }
    bool classesMatch = true;
    for (const auto &expected : targetClassCounts) {
      std::size_t matches = 0;
      int declaredInstances = 0;
      for (const DRW_Class &cls : dxfData.dxfClasses) {
        if (cls.recName != expected.first)
          continue;
        ++matches;
        declaredInstances = cls.instanceCount;
      }
      classesMatch = classesMatch && matches == 1u &&
                     declaredInstances >= static_cast<int>(expected.second);
    }
    if (!classesMatch) {
      std::cerr << "DXF CLASSES rows do not cover the dynamic-block closure\n";
      return false;
    }

    std::cout << "dynamic-block typed-DXF correlation: graph=" << std::hex
              << sourceDynamicGraph->handle << std::dec
              << " nodes=" << sourceDynamicGraph->m_nodes.size()
              << " edges=" << sourceDynamicGraph->m_edges.size()
              << " targets=" << targetClassCounts.size()
              << " classes=" << targetClassCounts.size()
              << " common-fields=" << commonFieldsCompared
              << " graph/owner/structure-match="
              << (graphMatches && targetStructureMatches ? "yes" : "no")
              << " classes-match=" << (classesMatch ? "yes" : "no")
              << " selector40-value-mismatches=" << selector40ValueMismatches
              << " DWG-records=" << dwgIface.dynamicObjects.size()
              << " DXF-records=" << dxfIface.dynamicRecords.size()
              << " (non-matching fields remain unqualified)\n";
    for (const auto &entry : targetClassCounts)
      std::cout << "  " << entry.first << ": " << entry.second << '\n';
    return graphMatches && targetStructureMatches && classesMatch &&
           selector40ValueMismatches == 0u;
}

bool runAcshPrefixSampleQualification(const std::filesystem::path& path) {
    if (!std::filesystem::is_regular_file(path))
        return false;

    class FrameCaptureIface final : public dx_iface {
    public:
        std::vector<DRW_DwgFramePublication> frames;
        void addDwgFramePublication(
            const DRW_DwgFramePublication& frame) override {
            frames.push_back(frame);
        }
    };
    dx_data captured;
    FrameCaptureIface iface;
    iface.cData = &captured;
    dwgRW reader(path.string().c_str());
    const bool readOk = reader.read(&iface, false);
    if (!readOk || reader.getVersion() != DRW::AC1027) {
        std::cerr << "ACSH sample read/version: read=" << readOk
                  << " version=" << static_cast<int>(reader.getVersion())
                  << '\n';
        return false;
    }

    const auto schemaByIndex = [&captured](std::uint32_t schemaIndex)
        -> const DRW_DataStorageSchema* {
        if (captured.dataStorageSections.size() != 1u)
            return nullptr;
        for (const DRW_DataStorageSchema& schema :
             captured.dataStorageSections.front().schemas) {
            if (schema.index == schemaIndex)
                return &schema;
        }
        return nullptr;
    };
    const auto propertyMatches = [](const DRW_DataStorageSchema* schema,
                                    std::size_t propertyIndex,
                                    std::uint32_t nameIndex,
                                    const char* name) {
        return schema != nullptr && propertyIndex < schema->properties.size()
            && schema->properties[propertyIndex].nameIndex == nameIndex
            && schema->properties[propertyIndex].name == name;
    };
    bool acdsSchemasMatch = false;
    if (captured.dataStorageSections.size() == 1u) {
        const DRW_DataStorageSection& storage =
            captured.dataStorageSections.front();
        const DRW_DataStorageSchema* thumbnail = schemaByIndex(0u);
        const DRW_DataStorageSchema* treated = schemaByIndex(1u);
        const DRW_DataStorageSchema* legacy = schemaByIndex(2u);
        const DRW_DataStorageSchema* indexable = schemaByIndex(3u);
        const DRW_DataStorageSchema* handleAttribute = schemaByIndex(4u);
        const DRW_DataStorageSchema* modeler = schemaByIndex(5u);
        const std::array<UTF8STRING, 8> propertyNames{{
            "AcDbDs::ID", "Thumbnail_Data", "AcDbDs::TreatedAsObjectData",
            "AcDbDs::Legacy", "AcDs:Indexable", "AcDbDs::HandleAttribute",
            "AcDbDs::ID", "ASM_Data"}};
        bool namesMatch = storage.schemaPropertyNameCount == 2u
            && storage.schemaPropertyNames.size() == 8u;
        if (namesMatch) {
            for (std::size_t index = 0; index < propertyNames.size(); ++index) {
                namesMatch = namesMatch
                    && storage.schemaPropertyNames[index]
                        == propertyNames[index];
            }
        }
        const bool propertiesMatch = namesMatch
            && thumbnail != nullptr && treated != nullptr && legacy != nullptr
            && indexable != nullptr && handleAttribute != nullptr
            && modeler != nullptr
            && thumbnail->segmentIndex == treated->segmentIndex
            && thumbnail->segmentIndex == legacy->segmentIndex
            && thumbnail->segmentIndex == indexable->segmentIndex
            && thumbnail->segmentIndex == handleAttribute->segmentIndex
            && thumbnail->segmentIndex != modeler->segmentIndex
            && thumbnail->properties.size() == 2u
            && propertyMatches(thumbnail, 0u, 0u, "AcDbDs::ID")
            && propertyMatches(thumbnail, 1u, 1u, "Thumbnail_Data")
            && treated != nullptr && treated->properties.size() == 1u
            && propertyMatches(treated, 0u, 2u,
                               "AcDbDs::TreatedAsObjectData")
            && legacy != nullptr && legacy->properties.size() == 1u
            && propertyMatches(legacy, 0u, 3u, "AcDbDs::Legacy")
            && indexable != nullptr && indexable->properties.size() == 1u
            && propertyMatches(indexable, 0u, 4u, "AcDs:Indexable")
            && handleAttribute != nullptr
            && handleAttribute->properties.size() == 1u
            && propertyMatches(handleAttribute, 0u, 5u,
                               "AcDbDs::HandleAttribute")
            && modeler->properties.size() == 2u
            && propertyMatches(modeler, 0u, 0u, "AcDbDs::ID")
            && propertyMatches(modeler, 1u, 1u, "ASM_Data");
        std::size_t thumbnailRecords = 0;
        std::size_t modelerRecords = 0;
        for (const DRW_DataStorageRecord& record : storage.records) {
            const bool isThumbnail = record.schemaIndex == 0u
                && !record.hasPayloadMarker && record.payload.size() >= 8u
                && record.payload[0] == 0x89u && record.payload[1] == 'P'
                && record.payload[2] == 'N' && record.payload[3] == 'G';
            const bool isModeler = record.schemaIndex == 5u
                && record.hasPayloadMarker
                && record.payload.size() >= 15u
                && std::equal(record.payload.begin(),
                              record.payload.begin() + 15,
                              "ACIS BinaryFile");
            thumbnailRecords += isThumbnail ? 1u : 0u;
            modelerRecords += isModeler ? 1u : 0u;
        }
        acdsSchemasMatch = storage.schemaCount == 6u && namesMatch
            && propertiesMatch && thumbnailRecords == 5u
            && modelerRecords == 3u;
        if (!acdsSchemasMatch) {
            std::cerr << "ACDS segment-local schema qualification failed: "
                      << "sections=" << captured.dataStorageSections.size()
                      << " schemas=" << storage.schemaCount
                      << " names=" << storage.schemaPropertyNames.size()
                      << " records=" << storage.records.size()
                      << " thumbnails=" << thumbnailRecords
                      << " modelers=" << modelerRecords
                      << " properties=" << propertiesMatch << '\n';
        }
    }

    const auto findObject = [&captured](const UTF8STRING& name,
                                        std::uint32_t handle)
        -> const DRW_AcShHistoryObject* {
        const DRW_AcShHistoryObject* found = nullptr;
        for (const DRW_AcShHistoryObject& object :
             captured.acshHistoryObjects) {
            if (object.m_recordName != name || object.handle != handle)
                continue;
            if (found != nullptr)
                return nullptr;
            found = &object;
        }
        return found;
    };
    const DRW_AcShHistoryObject* box =
        findObject("ACSH_BOX_CLASS", 0xD68u);
    const DRW_AcShHistoryObject* extrusion =
        findObject("ACSH_EXTRUSION_CLASS", 0xD6Du);
    const DRW_AcShHistoryObject* boxHistory =
        findObject("ACSH_HISTORY_CLASS", 0xD66u);
    const DRW_AcShHistoryObject* extrusionHistory =
        findObject("ACSH_HISTORY_CLASS", 0xD6Bu);
    const auto findGraph = [&captured](std::uint32_t handle)
        -> const DRW_EvaluationGraph* {
        const DRW_EvaluationGraph* found = nullptr;
        for (const DRW_EvaluationGraph& graph : captured.evaluationGraphs) {
            if (graph.handle != handle)
                continue;
            if (found != nullptr)
                return nullptr;
            found = &graph;
        }
        return found;
    };
    const DRW_EvaluationGraph* boxGraph = findGraph(0xD67u);
    const DRW_EvaluationGraph* extrusionGraph = findGraph(0xD6Cu);
    if (box == nullptr || extrusion == nullptr || boxHistory == nullptr
        || extrusionHistory == nullptr || boxGraph == nullptr
        || extrusionGraph == nullptr) {
        std::cerr << "ACSH sample object lookup failed; retained"
                  << captured.acshHistoryObjects.size() << " objects:";
        for (const DRW_AcShHistoryObject& object :
             captured.acshHistoryObjects) {
            std::cerr << ' ' << object.m_recordName << '@' << std::hex
                      << object.handle << std::dec;
        }
        std::cerr << '\n';
        return false;
    }

    const auto findModeler = [&captured](std::uint32_t handle)
        -> const DRW_ModelerGeometry* {
        const DRW_ModelerGeometry* found = nullptr;
        for (const DRW_Entity* entity : captured.mBlock->ent) {
            if (entity == nullptr || entity->handle != handle
                || (entity->eType != DRW::E3DSOLID
                    && entity->eType != DRW::REGION))
                continue;
            if (found != nullptr)
                return nullptr;
            found = static_cast<const DRW_ModelerGeometry*>(entity);
        }
        return found;
    };
    const DRW_ModelerGeometry* boxModeler = findModeler(0xD65u);
    const bool boxClosureLinksMatch = boxModeler != nullptr
        && boxHistory->m_major == 33u && boxHistory->m_minor == 329u
        && boxHistory->m_historyNodeId == 1u
        && boxModeler->m_historyHandle == boxHistory->handle
        && boxHistory->parentHandle == boxModeler->handle
        && boxHistory->m_ownerHandle == boxGraph->handle
        && boxGraph->parentHandle == boxHistory->handle
        && boxGraph->m_value96 == 1 && boxGraph->m_value97 == 1
        && boxGraph->m_nodes.size() == 1u
        && boxGraph->m_nodes.front().m_index == 0
        && boxGraph->m_nodes.front().m_flags == 32
        && boxGraph->m_nodes.front().m_expressionHandle == box->handle
        && boxGraph->m_edges.empty()
        && box->parentHandle == boxGraph->handle
        && box->m_historyNodePrefix.m_handle == 0x96u;
    const DRW_ModelerGeometry* extrusionModeler = findModeler(0xD6Au);
    const bool extrusionClosureLinksMatch = extrusionModeler != nullptr
        && extrusionModeler->m_historyHandle == extrusionHistory->handle
        && extrusionHistory->parentHandle == extrusionModeler->handle
        && extrusionHistory->m_ownerHandle == extrusionGraph->handle
        && extrusionGraph->parentHandle == extrusionHistory->handle
        && extrusionGraph->m_nodes.size() == 1u
        && extrusionGraph->m_nodes.front().m_expressionHandle
            == extrusion->handle
        && extrusion->parentHandle == extrusionGraph->handle;

    const std::array<double, 16> boxTransform{{
        1.0, 0.0, 0.0, 17.77672546982376,
        0.0, 1.0, 0.0, -220.8501226607159,
        0.0, 0.0, 1.0, 2.5,
        0.0, 0.0, 0.0, 1.0}};
    const std::array<double, 16> extrusionTransform{{
        1.0, 0.0, 0.0, 15.27672546982376,
        0.0, 1.0, 0.0, -223.3501226607159,
        0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0}};
    const auto close = [](double left, double right) {
        return std::abs(left - right) <= 1e-12;
    };
    const auto prefixMatches = [&close](
        const DRW_AcShHistoryObject& object,
        const std::array<double, 16>& expectedTransform,
        std::int32_t expectedStep) {
        if (!object.m_evalExprPrefix.m_complete
            || object.m_evalExprPrefix.m_value98 != 33
            || object.m_evalExprPrefix.m_value99 != 329
            || object.m_evalExprPrefix.m_id != 1
            || object.m_evalExprPrefix.m_hasEvaluatedValue
            || !object.m_historyNodePrefix.m_complete
            || object.m_historyNodePrefix.m_major != 33
            || object.m_historyNodePrefix.m_minor != 329
            || object.m_historyNodePrefix.m_colorIndex != 256
            || object.m_historyNodePrefix.m_nodeValue != expectedStep
            || object.m_historyNodePrefix.m_handle != 0x96u)
            return false;
        for (std::size_t index = 0; index < expectedTransform.size(); ++index) {
            if (!close(object.m_historyNodePrefix.m_transform[index],
                       expectedTransform[index]))
                return false;
        }
        return true;
    };
    const bool prefixesMatch = prefixMatches(*box, boxTransform, 3)
        && prefixMatches(*extrusion, extrusionTransform, 4);
    if (!prefixesMatch) {
        const auto printPrefix = [](const DRW_AcShHistoryObject& object) {
            std::cerr << object.m_recordName << '@' << std::hex << object.handle
                      << std::dec << " eval=" << object.m_evalExprPrefix.m_complete
                      << ':' << object.m_evalExprPrefix.m_unknown << '/'
                      << object.m_evalExprPrefix.m_value98 << '/'
                      << object.m_evalExprPrefix.m_value99 << '/'
                      << object.m_evalExprPrefix.m_valueCode << '/'
                      << object.m_evalExprPrefix.m_id << " history="
                      << object.m_historyNodePrefix.m_complete << ':'
                      << object.m_historyNodePrefix.m_major << '/'
                      << object.m_historyNodePrefix.m_minor << '/'
                      << object.m_historyNodePrefix.m_colorIndex << '/'
                      << object.m_historyNodePrefix.m_nodeValue << '/'
                      << std::hex << object.m_historyNodePrefix.m_handle
                      << std::dec << " transform:";
            for (double value : object.m_historyNodePrefix.m_transform)
                std::cerr << ' ' << value;
            std::cerr << '\n';
        };
        printPrefix(*box);
        printPrefix(*extrusion);
    }
    if (prefixesMatch && boxClosureLinksMatch && extrusionClosureLinksMatch) {
        std::cout << "ACSH typed closure witness: modelers=2 graphs="
                  << captured.evaluationGraphs.size() << " history="
                  << captured.acshHistoryObjects.size() << " materials="
                  << captured.materials.size() << " proxies="
                  << captured.proxyObjects.size() << " linked-box=yes"
                  << " linked-extrusion=yes box-history="
                  << boxHistory->m_major << '/' << boxHistory->m_minor << '/'
                  << boxHistory->m_historyNodeId << '\n';
        for (const DRW_EvaluationGraph& graph : captured.evaluationGraphs) {
            if (graph.handle == boxGraph->handle
                || graph.handle == extrusionGraph->handle)
                continue;
            const bool parentIsHistory = std::any_of(
                captured.acshHistoryObjects.begin(),
                captured.acshHistoryObjects.end(),
                [&graph](const DRW_AcShHistoryObject& object) {
                    return object.handle == graph.parentHandle;
                });
            const bool parentIsModeler = std::any_of(
                captured.mBlock->ent.begin(), captured.mBlock->ent.end(),
                [&graph](const DRW_Entity* entity) {
                    return entity != nullptr
                        && entity->handle == graph.parentHandle;
                });
            std::cout << "ACSH additional graph: handle=" << std::hex
                      << graph.handle << " parent=" << graph.parentHandle
                      << std::dec << " parent-is-history=" << parentIsHistory
                      << " parent-is-modeler=" << parentIsModeler
                      << " nodes=" << graph.m_nodes.size()
                      << " edges=" << graph.m_edges.size() << " targets=";
            for (const DRW_EvaluationGraphNode& node : graph.m_nodes)
                std::cout << ' ' << std::hex << node.m_expressionHandle
                          << std::dec;
            std::cout << '\n';
            std::vector<std::uint32_t> associatedHandles{graph.parentHandle};
            for (const DRW_DwgFramePublication& frame : iface.frames) {
                if (frame.m_handle == graph.parentHandle
                    && frame.m_parentHandle != DRW::NoHandle
                    && frame.m_parentHandle != 0)
                    associatedHandles.push_back(frame.m_parentHandle);
            }
            for (const DRW_EvaluationGraphNode& node : graph.m_nodes) {
                if (node.m_expressionHandle != 0)
                    associatedHandles.push_back(node.m_expressionHandle);
            }
            std::sort(associatedHandles.begin(), associatedHandles.end());
            associatedHandles.erase(
                std::unique(associatedHandles.begin(), associatedHandles.end()),
                associatedHandles.end());
            for (const std::uint32_t handle : associatedHandles) {
                for (const DRW_DwgFramePublication& frame : iface.frames) {
                    if (frame.m_handle != handle)
                        continue;
                    std::cout << "ACSH additional graph closure frame: handle="
                              << std::hex << frame.m_handle << std::dec
                              << " record=" << frame.m_recordName
                              << " class=" << frame.m_className
                              << " encoded-type=" << frame.m_encodedType
                              << " resolved-type=" << frame.m_resolvedType
                              << " parent=" << std::hex
                              << frame.m_parentHandle << std::dec << '\n';
                }
            }
        }
    }
    return acdsSchemasMatch && prefixesMatch && boxClosureLinksMatch
        && extrusionClosureLinksMatch
        && box->m_shapeParams == std::vector<double>({5.0, 5.0, 5.0})
        && close(extrusion->m_direction.z, 4.380487155114503);
}

bool inspectAcshTorusSourceProfile(const std::filesystem::path& path) {
    dx_data data;
    dx_iface reader;
    if (!reader.fileImport(path.string(), &data, false)
        || data.sourceVersion != DRW::AC1021)
        return false;
    const DRW_ModelerGeometry* solid = nullptr;
    for (const DRW_Entity* entity : data.mBlock->ent) {
        if (entity != nullptr && entity->eType == DRW::E3DSOLID
            && entity->handle == 0x452u) {
            if (solid != nullptr)
                return false;
            solid = static_cast<const DRW_ModelerGeometry*>(entity);
        }
    }
    const DRW_AcShHistoryObject* history = nullptr;
    const DRW_AcShHistoryObject* torus = nullptr;
    for (const DRW_AcShHistoryObject& object : data.acshHistoryObjects) {
        if (object.handle == 0x453u
            && object.m_recordName == "ACSH_HISTORY_CLASS")
            history = &object;
        if (object.handle == 0x455u
            && object.m_recordName == "ACSH_TORUS_CLASS")
            torus = &object;
    }
    const DRW_EvaluationGraph* graph = nullptr;
    std::size_t historyCount = 0u;
    std::size_t torusCount = 0u;
    std::size_t graphCount = 0u;
    for (const DRW_AcShHistoryObject& object : data.acshHistoryObjects) {
        if (object.handle == 0x453u
            && object.m_recordName == "ACSH_HISTORY_CLASS")
            ++historyCount;
        if (object.handle == 0x455u
            && object.m_recordName == "ACSH_TORUS_CLASS")
            ++torusCount;
    }
    for (const DRW_EvaluationGraph& item : data.evaluationGraphs) {
        if (item.handle == 0x454u) {
            ++graphCount;
            graph = &item;
        }
    }
    static constexpr std::uint8_t sabSignature[] = {
        'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i', 'l', 'e'};
    static constexpr std::uint8_t sabEndMarker[] = {
        0x0E, 0x03, 'E', 'n', 'd', 0x0E, 0x02, 'o', 'f', 0x0E, 0x04,
        'A', 'C', 'I', 'S', 0x0D, 0x04, 'd', 'a', 't', 'a'};
    if (solid == nullptr || history == nullptr || graph == nullptr
        || torus == nullptr || historyCount != 1u || graphCount != 1u
        || torusCount != 1u || solid->m_historyHandle != history->handle
        || history->parentHandle != solid->handle
        || history->m_ownerHandle != graph->handle
        || graph->parentHandle != history->handle
        || graph->m_nodes.size() != 1u || !graph->m_edges.empty()
        || graph->m_nodes.front().m_expressionHandle != torus->handle
        || torus->parentHandle != graph->handle
        || torus->m_shapeParams.size() != 2u
        || std::abs(torus->m_shapeParams[0] - 19.0) > 1e-12
        || std::abs(torus->m_shapeParams[1] - 2.789983459616414) > 1e-12
        || torus->m_historyNodePrefix.m_colorMethod != 0xC3u
        || torus->m_historyNodePrefix.m_colorIndex != 2u
        || torus->m_historyNodePrefix.m_colorIndexRaw != 0u
        || torus->m_historyNodePrefix.m_handle != 0u
        || torus->m_historyNodePrefix.m_nodeValue != 0
        || data.dataStorageSections.size() != 0u
        || solid->hasDataStorageRecord
        || solid->dataStorageHandle != 0u
        || !solid->dataStorageHandleKey.empty()
        || !solid->dataStorageData.empty()
        || solid->m_dwgSourceVersion != DRW::AC1021
        || solid->m_modelerVersion != 2u
        || solid->m_isEmpty || !solid->m_hasModelerData
        || solid->m_objectSize != 1799u
        || solid->m_dwgAcisPayload.size() != 1059u
        || solid->m_dwgAcisPayload.size() < sizeof(sabSignature)
            + sizeof(sabEndMarker)
        || !std::equal(std::begin(sabSignature), std::end(sabSignature),
                       solid->m_dwgAcisPayload.begin())
        || !std::equal(std::begin(sabEndMarker), std::end(sabEndMarker),
                       solid->m_dwgAcisPayload.end() - sizeof(sabEndMarker))
        || solid->m_payloadRanges.size() != 1u
        || solid->m_payloadRanges.front().m_kind
               != DRW_ModelerPayloadRange::Kind::Sab
        || solid->m_payloadRanges.front().m_length != 1059u)
        return false;
    DRW_SabData parsedSab;
    if (!drw_parseSab(solid->m_dwgAcisPayload.data(),
                      solid->m_dwgAcisPayload.size(), parsedSab)
        || parsedSab.header.version != 21200
        || parsedSab.header.numRecords != 0
        || parsedSab.records.size() < 3u
        || parsedSab.records.back().type != "End-of-ACIS-data")
        return false;
    const auto& color = torus->m_historyNodePrefix;
    std::cout << "AC1021 TORUS source handles 452->453->454->455; radii="
              << torus->m_shapeParams[0] << ',' << torus->m_shapeParams[1]
              << " CMC method=0x" << std::hex
              << static_cast<unsigned>(color.m_colorMethod)
              << " scalar=" << std::dec << color.m_colorIndex
              << " raw-index=" << color.m_colorIndexRaw
              << " reserved=" << color.m_colorIndexIsReserved
              << " material=" << color.m_handle
              << " inlineSAB=" << solid->m_dwgAcisPayload.size()
              << " retainedFrame=" << solid->m_rawBytes.size()
              << " sabRangeBitOffset="
              << static_cast<unsigned>(
                     solid->m_payloadRanges.front().m_bitOffset)
              << " sabRangeConfidence="
              << static_cast<unsigned>(
                     solid->m_payloadRanges.front().m_confidence)
              << " modelerVersion=" << solid->m_modelerVersion
              << " SABVersion=" << parsedSab.header.version
              << " SABRecords=" << parsedSab.records.size()
              << " DataStorageSections=" << data.dataStorageSections.size()
              << '\n';
    std::cout << "AC1021 history source metadata: parent="
              << history->parentHandle << " owner=" << history->m_ownerHandle
              << " major=" << history->m_major << " minor=" << history->m_minor
              << " nodeId=" << history->m_historyNodeId
              << " prefixes=" << history->m_prefixStatuses.size()
              << " reactors=" << history->reactorHandles.size()
              << " xdict=" << history->xDictHandle
              << " extDictFlag="
              << static_cast<unsigned>(history->extensionDictionaryFlag())
              << " extData=" << history->extData.size()
              << " appData=" << history->appData.size() << '\n';
    for (const DRW_AssociativePrefixStatus& status : history->m_prefixStatuses)
        std::cout << "AC1021 history prefix kind="
                  << static_cast<int>(status.m_kind) << " status="
                  << static_cast<int>(status.m_status) << '\n';
    return true;
}

bool writeAcshTorusSourceSat(
    const std::filesystem::path& input,
    const std::filesystem::path& output, DRW::Version targetVersion) {
    if (std::filesystem::exists(output))
        return false;
    dx_data data;
    dx_iface reader;
    if (!reader.fileImport(input.string(), &data, false)
        || data.sourceVersion != DRW::AC1021)
        return false;
    const DRW_ModelerGeometry* solid = nullptr;
    for (const DRW_Entity* entity : data.mBlock->ent) {
        if (entity != nullptr && entity->eType == DRW::E3DSOLID
            && entity->handle == 0x452u) {
            if (solid != nullptr)
                return false;
            solid = static_cast<const DRW_ModelerGeometry*>(entity);
        }
    }
    if (solid == nullptr)
        return false;
    std::vector<std::uint8_t> sat;
    if (!drw_convertSabToSatV1(
            solid->m_dwgAcisPayload.data(),
            solid->m_dwgAcisPayload.size(), targetVersion, sat)
        || sat.empty())
        return false;
    std::ofstream stream(output, std::ios::binary | std::ios::out);
    if (!stream)
        return false;
    stream.write(reinterpret_cast<const char*>(sat.data()),
                 static_cast<std::streamsize>(sat.size()));
    return stream.good();
}

bool runAcisSab21200SatV1Controls() {
    std::vector<std::uint8_t> sab{
        'A','C','I','S',' ','B','i','n','a','r','y','F','i','l','e'};
    const auto putU32 = [&sab](std::uint32_t value) {
        for (unsigned shift = 0; shift < 32u; shift += 8u)
            sab.push_back(static_cast<std::uint8_t>(value >> shift));
    };
    const auto putU64 = [&sab](std::uint64_t value) {
        for (unsigned shift = 0; shift < 64u; shift += 8u)
            sab.push_back(static_cast<std::uint8_t>(value >> shift));
    };
    const auto putString = [&sab](std::uint8_t tag,
                                  const std::string& value) {
        sab.push_back(tag);
        sab.push_back(static_cast<std::uint8_t>(value.size()));
        sab.insert(sab.end(), value.begin(), value.end());
    };
    putU32(21200u); putU32(0u); putU32(1u); putU32(0u);
    putString(7u, "P"); putString(7u, "A"); putString(7u, "D");
    const auto putDouble = [&sab](double value) {
        sab.push_back(6u);
        std::uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(value));
        for (unsigned shift = 0; shift < 64u; shift += 8u)
            sab.push_back(static_cast<std::uint8_t>(bits >> shift));
    };
    putDouble(1.0); putDouble(0.1); putDouble(0.01);
    const std::vector<std::uint8_t> torusHeader = sab;

    putString(13u, "body");
    sab.push_back(2u); sab.push_back(0xFFu); // signed char -1
    sab.push_back(3u); sab.push_back(0x34u); sab.push_back(0x12u);
    sab.push_back(5u);
    const float floatValue = 1.5f;
    std::uint32_t floatBits = 0;
    std::memcpy(&floatBits, &floatValue, sizeof(floatValue));
    putU32(floatBits);
    putString(7u, "xyz");
    sab.push_back(8u); sab.push_back(2u); sab.push_back(0u);
    sab.insert(sab.end(), {'a','b'});
    sab.push_back(9u); putU32(3u); sab.insert(sab.end(), {'c','d','e'});
    sab.push_back(23u); putU64(static_cast<std::uint64_t>(-7));
    sab.push_back(10u); sab.push_back(11u);
    sab.push_back(15u); sab.push_back(16u); sab.push_back(17u);
    sab.insert(sab.end(), {0x0Eu,0x03u,'E','n','d',
                           0x0Eu,0x02u,'o','f',
                           0x0Eu,0x04u,'A','C','I','S',
                           0x0Du,0x04u,'d','a','t','a'});

    DRW_SabData parsed;
    if (!drw_parseSab(sab.data(), sab.size(), parsed)
        || parsed.header.version != 21200
        || parsed.header.numRecords != 0
        || parsed.records.size() != 2u
        || parsed.records.back().type != "End-of-ACIS-data")
        return false;
    std::vector<std::uint8_t> sat;
    if (!drw_convertSabToSatV1(sab.data(), sab.size(), DRW::AC1021, sat))
        return false;
    // The source uses a zero count with an explicit terminal marker. The
    // SAT count covers the single body record.
    const std::string expected =
        "21200 1 1 0 \n"
        "1 P 1 A 1 D \n"
        "1 0.10000000000000001 0.01 \n"
        "body -1 4660 1.5 3 xyz ab cde $-7 I F { } #\n"
        "End-of-ACIS-data \n";
    if (sat != std::vector<std::uint8_t>(expected.begin(), expected.end()))
        return false;

    std::vector<std::uint8_t> nonFinite = sab;
    const std::size_t resTolOffset = 15u + 4u * sizeof(std::uint32_t)
        + 3u * 3u + 2u + sizeof(double);
    const std::uint64_t quietNanBits = 0x7ff8000000000000ULL;
    for (unsigned byte = 0u; byte < sizeof(quietNanBits); ++byte)
        nonFinite[resTolOffset + byte] = static_cast<std::uint8_t>(
            quietNanBits >> (byte * 8u));
    DRW_SabData nonFiniteParsed;
    if (!drw_parseSab(nonFinite.data(), nonFinite.size(), nonFiniteParsed)
        || !std::isnan(nonFiniteParsed.header.resTol))
        return false;
    std::vector<std::uint8_t> preservedSat{0xA5u, 0x5Au};
    if (drw_convertSabToSatV1(nonFinite.data(), nonFinite.size(),
                              DRW::AC1021, preservedSat)
        || preservedSat != std::vector<std::uint8_t>({0xA5u, 0x5Au}))
        return false;

    const auto makeTorusSat = [&torusHeader](bool reverseV, bool finiteUStart,
                                             std::string& output,
                                             std::vector<std::uint8_t>& source) {
        std::vector<std::uint8_t> torus = torusHeader;
        const auto putU32 = [&torus](std::uint32_t value) {
            for (unsigned shift = 0; shift < 32u; shift += 8u)
                torus.push_back(static_cast<std::uint8_t>(value >> shift));
        };
        const auto putDouble = [&torus](double value) {
            torus.push_back(6u);
            std::uint64_t bits = 0u;
            std::memcpy(&bits, &value, sizeof(value));
            for (unsigned shift = 0; shift < 64u; shift += 8u)
                torus.push_back(static_cast<std::uint8_t>(bits >> shift));
        };
        const auto putVector = [&torus](std::uint8_t tag,
                                        double x, double y, double z) {
            torus.push_back(tag);
            for (double value : {x, y, z}) {
                std::uint64_t bits = 0u;
                std::memcpy(&bits, &value, sizeof(value));
                for (unsigned shift = 0; shift < 64u; shift += 8u)
                    torus.push_back(static_cast<std::uint8_t>(bits >> shift));
            }
        };
        const auto putText = [&torus](std::uint8_t tag,
                                     const std::string& value) {
            torus.push_back(tag);
            torus.push_back(static_cast<std::uint8_t>(value.size()));
            torus.insert(torus.end(), value.begin(), value.end());
        };
        putText(13u, "torus-surface");
        for (unsigned reference = 0u; reference < 3u; ++reference) {
            torus.push_back(12u);
            putU32(std::numeric_limits<std::uint32_t>::max());
        }
        putVector(19u, 1.2345678901234567, -2.345678901234567,
                  3.456789012345678);
        putVector(20u, 0.0, 0.0, 1.0);
        putDouble(19.123456789012345);
        putDouble(2.7899834596164137);
        putVector(20u, 1.0, 0.0, 0.0);
        torus.push_back(reverseV ? 10u : 11u);
        if (finiteUStart) {
            torus.push_back(10u); // finite U start
            putDouble(0.25);
        } else {
            torus.push_back(11u); // indefinite U start
        }
        torus.insert(torus.end(), {11u, 11u, 11u});
        torus.push_back(17u); // record terminator
        torus.insert(torus.end(), {0x0Eu,0x03u,'E','n','d',
                                   0x0Eu,0x02u,'o','f',
                                   0x0Eu,0x04u,'A','C','I','S',
                                   0x0Du,0x04u,'d','a','t','a'});
        source = torus;
        std::vector<std::uint8_t> converted;
        if (!drw_convertSabToSatV1(torus.data(), torus.size(),
                                   DRW::AC1024, converted))
            return false;
        output.assign(converted.begin(), converted.end());
        return true;
    };
    std::string fullTorusSat;
    std::string finiteTorusSat;
    std::string reverseTorusSat;
    std::vector<std::uint8_t> fullTorusSource;
    std::vector<std::uint8_t> finiteTorusSource;
    std::vector<std::uint8_t> reverseTorusSource;
    if (!makeTorusSat(false, false, fullTorusSat, fullTorusSource)
        || !makeTorusSat(false, true, finiteTorusSat, finiteTorusSource)
        || !makeTorusSat(true, false, reverseTorusSat, reverseTorusSource))
        return false;
    const std::string torusRecordPrefix =
        "torus-surface $-1 $-1 $-1 1.2345678901234567 "
        "-2.3456789012345669 3.4567890123456779 0 0 1 "
        "19.123456789012344 2.7899834596164137 1 0 0 forward_v ";
    if (fullTorusSat.find(torusRecordPrefix + "I I I I #\n")
            == std::string::npos
        || finiteTorusSat.find(torusRecordPrefix + "F 0.25 I I I #\n")
            == std::string::npos
        || reverseTorusSat.find(
               "torus-surface $-1 $-1 $-1 1.2345678901234567 "
               "-2.3456789012345669 3.4567890123456779 0 0 1 "
               "19.123456789012344 2.7899834596164137 1 0 0 reverse_v I I I I #\n")
            == std::string::npos)
        return false;

    const auto locationVectorTag = std::find(fullTorusSource.begin(),
                                              fullTorusSource.end(), 19u);
    if (locationVectorTag == fullTorusSource.end()) return false;
    const std::size_t firstVectorValue = static_cast<std::size_t>(
        locationVectorTag - fullTorusSource.begin()) + 1u;
    const std::uint64_t quietNanVectorBits = 0x7ff8000000000000ULL;
    std::vector<std::uint8_t> nonFiniteVectorSource = fullTorusSource;
    for (unsigned byte = 0u; byte < sizeof(quietNanVectorBits); ++byte)
        nonFiniteVectorSource[firstVectorValue + byte] =
            static_cast<std::uint8_t>(quietNanVectorBits >> (byte * 8u));
    DRW_SabData nonFiniteVectorParsed;
    if (!drw_parseSab(nonFiniteVectorSource.data(),
                      nonFiniteVectorSource.size(), nonFiniteVectorParsed))
        return false;
    const auto parsedLocation = std::find_if(
        nonFiniteVectorParsed.records.front().tokens.begin(),
        nonFiniteVectorParsed.records.front().tokens.end(),
        [](const DRW_SabToken& token) {
            return token.tag == DRW_SabTag::LocationVec;
        });
    if (parsedLocation == nonFiniteVectorParsed.records.front().tokens.end()
        || !std::isnan(parsedLocation->vec.x))
        return false;
    std::vector<std::uint8_t> preservedVectorSat{0x3Cu, 0xC3u};
    if (drw_convertSabToSatV1(nonFiniteVectorSource.data(),
                              nonFiniteVectorSource.size(), DRW::AC1024,
                              preservedVectorSat)
        || preservedVectorSat != std::vector<std::uint8_t>({0x3Cu, 0xC3u}))
        return false;

    std::vector<std::uint8_t> extraTorusBooleanSource = fullTorusSource;
    const std::uint8_t terminalRecordMarker[] = {0x0Eu, 0x03u, 'E', 'n', 'd'};
    const auto terminalMarker = std::search(
        extraTorusBooleanSource.begin(), extraTorusBooleanSource.end(),
        std::begin(terminalRecordMarker), std::end(terminalRecordMarker));
    if (terminalMarker == extraTorusBooleanSource.end()
        || terminalMarker == extraTorusBooleanSource.begin())
        return false;
    extraTorusBooleanSource.insert(terminalMarker - 1, 10u);
    DRW_SabData extraTorusBooleanParsed;
    if (!drw_parseSab(extraTorusBooleanSource.data(),
                      extraTorusBooleanSource.size(), extraTorusBooleanParsed))
        return false;
    std::vector<std::uint8_t> preservedExtraBooleanSat{0x69u, 0x96u};
    if (drw_convertSabToSatV1(extraTorusBooleanSource.data(),
                              extraTorusBooleanSource.size(), DRW::AC1024,
                              preservedExtraBooleanSat)
        || preservedExtraBooleanSat
            != std::vector<std::uint8_t>({0x69u, 0x96u}))
        return false;

    std::vector<std::uint8_t> preserved{0xA5u, 0x5Au};
    std::vector<std::uint8_t> unsupported = sab;
    unsupported.insert(unsupported.begin() + 73, {1u, 0x10u});
    return !drw_convertSabToSatV1(unsupported.data(), unsupported.size(),
                                  DRW::AC1021, preserved)
        && preserved == std::vector<std::uint8_t>({0xA5u, 0x5Au});
}
}
