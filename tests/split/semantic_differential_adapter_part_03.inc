#line 5125 "tests/semantic_differential_adapter.cpp"
namespace {
template <typename Reader>
bool verifyCleanReadbackObservation(const Reader& reader,
                                    std::string& envelope) {
    envelope = serializeDwgObservationEnvelope(
        reader, "outputReadback", "AC1027");
    if constexpr (HasDwgReadObservations<Reader>::value) {
        const auto observations = reader.getReadObservations();
        return observations.entityParseFailures == 0
            && observations.objectParseFailures == 0
            && static_cast<int>(observations.frames.status) == 2
            && observations.frames.sourceFrames != 0
            && envelope.find("\"availability\":\"available\"")
                != std::string::npos
            && envelope.find("\"phase\":\"outputReadback\"")
                != std::string::npos
            && envelope.find("\"sourceVersion\":\"AC1027\"")
                != std::string::npos
            && envelope.find("\"entityParseFailures\":0")
                != std::string::npos;
    }
    return envelope.find("\"availability\":\"unavailable\"")
            != std::string::npos
        && envelope.find("\"reason\":\"readerApiNotPresent\"")
            != std::string::npos
        && envelope.find("\"sourceVersion\":\"AC1027\"")
            != std::string::npos;
}

bool runCleanDwgReadbackControl() {
    std::error_code error;
    const std::filesystem::path temporaryRoot =
        std::filesystem::temp_directory_path(error);
    if (error)
        return false;
    std::filesystem::path directory;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (unsigned attempt = 0; attempt < 32; ++attempt) {
        directory = temporaryRoot / ("libdxfrw-semantic-clean-readback-"
            + std::to_string(stamp) + "-" + std::to_string(attempt));
        error.clear();
        if (std::filesystem::create_directory(directory, error))
            break;
        if (error && error != std::errc::file_exists)
            return false;
        directory.clear();
    }
    if (directory.empty())
        return false;

    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code cleanupError;
            std::filesystem::remove_all(path, cleanupError);
        }
    } cleanup{directory};

    const std::filesystem::path output = directory / "clean-readback.dwg";
    const std::string outputName = output.string();
    SemanticSink producer("dwgRW", "write");
    dwgRW writer(outputName.c_str());
    producer.configureWrite(&writer);
    if (!writer.write(&producer, DRW::AC1027, true)
        || !producer.writeRecipeSucceeded()) {
        std::cerr << "clean DWG readback control generation failed; error="
                  << static_cast<int>(writer.getError()) << '\n';
        return false;
    }

    SemanticSink consumer("dwgRW", "read");
    dwgRW reader(outputName.c_str());
    if (!reader.read(&consumer, false) || reader.getError() != DRW::BAD_NONE
        || !consumer.diagnostics.empty()) {
        std::cerr << "clean DWG readback failed; error="
                  << static_cast<int>(reader.getError())
                  << ", diagnostics=" << consumer.diagnostics.size() << '\n';
        return false;
    }
    const auto lineCount = static_cast<std::size_t>(std::count_if(
        consumer.records.begin(), consumer.records.end(),
        [](const RecordRow& row) { return row.entity == "LINE"; }));
    std::string observations;
    const bool observationsMatch =
        verifyCleanReadbackObservation(reader, observations);
    if (lineCount != 1
        || !fieldEquals(consumer, "LINE", "start", "{\"x\":1,\"y\":2,\"z\":3}")
        || !fieldEquals(consumer, "LINE", "end", "{\"x\":4,\"y\":5,\"z\":6}")
        || !observationsMatch) {
        std::cerr << "clean DWG readback mismatch; lines=" << lineCount
                  << ", observationsMatch=" << observationsMatch
                  << ", observations=" << observations << '\n';
        return false;
    }
    return true;
}

template <typename Summary>
bool namedObservationIsOne(const Summary& summary,
                           const std::string& expectedName) {
    if (summary.instances != 1 || summary.sourceNames != 1
        || summary.retained != 1 || summary.rows[0].instances != 1
        || summary.rows[0].name.length != expectedName.size()
        || summary.rows[0].name.sourceBytes != expectedName.size())
        return false;
    for (std::size_t i = 0; i < expectedName.size(); ++i) {
        if (summary.rows[0].name.bytes[i]
            != static_cast<std::uint8_t>(expectedName[i]))
            return false;
    }
    return true;
}

template <typename Reader>
bool verifyPartialReadbackObservation(const Reader& reader,
                                      std::string& envelope) {
    envelope = serializeDwgObservationEnvelope(
        reader, "outputReadback", "AC1027");
    if constexpr (HasDwgReadObservations<Reader>::value) {
        const auto observations = reader.getReadObservations();
        return observations.entityParseFailures == 1
            && observations.objectParseFailures == 0
            && static_cast<int>(observations.frames.status) == 3
            && observations.frames.sourceFrames != 0
            && observations.frames.dispositions[5] == 1
            && envelope.find("\"entityParseFailures\":1") != std::string::npos
            && envelope.find("\"status\":\"finalizedPartial\"")
                != std::string::npos;
    }
    return envelope.find("\"availability\":\"unavailable\"")
            != std::string::npos
        && envelope.find("\"reason\":\"readerApiNotPresent\"")
            != std::string::npos
        && envelope.find("\"sourceVersion\":\"AC1027\"")
            != std::string::npos;
}

template <typename Reader>
bool verifyOpaqueReadbackObservation(const Reader& reader,
                                     std::string& envelope) {
    envelope = serializeDwgObservationEnvelope(
        reader, "outputReadback", "AC1027");
    if constexpr (HasDwgReadObservations<Reader>::value) {
        const auto observations = reader.getReadObservations();
        return observations.entityParseFailures == 0
            && observations.objectParseFailures == 0
            && namedObservationIsOne(observations.skippedCustomClasses,
                                     "AcDbSemanticOpaqueTest")
            && namedObservationIsOne(observations.skippedUnsupportedObjects,
                                     "SEMANTIC_OPAQUE_TEST")
            && static_cast<int>(observations.frames.status) == 2
            && observations.frames.sourceFrames != 0
            && observations.frames.dispositions[3]
                == observations.frames.sourceFrames;
    }
    return envelope.find("\"availability\":\"unavailable\"")
            != std::string::npos
        && envelope.find("\"reason\":\"readerApiNotPresent\"")
            != std::string::npos
        && envelope.find("\"sourceVersion\":\"AC1027\"")
            != std::string::npos;
}

