namespace {
bool runAcshTorusSourceProjection(
    const std::filesystem::path& path,
    const std::filesystem::path& outputDirectory) {
    dx_data physical;
    dx_iface reader;
    if (!reader.fileImport(path.string(), &physical, false)
        || physical.sourceVersion != DRW::AC1021
        || physical.dataStorageSections.size() != 0u)
        return false;

    const DRW_ModelerGeometry* sourceSolid = nullptr;
    std::size_t solidCount = 0u;
    for (const DRW_Entity* entity : physical.mBlock->ent) {
        if (entity != nullptr && entity->eType == DRW::E3DSOLID
            && entity->handle == 0x452u) {
            ++solidCount;
            sourceSolid = static_cast<const DRW_ModelerGeometry*>(entity);
        }
    }
    if (solidCount != 1u || sourceSolid == nullptr
        || sourceSolid->m_dwgAcisPayload.size() != 1059u
        || sourceSolid->m_modelerVersion != 2u
        || sourceSolid->hasDataStorageRecord)
        return false;

    dx_data selected;
    selected.sourceVersion = physical.sourceVersion;
    // Preserve the truthful source family so the bounded, source-versioned
    // inline-SAB/history closure can be validated. The separate full-source
    // check below still exercises strict admission on the actual DWG import.
    selected.sourceFormat = dx_source_format::DWG;
    selected.dwgClassCoverage = physical.dwgClassCoverage;
    selected.dwgClassCoverage.m_entries.erase(
        std::remove_if(selected.dwgClassCoverage.m_entries.begin(),
                       selected.dwgClassCoverage.m_entries.end(),
            [](const DRW_DwgClassCoverageEntry& entry) {
                return entry.m_recordName != "ACSH_HISTORY_CLASS"
                    && entry.m_recordName != "ACAD_EVALUATION_GRAPH"
                    && entry.m_recordName != "ACSH_TORUS_CLASS";
            }),
        selected.dwgClassCoverage.m_entries.end());
    auto* selectedSolid = new DRW_ModelerGeometry(*sourceSolid);
    selected.mBlock->ent.push_back(selectedSolid);
    for (const DRW_AcShHistoryObject& object : physical.acshHistoryObjects) {
        if ((object.handle == 0x453u
             && object.m_recordName == "ACSH_HISTORY_CLASS")
            || (object.handle == 0x455u
                && object.m_recordName == "ACSH_TORUS_CLASS"))
            selected.acshHistoryObjects.push_back(object);
    }
    for (const DRW_EvaluationGraph& graph : physical.evaluationGraphs) {
        if (graph.handle == 0x454u)
            selected.evaluationGraphs.push_back(graph);
    }
    if (selected.dwgClassCoverage.m_entries.size() != 3u
        || selected.acshHistoryObjects.size() != 2u
        || selected.evaluationGraphs.size() != 1u)
        return false;
    std::size_t selectedLayerCount = 0u;
    for (const DRW_Layer& layer : physical.layers) {
        if (layer.name == sourceSolid->layer) {
            ++selectedLayerCount;
            selected.layers.push_back(layer);
        }
    }
    if (selectedLayerCount != 1u)
        return false;
    std::size_t selectedBlockRecordCount = 0u;
    for (const DRW_Block_Record& record : physical.blockRecords) {
        if (record.handle == sourceSolid->parentHandle) {
            ++selectedBlockRecordCount;
            selected.blockRecords.push_back(record);
        }
    }
    if (selectedBlockRecordCount > 1u)
        return false;
    std::vector<std::uint32_t> pendingExtensionDictionaries;
    if (!selected.layers.empty() && selected.layers.front().xDictHandle != 0u)
        pendingExtensionDictionaries.push_back(
            selected.layers.front().xDictHandle);
    std::unordered_set<std::uint32_t> visitedExtensionDictionaries;
    while (!pendingExtensionDictionaries.empty()) {
        const std::uint32_t handle = pendingExtensionDictionaries.back();
        pendingExtensionDictionaries.pop_back();
        if (!visitedExtensionDictionaries.insert(handle).second)
            continue;
        const DRW_Dictionary* found = nullptr;
        for (const DRW_Dictionary& dictionary : physical.dictionaries) {
            if (dictionary.handle == handle) {
                if (found != nullptr)
                    return false;
                found = &dictionary;
            }
        }
        if (found == nullptr)
            return false;
        selected.dictionaries.push_back(*found);
        for (const DRW_Dictionary::Entry& entry : found->m_entries) {
            if (entry.m_handle == 0u || entry.m_handle == DRW::NoHandle)
                continue;
            const bool childDictionary = std::any_of(
                physical.dictionaries.begin(), physical.dictionaries.end(),
                [&entry](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == entry.m_handle;
                });
            if (childDictionary) {
                pendingExtensionDictionaries.push_back(entry.m_handle);
                continue;
            }
            const auto xrecord = std::find_if(
                physical.xRecords.begin(), physical.xRecords.end(),
                [&entry](const DRW_XRecord& record) {
                    return record.handle == entry.m_handle;
                });
            if (xrecord == physical.xRecords.end()
                || std::find_if(std::next(xrecord), physical.xRecords.end(),
                    [&entry](const DRW_XRecord& record) {
                        return record.handle == entry.m_handle;
                    }) != physical.xRecords.end())
                return false;
            selected.xRecords.push_back(*xrecord);
        }
    }

    std::filesystem::create_directories(outputDirectory);
    const auto exportsAndReadsBack = [](
        dx_data* data, const std::filesystem::path& output, bool binary) {
        if (std::filesystem::exists(output))
            return false;
        DRW_ModelerGeometry* solid = nullptr;
        for (DRW_Entity* entity : data->mBlock->ent) {
            if (entity != nullptr && entity->eType == DRW::E3DSOLID
                && entity->handle == 0x452u) {
                if (solid != nullptr)
                    return false;
                solid = static_cast<DRW_ModelerGeometry*>(entity);
            }
        }
        if (solid == nullptr || solid->m_payloadRanges.size() != 1u)
            return false;

        constexpr const char* sentinel = "inline SAB retry sentinel";
        {
            std::ofstream file(output, std::ios::binary | std::ios::trunc);
            file << sentinel;
            if (!file) return false;
        }
        const auto originalConfidence =
            solid->m_payloadRanges.front().m_confidence;
        solid->m_payloadRanges.front().m_confidence =
            DRW_ModelerPayloadRange::Confidence::Unknown;
        dx_iface exporter;
        const auto exportSelected = [&]() {
            return exporter.fileExport(
                output.string(), DRW::AC1024, binary, data, true, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy);
        };
        const bool rejected = !exportSelected();
        solid->m_payloadRanges.front().m_confidence = originalConfidence;
        std::ifstream previous(output, std::ios::binary);
        const std::string retained{
            std::istreambuf_iterator<char>(previous),
            std::istreambuf_iterator<char>()};
        if (!rejected || retained != sentinel || !exportSelected())
            return false;

        dx_data imported;
        dx_iface importer;
        if (!importer.fileImport(output.string(), &imported, binary)
            || imported.mBlock == nullptr)
            return false;
        const DRW_ModelerGeometry* importedSolid = nullptr;
        for (const DRW_Entity* entity : imported.mBlock->ent) {
            if (entity != nullptr && entity->eType == DRW::E3DSOLID) {
                if (importedSolid != nullptr)
                    return false;
                importedSolid =
                    static_cast<const DRW_ModelerGeometry*>(entity);
            }
        }
        if (importedSolid == nullptr)
            return false;
        const DRW_RawDxfObject* importedHistory = nullptr;
        const DRW_RawDxfObject* importedTorus = nullptr;
        for (const DRW_RawDxfObject& object :
             imported.rawAcdsHistoryObjects) {
            if (object.handle == importedSolid->m_historyHandle
                && object.name == "ACSH_HISTORY_CLASS")
                importedHistory = &object;
        }
        const auto rawHandle = [](const DRW_RawDxfObject* object,
                                  std::size_t index, int code,
                                  std::uint32_t& value) {
            if (object == nullptr || index >= object->groups.size()
                || object->groups[index].code() != code
                || object->groups[index].type() != DRW_Variant::STRING
                || object->groups[index].c_str() == nullptr)
                return false;
            const std::string text = object->groups[index].c_str();
            std::size_t parsed = 0u;
            try {
                const unsigned long handle = std::stoul(text, &parsed, 16);
                if (parsed != text.size()
                    || handle > std::numeric_limits<std::uint32_t>::max())
                    return false;
                value = static_cast<std::uint32_t>(handle);
                return true;
            } catch (...) {
                return false;
            }
        };
        std::uint32_t historyGraphHandle = 0u;
        const bool historyGraphLink = rawHandle(
            importedHistory, 5u, 360, historyGraphHandle);
        const DRW_EvaluationGraph* importedGraph = nullptr;
        for (const DRW_EvaluationGraph& graph : imported.evaluationGraphs) {
            if (historyGraphLink && graph.handle == historyGraphHandle) {
                if (importedGraph != nullptr)
                    return false;
                importedGraph = &graph;
            }
        }
        if (importedGraph != nullptr
            && importedGraph->m_nodes.size() == 1u) {
            for (const DRW_RawDxfObject& object :
                 imported.rawAcdsHistoryObjects) {
                if (object.handle
                        == importedGraph->m_nodes.front().m_expressionHandle
                    && object.name == "ACSH_TORUS_CLASS")
                    importedTorus = &object;
            }
        }
        std::uint32_t torusGraphHandle = 0u;
        const bool torusShapeMatches = importedTorus != nullptr
            && importedTorus->groups.size() == 34u
            && importedTorus->groups[32].code() == 40
            && importedTorus->groups[32].type() == DRW_Variant::DOUBLE
            && importedTorus->groups[33].code() == 41
            && importedTorus->groups[33].type() == DRW_Variant::DOUBLE
            && importedTorus->groups[32].d_val() == 19.0
            && std::abs(importedTorus->groups[33].d_val()
                        - 2.789983459616414) < 1e-12
            && importedTorus->parentHandle
                == (importedGraph == nullptr ? 0u : importedGraph->handle);
        std::vector<std::uint8_t> sat;
        if (!drw_convertSabToSatV1(
                solid->m_dwgAcisPayload.data(),
                solid->m_dwgAcisPayload.size(), DRW::AC1024, sat)
            || sat.empty())
            return false;
        for (std::uint8_t& byte : sat) {
            if (byte > 0x20u)
                byte = static_cast<std::uint8_t>(0x9Fu - byte);
        }
        const bool carrierMatches = importedSolid != nullptr
            && importedSolid->m_modelerVersion == 1u
            && importedSolid->m_historyHandle
                == (importedHistory == nullptr ? 0u : importedHistory->handle)
            && !importedSolid->m_rawBytes.empty()
            && importedSolid->m_rawBytes == sat
            && !importedSolid->m_dxfPayloadChunks.empty()
            && std::all_of(importedSolid->m_dxfPayloadChunks.begin(),
                importedSolid->m_dxfPayloadChunks.end(),
                [](const DRW_ModelerPayloadChunk& chunk) {
                    return chunk.m_groupCode == 1;
                });
        return carrierMatches
            && importedHistory != nullptr && importedGraph != nullptr
            && importedTorus != nullptr && historyGraphLink
            && importedHistory->parentHandle == importedSolid->handle
            && torusShapeMatches
            && importedSolid->m_historyHandle == importedHistory->handle
            && importedGraph->parentHandle == importedHistory->handle
            && importedGraph->m_nodes.size() == 1u
            && importedGraph->m_nodes.front().m_expressionHandle
                == importedTorus->handle
            && rawHandle(importedTorus, 1u, 330, torusGraphHandle)
            && torusGraphHandle == importedGraph->handle;
    };
    const auto refusesWithoutPublishing = [](
        dx_data* data, const std::filesystem::path& output) {
        constexpr const char* sentinel = "full source refusal sentinel";
        {
            std::ofstream file(output, std::ios::binary | std::ios::trunc);
            file << sentinel;
            if (!file) return false;
        }
        dx_iface exporter;
        const bool exported = exporter.fileExport(
            output.string(), DRW::AC1027, false, data, true, true,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible,
            dx_dwgReadCompletenessPolicy::RequireComplete);
        std::ifstream file(output, std::ios::binary);
        const std::string retained{
            std::istreambuf_iterator<char>(file),
            std::istreambuf_iterator<char>()};
        return !exported && retained == sentinel;
    };
    const auto nonce = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto selectedAscii = outputDirectory
        / ("torus-inline-selected-ascii-" + nonce + ".dxf");
    const auto selectedBinary = outputDirectory
        / ("torus-inline-selected-binary-" + nonce + ".dxf");
    const auto fullSource = outputDirectory
        / ("torus-inline-full-source-" + nonce + ".dxf");
    std::error_code ec;
    const bool selectedAsciiPassed = exportsAndReadsBack(
        &selected, selectedAscii, false);
    const bool selectedBinaryPassed = exportsAndReadsBack(
        &selected, selectedBinary, true);
    const bool fullSourceRefused = refusesWithoutPublishing(
        &physical, fullSource);
    const char* keepOutputValue =
        std::getenv("LIBDXFRW_KEEP_ACSH_TORUS_PROJECTION");
    const bool keepOutputs = keepOutputValue != nullptr
        && keepOutputValue[0] != '\0' && keepOutputValue[0] != '0';
    if (keepOutputs) {
        std::cout << "Kept AC1021 TORUS projection files: "
                  << selectedAscii << " ; " << selectedBinary << '\n';
    } else {
        std::filesystem::remove(selectedAscii, ec);
        std::filesystem::remove(selectedBinary, ec);
    }
    std::filesystem::remove(fullSource, ec);
    std::cout << "AC1021 selected physical subgraph projection: ASCII readback="
              << selectedAsciiPassed << " Binary readback="
              << selectedBinaryPassed << " strict full-source refused="
              << fullSourceRefused << '\n';
    return selectedAsciiPassed && selectedBinaryPassed && fullSourceRefused;
}

bool runDxfEvaluationGraphRoundTrip(
    bool binary, const std::filesystem::path& directory, bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output = directory /
        ("libdxfrw-ac1027-evaluation-graph-" + encoding + ".dxf");
    const std::filesystem::path rejectedOutput = directory /
        ("libdxfrw-ac1018-evaluation-graph-" + encoding + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);
    std::filesystem::remove(rejectedOutput, ec);

    dx_data source;
    auto* line = new DRW_Line();
    line->handle = DRW::DwgNamedObjectsDictionaryHandle;
    const std::uint32_t sourceLineHandle = line->handle;
    line->basePoint = DRW_Coord(1.0, 2.0, 3.0);
    line->secPoint = DRW_Coord(4.0, 5.0, 6.0);
    source.mBlock->ent.push_back(line);

    DRW_EvaluationGraph graph;
    graph.handle = 0xD67u;
    graph.m_value96 = 26;
    graph.m_value97 = 26;
    DRW_EvaluationGraphNode node;
    node.m_index = 0;
    node.m_flags = 32;
    node.m_nextNodeIndex = 1;
    node.m_expressionHandle = line->handle;
    node.m_data1 = 2;
    node.m_data2 = 5;
    node.m_data3 = 0;
    node.m_data4 = 6;
    graph.m_nodes.push_back(node);
    DRW_EvaluationGraphEdge edge;
    edge.m_value92 = -1;
    edge.m_value93 = -1;
    edge.m_value94 = 2;
    edge.m_value91a = 2;
    edge.m_value91b = 2;
    edge.m_value92a = 1;
    edge.m_value92b = 2;
    edge.m_value92c = 3;
    edge.m_value92d = 4;
    edge.m_value92e = 5;
    graph.m_edges.push_back(edge);
    source.evaluationGraphs.push_back(graph);

    DRW_Class aliasClass;
    if (!dxfRW::dxfClassForRecordName("EVALUATION_GRAPH", aliasClass))
        return false;
    aliasClass.instanceCount = 99;
    source.dxfClasses.push_back(aliasClass);

    dx_iface exporter;
    if (!exporter.fileExport(output.string(), DRW::AC1027, binary,
                             &source, false)) {
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }
    dx_data imported;
    dx_iface importer;
    if (!importer.fileImport(output.string(), &imported, false)) {
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }

    const DRW_Line* importedLine = nullptr;
    for (const DRW_Entity* entity : imported.mBlock->ent) {
        if (entity != nullptr && entity->eType == DRW::LINE) {
            importedLine = static_cast<const DRW_Line*>(entity);
            break;
        }
    }
    const bool classesMatch = imported.dxfClasses.size() == 3u
        && imported.dxfClasses[0].recName == "ACAD_EVALUATION_GRAPH"
        && imported.dxfClasses[0].instanceCount == 1
        && imported.dxfClasses[1].recName == "ACDBDICTIONARYWDFLT"
        && imported.dxfClasses[1].instanceCount == 1
        && imported.dxfClasses[2].recName == "ACDBPLACEHOLDER"
        && imported.dxfClasses[2].instanceCount == 1;
    const bool graphMatch = imported.evaluationGraphs.size() == 1u
        && imported.evaluationGraphs.front().handle == graph.handle
        && imported.evaluationGraphs.front().parentHandle
               == DRW::DwgNamedObjectsDictionaryHandle
        && imported.evaluationGraphs.front().m_value96 == graph.m_value96
        && imported.evaluationGraphs.front().m_value97 == graph.m_value97
        && imported.evaluationGraphs.front().m_nodes.size() == 1u
        && imported.evaluationGraphs.front().m_nodes.front().m_flags == 32
        && imported.evaluationGraphs.front().m_nodes.front()
               .m_expressionHandle != sourceLineHandle
        && imported.evaluationGraphs.front().m_nodes.front()
               .m_expressionHandle
               == (importedLine == nullptr ? 0u : importedLine->handle)
        && imported.evaluationGraphs.front().m_nodes.front().m_data4 == 6
        && imported.evaluationGraphs.front().m_edges.size() == 1u
        && imported.evaluationGraphs.front().m_edges.front().m_value92 == -1
        && imported.evaluationGraphs.front().m_edges.front().m_value92e == 5;

    // AC1021 is the minimum version for this typed OBJECT. A rejected older
    // target must not publish a partial DXF at its final path.
    dx_iface oldVersionExporter;
    const bool oldVersionRejected =
        !oldVersionExporter.fileExport(rejectedOutput.string(), DRW::AC1018,
                                       binary, &source, false)
        && !std::filesystem::exists(rejectedOutput);
    if (!keepOutput)
        std::filesystem::remove(output, ec);
    if (!(importedLine != nullptr && classesMatch && graphMatch
          && oldVersionRejected)) {
        std::cerr << "EvaluationGraph round-trip details (" << encoding
                  << "): line=" << (importedLine != nullptr)
                  << " class=" << classesMatch << " graphs="
                  << imported.evaluationGraphs.size() << " graph="
                  << graphMatch << " old-version=" << oldVersionRejected
                  << '\n';
        if (!imported.evaluationGraphs.empty()) {
            const DRW_EvaluationGraph& actual =
                imported.evaluationGraphs.front();
            std::cerr << "EvaluationGraph values: handle=" << actual.handle
                      << " owner=" << actual.parentHandle << " nodes="
                      << actual.m_nodes.size() << " edges="
                      << actual.m_edges.size();
            if (!actual.m_nodes.empty()) {
                std::cerr << " expression="
                          << actual.m_nodes.front().m_expressionHandle
                          << " target="
                          << (importedLine == nullptr
                                  ? 0u : importedLine->handle);
            }
            std::cerr << '\n';
        }
        std::cerr << "EvaluationGraph classes (" << imported.dxfClasses.size()
                  << "):";
        for (const DRW_Class& cls : imported.dxfClasses)
            std::cerr << ' ' << cls.recName << '/' << cls.className
                      << '/' << cls.instanceCount;
        std::cerr << '\n';
    }
    return importedLine != nullptr && classesMatch && graphMatch
        && oldVersionRejected;
}

void printLocalDxfHeaderFailure(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    std::string code;
    std::string value;
    std::vector<std::string> firstRows;
    std::vector<std::string> lastHeaderRows;
    std::vector<std::string> recentRows;
    std::vector<std::string> invalidGroupCodeRows;
    bool sawSection = false;
    bool inHeader = false;
    bool endedHeader = false;
    std::size_t headerPairs = 0u;
    std::size_t totalPairs = 0u;
    const auto trimCodePadding = [](std::string& row) {
        const std::size_t first = row.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) {
            row.clear();
            return;
        }
        const std::size_t last = row.find_last_not_of(" \t\r\n");
        row = row.substr(first, last - first + 1u);
    };
    const auto trimCarriageReturn = [](std::string& row) {
        while (!row.empty() && row.back() == '\r')
            row.pop_back();
    };
    const auto printableRow = [](const std::string& row) {
        std::string result;
        result.reserve(std::min(row.size(), std::size_t{80u}));
        for (const unsigned char character : row) {
            if (result.size() == 80u)
                break;
            result.push_back(character >= 0x20u && character <= 0x7Eu
                ? static_cast<char>(character) : '?');
        }
        return result;
    };
    while (totalPairs < 20000u && std::getline(input, code)
           && std::getline(input, value)) {
        ++totalPairs;
        trimCodePadding(code);
        trimCarriageReturn(value);
        const std::string row = code + "=" + printableRow(value);
        if (firstRows.size() < 16u)
            firstRows.push_back(row);
        const bool numericGroupCode = !code.empty()
            && std::all_of(code.begin(), code.end(), [](char character) {
                return character >= '0' && character <= '9';
            });
        if (!numericGroupCode && invalidGroupCodeRows.size() < 8u) {
            std::string context = "pair=" + std::to_string(totalPairs)
                + " previous=";
            for (const std::string& previous : recentRows)
                context += '[' + previous + ']';
            context += " token=[" + row + ']';
            invalidGroupCodeRows.push_back(std::move(context));
        }
        recentRows.push_back(row);
        if (recentRows.size() > 4u)
            recentRows.erase(recentRows.begin());
        if (code == "0" && value == "SECTION") {
            sawSection = true;
        } else if (sawSection && code == "2") {
            inHeader = value == "HEADER";
            sawSection = false;
        } else if (code == "0") {
            sawSection = false;
        }
        if (inHeader) {
            ++headerPairs;
            lastHeaderRows.push_back(row);
            if (lastHeaderRows.size() > 12u)
                lastHeaderRows.erase(lastHeaderRows.begin());
            if (code == "0" && value == "ENDSEC") {
                endedHeader = true;
                inHeader = false;
            }
        }
        if (endedHeader)
            break;
    }
    std::cerr << "ACDS replay HEADER wire: file=" << path
              << " exists=" << std::filesystem::exists(path)
              << " ended=" << endedHeader << " pairs=" << headerPairs
              << " first=";
    for (const std::string& row : firstRows)
        std::cerr << '[' << row << ']';
    std::cerr << " tail=";
    for (const std::string& row : lastHeaderRows)
        std::cerr << '[' << row << ']';
    std::cerr << " invalidGroupCodes=";
    for (const std::string& row : invalidGroupCodeRows)
        std::cerr << '[' << row << ']';
    std::cerr << '\n';
}

bool runDxfAcdsDataStorageProjection(
    bool binary, const std::filesystem::path& directory, bool keepOutput,
    bool reverseCallbackCollections = false,
    bool reverseEntityOrder = false,
    bool reassignedClassIds = false, bool paperSpaceModeler = false,
    DRW::Version targetVersion = DRW::AC1027,
    DRW::Version sourceVersion = DRW::AC1027, bool pagedPayload = false,
    unsigned blobFault = 0u) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output = directory /
        ("libdxfrw-acds-projection-"
         + std::to_string(static_cast<int>(targetVersion)) + "-" + encoding
         + (reverseCallbackCollections ? "-reversed-callbacks" : "")
         + (reverseEntityOrder ? "-reversed-entities" : "")
         + (reassignedClassIds ? "-reassigned-classes" : "")
         + (paperSpaceModeler ? "-paperspace" : "")
         + (pagedPayload ? "-paged" : "")
         + (blobFault ? "-fault-" + std::to_string(blobFault) : "")
         + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    const std::uint32_t sourceHandle = pagedPayload ? 0x701u : 0xFC20u;
    std::vector<std::uint8_t> payload = makeLocalSabCarrierToken(0x01u);
    if (!pagedPayload) payload.resize(31u);
    if (pagedPayload) {
        payload.resize(DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE + 1u);
        for (std::size_t index = 32u; index < payload.size(); ++index)
            payload[index] = static_cast<std::uint8_t>(index * 37u);
    }
    const auto exactPagedWire = [&](const DRW_RawDxfSection& section) {
        if (!pagedPayload) return true;
        bool record = false, asmData = false;
        unsigned lengths = 0u, payloads = 0u;
        std::size_t bytes = 0u;
        for (const auto& field : section.m_groups) {
            if (field.code() == 0) {
                record = field.type() == DRW_Variant::STRING && field.c_str()
                    && std::strcmp(field.c_str(), "ACDSRECORD") == 0;
                asmData = false;
            } else if (record && field.code() == 2 && field.type() == DRW_Variant::STRING
                       && field.c_str() && std::strcmp(field.c_str(), "ASM_Data") == 0) {
                asmData = true;
                ++payloads;
            } else if (asmData && field.code() == 94) {
                if (++lengths != 1u || field.type() != DRW_Variant::INTEGER
                    || field.i_val() != static_cast<int>(payload.size())) return false;
            } else if (asmData && field.code() == 310) {
                if (bytes >= payload.size() || field.type() != DRW_Variant::STRING || !field.c_str()) return false;
                const std::size_t count = std::min(std::size_t{127u}, payload.size() - bytes);
                if (std::strlen(field.c_str()) != count * 2u) return false;
                bytes += count;
            }
        }
        return payloads == 1u && lengths == 1u && bytes == payload.size();
    };
    dx_data source;
    auto* neighborLine = new DRW_Line();
    neighborLine->basePoint = DRW_Coord(10.0, 20.0, 30.0);
    neighborLine->secPoint = DRW_Coord(14.0, 25.0, 36.0);
    if (!reverseEntityOrder)
        source.mBlock->ent.push_back(neighborLine);
    DRW_ModelerGeometry* sourceModeler = addLocalAcdsDataStorageModeler(
        source, sourceHandle, payload, DRW::E3DSOLID, true, sourceVersion);
    if (pagedPayload) {
        // Parse real paged storage bytes, then pair the decoded record with
        // this control's existing authored schema/history profile. This is
        // not a whole native DWG import or a semantically valid SAB sample.
        const std::vector<std::uint8_t> direct(
            DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE, 0x29u);
        const auto bytes = makeLocalDataStorageThresholdBlobVector(direct, payload);
        const auto decoded = DRW_parseDataStorage(bytes.bytes, sourceVersion);
        const auto* blob = decoded.findRecordByHandle(sourceHandle);
        if (decoded.parseFailed || !decoded.structurallyValid || !decoded.replayAllowed
            || !decoded.payloadsRetained || !blob || !blob->isBlobReference
            || !blob->blobPayloadRetained || blob->payload != payload)
            return false;
        source.dataStorageSections.front().records.front() = *blob;
        sourceModeler->dataStorageSegmentIndex = blob->segmentIndex;
        sourceModeler->dataStorageSchemaIndex = blob->schemaIndex;
    }
    sourceModeler->space = paperSpaceModeler
        ? DRW::PaperSpace : DRW::ModelSpace;
    sourceModeler->parentHandle = paperSpaceModeler
        ? DRW::DxfPaperSpaceBlockRecordHandle
        : DRW::DxfModelSpaceBlockRecordHandle;
    if (reassignedClassIds) {
        const std::int32_t renumbered[] = {500, 501, 502};
        std::size_t index = 0;
        for (DRW_ProxyObject& proxy : source.proxyObjects)
            proxy.m_proxyClassId = renumbered[index++];
        index = 0;
        for (DRW_DwgClassCoverageEntry& cls :
             source.dwgClassCoverage.m_entries) {
            cls.m_classNumber =
                static_cast<std::uint16_t>(renumbered[index++]);
        }
    }
    if (reverseEntityOrder)
        source.mBlock->ent.push_back(neighborLine);
    if (reverseCallbackCollections) {
        source.proxyObjects.reverse();
        source.materials.reverse();
        source.dictionaries.reverse();
    }

    dx_iface exporter;
    const bool blobVersionMismatch = pagedPayload && targetVersion != sourceVersion;
    if (!binary && !pagedPayload && !reverseCallbackCollections
        && !reverseEntityOrder && !reassignedClassIds && !paperSpaceModeler
        && targetVersion == DRW::AC1027 && sourceVersion == DRW::AC1027) {
        auto& record = source.dataStorageSections.front().records.front();
        const auto saved = record;
        auto shortHeader = payload;
        shortHeader.pop_back();
        record.payload = shortHeader;
        record.dataByteLength = static_cast<std::uint32_t>(shortHeader.size());
        sourceModeler->dataStorageData = shortHeader;
        const std::string sentinel = "prior destination at SAB header boundary";
        { std::ofstream stream(output, std::ios::binary | std::ios::trunc); stream << sentinel; }
        const bool refused = !exporter.fileExport(output.string(), targetVersion,
                                                 binary, &source, false);
        std::ifstream stream(output, std::ios::binary);
        const std::string after(std::istreambuf_iterator<char>{stream}, {});
        stream.close();
        record = saved;
        sourceModeler->dataStorageData = payload;
        if (!refused || after != sentinel) return false;
        std::vector<std::uint8_t> dxfText(30u, 'A');
        const std::string marker = "ACIS BinaryFile";
        std::copy(marker.begin(), marker.end(), dxfText.begin());
        if (!runDxfModelerCarrierRoundTrip(DRW::AC1021, dxfText,
                                         "short-dxf-origin-ascii", false)
            || !runDxfModelerCarrierRoundTrip(DRW::AC1021, dxfText,
                                             "short-dxf-origin-binary", true))
            return false;
        // The regular successful path below retries on this same facade and
        // verifies 31-byte carrier readback and DXF-origin AcDs replay.
    }
    if (pagedPayload && (blobFault || blobVersionMismatch)) {
        auto& record = source.dataStorageSections.front().records.front();
        const auto saved = record;
        switch (blobFault) {
        case 0: break; // Explicit incompatible-target refusal, not a record edit.
        case 1: record.blobPayloadRetained = false; break;
        case 2: --record.blobTotalByteLength; break;
        case 3: --record.blobPageCount; break;
        case 4: record.blobPages.clear(); break;
        case 5: --record.blobPages.front().byteLength; break;
        case 6: record.blobPages.front().byteLength = 0u; break;
        case 7: record.blobPages.front().byteLength = static_cast<std::uint32_t>(payload.size()); break;
        case 8: record.blobPageCount = DRW_DataStorageConst::HARD_MAX_ENTRIES + 1u; break;
        case 9: record.blobPages.front().byteLength = DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE + 1u; break;
        case 10: --record.dataByteLength; break;
        case 11: record.payload.back() ^= 1u; break;
        default: return false;
        }
        const std::string sentinel = "preserve destination on incomplete paged payload";
        { std::ofstream stream(output, std::ios::binary | std::ios::trunc); stream << sentinel; if (!stream) return false; }
        const bool refused = !exporter.fileExport(output.string(), targetVersion, binary, &source, false);
        std::ifstream stream(output, std::ios::binary);
        const std::string after(std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{});
        stream.close();
        record = saved;
        if (!refused || after != sentinel || sourceModeler->dataStorageData != payload) {
            std::filesystem::remove(output, ec);
            std::cerr << "Paged payload fault=" << blobFault << " did not refuse atomically\n";
            return false;
        }
        // This is an explicit corrected test request, not a writer fallback:
        // the incompatible original request above must refuse atomically.
        if (blobVersionMismatch) targetVersion = sourceVersion;
        // The successful path below retries on this same facade and verifies
        // actual import and opposite-encoding reexport after restoration.
    }
    if (!exporter.fileExport(output.string(), targetVersion, binary,
                             &source, false)) {
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }

    if (!binary && !pagedPayload && !reverseCallbackCollections
        && !reverseEntityOrder && !reassignedClassIds && !paperSpaceModeler
        && targetVersion == DRW::AC1027 && sourceVersion == DRW::AC1027) {
        // A DXF-origin opaque ACDSDATA section remains replayable even when
        // its carrier is too short to qualify a DWG-associated projection.
        auto shortSource = output;
        shortSource += ".short-source.dxf";
        auto shortReplay = output;
        shortReplay += ".short-replay.dxf";
        struct CleanupShortDxf {
            std::filesystem::path first, second;
            ~CleanupShortDxf() { std::error_code error;
                std::filesystem::remove(first, error);
                std::filesystem::remove(second, error); }
        } cleanupShort{shortSource, shortReplay};
        std::ifstream input(output);
        std::vector<std::string> lines;
        for (std::string line; std::getline(input, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            lines.push_back(std::move(line));
        }
        bool asmData = false, changedLength = false, changedBytes = false;
        for (std::size_t i = 0; i + 1u < lines.size(); i += 2u) {
            const int code = std::stoi(lines[i]);
            if (code == 2 && lines[i + 1u] == "ASM_Data") asmData = true;
            else if (asmData && code == 94 && !changedLength) {
                if (std::stoi(lines[i + 1u]) != 31) return false;
                lines[i + 1u] = "30";
                changedLength = true;
            } else if (asmData && code == 310 && changedLength && !changedBytes) {
                if (lines[i + 1u].size() != 62u) return false;
                lines[i + 1u].resize(60u);
                changedBytes = true;
                break;
            }
        }
        if (!changedLength || !changedBytes) return false;
        { std::ofstream authored(shortSource);
          for (const auto& line : lines) authored << line << '\n';
          if (!authored) return false; }
        dx_data fromDxf;
        dx_iface dxfImporter, dxfExporter;
        if (!dxfImporter.fileImport(shortSource.string(), &fromDxf, false)
            || fromDxf.sourceFormat != dx_source_format::DXF
            || !dxfExporter.fileExport(shortReplay.string(), targetVersion,
                                       false, &fromDxf, false)) return false;
        dx_data replayed;
        dx_iface readReplay;
        if (!readReplay.fileImport(shortReplay.string(), &replayed, false)
            || replayed.rawDxfSections.size() != fromDxf.rawDxfSections.size())
            return false;
        const auto acds = [](const dx_data& value) -> const DRW_RawDxfSection* {
            for (const auto& section : value.rawDxfSections)
                if (section.m_name == "ACDSDATA") return &section;
            return nullptr;
        };
        const auto* originalAcds = acds(fromDxf);
        const auto* replayedAcds = acds(replayed);
        std::vector<LocalAcdsRecordPayload> before, after;
        if (!originalAcds || !replayedAcds
            || !collectAcdsRecordPayloads(*originalAcds, "ASM_Data", before)
            || !collectAcdsRecordPayloads(*replayedAcds, "ASM_Data", after)
            || before.size() != 1u || before.front().second.size() != 30u
            || before != after) return false;
    }

    dx_data imported;
    dx_iface importer;
    const bool readOk = importer.fileImport(output.string(), &imported, false);
    if (!readOk) {
        const auto& outcome = imported.dxfReadOutcome;
        std::cerr << "ACDS projection readback failed: target="
                  << static_cast<int>(targetVersion) << " encoding="
                  << encoding << " error=" << static_cast<int>(outcome.error);
        if (outcome.diagnosticAvailable) {
            std::cerr << " diagnostic=" << outcome.diagnostic.code
                      << " phase=" << static_cast<int>(outcome.diagnostic.phase)
                      << " message=" << outcome.diagnostic.message;
        }
        std::cerr << '\n';
    }
    const DRW_ModelerGeometry* importedModeler = nullptr;
    if (readOk) {
        for (const DRW_Entity* entity : imported.mBlock->ent) {
            if (entity != nullptr && entity->eType == DRW::E3DSOLID) {
                importedModeler =
                    static_cast<const DRW_ModelerGeometry*>(entity);
                break;
            }
        }
    }
    std::string linkedHandle;
    std::vector<std::uint8_t> parsedPayload;
    char expectedHandle[9] = {};
    if (importedModeler != nullptr)
        std::snprintf(expectedHandle, sizeof(expectedHandle), "%X",
                      importedModeler->handle);
    const bool schemaMatch = imported.rawDxfSections.size() == 1u
        && imported.rawDxfSections.front().m_name == "ACDSDATA"
        && hasExpectedAcdsSchemaDefinitions(imported.rawDxfSections.front());
    const bool proxyTerminators = readOk
        && std::all_of(imported.rawProxyObjects.begin(),
                       imported.rawProxyObjects.end(),
                       [](const DRW_RawDxfObject& object) {
                           return std::count_if(
                                      object.groups.begin(),
                                      object.groups.end(),
                                      [](const DRW_Variant& group) {
                                          return group.code() == 94
                                              && group.type()
                                                     == DRW_Variant::INTEGER
                                              && group.i_val() == 0;
                                      }) == 1;
                       });
    const std::array<std::pair<const char*, int>, 6> expectedClasses {{
        {"ACSH_HISTORY_CLASS", 1},
        {"ACAD_EVALUATION_GRAPH", 1},
        {"ACSH_CONE_CLASS", 1},
        {"MATERIAL", 3},
        {"ACDBDICTIONARYWDFLT", 1},
        {"ACDBPLACEHOLDER", 1}
    }};
    bool classesMatch = imported.dxfClasses.size() == expectedClasses.size();
    if (classesMatch) {
        for (std::size_t index = 0; index < expectedClasses.size(); ++index) {
            const DRW_Class& cls = imported.dxfClasses[index];
            if (cls.recName != expectedClasses[index].first
                || cls.instanceCount != expectedClasses[index].second
                || cls.wasaProxyFlag != 0
                || cls.entityFlag != 0) {
                classesMatch = false;
                break;
            }
        }
    }
    const bool neighborLineMatch = readOk
        && std::any_of(imported.mBlock->ent.begin(), imported.mBlock->ent.end(),
                       [](const DRW_Entity* entity) {
                           if (entity == nullptr || entity->eType != DRW::LINE)
                               return false;
                           const auto* line =
                               static_cast<const DRW_Line*>(entity);
                           return line->basePoint.x == 10.0
                               && line->basePoint.y == 20.0
                               && line->basePoint.z == 30.0
                               && line->secPoint.x == 14.0
                               && line->secPoint.y == 25.0
                               && line->secPoint.z == 36.0;
                       });
    const bool hasSection = !imported.rawDxfSections.empty();
    const bool exactWire = hasSection
        && exactPagedWire(imported.rawDxfSections.front());
    const bool payloadRecordMatch = hasSection
        && findAcdsRecordPayload(imported.rawDxfSections.front(), "ASM_Data",
                                 linkedHandle, parsedPayload)
        && linkedHandle == expectedHandle && parsedPayload == payload;
    const bool dictionaryMatch = std::any_of(
        imported.dictionaries.begin(), imported.dictionaries.end(),
        [](const DRW_Dictionary& dictionary) {
            return dictionary.handle == 0x72u
                && dictionary.parentHandle == 0xCu
                && dictionary.m_entries.size() == 3u;
        });
    const bool modelerMetadataMatch = importedModeler != nullptr
        && importedModeler->handle != sourceHandle
        && importedModeler->space == (paperSpaceModeler
            ? DRW::PaperSpace : DRW::ModelSpace)
        && importedModeler->m_historyHandle == 0x20Eu
        && importedModeler->m_hasDxfModelerFlag
        && importedModeler->m_dxfModelerFlag
            == sourceModeler->m_dxfModelerFlag
        && importedModeler->m_hasDxfModelerUid
        && importedModeler->m_dxfModelerUid
            == sourceModeler->m_dxfModelerUid;
    bool result = modelerMetadataMatch && neighborLineMatch && schemaMatch
        && classesMatch && exactWire && payloadRecordMatch
        && imported.proxyObjects.size() == 3u
        && imported.rawProxyObjects.size() == 3u && proxyTerminators
        && dictionaryMatch && imported.materials.size() == 3u;
    if (!result) {
        std::cerr << "ACDS projection checks: encoding=" << encoding
                  << " target=" << static_cast<int>(targetVersion)
                  << " read=" << readOk
                  << " modeler=" << (importedModeler != nullptr)
                  << " modelerMetadata=" << modelerMetadataMatch
                  << " modelerShellFlagPresent="
                  << (importedModeler != nullptr
                      && importedModeler->m_hasDxfModelerFlag)
                  << " modelerShellUidPresent="
                  << (importedModeler != nullptr
                      && importedModeler->m_hasDxfModelerUid)
                  << " neighbor=" << neighborLineMatch
                  << " section=" << hasSection
                  << " schema=" << schemaMatch
                  << " classes=" << classesMatch
                  << " exactWire=" << exactWire
                  << " payload=" << payloadRecordMatch
                  << " linkedHandle=" << linkedHandle
                  << " payloadBytes=" << parsedPayload.size()
                  << " proxies=" << imported.proxyObjects.size()
                  << " rawProxies=" << imported.rawProxyObjects.size()
                  << " proxyTerminators=" << proxyTerminators
                  << " dictionary=" << dictionaryMatch
                  << " materials=" << imported.materials.size() << '\n';
    }
    if (result) {
        std::unordered_map<std::uint32_t, const DRW_ProxyObject*> proxies;
        for (const DRW_ProxyObject& value : imported.proxyObjects)
            proxies.emplace(value.handle, &value);
        const auto history = proxies.find(0x20Eu);
        const auto evaluation = proxies.find(0x20Du);
        const auto operation = proxies.find(0x20Cu);
        const auto hasReference = [](const DRW_ProxyObject* value,
                                     int code, std::uint32_t handle) {
            const std::uint8_t handleCode = code == 360 ? 3u : 5u;
            return value != nullptr
                && std::any_of(value->m_objectIdRefs.begin(),
                               value->m_objectIdRefs.end(),
                               [code, handle, handleCode](
                                   const DRW_ProxyObjectIdRef& reference) {
                                   return reference.m_dxfCode == code
                                       && reference.m_handleCode == handleCode
                                       && reference.m_handle == handle;
                               });
        };
        const auto hasPayload = [](const DRW_ProxyObject* value,
                                   std::uint32_t bits, std::uint8_t byte) {
            if (value == nullptr || value->m_objectDataBitSize != bits
                || value->m_objectData.size() != (bits + 7u) / 8u)
                return false;
            for (std::size_t index = 0; index < value->m_objectData.size();
                 ++index) {
                const std::uint8_t expected =
                    (index + 1u == value->m_objectData.size()
                     && (bits & 7u) != 0u)
                        ? static_cast<std::uint8_t>(
                              byte & (0xFFu << (8u - (bits & 7u))))
                        : byte;
                if (value->m_objectData[index] != expected)
                    return false;
            }
            return true;
        };
        if (history == proxies.end() || evaluation == proxies.end()
            || operation == proxies.end()
            || history->second->parentHandle != importedModeler->handle
            || evaluation->second->parentHandle != 0x20Eu
            || operation->second->parentHandle != 0x20Du
            || history->second->m_proxyClassId != 500
            || evaluation->second->m_proxyClassId != 501
            || operation->second->m_proxyClassId != 502
            || !hasReference(history->second, 360, 0x20Du)
            || !hasReference(evaluation->second, 360, 0x20Cu)
            || !hasReference(operation->second, 340, 0x96u)
            || !hasPayload(history->second, 32, 0x0Eu)
            || !hasPayload(evaluation->second, 190, 0x0Du)
            || !hasPayload(operation->second, 558, 0x0Cu)) {
            std::filesystem::remove(output, ec);
            return false;
        }
    }
    if (result && !reverseCallbackCollections && !reverseEntityOrder) {
        // Re-exporting DXF input uses the captured CLASS records, not the
        // DWG DataStorage projection. Exercise that distinct writer branch.
        const std::filesystem::path replay = directory /
            (output.stem().string() + "-replay.dxf");
        std::filesystem::remove(replay, ec);
        dx_iface replayExporter;
        dx_data replayed;
        dx_iface replayImporter;
        const bool replayExported = replayExporter.fileExport(
            replay.string(), targetVersion, pagedPayload ? !binary : binary,
            &imported, false);
        const bool replayImported = replayExported
            && replayImporter.fileImport(replay.string(), &replayed, false);
        if (replayExported && !replayImported) {
            const auto& outcome = replayed.dxfReadOutcome;
            std::cerr << "ACDS projection replay readback failed: target="
                      << static_cast<int>(targetVersion) << " encoding="
                      << (pagedPayload ? (binary ? "ascii" : "binary")
                                       : encoding)
                      << " error=" << static_cast<int>(outcome.error);
            if (outcome.diagnosticAvailable) {
                std::cerr << " diagnostic=" << outcome.diagnostic.code
                          << " phase=" << static_cast<int>(outcome.diagnostic.phase)
                          << " message=" << outcome.diagnostic.message;
            }
            std::cerr << '\n';
            if (!binary && !reverseCallbackCollections
                && !reverseEntityOrder && !reassignedClassIds
                && !paperSpaceModeler && targetVersion == DRW::AC1027)
                printLocalDxfHeaderFailure(replay);
        }
        result = replayExported && replayImported
            && replayed.dxfClasses.size() == imported.dxfClasses.size()
            && replayed.rawProxyObjects.size() == 3u
            && replayed.rawDxfSections.size() == 1u
            && exactPagedWire(replayed.rawDxfSections.front());
        if (result) {
            for (std::size_t index = 0; index < imported.dxfClasses.size();
                 ++index) {
                const DRW_Class& before = imported.dxfClasses[index];
                const DRW_Class& after = replayed.dxfClasses[index];
                // The standard dictionary-with-default class is emitted
                // with ACDB prefix and accepted by the reader without it.
                const bool dictionaryWithDefaultAlias =
                    before.recName == "ACDBDICTIONARYWDFLT"
                    && after.recName == "DICTIONARYWDFLT";
                if ((before.recName != after.recName
                     && !dictionaryWithDefaultAlias)
                    || before.className != after.className
                    || before.instanceCount != after.instanceCount
                    || before.wasaProxyFlag != after.wasaProxyFlag) {
                    result = false;
                    break;
                }
            }
        }
        if (result) {
            const DRW_ModelerGeometry* replayedModeler = nullptr;
            for (const DRW_Entity* entity : replayed.mBlock->ent) {
                if (entity != nullptr && entity->eType == DRW::E3DSOLID) {
                    replayedModeler =
                        static_cast<const DRW_ModelerGeometry*>(entity);
                    break;
                }
            }
            std::string replayedKey;
            std::vector<std::uint8_t> replayedPayload;
            char replayedExpectedHandle[9] = {};
            if (replayedModeler != nullptr) {
                std::snprintf(replayedExpectedHandle,
                              sizeof(replayedExpectedHandle), "%X",
                              replayedModeler->handle);
            }
            result = replayedModeler != nullptr
                && replayedModeler->m_historyHandle == 0x20Eu
                && findAcdsRecordPayload(replayed.rawDxfSections.front(),
                                         "ASM_Data", replayedKey,
                                         replayedPayload)
                && replayedKey == replayedExpectedHandle
                && replayedPayload == payload;
        }
        if (!keepOutput || !result)
            std::filesystem::remove(replay, ec);
    }
    if (!keepOutput || !result)
        std::filesystem::remove(output, ec);
    return result;
}

bool runDxfAcdsBlockModelerProjection(
    bool binary, const std::filesystem::path& directory, bool keepOutputs) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output = directory /
        ("libdxfrw-ac1027-acds-block-modeler-" + encoding + ".dxf");
    const std::filesystem::path replay = directory /
        ("libdxfrw-ac1027-acds-block-modeler-replay-" + encoding + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);
    std::filesystem::remove(replay, ec);

    constexpr std::uint32_t sourceModelerHandle = 0xFC20u;
    constexpr std::uint32_t sourceRegionHandle = 0xFC10u;
    constexpr std::uint32_t sourceBlockRecordHandle = 0xFC30u;
    constexpr std::uint32_t sourceBlockHandle = 0xFC31u;
    constexpr std::uint32_t sourceOuterBlockRecordHandle = 0xFC32u;
    constexpr std::uint32_t sourceOuterBlockHandle = 0xFC33u;
    const std::string blockName = "LOCAL_ACDS_MODEL_BLOCK";
    const std::string outerBlockName = "LOCAL_ACDS_OUTER_BLOCK";
    // This locally authored marker payload tests carrier association and
    // owner remapping only; it is not a valid or semantically decoded SAB.
    const std::vector<std::uint8_t> payload = makeLocalSabCarrierToken(0x01u);
    std::vector<std::uint8_t> regionPayload = makeLocalSabCarrierToken(0xA1u);
    regionPayload.resize(256u);
    for (std::size_t index = 32u; index < regionPayload.size(); ++index) {
        regionPayload[index] = static_cast<std::uint8_t>(
            (index * 37u + 0xA1u) & 0xFFu);
    }

    dx_data source;
    DRW_Block_Record sourceBlockRecord;
    sourceBlockRecord.name = blockName;
    sourceBlockRecord.handle = sourceBlockRecordHandle;
    source.blockRecords.push_back(sourceBlockRecord);

    auto* sourceBlock = new dx_ifaceBlock;
    sourceBlock->name = blockName;
    sourceBlock->handle = sourceBlockHandle;
    sourceBlock->parentHandle = sourceBlockRecordHandle;
    sourceBlock->basePoint = DRW_Coord(3.0, -2.0, 5.0);
    source.blocks.push_back(sourceBlock);

    DRW_Block_Record sourceOuterBlockRecord;
    sourceOuterBlockRecord.name = outerBlockName;
    sourceOuterBlockRecord.handle = sourceOuterBlockRecordHandle;
    source.blockRecords.push_back(sourceOuterBlockRecord);

    auto* sourceOuterBlock = new dx_ifaceBlock;
    sourceOuterBlock->name = outerBlockName;
    sourceOuterBlock->handle = sourceOuterBlockHandle;
    sourceOuterBlock->parentHandle = sourceOuterBlockRecordHandle;
    sourceOuterBlock->basePoint = DRW_Coord(-4.0, 1.0, 0.0);
    source.blocks.push_back(sourceOuterBlock);

    DRW_ModelerGeometry* sourceModeler = addLocalAcdsDataStorageModeler(
        source, sourceModelerHandle, payload);
    source.mBlock->ent.remove(sourceModeler);
    sourceModeler->parentHandle = sourceBlockRecordHandle;
    sourceBlock->ent.push_back(sourceModeler);

    DRW_ModelerGeometry* sourceRegion = addLocalAcdsDataStorageModeler(
        source, sourceRegionHandle, regionPayload, DRW::REGION, false);
    source.mBlock->ent.remove(sourceRegion);
    sourceRegion->parentHandle = sourceBlockRecordHandle;
    sourceBlock->ent.push_back(sourceRegion);

    // Keep one qualified section but make its record order differ from the
    // modeler entity order. Association must follow each owner's handle, not
    // the incidental order of either vector.
    if (source.dataStorageSections.size() != 2u
        || source.dataStorageSections.front().records.size() != 1u
        || source.dataStorageSections.back().records.size() != 1u) {
        return false;
    }
    DRW_DataStorageRecord regionRecord = std::move(
        source.dataStorageSections.back().records.front());
    source.dataStorageSections.pop_back();
    source.dataStorageSections.front().records.insert(
        source.dataStorageSections.front().records.begin(),
        std::move(regionRecord));

    // The outer definition deliberately mixes ordinary geometry with a
    // nested reference to the modeler-only inner definition. Two modelspace
    // INSERTs then share that outer definition through different transforms.
    auto* nestedInsert = new DRW_Insert();
    nestedInsert->name = blockName;
    nestedInsert->basePoint = DRW_Coord(7.0, -1.0, 3.0);
    nestedInsert->xscale = 1.25;
    nestedInsert->yscale = 0.75;
    nestedInsert->zscale = 2.0;
    nestedInsert->angle = -0.25;
    nestedInsert->parentHandle = sourceOuterBlockRecordHandle;
    sourceOuterBlock->ent.push_back(nestedInsert);

    auto* blockLine = new DRW_Line();
    blockLine->basePoint = DRW_Coord(-2.0, 4.0, 1.0);
    blockLine->secPoint = DRW_Coord(3.0, 8.0, -1.0);
    blockLine->parentHandle = sourceOuterBlockRecordHandle;
    sourceOuterBlock->ent.push_back(blockLine);

    auto* line = new DRW_Line();
    line->basePoint = DRW_Coord(1.0, 2.0, 3.0);
    line->secPoint = DRW_Coord(4.0, 5.0, 6.0);
    source.mBlock->ent.push_back(line);
    auto* firstInsert = new DRW_Insert();
    firstInsert->name = outerBlockName;
    firstInsert->basePoint = DRW_Coord(11.0, 13.0, 17.0);
    firstInsert->xscale = 2.0;
    firstInsert->yscale = 3.0;
    firstInsert->zscale = 4.0;
    firstInsert->angle = 0.5;
    source.mBlock->ent.push_back(firstInsert);

    auto* secondInsert = new DRW_Insert();
    secondInsert->name = outerBlockName;
    secondInsert->basePoint = DRW_Coord(-19.0, 23.0, 29.0);
    secondInsert->xscale = 0.5;
    secondInsert->yscale = 1.5;
    secondInsert->zscale = 2.5;
    secondInsert->angle = -0.75;
    source.mBlock->ent.push_back(secondInsert);

    const auto hasHistoryProxyClosure = [](
        const dx_data& data, const DRW_ModelerGeometry& solid) {
        if (data.proxyObjects.size() != 3u
            || data.rawProxyObjects.size() != 3u) {
            return false;
        }

        const auto findUniqueProxy = [&data](std::uint32_t handle)
            -> const DRW_ProxyObject* {
            const DRW_ProxyObject* found = nullptr;
            for (const DRW_ProxyObject& proxy : data.proxyObjects) {
                if (proxy.handle != handle)
                    continue;
                if (found != nullptr)
                    return nullptr;
                found = &proxy;
            }
            return found;
        };
        const DRW_ProxyObject* history = findUniqueProxy(0x20Eu);
        const DRW_ProxyObject* evaluation = findUniqueProxy(0x20Du);
        const DRW_ProxyObject* operation = findUniqueProxy(0x20Cu);
        if (history == nullptr || evaluation == nullptr || operation == nullptr)
            return false;

        const auto hasReference = [](const DRW_ProxyObject& proxy,
                                     int code, std::uint8_t handleCode,
                                     std::uint32_t handle) {
            return std::any_of(
                proxy.m_objectIdRefs.begin(), proxy.m_objectIdRefs.end(),
                [code, handleCode, handle](
                    const DRW_ProxyObjectIdRef& reference) {
                    return reference.m_dxfCode == code
                        && reference.m_handleCode == handleCode
                        && reference.m_handle == handle;
                });
        };
        const auto hasPayload = [](const DRW_ProxyObject& proxy,
                                   std::uint32_t bits, std::uint8_t byte) {
            if (proxy.m_objectDataBitSize != bits
                || proxy.m_objectData.size() != (bits + 7u) / 8u) {
                return false;
            }
            for (std::size_t index = 0; index < proxy.m_objectData.size();
                 ++index) {
                const std::uint8_t expected =
                    index + 1u == proxy.m_objectData.size()
                        && (bits & 7u) != 0u
                        ? static_cast<std::uint8_t>(
                              byte & (0xFFu << (8u - (bits & 7u))))
                        : byte;
                if (proxy.m_objectData[index] != expected)
                    return false;
            }
            return true;
        };

        const std::size_t materialCount = static_cast<std::size_t>(
            std::count_if(data.materials.begin(), data.materials.end(),
                          [](const DRW_Material& material) {
                              return material.handle == 0x96u;
                          }));
        const bool materialOwnerMatches = std::any_of(
            data.materials.begin(), data.materials.end(),
            [](const DRW_Material& material) {
                return material.handle == 0x96u
                    && material.parentHandle == 0x72u
                    && material.m_name == "ByLayer";
            });
        const std::size_t materialDictionaryCount = static_cast<std::size_t>(
            std::count_if(data.dictionaries.begin(), data.dictionaries.end(),
                          [](const DRW_Dictionary& dictionary) {
                              return dictionary.handle == 0x72u;
                          }));
        const bool materialDictionaryMatches = std::any_of(
            data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == 0x72u
                    && dictionary.parentHandle == 0xCu
                    && dictionary.m_entries.size() == 3u
                    && std::count_if(
                           dictionary.m_entries.begin(),
                           dictionary.m_entries.end(),
                           [](const DRW_Dictionary::Entry& entry) {
                               return entry.m_name == "ByLayer"
                                   && entry.m_handle == 0x96u;
                           }) == 1;
            });

        return solid.m_historyHandle == history->handle
            && history->parentHandle == solid.handle
            && evaluation->parentHandle == history->handle
            && operation->parentHandle == evaluation->handle
            && history->m_hasProxyClassId && history->m_proxyClassId == 500
            && evaluation->m_hasProxyClassId
            && evaluation->m_proxyClassId == 501
            && operation->m_hasProxyClassId
            && operation->m_proxyClassId == 502
            && hasReference(*history, 360, 3u, evaluation->handle)
            && hasReference(*evaluation, 360, 3u, operation->handle)
            && hasReference(*operation, 340, 5u, 0x96u)
            && hasPayload(*history, 32u, 0x0Eu)
            && hasPayload(*evaluation, 190u, 0x0Du)
            && hasPayload(*operation, 558u, 0x0Cu)
            && materialCount == 1u && materialOwnerMatches
            && materialDictionaryCount == 1u
            && materialDictionaryMatches;
    };

    const auto hasBlockOwnerClosure = [&payload, &regionPayload, &blockName,
                                       &hasHistoryProxyClosure](
        const dx_data& data) {
        const std::string outerBlockName = "LOCAL_ACDS_OUTER_BLOCK";
        const auto innerBlock = std::find_if(
            data.blocks.begin(), data.blocks.end(),
            [&blockName](const dx_ifaceBlock* candidate) {
                return candidate != nullptr && candidate->name == blockName;
            });
        const auto innerBlockRecord = std::find_if(
            data.blockRecords.begin(), data.blockRecords.end(),
            [&blockName](const DRW_Block_Record& candidate) {
                return candidate.name == blockName;
            });
        const auto outerBlock = std::find_if(
            data.blocks.begin(), data.blocks.end(),
            [&outerBlockName](const dx_ifaceBlock* candidate) {
                return candidate != nullptr
                    && candidate->name == outerBlockName;
            });
        const auto outerBlockRecord = std::find_if(
            data.blockRecords.begin(), data.blockRecords.end(),
            [&outerBlockName](const DRW_Block_Record& candidate) {
                return candidate.name == outerBlockName;
            });
        const std::size_t blockNameCount = static_cast<std::size_t>(
            std::count_if(data.blocks.begin(), data.blocks.end(),
                          [&blockName](const dx_ifaceBlock* candidate) {
                              return candidate != nullptr
                                  && candidate->name == blockName;
                          }));
        const std::size_t recordNameCount = static_cast<std::size_t>(
            std::count_if(data.blockRecords.begin(), data.blockRecords.end(),
                          [&blockName](const DRW_Block_Record& candidate) {
                              return candidate.name == blockName;
                          }));
        const std::size_t outerBlockNameCount = static_cast<std::size_t>(
            std::count_if(data.blocks.begin(), data.blocks.end(),
                          [&outerBlockName](const dx_ifaceBlock* candidate) {
                              return candidate != nullptr
                                  && candidate->name == outerBlockName;
                          }));
        const std::size_t outerRecordNameCount = static_cast<std::size_t>(
            std::count_if(data.blockRecords.begin(), data.blockRecords.end(),
                          [&outerBlockName](const DRW_Block_Record& candidate) {
                              return candidate.name == outerBlockName;
                          }));
        if (innerBlock == data.blocks.end()
            || innerBlockRecord == data.blockRecords.end()
            || outerBlock == data.blocks.end()
            || outerBlockRecord == data.blockRecords.end()
            || blockNameCount != 1u || recordNameCount != 1u
            || outerBlockNameCount != 1u || outerRecordNameCount != 1u
            || (*innerBlock)->ent.size() != 2u
            || (*outerBlock)->ent.size() != 2u
            || (*innerBlock)->parentHandle != innerBlockRecord->handle
            || (*outerBlock)->parentHandle != outerBlockRecord->handle
            || (*innerBlock)->handle == 0 || innerBlockRecord->handle == 0
            || (*outerBlock)->handle == 0 || outerBlockRecord->handle == 0
            || (*innerBlock)->handle == innerBlockRecord->handle
            || (*outerBlock)->handle == outerBlockRecord->handle
            || (*innerBlock)->basePoint.x != 3.0
            || (*innerBlock)->basePoint.y != -2.0
            || (*innerBlock)->basePoint.z != 5.0
            || (*outerBlock)->basePoint.x != -4.0
            || (*outerBlock)->basePoint.y != 1.0
            || (*outerBlock)->basePoint.z != 0.0
            || data.mBlock == nullptr || data.mBlock->ent.size() != 3u
            || data.rawDxfSections.size() != 1u
            || data.rawDxfSections.front().m_name != "ACDSDATA") {
            std::cerr << "ACDS block closure metadata mismatch: blocks="
                      << data.blocks.size() << " blockRecords="
                      << data.blockRecords.size() << " namedBlocks="
                      << blockNameCount << "/" << outerBlockNameCount
                      << " namedRecords=" << recordNameCount << "/"
                      << outerRecordNameCount
                      << " sections=" << data.rawDxfSections.size() << '\n';
            return false;
        }

        const DRW_ModelerGeometry* solid = nullptr;
        const DRW_ModelerGeometry* region = nullptr;
        for (const DRW_Entity* entity : (*innerBlock)->ent) {
            const auto* candidate =
                dynamic_cast<const DRW_ModelerGeometry*>(entity);
            if (candidate == nullptr
                || candidate->parentHandle != innerBlockRecord->handle
                || candidate->handle == 0) {
                return false;
            }
            if (candidate->eType == DRW::E3DSOLID && solid == nullptr)
                solid = candidate;
            else if (candidate->eType == DRW::REGION && region == nullptr)
                region = candidate;
            else
                return false;
        }
        if (solid == nullptr || region == nullptr
            || solid->handle == region->handle
            || solid->m_historyHandle == 0
            || region->m_historyHandle != 0) {
            std::cerr << "ACDS block modeler identity mismatch: solid="
                      << (solid != nullptr)
                      << " region=" << (region != nullptr)
                      << " solidHandle=" << (solid == nullptr ? 0u : solid->handle)
                      << " regionHandle=" << (region == nullptr ? 0u : region->handle)
                      << " solidHistory=" << (solid == nullptr ? 0u
                          : solid->m_historyHandle)
                      << " regionHistory=" << (region == nullptr ? 0u
                          : region->m_historyHandle) << '\n';
            return false;
        }

        const auto ownerKey = [](std::uint32_t handle) {
            char text[9] = {};
            std::snprintf(text, sizeof(text), "%X", handle);
            return std::string(text);
        };
        std::map<std::string, std::vector<std::uint8_t>> expectedPayloads;
        expectedPayloads.emplace(ownerKey(solid->handle), payload);
        expectedPayloads.emplace(ownerKey(region->handle), regionPayload);
        std::vector<LocalAcdsRecordPayload> observedRecords;
        const bool entityOrderMatches =
            (*innerBlock)->ent.front() != nullptr
            && (*innerBlock)->ent.front()->eType == DRW::E3DSOLID
            && (*innerBlock)->ent.back() != nullptr
            && (*innerBlock)->ent.back()->eType == DRW::REGION;
        if (expectedPayloads.size() != 2u
            || !collectAcdsRecordPayloads(data.rawDxfSections.front(),
                                          "ASM_Data", observedRecords)
            || observedRecords.size() != expectedPayloads.size()
            || !entityOrderMatches
            || observedRecords.front().first != ownerKey(region->handle)
            || observedRecords.back().first != ownerKey(solid->handle)) {
            std::cerr << "ACDS block payload record census mismatch: expected=2 observed="
                      << observedRecords.size()
                      << " entityOrder=" << entityOrderMatches
                      << " firstRecord=" << (observedRecords.empty()
                          ? std::string("<none>")
                          : observedRecords.front().first)
                      << " region=" << ownerKey(region->handle)
                      << " lastRecord=" << (observedRecords.empty()
                          ? std::string("<none>")
                          : observedRecords.back().first)
                      << " solid=" << ownerKey(solid->handle) << '\n';
            return false;
        }
        for (const LocalAcdsRecordPayload& record : observedRecords) {
            const auto expected = expectedPayloads.find(record.first);
            if (expected == expectedPayloads.end()
                || expected->second != record.second) {
                std::cerr << "ACDS block payload mapping mismatch: key="
                          << record.first << " bytes=" << record.second.size()
                          << '\n';
                return false;
            }
        }

        const bool historyProxyClosureMatches =
            hasHistoryProxyClosure(data, *solid);
        const bool insertReachesBlock = std::any_of(
            data.mBlock->ent.begin(), data.mBlock->ent.end(),
            [&outerBlockName](const DRW_Entity* entity) {
                const auto* candidate = dynamic_cast<const DRW_Insert*>(entity);
                return candidate != nullptr
                    && candidate->name == outerBlockName
                    && candidate->basePoint.x == 11.0
                    && candidate->basePoint.y == 13.0
                    && candidate->basePoint.z == 17.0
                    && candidate->xscale == 2.0
                    && candidate->yscale == 3.0
                    && candidate->zscale == 4.0
                    && candidate->angle == 0.5;
            });
        const std::size_t outerInsertCount = static_cast<std::size_t>(
            std::count_if(data.mBlock->ent.begin(), data.mBlock->ent.end(),
                          [&outerBlockName](const DRW_Entity* entity) {
                              const auto* candidate =
                                  dynamic_cast<const DRW_Insert*>(entity);
                              return candidate != nullptr
                                  && candidate->name == outerBlockName;
                          }));
        const bool secondInsertReachesSharedBlock = std::any_of(
            data.mBlock->ent.begin(), data.mBlock->ent.end(),
            [&outerBlockName](const DRW_Entity* entity) {
                const auto* candidate = dynamic_cast<const DRW_Insert*>(entity);
                return candidate != nullptr
                    && candidate->name == outerBlockName
                    && candidate->basePoint.x == -19.0
                    && candidate->basePoint.y == 23.0
                    && candidate->basePoint.z == 29.0
                    && candidate->xscale == 0.5
                    && candidate->yscale == 1.5
                    && candidate->zscale == 2.5
                    && candidate->angle == -0.75;
            });
        const bool nestedInsertReachesInnerBlock = std::any_of(
            (*outerBlock)->ent.begin(), (*outerBlock)->ent.end(),
            [&blockName, &outerBlockRecord](const DRW_Entity* entity) {
                const auto* candidate = dynamic_cast<const DRW_Insert*>(entity);
                return candidate != nullptr && candidate->name == blockName
                    && candidate->parentHandle == outerBlockRecord->handle
                    && candidate->basePoint.x == 7.0
                    && candidate->basePoint.y == -1.0
                    && candidate->basePoint.z == 3.0
                    && candidate->xscale == 1.25
                    && candidate->yscale == 0.75
                    && candidate->zscale == 2.0
                    && candidate->angle == -0.25;
            });
        const bool mixedBlockLineSurvives = std::any_of(
            (*outerBlock)->ent.begin(), (*outerBlock)->ent.end(),
            [&outerBlockRecord](const DRW_Entity* entity) {
                const auto* candidate = dynamic_cast<const DRW_Line*>(entity);
                return candidate != nullptr
                    && candidate->parentHandle == outerBlockRecord->handle
                    && candidate->basePoint.x == -2.0
                    && candidate->basePoint.y == 4.0
                    && candidate->basePoint.z == 1.0
                    && candidate->secPoint.x == 3.0
                    && candidate->secPoint.y == 8.0
                    && candidate->secPoint.z == -1.0;
            });
        const bool neighboringLineSurvives = std::any_of(
            data.mBlock->ent.begin(), data.mBlock->ent.end(),
            [](const DRW_Entity* entity) {
                const auto* candidate = dynamic_cast<const DRW_Line*>(entity);
                return candidate != nullptr
                    && candidate->basePoint.x == 1.0
                    && candidate->basePoint.y == 2.0
                    && candidate->basePoint.z == 3.0
                    && candidate->secPoint.x == 4.0
                    && candidate->secPoint.y == 5.0
                    && candidate->secPoint.z == 6.0;
            });
        if (!historyProxyClosureMatches || !insertReachesBlock
            || !secondInsertReachesSharedBlock || outerInsertCount != 2u
            || !nestedInsertReachesInnerBlock || !mixedBlockLineSurvives
            || !neighboringLineSurvives) {
            std::cerr << "ACDS block closure links mismatch: historyProxyClosure="
                      << historyProxyClosureMatches << " insert=" << insertReachesBlock
                      << " sharedInsert=" << secondInsertReachesSharedBlock
                      << " insertCount=" << outerInsertCount
                      << " nestedInsert=" << nestedInsertReachesInnerBlock
                      << " blockLine=" << mixedBlockLineSurvives
                      << " neighborLine=" << neighboringLineSurvives << '\n';
            return false;
        }
        return true;
    };

    dx_iface exporter;
    dx_data imported;
    dx_iface importer;
    const bool exportSucceeded = exporter.fileExport(
        output.string(), DRW::AC1027, binary, &source, false);
    const bool importSucceeded = exportSucceeded
        && importer.fileImport(output.string(), &imported, false);
    bool result = importSucceeded && hasBlockOwnerClosure(imported);
    if (!result) {
        std::cerr << "ACDS block projection failed: encoding=" << encoding
                  << " export=" << exportSucceeded
                  << " import=" << importSucceeded << '\n';
    }

    if (result) {
        dx_iface replayExporter;
        dx_data replayed;
        dx_iface replayImporter;
        const bool replayExported = replayExporter.fileExport(
            replay.string(), DRW::AC1027, binary, &imported, false);
        const bool replayImported = replayExported
            && replayImporter.fileImport(replay.string(), &replayed, false);
        if (replayExported && !replayImported) {
            const auto& outcome = replayed.dxfReadOutcome;
            std::cerr << "ACDS block projection replay readback failed: encoding="
                      << encoding << " error="
                      << static_cast<int>(outcome.error);
            if (outcome.diagnosticAvailable) {
                std::cerr << " diagnostic=" << outcome.diagnostic.code
                          << " phase=" << static_cast<int>(outcome.diagnostic.phase)
                          << " message=" << outcome.diagnostic.message;
            }
            std::cerr << '\n';
        }
        result = replayExported && replayImported
            && hasBlockOwnerClosure(replayed);
    }

    if (!keepOutputs && result) {
        std::filesystem::remove(output, ec);
        std::filesystem::remove(replay, ec);
    }
    return result;
}