bool runPartialDwgReadbackControl() {
    std::error_code error;
    const std::filesystem::path temporaryRoot =
        std::filesystem::temp_directory_path(error);
    if (error)
        return false;
    std::filesystem::path directory;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (unsigned attempt = 0; attempt < 32; ++attempt) {
        directory = temporaryRoot / ("libdxfrw-semantic-partial-readback-"
            + std::to_string(stamp) + "-" + std::to_string(attempt));
        error.clear();
        if (std::filesystem::create_directory(directory, error))
            break;
        if (error && error != std::errc::file_exists)
            return false;
        directory.clear();
    }
    if (directory.empty())
        return false;

    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code cleanupError;
            std::filesystem::remove_all(path, cleanupError);
        }
    } cleanup{directory};

    const std::filesystem::path output = directory / "partial-readback.dwg";
    const std::string outputName = output.string();

    SemanticSink producer("dwgRW", "write");
    producer.enablePartialDwgReadbackControl();
    dwgRW writer(outputName.c_str());
    producer.configureWrite(&writer);
    if (!writer.write(&producer, DRW::AC1027, true)
        || !producer.writeRecipeSucceeded()) {
        std::cerr << "partial DWG readback control generation failed; error="
                  << static_cast<int>(writer.getError())
                  << ", recipe=" << producer.writeRecipeSucceeded() << '\n';
        return false;
    }

    SemanticSink consumer("dwgRW", "read");
    dwgRW reader(outputName.c_str());
    const bool operationSucceeded = reader.read(&consumer, false);
    std::string observations;
    if constexpr (HasDwgReadObservations<dwgRW>::value) {
        if (!operationSucceeded || !consumer.diagnostics.empty()) {
            std::cerr << "standalone partial DWG readback failed; error="
                      << static_cast<int>(reader.getError())
                      << ", diagnostics=" << consumer.diagnostics.size() << '\n';
            return false;
        }
        const std::size_t lines = static_cast<std::size_t>(std::count_if(
            consumer.records.begin(), consumer.records.end(),
            [](const RecordRow& row) { return row.entity == "LINE"; }));
        const std::size_t hatches = static_cast<std::size_t>(std::count_if(
            consumer.records.begin(), consumer.records.end(),
            [](const RecordRow& row) { return row.entity == "HATCH"; }));
        const bool observationsMatch =
            verifyPartialReadbackObservation(reader, observations);
        if (lines != 1 || hatches != 0 || !observationsMatch) {
            std::cerr << "standalone partial DWG readback mismatch; lines="
                      << lines << ", hatches=" << hatches
                      << ", observationsMatch=" << observationsMatch
                      << ", observations=" << observations << '\n';
            return false;
        }
        return true;
    }

    if (!operationSucceeded || reader.getError() != DRW::BAD_NONE
        || !consumer.diagnostics.empty()
        || !verifyPartialReadbackObservation(reader, observations)) {
        std::cerr << "locked-target partial DWG readback disposition changed; "
                  << "operationSucceeded=" << operationSucceeded
                  << ", error=" << static_cast<int>(reader.getError())
                  << ", diagnostics=" << consumer.diagnostics.size()
                  << ", observations=" << observations << '\n';
        return false;
    }
    return true;
}

bool runOpaqueDwgReadbackControl() {
    std::error_code error;
    const std::filesystem::path temporaryRoot =
        std::filesystem::temp_directory_path(error);
    if (error)
        return false;
    std::filesystem::path directory;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (unsigned attempt = 0; attempt < 32; ++attempt) {
        directory = temporaryRoot / ("libdxfrw-semantic-opaque-readback-"
            + std::to_string(stamp) + "-" + std::to_string(attempt));
        error.clear();
        if (std::filesystem::create_directory(directory, error))
            break;
        if (error && error != std::errc::file_exists)
            return false;
        directory.clear();
    }
    if (directory.empty())
        return false;

    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code cleanupError;
            std::filesystem::remove_all(path, cleanupError);
        }
    } cleanup{directory};

    const std::filesystem::path output = directory / "opaque-readback.dwg";
    const std::string outputName = output.string();
    SemanticSink producer("dwgRW", "write");
    producer.enableOpaqueDwgReadbackControl();
    dwgRW writer(outputName.c_str());
    producer.configureWrite(&writer);
    if (!writer.write(&producer, DRW::AC1027, true)
        || !producer.writeRecipeSucceeded()) {
        std::cerr << "opaque DWG readback control generation failed; error="
                  << static_cast<int>(writer.getError()) << '\n';
        return false;
    }

    SemanticSink consumer("dwgRW", "read");
    dwgRW reader(outputName.c_str());
    const bool operationSucceeded = reader.read(&consumer, false);
    std::string observations;
    if (!operationSucceeded || reader.getError() != DRW::BAD_NONE
        || !consumer.diagnostics.empty()) {
        std::cerr << "opaque DWG readback failed; operationSucceeded="
                  << operationSucceeded << ", error="
                  << static_cast<int>(reader.getError())
                  << ", diagnostics=" << consumer.diagnostics.size() << '\n';
        return false;
    }

    const auto lineCount = static_cast<std::size_t>(std::count_if(
        consumer.records.begin(), consumer.records.end(),
        [](const RecordRow& row) { return row.entity == "LINE"; }));
    const RecordRow* opaqueRecord = nullptr;
    std::size_t opaqueRecordCount = 0;
    for (const RecordRow& row : consumer.records) {
        if (row.kind == "unsupported"
            && row.entity == "SEMANTIC_OPAQUE_TEST") {
            opaqueRecord = &row;
            ++opaqueRecordCount;
        }
    }
    const auto hasField = [](const RecordRow* record,
                             const std::string& name,
                             const std::string& expected) {
        if (record == nullptr)
            return false;
        for (const Field& field : record->fields) {
            if (field.name == name)
                return field.value == expected;
        }
        return false;
    };
    std::size_t matchingCarriers = 0;
    const auto hasSourceSuffix = [](const std::string& source,
                                    const std::string& suffix) {
        return source.size() >= suffix.size()
            && source.compare(source.size() - suffix.size(),
                              suffix.size(), suffix) == 0;
    };
    for (const CarrierRow& carrier : consumer.carriers) {
        if (hasSourceSuffix(carrier.source, "/dwgUnsupportedObject")
            && opaqueRecord != nullptr
            && carrier.recordId == opaqueRecord->id && carrier.size != 0)
            ++matchingCarriers;
    }
    std::size_t matchingUnsupportedRows = 0;
    for (const UnsupportedRow& row : consumer.unsupported) {
        if (row.kind == "opaqueObject"
            && hasSourceSuffix(row.source, "/dwg")
            && opaqueRecord != nullptr && row.recordId == opaqueRecord->id
            && row.disposition == "preserved" && !row.carrierId.empty())
            ++matchingUnsupportedRows;
    }
    const bool callbackContract = lineCount == 1
        && fieldEquals(consumer, "LINE", "start", "{\"x\":11,\"y\":12,\"z\":13}")
        && fieldEquals(consumer, "LINE", "end", "{\"x\":21,\"y\":22,\"z\":23}")
        && opaqueRecordCount == 1
        && hasField(opaqueRecord, "handle", jsonString("700"))
        && hasField(opaqueRecord, "isEntity", "false");
    const bool carrierContract = matchingCarriers == 1
        && matchingUnsupportedRows == 1;
    const bool observationsMatch =
        verifyOpaqueReadbackObservation(reader, observations);
    if (!callbackContract || !carrierContract || !observationsMatch) {
        std::cerr << "opaque DWG readback mismatch; lines=" << lineCount
                  << ", opaqueRecords=" << opaqueRecordCount
                  << ", carriers=" << matchingCarriers
                  << ", unsupportedRows=" << matchingUnsupportedRows
                  << ", observationsMatch=" << observationsMatch
                  << ", observations=" << observations << '\n';
        return false;
    }
    return true;
}

template <typename Fail>
int verifySemanticFallbackAndFraming(const Fail& fail) {
#line 5507 "tests/semantic_differential_adapter.cpp"
    // Older consumers implement addInsert but do not override the newer
    // addTable callback. Keep the default TABLE-to-INSERT projection intact,
    // including for a useful but semantically incomplete TABLE prefix.
    SemanticSink legacyTableSink("DRW_Interface", "read");
    DRW_Table partialTable;
    partialTable.handle = 0x715u;
    partialTable.parentHandle = 0x30u;
    partialTable.name = "PARTIAL_TABLE_BLOCK";
    partialTable.basePoint = DRW_Coord{12.0, 34.0, 5.0};
    partialTable.angle = 0.25;
    partialTable.proxyGraphics = {0x41u, 0x00u, 0x42u};
    partialTable.m_hasSemanticContent = true;
    partialTable.m_semanticContentComplete = false;
    DRW_Interface& legacyCallbacks = legacyTableSink;
    legacyCallbacks.DRW_Interface::addTable(partialTable);
    if (legacyTableSink.records.size() != 1u
        || legacyTableSink.callbacks.size() != 1u
        || legacyTableSink.callbacks.front().kind != "addInsert"
        || legacyTableSink.records.front().entity != "INSERT"
        || !fieldEquals(legacyTableSink, "INSERT", "handle", jsonString("715"))
        || !fieldEquals(legacyTableSink, "INSERT", "blockName",
                        jsonString("PARTIAL_TABLE_BLOCK"))
        || !fieldEquals(legacyTableSink, "INSERT", "insertionPoint",
                        "{\"x\":12,\"y\":34,\"z\":5}")
        || legacyTableSink.carriers.size() != 1u
        || legacyTableSink.carriers.front().source.find(
               "/entityProxyGraphics") == std::string::npos
        || legacyTableSink.carriers.front().size != 3u
        || legacyTableSink.carriers.front().disposition != "preserved"
        || legacyTableSink.carriers.front().recordId
            != legacyTableSink.records.front().id)
        return fail(__LINE__);

    // Consumers predating addMesh inherit a wireframe projection through
    // their established addPolyline/addLine callbacks. Preserve WCS
    // coordinates and presentation attributes, deduplicate explicit edges
    // already drawn by face boundaries, skip malformed topology, and avoid
    // copying MESH identity/ownership onto synthesized records.
    DRW_Mesh fallbackMesh;
    fallbackMesh.handle = 0x716u;
    fallbackMesh.parentHandle = 0x30u;
    fallbackMesh.layer = "MESH_FALLBACK";
    fallbackMesh.lineType = "CONTINUOUS";
    fallbackMesh.color = 3;
    fallbackMesh.color24 = 0x123456;
    fallbackMesh.colorName = "fallback-color";
    fallbackMesh.material = 0x123u;
    fallbackMesh.transparency = 0x5A000000;
    fallbackMesh.plotStyle = 0x456u;
    fallbackMesh.shadow = static_cast<DRW::ShadowMode>(3);
    fallbackMesh.lWeight = DRW_LW_Conv::width11;
    fallbackMesh.ltypeScale = 2.5;
    fallbackMesh.visible = false;
    fallbackMesh.space = DRW::PaperSpace;
    fallbackMesh.vertices = {DRW_Coord{1.0, 2.0, 3.0},
                             DRW_Coord{4.0, 5.0, 6.0},
                             DRW_Coord{7.0, 8.0, 9.0},
                             DRW_Coord{10.0, 11.0, 12.0}};
    fallbackMesh.faces = {{2, 0, 1}, {0, 1}, {0, -1, 2}, {0, 1, 4}};
    fallbackMesh.edges = {{0, 1}, {1, 2}, {0, 3}, {3, 0},
                          {-1, 0}, {0, 9}, {0, 0}};
    SemanticSink legacyMeshSink("DRW_Interface", "read");
    legacyMeshSink.exerciseDefaultMeshFallback(fallbackMesh);
    if (legacyMeshSink.meshFallbackPolylines.size() != 1u
        || legacyMeshSink.meshFallbackLines.size() != 1u)
        return fail(__LINE__);
    const DRW_Polyline& fallbackPolyline =
        legacyMeshSink.meshFallbackPolylines.front();
    if (fallbackPolyline.flags != (1 | 8)
        || fallbackPolyline.vertlist.size() != 3u
        || fallbackPolyline.vertlist[0]->basePoint.x != 7.0
        || fallbackPolyline.vertlist[0]->basePoint.y != 8.0
        || fallbackPolyline.vertlist[0]->basePoint.z != 9.0
        || fallbackPolyline.vertlist[1]->basePoint.x != 1.0
        || fallbackPolyline.vertlist[2]->basePoint.z != 6.0
        || fallbackPolyline.vertlist[0]->flags != 32
        || fallbackPolyline.layer != fallbackMesh.layer
        || fallbackPolyline.lineType != fallbackMesh.lineType
        || fallbackPolyline.color != fallbackMesh.color
        || fallbackPolyline.color24 != fallbackMesh.color24
        || fallbackPolyline.colorName != fallbackMesh.colorName
        || fallbackPolyline.material != fallbackMesh.material
        || fallbackPolyline.transparency != fallbackMesh.transparency
        || fallbackPolyline.plotStyle != fallbackMesh.plotStyle
        || fallbackPolyline.shadow != fallbackMesh.shadow
        || fallbackPolyline.lWeight != fallbackMesh.lWeight
        || fallbackPolyline.ltypeScale != fallbackMesh.ltypeScale
        || fallbackPolyline.visible != fallbackMesh.visible
        || fallbackPolyline.space != fallbackMesh.space
        || fallbackPolyline.handle != DRW::NoHandle
        || fallbackPolyline.parentHandle != DRW::NoHandle)
        return fail(__LINE__);
    const DRW_Line& fallbackLine = legacyMeshSink.meshFallbackLines.front();
    if (fallbackLine.basePoint.x != 1.0
        || fallbackLine.basePoint.y != 2.0
        || fallbackLine.basePoint.z != 3.0
        || fallbackLine.secPoint.x != 10.0
        || fallbackLine.secPoint.y != 11.0
        || fallbackLine.secPoint.z != 12.0
        || fallbackLine.layer != fallbackMesh.layer
        || fallbackLine.color != fallbackMesh.color
        || fallbackLine.material != fallbackMesh.material
        || fallbackLine.transparency != fallbackMesh.transparency
        || fallbackLine.plotStyle != fallbackMesh.plotStyle
        || fallbackLine.shadow != fallbackMesh.shadow
        || fallbackLine.handle != DRW::NoHandle
        || fallbackLine.parentHandle != DRW::NoHandle)
        return fail(__LINE__);

    DRW_3Dface fallbackFace;
    fallbackFace.layer = "face-fallback-layer";
    fallbackFace.lineType = "DASHED";
    fallbackFace.color = 5;
    fallbackFace.color24 = 0x2468AC;
    fallbackFace.colorName = "face-fallback-color";
    fallbackFace.material = 0x234u;
    fallbackFace.transparency = 0x44000000;
    fallbackFace.plotStyle = 0x567u;
    fallbackFace.shadow = static_cast<DRW::ShadowMode>(2);
    fallbackFace.lWeight = DRW_LW_Conv::width13;
    fallbackFace.ltypeScale = 1.75;
    fallbackFace.visible = false;
    fallbackFace.space = DRW::PaperSpace;
    fallbackFace.invisibleflag = DRW_3Dface::SecodEdge;
    fallbackFace.basePoint = DRW_Coord{1.0, 2.0, 3.0};
    fallbackFace.secPoint = DRW_Coord{4.0, 5.0, 6.0};
    fallbackFace.thirdPoint = DRW_Coord{7.0, 8.0, 9.0};
    fallbackFace.fourPoint = DRW_Coord{10.0, 11.0, 12.0};
    SemanticSink legacyFaceSink("DRW_Interface", "read");
    legacyFaceSink.exerciseDefault3DFaceFallback(fallbackFace);
    if (legacyFaceSink.faceFallbackLines.size() != 3u)
        return fail(__LINE__);
    const DRW_Line& firstFaceEdge = legacyFaceSink.faceFallbackLines[0];
    const DRW_Line& thirdFaceEdge = legacyFaceSink.faceFallbackLines[1];
    const DRW_Line& fourthFaceEdge = legacyFaceSink.faceFallbackLines[2];
    if (firstFaceEdge.basePoint.x != 1.0
        || firstFaceEdge.basePoint.y != 2.0
        || firstFaceEdge.basePoint.z != 3.0
        || firstFaceEdge.secPoint.x != 4.0
        || firstFaceEdge.secPoint.y != 5.0
        || firstFaceEdge.secPoint.z != 6.0
        || thirdFaceEdge.basePoint.x != 7.0
        || thirdFaceEdge.secPoint.x != 10.0
        || fourthFaceEdge.basePoint.x != 10.0
        || fourthFaceEdge.secPoint.x != 1.0
        || firstFaceEdge.layer != fallbackFace.layer
        || firstFaceEdge.lineType != fallbackFace.lineType
        || firstFaceEdge.color != fallbackFace.color
        || firstFaceEdge.color24 != fallbackFace.color24
        || firstFaceEdge.colorName != fallbackFace.colorName
        || firstFaceEdge.material != fallbackFace.material
        || firstFaceEdge.transparency != fallbackFace.transparency
        || firstFaceEdge.plotStyle != fallbackFace.plotStyle
        || firstFaceEdge.shadow != fallbackFace.shadow
        || firstFaceEdge.lWeight != fallbackFace.lWeight
        || firstFaceEdge.ltypeScale != fallbackFace.ltypeScale
        || firstFaceEdge.visible != fallbackFace.visible
        || firstFaceEdge.space != fallbackFace.space
        || firstFaceEdge.handle != DRW::NoHandle
        || firstFaceEdge.parentHandle != DRW::NoHandle)
        return fail(__LINE__);
    fallbackFace.invisibleflag = DRW_3Dface::NoEdge;
    fallbackFace.fourPoint = fallbackFace.thirdPoint;
    legacyFaceSink.faceFallbackLines.clear();
    legacyFaceSink.exerciseDefault3DFaceFallback(fallbackFace);
    if (legacyFaceSink.faceFallbackLines.size() != 3u)
        return fail(__LINE__);

    // SOLID/TRACE store the last two raw OCS slots in reverse perimeter
    // order. The legacy fallback applies Autodesk's arbitrary-axis OCS basis
    // before delivering WCS line callbacks.
    DRW_Trace fallbackTrace;
    fallbackTrace.layer = "trace-fallback-layer";
    fallbackTrace.lineType = "DASHED";
    fallbackTrace.color = 6;
    fallbackTrace.color24 = 0x13579B;
    fallbackTrace.basePoint = DRW_Coord{1.0, 2.0, 3.0};
    fallbackTrace.secPoint = DRW_Coord{4.0, 5.0, 3.0};
    fallbackTrace.thirdPoint = DRW_Coord{7.0, 8.0, 3.0};
    fallbackTrace.fourPoint = DRW_Coord{10.0, 11.0, 3.0};
    SemanticSink legacyTraceSink("DRW_Interface", "read");
    legacyTraceSink.exerciseDefaultTraceFallback(fallbackTrace);
    if (legacyTraceSink.traceFallbackLines.size() != 4u)
        return fail(__LINE__);
    const auto& traceEdges = legacyTraceSink.traceFallbackLines;
    if (traceEdges[0].basePoint.x != 1.0
        || traceEdges[0].secPoint.x != 4.0
        || traceEdges[1].basePoint.x != 4.0
        || traceEdges[1].secPoint.x != 10.0
        || traceEdges[2].basePoint.x != 10.0
        || traceEdges[2].secPoint.x != 7.0
        || traceEdges[3].basePoint.x != 7.0
        || traceEdges[3].secPoint.x != 1.0
        || traceEdges[0].layer != fallbackTrace.layer
        || traceEdges[0].lineType != fallbackTrace.lineType
        || traceEdges[0].color != fallbackTrace.color
        || traceEdges[0].color24 != fallbackTrace.color24
        || traceEdges[0].handle != DRW::NoHandle
        || traceEdges[0].parentHandle != DRW::NoHandle)
        return fail(__LINE__);

    fallbackTrace.thickness = 2.0;
    legacyTraceSink.traceFallbackLines.clear();
    legacyTraceSink.exerciseDefaultTraceFallback(fallbackTrace);
    if (legacyTraceSink.traceFallbackLines.size() != 12u)
        return fail(__LINE__);
    const auto& thickTraceEdges = legacyTraceSink.traceFallbackLines;
    if (thickTraceEdges[4].basePoint.x != 1.0
        || thickTraceEdges[4].basePoint.z != 5.0
        || thickTraceEdges[4].secPoint.x != 4.0
        || thickTraceEdges[4].secPoint.z != 5.0
        || thickTraceEdges[5].basePoint.x != 1.0
        || thickTraceEdges[5].basePoint.z != 3.0
        || thickTraceEdges[5].secPoint.x != 1.0
        || thickTraceEdges[5].secPoint.z != 5.0
        || thickTraceEdges[4].layer != fallbackTrace.layer
        || thickTraceEdges[4].handle != DRW::NoHandle
        || thickTraceEdges[4].parentHandle != DRW::NoHandle)
        return fail(__LINE__);

    fallbackTrace.thickness = -1.5;
    legacyTraceSink.traceFallbackLines.clear();
    legacyTraceSink.exerciseDefaultTraceFallback(fallbackTrace);
    if (legacyTraceSink.traceFallbackLines.size() != 12u
        || legacyTraceSink.traceFallbackLines[4].basePoint.z != 1.5
        || legacyTraceSink.traceFallbackLines[5].secPoint.z != 1.5)
        return fail(__LINE__);

    fallbackTrace.thickness = std::numeric_limits<double>::infinity();
    legacyTraceSink.traceFallbackLines.clear();
    legacyTraceSink.exerciseDefaultTraceFallback(fallbackTrace);
    if (legacyTraceSink.traceFallbackLines.size() != 4u)
        return fail(__LINE__);

    DRW_Solid fallbackSolid;
    fallbackSolid.basePoint = DRW_Coord{0.0, 0.0, 2.0};
    fallbackSolid.secPoint = DRW_Coord{3.0, 0.0, 2.0};
    fallbackSolid.thirdPoint = DRW_Coord{3.0, 2.0, 2.0};
    fallbackSolid.fourPoint = fallbackSolid.thirdPoint;
    SemanticSink legacySolidSink("DRW_Interface", "read");
    legacySolidSink.exerciseDefaultSolidFallback(fallbackSolid);
    if (legacySolidSink.traceFallbackLines.size() != 3u)
        return fail(__LINE__);
    fallbackSolid.thickness = 1.25;
    legacySolidSink.traceFallbackLines.clear();
    legacySolidSink.exerciseDefaultSolidFallback(fallbackSolid);
    if (legacySolidSink.traceFallbackLines.size() != 9u
        || legacySolidSink.traceFallbackLines[3].basePoint.z != 3.25
        || legacySolidSink.traceFallbackLines[6].basePoint.z != 2.0
        || legacySolidSink.traceFallbackLines[6].secPoint.z != 3.25)
        return fail(__LINE__);

    fallbackTrace.extPoint = DRW_Coord{0.0, 2.0, 0.0};
    fallbackTrace.thickness = 2.0;
    legacyTraceSink.traceFallbackLines.clear();
    legacyTraceSink.exerciseDefaultTraceFallback(fallbackTrace);
    if (legacyTraceSink.traceFallbackLines.size() != 12u
        || legacyTraceSink.traceFallbackLines[0].basePoint.x != -1.0
        || legacyTraceSink.traceFallbackLines[0].basePoint.y != 3.0
        || legacyTraceSink.traceFallbackLines[0].basePoint.z != 2.0
        || legacyTraceSink.traceFallbackLines[0].secPoint.x != -4.0
        || legacyTraceSink.traceFallbackLines[0].secPoint.y != 3.0
        || legacyTraceSink.traceFallbackLines[0].secPoint.z != 5.0
        || legacyTraceSink.traceFallbackLines[4].basePoint.y != 5.0
        || legacyTraceSink.traceFallbackLines[5].basePoint.y != 3.0
        || legacyTraceSink.traceFallbackLines[5].secPoint.y != 5.0)
        return fail(__LINE__);

    fallbackTrace.extPoint = DRW_Coord{0.0, 0.0, 0.0};
    legacyTraceSink.traceFallbackLines.clear();
    legacyTraceSink.exerciseDefaultTraceFallback(fallbackTrace);
    if (!legacyTraceSink.traceFallbackLines.empty())
        return fail(__LINE__);

    SemanticSink dimensionSink("dxfRW", "read");
    DRW_DimAligned dimension;
    dimension.setDefPoint({-3, -4, 8});
    dimension.setTextPoint({2, 3, 4});
    dimension.setClonePoint({1, -2, 4});
    dimension.setExtrusion({0, 1, 0});
    dimensionSink.addDimAlign(&dimension);
    if (!fieldEquals(dimensionSink, "DIMALIGNED", "definitionPointWcs", "{\"x\":-3,\"y\":-4,\"z\":8}")
        || !fieldEquals(dimensionSink, "DIMALIGNED", "textPointOcs", "{\"x\":2,\"y\":3,\"z\":4}")
        || !fieldEquals(dimensionSink, "DIMALIGNED", "clonePointOcs", "{\"x\":1,\"y\":-2,\"z\":4}")
        || !fieldEquals(dimensionSink, "DIMALIGNED", "extrusion", "{\"x\":0,\"y\":1,\"z\":0}"))
        return fail(__LINE__);
    if (sha256("abc") != "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
        return fail(__LINE__);
    if (jsonString("a\n\"b") != "\"a\\n\\\"b\"")
        return fail(__LINE__);
    std::string oneRecord;
    appendLengthFramed(oneRecord, "1:0:a\n2:0:b");
    std::string twoRecords;
    appendLengthFramed(twoRecords, "1:0:a");
    appendLengthFramed(twoRecords, "2:0:b");
    if (oneRecord == twoRecords)
        return fail(__LINE__);
    try {
        (void)number(std::numeric_limits<double>::infinity());
        return fail(__LINE__);
    } catch (const std::domain_error&) {
    }
    const DrawingIdentity dwgIdentity = classifyDrawingPrefix("AC1024payload");
    if (dwgIdentity.format != "dwg" || dwgIdentity.version != "AC1024")
        return fail(__LINE__);
    const DrawingIdentity asciiIdentity = classifyDrawingPrefix(
        "  0\nSECTION\n  2\nHEADER\n  9\n$ACADVER\n  1\nAC1021\n  0\nENDSEC\n");
    if (asciiIdentity.format != "dxf-ascii" || asciiIdentity.version != "AC1021")
        return fail(__LINE__);
    std::string binary("AutoCAD Binary DXF\r\n");
    binary.push_back(static_cast<char>(0x1a));
    binary.push_back('\0');
    binary.push_back(static_cast<char>(9));
    binary.push_back('\0');
    binary.append("$ACADVER");
    binary.push_back('\0');
    binary.push_back(static_cast<char>(1));
    binary.push_back('\0');
    binary.append("AC1027");
    binary.push_back('\0');
    const DrawingIdentity binaryIdentity = classifyDrawingPrefix(binary);
    if (binaryIdentity.format != "dxf-binary" || binaryIdentity.version != "AC1027")
        return fail(__LINE__);
    if (classifyDrawingPrefix("{\"version\":\"AC1024\"}\n").format != "unknown")
        return fail(__LINE__);
    if (classifyDrawingPrefix("AutoCAD Binary DXFAC1024").format != "unknown")
        return fail(__LINE__);
    if (failureStage(static_cast<int>(DRW::BAD_READ_SECTION)) != "section" ||
        failureStage(static_cast<int>(DRW::BAD_CODE_PARSED)) != "parseCode")
        return fail(__LINE__);

    return 0;
}

#line 5495 "tests/semantic_differential_adapter.cpp"
int selfTest() {
    const auto fail = [](int line) {
        std::cerr << "semantic adapter self-test failed at line " << line
                  << '\n';
        return 1;
    };
    if (!runCleanDwgReadbackControl())
        return fail(__LINE__);
    if (!runPartialDwgReadbackControl())
        return fail(__LINE__);
    if (!runOpaqueDwgReadbackControl())
        return fail(__LINE__);
    if (const int result = verifySemanticFallbackAndFraming(fail))
        return result;
#line 5838 "tests/semantic_differential_adapter.cpp"
#ifdef LIBDXFRW_SEMANTIC_3D_CONSUMER_PROBE
    if (!run3DConsumerProbe(false) || !run3DConsumerProbe(true)
        || !runNestedMTextAttributeProbe(false)
        || !runNestedMTextAttributeProbe(true)
        || !runPlaneSurfaceInlinePayloadRefusal(false)
        || !runPlaneSurfaceInlinePayloadRefusal(true)
        || !runModelerCarrierProbe(false) || !runModelerCarrierProbe(true))
        return fail(__LINE__);
#endif

    const auto fieldValue = [](const SemanticSink& sink, const std::string& name) {
        if (sink.records.empty())
            return std::string();
        for (const Field& field : sink.records.front().fields) {
            if (field.name == name)
                return field.value;
        }
        return std::string();
    };
    DRW_Mesh firstMesh;
    firstMesh.vertices.push_back(DRW_Coord{1.0, 2.0, 3.0});
    firstMesh.faces.push_back({0, 0, 0});
    SemanticSink firstMeshSink("dxfRW", "read");
    firstMeshSink.addMesh(firstMesh);
    DRW_Mesh changedMesh = firstMesh;
    changedMesh.vertices[0].z = 4.0;
    SemanticSink changedMeshSink("dxfRW", "read");
    changedMeshSink.addMesh(changedMesh);
    if (fieldValue(firstMeshSink, "vertex.0") == std::string()
        || fieldValue(firstMeshSink, "vertex.0")
            == fieldValue(changedMeshSink, "vertex.0")
        || fieldValue(firstMeshSink, "face.0.vertex.2")
            != "0")
        return fail(__LINE__);

    DRW_Insert insert;
    insert.name = "block";
    insert.basePoint = DRW_Coord{2.0, 3.0, 4.0};
    insert.extPoint = DRW_Coord{0.0, 1.0, 0.0};
    insert.xscale = -2.0;
    auto attribute = std::make_shared<DRW_Attrib>();
    attribute->tag = "TAG";
    attribute->text = "value";
    attribute->basePoint = DRW_Coord{5.0, 6.0, 7.0};
    attribute->extPoint = DRW_Coord{0.0, 0.0, 1.0};
    attribute->attribFlags = 4;
    attribute->m_fieldLength = 12;
    insert.attlist.push_back(attribute);
    SemanticSink insertSink("dxfRW", "read");
    insertSink.addInsert(insert);
    if (fieldValue(insertSink, "insertionPoint") != "{\"x\":2,\"y\":3,\"z\":4}"
        || fieldValue(insertSink, "xScale") != "-2"
        || fieldValue(insertSink, "attribute.0.tag") != jsonString("TAG")
        || fieldValue(insertSink, "attribute.0.extrusion")
            != "{\"x\":0,\"y\":0,\"z\":1}"
        || fieldValue(insertSink, "attribute.0.flags") != "4"
        || fieldValue(insertSink, "attribute.0.fieldLength") != "12")
        return fail(__LINE__);

    DRW_LoftedSurface lofted;
    lofted.rawAcisData = {0x11, 0x22, 0x33};
    const bool hasSurfaceDxfPayloadChunks = setSurfaceDxfPayloadChunk(lofted);
    lofted.dxfReferenceData.emplace_back(90, std::int32_t{3});
    lofted.dxfReferenceData.emplace_back(310,
        std::vector<std::uint8_t>{0x41, 0x42, 0x43});
    SemanticSink loftedSink("dxfRW", "read");
    loftedSink.addSurface(&lofted);
    bool foundLoftedBinaryReference = false;
    for (const CarrierRow& carrier : loftedSink.carriers) {
        if (carrier.source.find("loftDxfReference.1.group310")
                != std::string::npos
            && carrier.size == 3
            && carrier.digest == sha256(lofted.dxfReferenceData[1].binary()->data(), 3))
            foundLoftedBinaryReference = true;
    }
    if (fieldValue(loftedSink, "dxfReferenceData.0.value") != "3"
        || fieldValue(loftedSink, "dxfReferenceData.1.byteCount") != "3"
        || loftedSink.carriers.size() != 2
        || !foundLoftedBinaryReference)
        return fail(__LINE__);
    if ((hasSurfaceDxfPayloadChunks
            && (!fieldEquals(loftedSink, "LOFTEDSURFACE", "dxfAcisChunk.count", "1")
                || !fieldEquals(loftedSink, "LOFTEDSURFACE",
                                "dxfAcisChunk.0.groupCode", "310")
                || !fieldEquals(loftedSink, "LOFTEDSURFACE",
                                "dxfAcisChunk.0.inBounds", "true")))
        || (!hasSurfaceDxfPayloadChunks
            && !hasExcludedField(loftedSink, "dxfAcisChunks")))
        return fail(__LINE__);

    DRW_ModelerGeometry modeler(DRW::E3DSOLID);
    modeler.handle = 0x101u;
    modeler.m_historyHandle = 0x202u;
    modeler.m_rawBytes = {0x41, 0x42, 0x43};
    const std::vector<std::uint8_t> inlineAcisPayload{0x46, 0x47, 0x48};
    const bool hasDwgSourceVersion =
        setModelerDwgSourceVersion(modeler, DRW::AC1024);
    const bool hasDwgAcisPayload =
        setModelerDwgAcisPayload(modeler, inlineAcisPayload);
    const bool hasModelerDxfPayloadChunks =
        setModelerDxfPayloadChunk(modeler);
    DRW_ModelerPayloadRange payloadRange;
    payloadRange.m_offset = 1;
    payloadRange.m_length = 2;
    const bool hasPayloadRangeBitOffset =
        setPayloadRangeBitOffset(payloadRange, 13);
    modeler.m_payloadRanges.push_back(payloadRange);
    modeler.hasDataStorageRecord = true;
    modeler.setHasDataStorageBinaryData(true);
    modeler.dataStorageHandle = 0x123456789u;
    modeler.dataStorageHandleKey = "123456789";
    modeler.dataStorageData = {0x44, 0x45};
    SemanticSink modelerSink("dwgRW", "read");
    modelerSink.addModelerGeometry(modeler);
    bool foundFrameCarrier = false;
    bool foundInlineAcisCarrier = false;
    bool foundDataStorageCarrier = false;
    bool foundHistoryReference = false;
    for (const EdgeRow& edge : modelerSink.edges) {
        if (edge.kind == "historyReference"
            && edge.from == "node:" + modelerSink.records.front().id
            && edge.to == "node:handle:202"
            && graphEdgeDisposition(modelerSink, edge) == "unresolved") {
            foundHistoryReference = true;
        }
    }
    for (const CarrierRow& carrier : modelerSink.carriers) {
        if (carrier.source.find("dwgModelerObjectFrameBody-unclassified-payload")
            != std::string::npos) {
            foundFrameCarrier = carrier.size == modeler.m_rawBytes.size()
                && carrier.digest == sha256(modeler.m_rawBytes.data(),
                                             modeler.m_rawBytes.size());
        } else if (carrier.source.find("dwgModelerInlineAcisPayload")
                   != std::string::npos) {
            foundInlineAcisCarrier = carrier.size == inlineAcisPayload.size()
                && carrier.digest == sha256(inlineAcisPayload.data(),
                                             inlineAcisPayload.size());
        } else if (carrier.source.find("dwgLinkedDataStoragePayload")
                   != std::string::npos) {
            foundDataStorageCarrier = carrier.size == modeler.dataStorageData.size()
                && carrier.digest == sha256(modeler.dataStorageData.data(),
                                             modeler.dataStorageData.size());
        }
    }
    if (fieldValue(modelerSink, "rawByteCarrierKind")
            != jsonString("dwgObjectFrameBody-unclassified-payload")
        || fieldValue(modelerSink, "hasRawBytes") != "true"
        || fieldValue(modelerSink, "rawByteCount") != "3"
        || fieldValue(modelerSink, "hasDataStorageBinaryData") != "true"
        || fieldValue(modelerSink, "hasDataStorageRecord") != "true"
        || fieldValue(modelerSink, "historyHandle") != jsonString("202")
        || fieldValue(modelerSink, "dataStorageByteCount") != "2"
        || fieldValue(modelerSink, "dataStorageHandle") != "4886718345"
        || modelerSink.carriers.size() != (hasDwgAcisPayload ? 3u : 2u)
        || !foundFrameCarrier || foundInlineAcisCarrier != hasDwgAcisPayload
        || !foundDataStorageCarrier || !foundHistoryReference) {
        std::cerr << "modeler semantic self-test mismatch; rawCarrier="
                  << fieldValue(modelerSink, "rawByteCarrierKind")
                  << ", hasRawBytes="
                  << fieldValue(modelerSink, "hasRawBytes")
                  << ", rawByteCount="
                  << fieldValue(modelerSink, "rawByteCount")
                  << ", hasDataStorageRecord="
                  << fieldValue(modelerSink, "hasDataStorageRecord")
                  << ", dataStorageByteCount="
                  << fieldValue(modelerSink, "dataStorageByteCount")
                  << ", dataStorageHandle="
                  << fieldValue(modelerSink, "dataStorageHandle")
                  << ", carriers=" << modelerSink.carriers.size()
                  << ", foundFrame=" << foundFrameCarrier
                  << ", foundInlineAcis=" << foundInlineAcisCarrier
                  << ", expectsInlineAcis=" << hasDwgAcisPayload
                  << ", foundDataStorage=" << foundDataStorageCarrier
                  << ", foundHistoryReference=" << foundHistoryReference << '\n';
        return fail(__LINE__);
    }
    if ((hasDwgSourceVersion
            && !fieldEquals(modelerSink, "MODELER_GEOMETRY", "dwgSourceVersion",
                            std::to_string(static_cast<int>(DRW::AC1024))))
        || (!hasDwgSourceVersion
            && !hasExcludedField(modelerSink, "dwgSourceVersion"))
        || (hasDwgAcisPayload
            && (fieldValue(modelerSink, "hasDwgInlineAcisPayload") != "true"
                || !fieldEquals(modelerSink, "MODELER_GEOMETRY",
                                "dwgInlineAcisByteCount", "3")))
        || (!hasDwgAcisPayload
            && !hasExcludedField(modelerSink, "dwgInlineAcisPayload"))
        || (hasModelerDxfPayloadChunks
            && (!fieldEquals(modelerSink, "MODELER_GEOMETRY",
                             "dxfPayloadChunk.count", "1")
                || !fieldEquals(modelerSink, "MODELER_GEOMETRY",
                                "dxfPayloadChunk.0.groupCode", "310")
                || !fieldEquals(modelerSink, "MODELER_GEOMETRY",
                                "dxfPayloadChunk.0.inBounds", "true")))
        || (!hasModelerDxfPayloadChunks
            && !hasExcludedField(modelerSink, "dxfPayloadChunks"))
        || (hasPayloadRangeBitOffset
            && !fieldEquals(modelerSink, "MODELER_GEOMETRY",
                            "payloadRange.0.bitOffset", "13"))
        || (!hasPayloadRangeBitOffset
            && !hasExcludedField(modelerSink, "payloadRange.0.bitOffset")))
        return fail(__LINE__);
    if ((HasModelerPayloadStatusName<DRW_ModelerGeometry>::value
            && fieldValue(modelerSink, "modelerPayloadStatus")
                != jsonString("carrier-bytes-present"))
        || (!HasModelerPayloadStatusName<DRW_ModelerGeometry>::value
            && !hasExcludedField(modelerSink, "modelerPayloadStatus")))
        return fail(__LINE__);

    // Keep a supported-but-empty optional payload distinct from a capability
    // that this adapter build cannot observe. In particular, empty data must
    // not create a carrier or imply that an ACIS body was present.
    DRW_ModelerGeometry emptyModeler(DRW::E3DSOLID);
    emptyModeler.m_isEmpty = true;
    SemanticSink emptyModelerSink("dwgRW", "read");
    emptyModelerSink.addModelerGeometry(emptyModeler);
    if (fieldValue(emptyModelerSink, "hasRawBytes") != "false"
        || fieldValue(emptyModelerSink, "rawByteCount") != "0"
        || fieldValue(emptyModelerSink, "hasDataStorageBinaryData") != "false"
        || fieldValue(emptyModelerSink, "hasDataStorageRecord") != "false"
        || fieldValue(emptyModelerSink, "dataStorageByteCount") != "0"
        || fieldValue(emptyModelerSink, "payloadRangeCount") != "0"
        || !emptyModelerSink.carriers.empty())
        return fail(__LINE__);

    DRW_ModelerGeometry resolvedModeler(DRW::E3DSOLID);
    resolvedModeler.handle = 0x303u;
    resolvedModeler.m_historyHandle = 0x404u;
    SemanticSink resolvedHistorySink("dxfRW", "read");
    resolvedHistorySink.addModelerGeometry(resolvedModeler);
    DRW_Line capturedHistoryRecord;
    capturedHistoryRecord.handle = 0x404u;
    resolvedHistorySink.addLine(capturedHistoryRecord);
    bool historyTargetResolved = false;
    for (const EdgeRow& edge : resolvedHistorySink.edges) {
        if (edge.kind == "historyReference"
            && edge.to == "node:handle:404"
            && graphEdgeDisposition(resolvedHistorySink, edge) == "resolved") {
            historyTargetResolved = true;
        }
    }
    if (!historyTargetResolved)
        return fail(__LINE__);

    // A zero parent handle is the adapter's null-owner representation: it
    // emits neither ownerHandle nor an owner edge. Nonzero owner edges are
    // resolved only against the complete captured record set, independent of
    // callback order.
    DRW_Line nullOwnerLine;
    nullOwnerLine.handle = 0x505u;
    SemanticSink nullOwnerSink("dxfRW", "read");
    nullOwnerSink.addLine(nullOwnerLine);
    if (!nullOwnerSink.records.front().ownerHandle.empty()
        || std::any_of(nullOwnerSink.edges.begin(), nullOwnerSink.edges.end(),
                       [](const EdgeRow& edge) { return edge.kind == "owner"; }))
        return fail(__LINE__);

    DRW_Line unresolvedOwnerLine;
    unresolvedOwnerLine.handle = 0x606u;
    unresolvedOwnerLine.parentHandle = 0x707u;
    SemanticSink unresolvedOwnerSink("dxfRW", "read");
    unresolvedOwnerSink.addLine(unresolvedOwnerLine);
    bool ownerTargetUnresolved = false;
    for (const EdgeRow& edge : unresolvedOwnerSink.edges) {
        if (edge.kind == "owner" && edge.to == "node:handle:707"
            && graphEdgeDisposition(unresolvedOwnerSink, edge) == "unresolved") {
            ownerTargetUnresolved = true;
        }
    }
    if (!ownerTargetUnresolved)
        return fail(__LINE__);

    DRW_Line resolvedOwnerLine;
    resolvedOwnerLine.handle = 0x808u;
    resolvedOwnerLine.parentHandle = 0x909u;
    SemanticSink resolvedOwnerSink("dxfRW", "read");
    resolvedOwnerSink.addLine(resolvedOwnerLine);
    DRW_Line capturedOwnerRecord;
    capturedOwnerRecord.handle = 0x909u;
    resolvedOwnerSink.addLine(capturedOwnerRecord);
    bool ownerTargetResolved = false;
    for (const EdgeRow& edge : resolvedOwnerSink.edges) {
        if (edge.kind == "owner" && edge.to == "node:handle:909"
            && graphEdgeDisposition(resolvedOwnerSink, edge) == "resolved") {
            ownerTargetResolved = true;
        }
    }
    if (!ownerTargetResolved)
        return fail(__LINE__);

    SemanticSink blockOwnerSink = resolvedOwnerSink;
    for (NodeRow& node : blockOwnerSink.nodes) {
        if (node.id == "node:handle:909")
            node.kind = "block";
    }
    bool blockOwnerTargetResolved = false;
    for (const EdgeRow& edge : blockOwnerSink.edges) {
        if (edge.kind == "owner" && edge.to == "node:handle:909"
            && graphEdgeDisposition(blockOwnerSink, edge) == "resolved") {
            blockOwnerTargetResolved = true;
        }
    }
    if (!blockOwnerTargetResolved)
        return fail(__LINE__);

    if ((hasDwgAcisPayload
            && (fieldValue(emptyModelerSink, "hasDwgInlineAcisPayload") != "false"
                || fieldValue(emptyModelerSink, "dwgInlineAcisByteCount") != "0"))
        || (!hasDwgAcisPayload
            && !hasExcludedField(emptyModelerSink, "dwgInlineAcisPayload"))
        || (hasModelerDxfPayloadChunks
            && !fieldEquals(emptyModelerSink, "MODELER_GEOMETRY",
                            "dxfPayloadChunk.count", "0"))
        || (!hasModelerDxfPayloadChunks
            && !hasExcludedField(emptyModelerSink, "dxfPayloadChunks")))
        return fail(__LINE__);
    if ((HasModelerPayloadStatusName<DRW_ModelerGeometry>::value
            && fieldValue(emptyModelerSink, "modelerPayloadStatus")
                != jsonString("explicitly-empty"))
        || (!HasModelerPayloadStatusName<DRW_ModelerGeometry>::value
            && !hasExcludedField(emptyModelerSink, "modelerPayloadStatus")))
        return fail(__LINE__);

    DRW_ModelerGeometry missingPayloadModeler(DRW::E3DSOLID);
    missingPayloadModeler.m_isEmpty = false;
    missingPayloadModeler.m_hasModelerData = true;
    missingPayloadModeler.m_bodyBitSize = 24;
    missingPayloadModeler.m_objectSize = 3;
    missingPayloadModeler.m_rawBytes = {0x44, 0x57, 0x47};
    SemanticSink missingPayloadSink("dwgRW", "read");
    missingPayloadSink.addModelerGeometry(missingPayloadModeler);
    if ((HasModelerPayloadStatusName<DRW_ModelerGeometry>::value
            && fieldValue(missingPayloadSink, "modelerPayloadStatus")
                != jsonString("expected-but-unavailable"))
        || (!HasModelerPayloadStatusName<DRW_ModelerGeometry>::value
            && !hasExcludedField(missingPayloadSink, "modelerPayloadStatus")))
        return fail(__LINE__);

    SemanticSink failureSink;
    failureSink.addOperationFailure(2, "write", "/output", "write");
    if (failureSink.diagnostics.size() != 1 ||
        failureSink.diagnostics[0].code != "write-error-2" ||
        failureSink.diagnostics[0].path != "/output")
        return fail(__LINE__);
    return 0;
}

} // namespace