enum class LocalAcdsBlockMutation {
    SwappedPayloads,
    MissingBodyRecord,
    DuplicateOwnerRecord,
    ForeignOwnerRecord
};

bool runDxfAcdsBlockMultiBodyRejectsMutation(
    bool binary, const std::filesystem::path& directory,
    LocalAcdsBlockMutation mutation) {
    const char* mutationName = nullptr;
    switch (mutation) {
    case LocalAcdsBlockMutation::SwappedPayloads:
        mutationName = "swapped-payloads";
        break;
    case LocalAcdsBlockMutation::MissingBodyRecord:
        mutationName = "missing-record";
        break;
    case LocalAcdsBlockMutation::DuplicateOwnerRecord:
        mutationName = "duplicate-owner";
        break;
    case LocalAcdsBlockMutation::ForeignOwnerRecord:
        mutationName = "foreign-owner";
        break;
    }
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output = directory /
        (std::string("libdxfrw-ac1027-acds-block-multi-") + mutationName
         + "-" + encoding + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    constexpr std::uint32_t blockRecordHandle = 0xFC30u;
    constexpr std::uint32_t blockHandle = 0xFC31u;
    constexpr std::uint32_t solidHandle = 0xFC20u;
    constexpr std::uint32_t regionHandle = 0xFC10u;
    constexpr std::uint32_t foreignHandle = 0xFC99u;
    const std::vector<std::uint8_t> solidPayload = makeLocalSabCarrierToken(0x11u);
    const std::vector<std::uint8_t> regionPayload = makeLocalSabCarrierToken(0xA1u);

    dx_data source;
    DRW_Block_Record blockRecord;
    blockRecord.name = "LOCAL_ACDS_MULTI_BODY_BLOCK";
    blockRecord.handle = blockRecordHandle;
    source.blockRecords.push_back(blockRecord);
    auto* block = new dx_ifaceBlock;
    block->name = blockRecord.name;
    block->handle = blockHandle;
    block->parentHandle = blockRecordHandle;
    source.blocks.push_back(block);

    DRW_ModelerGeometry* solid = addLocalAcdsDataStorageModeler(
        source, solidHandle, solidPayload);
    source.mBlock->ent.remove(solid);
    solid->parentHandle = blockRecordHandle;
    block->ent.push_back(solid);
    DRW_ModelerGeometry* region = addLocalAcdsDataStorageModeler(
        source, regionHandle, regionPayload, DRW::REGION, false);
    source.mBlock->ent.remove(region);
    region->parentHandle = blockRecordHandle;
    block->ent.push_back(region);

    if (source.dataStorageSections.size() != 2u
        || source.dataStorageSections.front().records.size() != 1u
        || source.dataStorageSections.back().records.size() != 1u) {
        std::filesystem::remove(output, ec);
        return false;
    }
    DRW_DataStorageRecord regionRecord = std::move(
        source.dataStorageSections.back().records.front());
    source.dataStorageSections.pop_back();
    DRW_DataStorageSection& storage = source.dataStorageSections.front();
    storage.records.insert(storage.records.begin(), std::move(regionRecord));
    if (storage.records.size() != 2u || storage.records[0].payload.size()
            != storage.records[1].payload.size()) {
        std::filesystem::remove(output, ec);
        return false;
    }

    switch (mutation) {
    case LocalAcdsBlockMutation::SwappedPayloads:
        std::swap(storage.records[0].payload, storage.records[1].payload);
        break;
    case LocalAcdsBlockMutation::MissingBodyRecord:
        storage.records.pop_back();
        break;
    case LocalAcdsBlockMutation::DuplicateOwnerRecord:
        storage.records[1] = storage.records[0];
        break;
    case LocalAcdsBlockMutation::ForeignOwnerRecord: {
        DRW_DataStorageRecord& record = storage.records[0];
        record.handle = foreignHandle;
        record.handleKey = "FC99";
        break;
    }
    }

    const std::string sentinel =
        "preserve multi-body ACDSDATA mutation destination\n";
    {
        std::ofstream destination(output, std::ios::binary | std::ios::trunc);
        destination << sentinel;
        if (!destination) {
            std::filesystem::remove(output, ec);
            return false;
        }
    }

    dx_iface exporter;
    const bool rejected = !exporter.fileExport(
        output.string(), DRW::AC1027, binary, &source, false);
    std::string retained;
    {
        std::ifstream destination(output, std::ios::binary);
        retained.assign(std::istreambuf_iterator<char>(destination), {});
    }
    std::filesystem::remove(output, ec);
    if (!rejected || retained != sentinel) {
        std::cerr << "ACDS multi-body mutation was not refused transactionally: "
                  << mutationName << " encoding=" << encoding
                  << " rejected=" << rejected
                  << " destinationPreserved=" << (retained == sentinel)
                  << '\n';
        return false;
    }
    return true;
}

bool runDxfAcdsBlockModelerRejectsOrphanAssociation(
    bool binary, const std::filesystem::path& directory) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output = directory /
        ("libdxfrw-ac1027-acds-block-orphan-" + encoding + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    constexpr std::uint32_t modelerHandle = 0xFC20u;
    constexpr std::uint32_t blockRecordHandle = 0xFC30u;
    constexpr std::uint32_t blockHandle = 0xFC31u;
    constexpr std::uint32_t orphanHandle = 0xFC99u;
    const std::string blockName = "LOCAL_ACDS_ORPHAN_MODEL_BLOCK";
    const std::vector<std::uint8_t> payload = makeLocalSabCarrierToken(0x01u);

    dx_data source;
    DRW_Block_Record blockRecord;
    blockRecord.name = blockName;
    blockRecord.handle = blockRecordHandle;
    source.blockRecords.push_back(blockRecord);
    auto* block = new dx_ifaceBlock;
    block->name = blockName;
    block->handle = blockHandle;
    block->parentHandle = blockRecordHandle;
    source.blocks.push_back(block);

    DRW_ModelerGeometry* modeler = addLocalAcdsDataStorageModeler(
        source, modelerHandle, payload);
    source.mBlock->ent.remove(modeler);
    modeler->parentHandle = blockRecordHandle;
    block->ent.push_back(modeler);
    if (source.dataStorageSections.size() != 1u
        || source.dataStorageSections.front().records.size() != 1u) {
        std::filesystem::remove(output, ec);
        return false;
    }
    DRW_DataStorageRecord& record =
        source.dataStorageSections.front().records.front();
    record.handle = orphanHandle;
    record.handleKey = "FC99";

    const std::string sentinel = "preserve orphan ACDSDATA destination\n";
    {
        std::ofstream destination(output, std::ios::binary | std::ios::trunc);
        destination << sentinel;
        if (!destination) {
            std::filesystem::remove(output, ec);
            return false;
        }
    }

    dx_iface exporter;
    const bool rejected = !exporter.fileExport(
        output.string(), DRW::AC1027, binary, &source, false);
    std::string retained;
    {
        std::ifstream destination(output, std::ios::binary);
        retained.assign(std::istreambuf_iterator<char>(destination), {});
    }
    std::filesystem::remove(output, ec);
    return rejected && retained == sentinel;
}

bool runDxfAcdsBlockModelerRejectsMismatchedOwner(
    bool binary, const std::filesystem::path& directory,
    bool modelSpaceOwner = false,
    DRW::ETYPE modelerType = DRW::E3DSOLID) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output = directory /
        ("libdxfrw-ac1027-acds-block-owner-mismatch-" + encoding
         + (modelSpaceOwner ? "-modelspace" : "")
         + (modelerType == DRW::REGION ? "-region" : "") + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    constexpr std::uint32_t modelerHandle = 0xFC20u;
    constexpr std::uint32_t blockRecordHandle = 0xFC30u;
    constexpr std::uint32_t blockHandle = 0xFC31u;
    constexpr std::uint32_t wrongBlockRecordHandle = 0xFC32u;
    constexpr std::uint32_t wrongBlockHandle = 0xFC33u;
    const std::string blockName = "LOCAL_ACDS_OWNER_MODEL_BLOCK";
    const std::string wrongBlockName = "LOCAL_ACDS_DIFFERENT_OWNER_BLOCK";
    const std::vector<std::uint8_t> payload = makeLocalSabCarrierToken(0x01u);

    dx_data source;
    DRW_Block_Record blockRecord;
    blockRecord.name = blockName;
    blockRecord.handle = blockRecordHandle;
    source.blockRecords.push_back(blockRecord);
    auto* block = new dx_ifaceBlock;
    block->name = blockName;
    block->handle = blockHandle;
    block->parentHandle = blockRecordHandle;
    source.blocks.push_back(block);

    DRW_Block_Record wrongBlockRecord;
    wrongBlockRecord.name = wrongBlockName;
    wrongBlockRecord.handle = wrongBlockRecordHandle;
    source.blockRecords.push_back(wrongBlockRecord);
    auto* wrongBlock = new dx_ifaceBlock;
    wrongBlock->name = wrongBlockName;
    wrongBlock->handle = wrongBlockHandle;
    wrongBlock->parentHandle = wrongBlockRecordHandle;
    source.blocks.push_back(wrongBlock);

    DRW_ModelerGeometry* modeler = addLocalAcdsDataStorageModeler(
        source, modelerHandle, payload, modelerType,
        modelerType != DRW::REGION);
    if (modelSpaceOwner) {
        // The ACDSDATA key/payload still correctly names this modeler, but
        // its explicit 330 owner names a user block, not modelspace.
        modeler->space = DRW::ModelSpace;
        modeler->parentHandle = wrongBlockRecordHandle;
    } else {
        source.mBlock->ent.remove(modeler);
        // The ACDSDATA key/payload still correctly names this modeler, but
        // its explicit 330 owner contradicts its physical BLOCK container.
        modeler->parentHandle = wrongBlockRecordHandle;
        block->ent.push_back(modeler);
    }

    const std::string sentinel =
        "preserve mismatched AcDs modeler owner destination\n";
    {
        std::ofstream destination(output, std::ios::binary | std::ios::trunc);
        destination << sentinel;
        if (!destination) {
            std::filesystem::remove(output, ec);
            return false;
        }
    }

    dx_iface exporter;
    const bool rejected = !exporter.fileExport(
        output.string(), DRW::AC1027, binary, &source, false);
    std::string retained;
    {
        std::ifstream destination(output, std::ios::binary);
        retained.assign(std::istreambuf_iterator<char>(destination), {});
    }
    std::filesystem::remove(output, ec);
    return rejected && retained == sentinel;
}

bool runDxfAcdsRegionWithoutHistoryProjection(
    bool binary, const std::filesystem::path& directory, bool keepOutputs) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output = directory /
        ("libdxfrw-ac1027-acds-region-no-history-" + encoding + ".dxf");
    const std::filesystem::path replay = directory /
        ("libdxfrw-ac1027-acds-region-no-history-replay-" + encoding
         + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);
    std::filesystem::remove(replay, ec);

    constexpr std::uint32_t sourceHandle = 0xFC20u;
    // Deliberately opaque marker bytes: this regression checks the REGION /
    // ACDSDATA transport and owner key only, not ACIS validity or geometry.
    const std::vector<std::uint8_t> payload = makeLocalSabCarrierToken(0x01u);
    dx_data source;
    DRW_ModelerGeometry* sourceRegion = addLocalAcdsDataStorageModeler(
        source, sourceHandle, payload, DRW::REGION, false);

    const auto hasExpectedRegionAndStorage = [&payload](const dx_data& data) {
        if (data.mBlock == nullptr || data.rawDxfSections.size() != 1u
            || data.rawDxfSections.front().m_name != "ACDSDATA"
            || !hasExpectedAcdsSchemaDefinitions(
                data.rawDxfSections.front())
            || !data.proxyObjects.empty() || !data.rawProxyObjects.empty()
            || !data.acshHistoryObjects.empty()
            || !data.evaluationGraphs.empty()) {
            std::cerr << "REGION ACDSDATA structure mismatch: block="
                      << (data.mBlock != nullptr) << " sections="
                      << data.rawDxfSections.size() << " proxy="
                      << data.proxyObjects.size() << '/'
                      << data.rawProxyObjects.size() << " history="
                      << data.acshHistoryObjects.size() << " graphs="
                      << data.evaluationGraphs.size() << '\n';
            return false;
        }

        const DRW_ModelerGeometry* region = nullptr;
        std::size_t regionCount = 0u;
        std::size_t solidCount = 0u;
        for (const DRW_Entity* entity : data.mBlock->ent) {
            if (entity == nullptr)
                continue;
            if (entity->eType == DRW::REGION) {
                ++regionCount;
                region = static_cast<const DRW_ModelerGeometry*>(entity);
            } else if (entity->eType == DRW::E3DSOLID) {
                ++solidCount;
            }
        }
        if (regionCount != 1u || solidCount != 0u || region == nullptr
            || region->handle == 0u || region->m_historyHandle != 0u) {
            std::cerr << "REGION ACDSDATA entity mismatch: regions="
                      << regionCount << " solids=" << solidCount
                      << " handle=" << (region == nullptr ? 0u
                                                           : region->handle)
                      << " history=" << (region == nullptr ? 0u
                                                            : region->m_historyHandle)
                      << '\n';
            return false;
        }

        char expectedHandle[9] = {};
        std::snprintf(expectedHandle, sizeof(expectedHandle), "%X",
                      region->handle);
        std::string linkedHandle;
        std::vector<std::uint8_t> parsedPayload;
        const bool recordMatches = findAcdsRecordPayload(
            data.rawDxfSections.front(), "ASM_Data", linkedHandle,
            parsedPayload)
            && linkedHandle == expectedHandle && parsedPayload == payload;
        if (!recordMatches) {
            std::cerr << "REGION ACDSDATA record mismatch: expected owner="
                      << expectedHandle << " actual owner=" << linkedHandle
                      << " bytes=" << parsedPayload.size() << '\n';
        }
        return recordMatches;
    };

    dx_iface exporter;
    dx_data imported;
    dx_iface importer;
    const bool exportOk = exporter.fileExport(output.string(), DRW::AC1027,
                                              binary, &source, false);
    const bool importOk = exportOk
        && importer.fileImport(output.string(), &imported, false);
    bool result = importOk && hasExpectedRegionAndStorage(imported);
    if (!result) {
        std::cerr << "REGION ACDSDATA first pass failed: export=" << exportOk
                  << " import=" << importOk << '\n';
    }

    // Re-exporting imported DXF exercises the separate DXF ACDSDATA replay
    // path, including the REGION handle-to-record owner mapping.
    if (result) {
        dx_iface replayExporter;
        dx_data replayed;
        dx_iface replayImporter;
        result = replayExporter.fileExport(replay.string(), DRW::AC1027,
                                           binary, &imported, false)
            && replayImporter.fileImport(replay.string(), &replayed, false)
            && hasExpectedRegionAndStorage(replayed);
    }

    // Editing only the linked payload would make the entity disagree with
    // its owner-keyed DataStorage record. The writer must refuse rather than
    // emit the stale section or silently drop the changed bytes. DXF import
    // retains ACDSDATA as a raw section, so exercise the source DWG handoff
    // where the typed modeler-to-record link exists.
    const std::filesystem::path handleEdited = directory /
        ("libdxfrw-ac1027-acds-region-handle-edited-" + encoding + ".dxf");
    const std::filesystem::path edited = directory /
        ("libdxfrw-ac1027-acds-region-edited-" + encoding + ".dxf");
    const std::string sentinel = "existing ACDSDATA destination\n";
    if (result && sourceRegion != nullptr) {
        sourceRegion->handle = sourceHandle + 1u;
        {
            std::ofstream outputFile(handleEdited, std::ios::binary);
            outputFile << sentinel;
            result = static_cast<bool>(outputFile);
        }
        if (result) {
            dx_iface editedHandleExporter;
            const bool rejected = !editedHandleExporter.fileExport(
                handleEdited.string(), DRW::AC1027, binary, &source, false);
            std::ifstream input(handleEdited, std::ios::binary);
            const std::string retained(
                (std::istreambuf_iterator<char>(input)), {});
            result = rejected && retained == sentinel;
        }
        sourceRegion->handle = sourceHandle;
    }
    if (result && sourceRegion != nullptr
        && !sourceRegion->dataStorageData.empty()) {
        sourceRegion->dataStorageData.back() ^= 0x01u;
        {
            std::ofstream outputFile(edited, std::ios::binary);
            outputFile << sentinel;
            result = static_cast<bool>(outputFile);
        }
        if (result) {
            dx_iface editedExporter;
            const bool rejected = !editedExporter.fileExport(
                edited.string(), DRW::AC1027, binary, &source, false);
            std::ifstream input(edited, std::ios::binary);
            const std::string retained(
                (std::istreambuf_iterator<char>(input)), {});
            result = rejected && retained == sentinel;
        }
    } else {
        result = false;
    }

    if (!keepOutputs) {
        std::filesystem::remove(output, ec);
        std::filesystem::remove(replay, ec);
        std::filesystem::remove(handleEdited, ec);
        std::filesystem::remove(edited, ec);
    }
    return result;
}

bool runDxfAcdsHistoryClosureRejectsAmbiguity(
    const std::filesystem::path& directory, bool duplicateHistoryProxy) {
    const std::string suffix = duplicateHistoryProxy
        ? "duplicate-proxy" : "duplicate-material-dictionary";
    const std::filesystem::path output = directory /
        ("libdxfrw-ac1027-acds-" + suffix + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);
    const std::vector<std::uint8_t> payload = makeLocalSabCarrierToken(0x01u);
    dx_data source;
    addLocalAcdsDataStorageModeler(source, 0xFC20u, payload);
    if (duplicateHistoryProxy) {
        source.proxyObjects.push_back(source.proxyObjects.front());
    } else {
        DRW_Dictionary duplicate = source.dictionaries.front();
        duplicate.handle = 0x73u;
        source.dictionaries.push_back(std::move(duplicate));
    }

    dx_iface exporter;
    const bool exportOk = exporter.fileExport(
        output.string(), DRW::AC1027, false, &source, false);
    const bool rejectedWithoutPublication = !exportOk
        && !std::filesystem::exists(output);
    std::filesystem::remove(output, ec);
    return rejectedWithoutPublication;
}

bool runDxfAcdsHistoryClosureRejectsMixedClasses(
    const std::filesystem::path& directory) {
    const std::vector<std::uint8_t> payload = makeLocalSabCarrierToken(0x01u);
    for (int mixed = 0; mixed < 2; ++mixed) {
        const std::filesystem::path output = directory /
            (mixed == 0 ? "libdxfrw-acds-mixed-raw-proxy.dxf"
                        : "libdxfrw-acds-mixed-class.dxf");
        std::error_code ec;
        std::filesystem::remove(output, ec);
        dx_data source;
        addLocalAcdsDataStorageModeler(source, 0xFC20u, payload);
        if (mixed == 0)
            source.rawProxyObjects.emplace_back();
        else
            source.dxfClasses.emplace_back();
        dx_iface exporter;
        if (exporter.fileExport(output.string(), DRW::AC1027, false,
                                &source, false)
            || std::filesystem::exists(output)) {
            std::filesystem::remove(output, ec);
            return false;
        }
    }
    return true;
}

bool runDxfAcdsSchemaFingerprintRejectsMismatch(
    const std::filesystem::path& directory) {
    const std::vector<std::uint8_t> payload = makeLocalSabCarrierToken(0x01u);
    for (bool binary : {false, true}) for (int mismatch = 0; mismatch < 6; ++mismatch) {
        const std::filesystem::path output = directory /
            ("libdxfrw-ac1027-acds-schema-mismatch-"
             + std::to_string(mismatch) + (binary ? "-binary.dxf" : "-ascii.dxf"));
        std::error_code ec;
        std::filesystem::remove(output, ec);
        dx_data source;
        auto* modeler = addLocalAcdsDataStorageModeler(source, 0xFC20u, payload);
        DRW_DataStorageSection& storage = source.dataStorageSections.front();
        const DRW_DataStorageSection valid = storage;
        const DRW_ModelerGeometry validModeler = *modeler;
        if (mismatch == 0) {
            storage.schemaPropertyNames[2] = "Unqualified_Property";
        } else if (mismatch == 1) {
            storage.schemas[1].properties[1].type = 14u;
        } else if (mismatch == 2) {
            storage.schemas[0].indexes[0] = 5u;
        } else if (mismatch == 3) {
            modeler->m_hasDxfModelerFlag = false;
        } else if (mismatch == 4) {
            modeler->m_hasDxfModelerUid = false;
        } else {
            modeler->m_dxfModelerUid.clear();
        }

        dx_iface exporter;
        { std::ofstream sentinel(output, std::ios::binary); sentinel << "preserved"; }
        const bool exportOk = exporter.fileExport(
            output.string(), DRW::AC1027, binary, &source, false);
        std::ifstream prior(output, std::ios::binary);
        const std::string previous{std::istreambuf_iterator<char>(prior), {}};
        const bool rejectedWithoutPublication = !exportOk && previous == "preserved";
        prior.close();
        storage = valid;
        *modeler = validModeler;
        const bool repaired = rejectedWithoutPublication && exporter.fileExport(
            output.string(), DRW::AC1027, binary, &source, false);
        dx_data imported;
        dx_iface reader;
        const bool readback = repaired && reader.fileImport(output.string(), &imported, false)
            && imported.rawDxfSections.size() == 1u;
        std::string key;
        std::vector<std::uint8_t> bytes;
        const bool payloadPreserved = readback
            && findAcdsRecordPayload(imported.rawDxfSections.front(), "ASM_Data", key, bytes)
            && bytes == payload;
        std::filesystem::remove(output, ec);
        if (!rejectedWithoutPublication || !payloadPreserved)
            return false;
    }
    return true;
}
}
