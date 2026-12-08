namespace {
int dispatchLocalRoundTripCommandGroupB3(int argc, char** argv, std::filesystem::path& directory, bool& keepOutputs, bool& localDwgRoundTripOnly) {
    if (argc == 4
        && (std::string(argv[1]) == "--native-historyless-solid-witness"
            || std::string(argv[1]) == "--native-historyless-solid-witness-faults")) {
        return nativeHistorylessSolidWitness(argv[2], argv[3],
            std::string(argv[1]) == "--native-historyless-solid-witness-faults") ? 0 : 1;
    } else if ((argc == 2 || argc == 3)
        && (std::string(argv[1]) == "--native-historyless-solid"
            || std::string(argv[1]) == "--native-historyless-solid-faults"
            || std::string(argv[1]) == "--native-historyless-solid-inline"
            || std::string(argv[1]) == "--native-historyless-solid-inline-faults")) {
        const std::string mode = argv[1];
        std::vector<std::uint8_t> inlineControl;
        if (mode.find("-inline") != std::string::npos) {
            inlineControl.resize(513u, 0x53u);
            const std::string marker = "ACIS BinaryFile";
            std::copy(marker.begin(), marker.end(), inlineControl.begin());
        }
        return nativePagedDataStorageProjection(mode.find("-faults") != std::string::npos,
            argc == 3 ? std::filesystem::path(argv[2]) : std::filesystem::path{},
            DRW::E3DSOLID, inlineControl) ? 0 : 1;
    } else if ((argc == 2 || argc == 3)
        && (std::string(argv[1]) == "--native-paged-datastorage"
            || std::string(argv[1]) == "--native-paged-datastorage-faults")) {
        return nativePagedDataStorageProjection(std::string(argv[1]) == "--native-paged-datastorage-faults",
            argc == 3 ? std::filesystem::path(argv[2]) : std::filesystem::path{}) ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--modeler-acds-blob-faults") {
        bool passed = true;
        for (bool binary : {false, true}) {
            for (unsigned fault = 1u; fault <= 11u; ++fault)
                passed = runDxfAcdsDataStorageProjection(binary, directory, false,
                    false, false, false, false, DRW::AC1032, DRW::AC1032, true, fault) && passed;
        }
        std::cout << "Paged DataStorage atomic refusal/restored readback retries=22: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--modeler-acds-blob-projection") {
        bool passed = true;
        for (DRW::Version sourceVersion : {DRW::AC1027, DRW::AC1032}) {
            for (DRW::Version targetVersion : {DRW::AC1027, DRW::AC1032}) {
                for (bool binary : {false, true}) {
                    const bool cell = runDxfAcdsDataStorageProjection(binary, directory, false,
                        false, false, false, false, targetVersion, sourceVersion, true);
                    if (!cell) std::cerr << "Paged projection source=" << sourceVersion
                        << " target=" << targetVersion << " binary=" << binary << '\n';
                    passed = cell && passed;
                }
            }
        }
        std::cout << "Paged DataStorage same-profile projections=4, cross-profile refusal/retries=4: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--modeler-acds-r2013plus-projection") {
        bool passed = true;
        for (DRW::Version version : {DRW::AC1027, DRW::AC1032}) {
            const bool ascii = runDxfAcdsDataStorageProjection(
                false, directory, false, false, false, false, false,
                version, version);
            const bool binary = runDxfAcdsDataStorageProjection(
                true, directory, false, false, false, false, false,
                version, version);
            passed = ascii && binary && passed;
        }
        std::cout << "R2013+/R2018 DXF ACDSDATA/SAB projection, "
                     "ASCII/Binary: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if ((argc == 2 || argc == 3) && std::string(argv[1]) == "--modeler-dxf-matrix") {
        return runModelerDxfWriterMatrix(argc == 3 ? argv[2] : directory, argc == 3) ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--modeler-body-acds-boundary") {
        const bool passed = runDxfAc1027BodyAcdsProfileRefusal(directory, false)
            && runDxfAc1027BodyAcdsProfileRefusal(directory, true);
        std::cout << "AC1027 BODY AcDs profile refusal: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--modeler-dxf-long-carrier") {
        const std::vector<std::uint8_t> payload = makeLongTextModelerCarrier();
        const bool passed =
            runDxfModelerCarrierRoundTrip(DRW::AC1018, payload,
                                          "text-multichunk-ascii", false)
            && runDxfModelerCarrierRoundTrip(DRW::AC1021, payload,
                                             "text-multichunk-binary", true);
        std::cout << "DXF modeler multi-chunk final-carrier readback: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--modeler-dxf-chunk-boundaries") {
        const bool passed = runDxfModelerTextChunkBoundaryMatrix();
        std::cout << "DXF modeler exact 254/255/256 and 509/510/511-byte "
                     "chunk boundaries, ASCII/Binary: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 4
        && std::string(argv[1]) == "--compare-modeler-dxf-encodings") {
        const bool passed = runDxfModelerBinaryEncodingDiagnostic(
            argv[2], argv[3]);
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--modeler-relative-history-ac1021") {
        const bool passed = runModelerAc1021RelativeHistory();
        std::cout << "AC1021 relative modeler history refusal and retry: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--modeler-sat-v1-extraction") {
        const bool passed = runModelerDwgSatV1Extraction()
            && runModelerAc1021HistoryWidth();
        std::cout << "AC1015/AC1018 SAT-v1 extraction and AC1021 history-width controls: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--modeler-ac1024-acis700-sat") {
        const bool passed = runAc1024Acis700SatDxfRoundTrip();
        std::cout << "AC1024 ACIS 700 SAT 700 ASCII/Binary output/readback: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--hatch-pattern-preservation") {
        const bool passed = runHatchPatternPredicateControls()
            && runDxfHatchPatternPreservation(false, directory, false)
            && runDxfHatchPatternPreservation(true, directory, false);
        std::cout << "HATCH pattern preservation: " << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 3 && (std::string(argv[1]) == "--generate-hatch-pattern"
                         || std::string(argv[1]) == "--generate-hatch-pattern-binary")) {
        return writePatternedHatchFile(argv[2],
                   std::string(argv[1]) == "--generate-hatch-pattern-binary")
            && verifyPatternedHatchFile(argv[2]) ? 0 : 1;
    } else if (argc == 3 && std::string(argv[1]) == "--verify-hatch-pattern") {
        return verifyPatternedHatchFile(argv[2]) ? 0 : 1;
    } else if (argc == 3 && (std::string(argv[1]) == "--generate-mpolygon-metadata"
                      || std::string(argv[1]) == "--generate-mpolygon-metadata-binary")) {
        return writeMPolygonMetadataFile(argv[2],
            std::string(argv[1]) == "--generate-mpolygon-metadata-binary") ? 0 : 1;
    } else if (argc == 3 && std::string(argv[1]) == "--verify-mpolygon-metadata") {
        return verifyMPolygonMetadataFile(argv[2]) ? 0 : 1;
    } else if (argc == 3 && (std::string(argv[1]) == "--generate-mpolygon-header"
                      || std::string(argv[1]) == "--generate-mpolygon-header-binary")) {
        return writeMPolygonHeaderLiteral(argv[2],
            std::string(argv[1]) == "--generate-mpolygon-header-binary") ? 0 : 1;
    } else if (argc == 3 && std::string(argv[1]) == "--verify-mpolygon-header") {
        return verifyMPolygonHeaderFile(argv[2]) ? 0 : 1;
    } else if (argc == 3 && (std::string(argv[1]) == "--generate-arc-dimension-flags"
                      || std::string(argv[1]) == "--generate-arc-dimension-flags-binary")) {
        return writeArcDimensionFlagLiteral(argv[2], std::string(argv[1]) == "--generate-arc-dimension-flags-binary") ? 0 : 1;
    } else if (argc == 3 && std::string(argv[1]) == "--verify-arc-dimension-flags") {
        return verifyArcDimensionFlagFile(argv[2]) ? 0 : 1;
    } else if (argc == 3 && (std::string(argv[1]) == "--generate-dimension-frames"
                      || std::string(argv[1]) == "--generate-dimension-frames-binary")) {
        return writeDimensionFrameLiteral(argv[2], std::string(argv[1]) == "--generate-dimension-frames-binary") ? 0 : 1;
    } else if (argc == 3 && std::string(argv[1]) == "--verify-dimension-frames") {
        return dwgCommonDimensionFlagsMatch()
            && verifyDimensionFrameFile(argv[2], false)
            && verifyDimensionFrameFile(argv[2], true) ? 0 : 1;
    } else if (argc == 3 && (std::string(argv[1]) == "--generate-hatch-tangents"
                      || std::string(argv[1]) == "--generate-hatch-tangents-binary")) {
        return writeHatchTangentLiteral(argv[2],
            std::string(argv[1]) == "--generate-hatch-tangents-binary", 5) ? 0 : 1;
    } else if (argc == 3 && std::string(argv[1]) == "--verify-hatch-tangents") {
        return verifyHatchTangentFile(argv[2], 5) ? 0 : 1;
    } else if (argc == 3
        && std::string(argv[1]) == "--verify-acsh-prefix-sample") {
        const bool passed = runAcshPrefixSampleQualification(argv[2]);
        std::cout << "ACSH pinned-sample prefix qualification: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 3
        && std::string(argv[1]) == "--inspect-acsh-torus-source") {
        const bool passed = inspectAcshTorusSourceProfile(argv[2]);
        std::cout << "ACSH pinned TORUS source profile: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 4
        && std::string(argv[1]) == "--check-acsh-torus-source-projection") {
        const bool inspected = inspectAcshTorusSourceProfile(argv[2]);
        const bool projected = inspected
            && runAcshTorusSourceProjection(argv[2], argv[3]);
        std::cout << "ACSH pinned TORUS selected physical projection: "
                  << (projected ? "PASS" : "FAIL") << '\n';
        return projected ? 0 : 1;
    } else if (argc == 4
        && std::string(argv[1]) == "--verify-dynamicblock-typed-pair") {
        const bool passed = runDynamicBlockTypedDxfPairQualification(
            argv[2], argv[3]);
        std::cout << "dynamic-block typed-DXF pair qualification: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 3 && std::string(argv[1]) == "--keep-dir") {
        directory = argv[2];
        std::filesystem::create_directories(directory);
        keepOutputs = true;
    } else if (argc == 2
        && std::string(argv[1]) == "--local-dwg-roundtrip-only") {
        localDwgRoundTripOnly = true;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-ltype-text-area-contract") {
        const bool passed = runDwgLtypeTextAreaContract(directory, false);
        std::cout << "DWG LTYPE string-area flags and text readback: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc != 1) {
        std::cerr << "usage: " << argv[0]
                  << " [--keep-dir DIRECTORY]"
                     " [--write-dwg-golden-control OUTPUT VERSION]"
                     " [--local-dwg-roundtrip-only]"
                     " [--dwg-ltype-text-area-contract]"
                     " [--header-date-time-publication]"
                     " [--layout-plot-dpi-read-controls]"
                     " [--dwg-eed-size-boundaries]"
                     " [--datastorage-page-boundaries]"
                     " [--raw-modeler-acds-replay]"
                     " [--dxf-ocs-axis-boundary]"
                     " [--spline-fit-only-dxf]"
                     " [--modeler-dxf-matrix [DIRECTORY]]"
                     " [--modeler-acds-r2013plus-projection]"
                     " [--modeler-acds-blob-projection] [--modeler-acds-blob-faults]"
                     " [--native-paged-datastorage[-faults] [EMPTY_DIRECTORY]]"
                     " [--native-historyless-solid[-inline][-faults] [EMPTY_DIRECTORY]]"
                     " [--native-historyless-solid-witness[-faults] SAB_FILE EMPTY_DIRECTORY]"
                     " [--acds-typed-historyless-companion]"
                     " [--acds-typed-torus]"
                     " [--acds-history-reexport-faults [EMPTY_DIRECTORY]]"
                     " [--acds-raw-scalar-wire-controls]"
                     " [--material-raw-scalar-wire-controls] [--acds-strict-material-closure [EMPTY_DIRECTORY]]"
                     " [--acds-record-wire-controls]"
                     " [--modeler-dxf-long-carrier]"
                     " [--modeler-dxf-chunk-boundaries]"
                     " [--compare-modeler-dxf-encodings ASCII BINARY]"
                     " [--modeler-sat-v1-extraction]"
                     " [--modeler-ac1024-acis700-sat]"
                     " [--modeler-block-census]"
                     " [--modeler-block-codec [DIRECTORY]]"
                     " [--dxf-spline-helix-source-identities]"
                     " [--modeler-block-failures [DIRECTORY]]"
                     " [--generate-modeler-blocks[-binary] DXF]"
                     " [--generate-modeler-blocks-missing-target[-binary] DXF]"
                     " [--verify-modeler-blocks DXF]"
                     " [--hatch-references [DIRECTORY]]"
                     " [--hatch-admission]"
                     " [--mpolygon-metadata]"
                     " [--hatch-adapter]"
                     " [--hatch-publication]"
                     " [--hatch-pixel-presence]"
                     " [--hatch-same-data]"
                     " [--hatch-gradient-cmc]"
                     " [--hatch-dwg-spline-weights]"
                     " [--hatch-dwg-boundary-references]"
                     " [--generate-hatch-references[-binary] DXF]"
                     " [--verify-hatch-references DXF]"
                     " [--hatch-pattern-preservation]"
                     " [--polyface-completed-pool]"
                     " [--viewport-group46-isolation]"
                     " [--generate-hatch-pattern[-binary] DXF]"
                     " [--verify-hatch-pattern DXF]"
                     " [--verify-acsh-prefix-sample DWG]"
                     " [--inspect-acsh-torus-source DWG]"
                     " [--check-acsh-torus-source-projection DWG OUTPUT_DIRECTORY]"
                     " [--generate-mpolygon-header[-binary] DXF]"
                     " [--verify-mpolygon-header DXF]"
                     " [--generate-mpolygon-metadata[-binary] DXF]"
                     " [--verify-mpolygon-metadata DXF]"
                     " [--generate-arc-dimension-flags[-binary] DXF]"
                     " [--verify-arc-dimension-flags DXF]"
                     " [--generate-dimension-frames[-binary] DXF]"
                     " [--verify-dimension-frames DXF]"
                     " [--generate-hatch-tangents[-binary] DXF]"
                     " [--verify-hatch-tangents DXF]"
                     " [--verify-dynamicblock-typed-pair DWG DXF]\n";
        return 2;
    }
    return kNoLocalRoundTripCommand;
}

void verifyLocalDwgMalformedRollback(
    const LocalDwgInterface& readIface, DRW::Version version,
    const std::string& suffix, int& failures) {
    expect(!readIface.readMalformedObjectSeen(),
           ("local DWG self-read omits rolled-back malformed object" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedStyleSeen(),
           ("local DWG self-read omits rolled-back malformed MLINESTYLE" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedMLeaderStyleSeen(),
           ("local DWG self-read omits rolled-back malformed MLEADERSTYLE" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedDictionaryVarSeen(),
           ("local DWG self-read omits rolled-back malformed DICTIONARYVAR" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedDictionaryWithDefaultSeen(),
           ("local DWG self-read omits rolled-back malformed DICTIONARYWDFLT" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedSortEntsTableSeen(),
           ("local DWG self-read omits rolled-back malformed SORTENTSTABLE" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedFieldListSeen(),
           ("local DWG self-read omits rolled-back malformed FIELDLIST" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedFieldSeen(),
           ("local DWG self-read omits rolled-back malformed FIELD" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedRasterVariablesSeen(),
           ("local DWG self-read omits rolled-back malformed RASTERVARIABLES" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedWipeoutVariablesSeen(),
           ("local DWG self-read omits rolled-back malformed WIPEOUTVARIABLES" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedVisualStyleSeen(),
           ("local DWG self-read omits rolled-back malformed VISUALSTYLE" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedRenderSettingsSeen(),
           ("local DWG self-read omits rolled-back malformed RENDERSETTINGS" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedRenderEnvironmentSeen(),
           ("local DWG self-read omits rolled-back malformed Environment RENDERSETTINGS" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedRenderGlobalSeen(),
           ("local DWG self-read omits rolled-back malformed Global RENDERSETTINGS" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedRenderEntrySeen(),
           ("local DWG self-read omits rolled-back malformed Entry RENDERSETTINGS" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedRenderRapidSeen(),
           ("local DWG self-read omits rolled-back malformed RapidRT RENDERSETTINGS" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedMaterialSeen(),
           ("local DWG self-read omits rolled-back malformed MATERIAL" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedDbColorSeen(),
           ("local DWG self-read omits rolled-back malformed DBCOLOR" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedLightListSeen(),
           ("local DWG self-read omits rolled-back malformed LIGHTLIST" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedScaleSeen(),
           ("local DWG self-read omits rolled-back malformed SCALE" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedIDBufferSeen(),
           ("local DWG self-read omits rolled-back malformed IDBUFFER" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedLayerIndexSeen(),
           ("local DWG self-read omits rolled-back malformed LAYER_INDEX" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedSpatialIndexSeen(),
           ("local DWG self-read omits rolled-back malformed SPATIAL_INDEX" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedTableStyleSeen(),
           ("local DWG self-read omits rolled-back malformed TABLESTYLE" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedSpatialFilterSeen(),
           ("local DWG self-read omits rolled-back malformed SPATIAL_FILTER" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedGeoDataSeen(),
           ("local DWG self-read omits rolled-back malformed GEODATA" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedPointCloudSeen(),
           ("local DWG self-read omits rolled-back malformed POINTCLOUDDEFINITION" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedPointCloudColorMapSeen(),
           ("local DWG self-read omits rolled-back malformed POINTCLOUDCOLORMAP" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedNavisworksModelDefSeen(),
           ("local DWG self-read omits rolled-back malformed NAVISWORKSMODELDEF" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedSunStudySeen(),
           ("local DWG self-read omits rolled-back malformed SUNSTUDY" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedMotionPathSeen(),
           ("local DWG self-read omits rolled-back malformed MOTIONPATH" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedCurvePathSeen(),
           ("local DWG self-read omits rolled-back malformed CURVEPATH" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedPointPathSeen(),
           ("local DWG self-read omits rolled-back malformed POINTPATH" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedObjectPtrSeen(),
           ("local DWG self-read omits rolled-back malformed OBJECT_PTR" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedPartialViewingIndexSeen(),
           ("local DWG self-read omits rolled-back malformed PARTIAL_VIEWING_INDEX" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedBackgroundSeen(),
           ("local DWG self-read omits rolled-back malformed BACKGROUND" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedSectionSeen(),
           ("local DWG self-read omits rolled-back malformed SECTION" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedTvDevicePropertiesSeen(),
           ("local DWG self-read omits rolled-back malformed TVDEVICEPROPERTIES" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedVxControlSeen(),
           ("local DWG self-read omits rolled-back malformed VXCONTROL" + suffix).c_str(),
           failures);
    expect(!readIface.readMalformedVxTableRecordSeen(),
           ("local DWG self-read omits rolled-back malformed VXTABLERECORD" + suffix).c_str(),
           failures);
    if (readIface.readLineSeen()) {
        const DRW_Line& line = readIface.readLine();
        expect(line.basePoint.x == 1.0 && line.basePoint.y == 2.0
                   && line.basePoint.z == 3.0,
               ("local DWG self-read preserves line start" + suffix).c_str(),
               failures);
        expect(line.secPoint.x == 4.0 && line.secPoint.y == 5.0
                   && line.secPoint.z == 6.0,
               ("local DWG self-read preserves line end" + suffix).c_str(),
               failures);
    }
    }

void runLocalDwgVersionRoundTrips(
    const std::vector<DRW::Version>& versions,
    const std::filesystem::path& directory, bool keepOutputs,
    std::error_code& ec, int& failures) {
    for (const DRW::Version version : versions) {
        DRW_Header headerProbe;
        LocalDwgHeaderProbe headerWriter(&headerProbe, version);
        const std::string suffix =
            " version " + std::to_string(static_cast<int>(version));
        expect(headerWriter.writesNamedObjectRootReference(),
               ("local DWG HEADER names root dictionary with hard ownership"
                + suffix).c_str(), failures);

        const std::filesystem::path output = directory /
            ("libdxfrw-local-roundtrip-" +
             std::to_string(static_cast<int>(version)) + ".dwg");
        std::filesystem::remove(output, ec);

        dwgRW writer(output.string().c_str());
        bool reservedSurfaceRetryHandles = true;
        for (std::uint32_t handle = 0xFB00u; handle <= 0xFB08u; ++handle)
            reservedSurfaceRetryHandles = writer.reserveHandle(handle)
                && reservedSurfaceRetryHandles;
        expect(reservedSurfaceRetryHandles,
               ("local DWG reserves the complete surface retry handle range"
                + suffix).c_str(), failures);
        LocalDwgInterface writeIface(&writer, version);
        const bool writeOk = writer.write(&writeIface, version, true);
        if (!writeOk) {
            const DRW_OperationDiagnostic diagnostic =
                writer.getLastDiagnostic();
            std::cerr << "local DWG writer failure" << suffix
                      << ": " << diagnostic.code << " — "
                      << diagnostic.message << '\n';
        }
        expect(writeOk, ("local DWG writer succeeds" + suffix).c_str(), failures);
        expect(writeIface.wroteLine(),
               ("local DWG writer emitted a line" + suffix).c_str(), failures);
        expect(writeIface.wroteSimpleEntities(),
               ("local DWG writer emitted simple entity set" + suffix).c_str(),
               failures);
        expect(writeIface.wroteAdvancedEntities(),
               ("local DWG writer emitted advanced entity set" + suffix).c_str(),
               failures);
        expect(writeIface.wroteOldPolyline(),
               ("local DWG writer emitted POLYLINE" + suffix).c_str(), failures);
        expect(writeIface.wroteStagingGrowthPolyline(),
               ("local DWG writer emitted 512-vertex POLYLINE" + suffix).c_str(),
               failures);
        const auto& writtenPolylineChains =
            writeIface.writtenPolylineHandleChains();
        expect(writtenPolylineChains.size() == 4u
                   && std::all_of(writtenPolylineChains.cbegin(),
                                  writtenPolylineChains.cend(),
                                  [](const auto& chain) {
                                      return (chain.size() == 4u
                                              || chain.size() == 6u
                                              || chain.size()
                                                  == LocalDwgInterface::kStagingGrowthProbeVertexCount
                                                      + 2u)
                                          && std::all_of(
                                              chain.cbegin(), chain.cend(),
                                              [](std::uint32_t handle) {
                                                  return handle != 0u;
                                              });
                                  }),
               ("scratch DWG records all generated POLYLINE handle chains"
                + suffix).c_str(), failures);
        expect(writeIface.wroteSpline(),
               ("local DWG writer emitted SPLINE" + suffix).c_str(), failures);
        expect(writeIface.wroteHelix(),
               ("local DWG writer emitted HELIX" + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedHelix(),
               ("local DWG writer rejected malformed HELIX transaction" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1018
                   ? writeIface.wroteCamera()
                   : !writeIface.wroteCamera(),
               ("local DWG CAMERA capability gate" + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedCamera(),
               ("local DWG writer rejected malformed CAMERA transaction" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1027
                   ? writeIface.wroteGeoPositionMarker()
                   : !writeIface.wroteGeoPositionMarker(),
               ("local DWG GEOPOSITIONMARKER capability gate" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedGeoPositionMarker(),
               ("local DWG writer rejected malformed GEOPOSITIONMARKER transaction"
                + suffix).c_str(), failures);
        expect(version >= DRW::AC1018
                   ? writeIface.wroteShape()
                   : !writeIface.wroteShape(),
               ("local DWG SHAPE capability gate" + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedShape(),
               ("local DWG writer rejected malformed SHAPE transaction"
                + suffix).c_str(), failures);
        expect(version >= DRW::AC1018
                   ? writeIface.wroteMLine()
                   : !writeIface.wroteMLine(),
               ("local DWG MLINE capability gate" + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedMLine(),
               ("local DWG writer rejected malformed MLINE transaction"
                + suffix).c_str(), failures);
        expect(version >= DRW::AC1021
                   ? writeIface.wroteLight()
                   : !writeIface.wroteLight(),
               ("local DWG LIGHT capability gate" + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedLight(),
               ("local DWG writer rejected malformed LIGHT transaction"
                + suffix).c_str(), failures);
        expect(version >= DRW::AC1018
                   ? writeIface.wroteMesh()
                   : !writeIface.wroteMesh(),
               ("local DWG MESH capability gate" + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedMesh(),
               ("local DWG writer rejected malformed MESH transaction"
                + suffix).c_str(), failures);
        expect(version >= DRW::AC1018
                   ? writeIface.wroteWipeout()
                   : !writeIface.wroteWipeout(),
               ("local DWG WIPEOUT capability gate" + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedWipeout(),
               ("local DWG writer rejected malformed WIPEOUT transaction"
                + suffix).c_str(), failures);
        expect(version >= DRW::AC1018
                   ? writeIface.wroteNavisworksModel()
                   : !writeIface.wroteNavisworksModel(),
               ("local DWG NAVISWORKSMODEL capability gate"
                + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedNavisworksModel(),
               ("local DWG writer rejected malformed NAVISWORKSMODEL transaction"
                + suffix).c_str(), failures);
        expect(version >= DRW::AC1018
                   ? writeIface.wroteUnderlay()
                   : !writeIface.wroteUnderlay(),
               ("local DWG UNDERLAY capability gate" + suffix).c_str(), failures);
        expect(version >= DRW::AC1018
                   ? writeIface.wroteDgnUnderlayEntity()
                   : !writeIface.wroteDgnUnderlayEntity(),
               ("local DWG DGNUNDERLAY capability gate" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1018
                   ? writeIface.wroteDwfUnderlayEntity()
                   : !writeIface.wroteDwfUnderlayEntity(),
               ("local DWG DWFUNDERLAY capability gate" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedUnderlay(),
               ("local DWG writer rejected malformed UNDERLAY transaction"
                + suffix).c_str(), failures);
        expect(version >= DRW::AC1021
                   ? writeIface.wroteSurfaceSet()
                   : !writeIface.wroteSurfaceSet(),
               ("local DWG SURFACE variant capability gate" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedSurface(),
               ("local DWG writer rejected malformed SURFACE transaction"
                + suffix).c_str(), failures);
        expect(version > DRW::AC1018
                   ? writeIface.wrotePointCloud()
                   : !writeIface.wrotePointCloud(),
               ("local DWG POINTCLOUD capability gate" + suffix).c_str(),
               failures);
        expect(version > DRW::AC1024
                   ? writeIface.wrotePointCloudEx()
                   : !writeIface.wrotePointCloudEx(),
               ("local DWG POINTCLOUDEX capability gate" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedPointCloudEntity(),
               ("local DWG writer rejected malformed POINTCLOUD transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedPointCloudEx(),
               ("local DWG writer rejected malformed POINTCLOUDEX transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wroteHatch(),
               ("local DWG writer emitted HATCH" + suffix).c_str(), failures);
        expect(version == DRW::AC1024
                   ? writeIface.wroteVport()
                   : !writeIface.wroteVport(),
               ("local DWG writer retained caller VPORT control" + suffix).c_str(),
               failures);
        expect(writeIface.wroteLeader(),
               ("local DWG writer emitted LEADER" + suffix).c_str(), failures);
        expect(writeIface.wroteTolerance(),
               ("local DWG writer emitted TOLERANCE" + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedTolerance(),
               ("local DWG writer rejected malformed TOLERANCE transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wroteRText(),
               ("local DWG writer emitted RTEXT" + suffix).c_str(), failures);
        expect(writeIface.wroteArcAlignedText(),
               ("local DWG writer emitted ARCALIGNEDTEXT" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedRText(),
               ("local DWG writer rejected malformed RTEXT transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedArcAlignedText(),
               ("local DWG writer rejected malformed ARCALIGNEDTEXT transaction" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1021
                   ? writeIface.wroteDimensionAssociation()
                   : !writeIface.wroteDimensionAssociation(),
               ("local DWG DIMASSOC capability gate" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1021
                   ? writeIface.wroteEvaluationGraph()
                   : !writeIface.wroteEvaluationGraph(),
               ("local DWG EVALUATION_GRAPH capability gate" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1021
                   ? writeIface.rejectedMalformedDimensionAssociation()
                   : true,
               ("local DWG writer rejected malformed DIMASSOC transaction" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1021
                   ? writeIface.rejectedMalformedEvaluationGraph()
                   : true,
               ("local DWG writer rejected malformed EVALUATION_GRAPH transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wroteBlockRepresentationData(),
               ("local DWG writer emitted BLOCKREPRESENTATIONDATA" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedBlockRepresentationData(),
               ("local DWG writer rejected malformed BLOCKREPRESENTATIONDATA transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wroteBlock(),
               ("local DWG writer emitted user block" + suffix).c_str(), failures);
        expect(version == DRW::AC1032
                   ? writeIface.wroteOuterAnnotativeAttdef()
                       && writeIface.outerAnnotativeAttdefSourceHandlePreserved()
                       && writeIface.wroteLineAfterOuterAnnotativeAttdef()
                   : !writeIface.wroteOuterAnnotativeAttdef()
                       && !writeIface.wroteLineAfterOuterAnnotativeAttdef(),
               ("local DWG writer emitted R2018 multiline ATTDEF and following LINE"
                + suffix).c_str(), failures);
        expect(version == DRW::AC1032
                   ? writeIface.outerAnnotativeAppIdRegistered()
                       && writeIface.outerAnnotativeAppIdHandle() != 0u
                   : !writeIface.outerAnnotativeAppIdRegistered(),
               ("local DWG writer registered R2018 outer annotation APPID"
                + suffix).c_str(), failures);
        expect(writeIface.wroteInsert(),
               ("local DWG writer emitted INSERT" + suffix).c_str(), failures);
        expect(writeIface.wroteAttrib(),
               ("local DWG writer emitted ATTRIB/SEQEND" + suffix).c_str(), failures);
        expect(version == DRW::AC1032
                   ? writeIface.outerAnnotativeAttribSourceHandlePreserved()
                   : !writeIface.outerAnnotativeAttribSourceHandlePreserved(),
               ("local DWG writer restored source outer APPID handles"
                + suffix).c_str(), failures);
        expect(writeIface.wroteGroup(),
               ("local DWG writer emitted GROUP object" + suffix).c_str(), failures);
        if (!writeIface.wroteObjectSet())
            writeIface.printObjectSetFailures();
        expect(writeIface.wroteObjectSet(),
               ("local DWG writer emitted object carrier set" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedObject(),
               ("local DWG writer rejected malformed object transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedStyle(),
               ("local DWG writer rejected malformed MLINESTYLE transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedUnmappedMLineStyleCmc(),
               ("local DWG writer refuses unprojected MLINESTYLE CMC without loss"
                + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedMLeaderStyle(),
               ("local DWG writer rejected malformed MLEADERSTYLE transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedDictionaryVar(),
               ("local DWG writer rejected malformed DICTIONARYVAR transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedDictionaryWithDefault(),
               ("local DWG writer rejected malformed DICTIONARYWDFLT transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedSortEntsTable(),
               ("local DWG writer rejected malformed SORTENTSTABLE transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedFieldList(),
               ("local DWG writer rejected malformed FIELDLIST transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedField(),
               ("local DWG writer rejected malformed FIELD transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedRasterVariables(),
               ("local DWG writer rejected malformed RASTERVARIABLES transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rasterDomainRetriesSucceeded(),
               ("local DWG RASTERVARIABLES scalar refusal supports same-writer correction retry" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedWipeoutVariables(),
               ("local DWG writer rejected malformed WIPEOUTVARIABLES transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedVisualStyle(),
               ("local DWG writer rejected malformed VISUALSTYLE transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedRenderSettings(),
               ("local DWG writer rejected malformed RENDERSETTINGS transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedRenderEnvironment(),
               ("local DWG writer rejected malformed Environment RENDERSETTINGS transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedRenderGlobal(),
               ("local DWG writer rejected malformed Global RENDERSETTINGS transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedRenderEntry(),
               ("local DWG writer rejected malformed Entry RENDERSETTINGS transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedRenderRapid(),
               ("local DWG writer rejected malformed RapidRT RENDERSETTINGS transaction" + suffix).c_str(),
               failures);
        expect(version > DRW::AC1018 || writeIface.rejectedMalformedMaterial(),
               ("local DWG MATERIAL malformed check for supported authored profile" + suffix).c_str(),
               failures);
        expect(version == DRW::AC1015
                   ? writeIface.rejectedUnsupportedDbColor()
                   : writeIface.wroteDbColor(),
               ("local DWG DBCOLOR version gate" + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedDbColor(),
               ("local DWG writer rejected malformed DBCOLOR transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedLightList(),
               ("local DWG writer rejected malformed LIGHTLIST transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedScale(),
               ("local DWG writer rejected malformed SCALE transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedIDBuffer(),
               ("local DWG writer rejected malformed IDBUFFER transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedLayerIndex(),
               ("local DWG writer rejected malformed LAYER_INDEX transaction" + suffix).c_str(),
               failures);
        expect(
            writeIface.rejectedMalformedSpatialIndex(),
            ("local DWG writer rejected malformed SPATIAL_INDEX transaction" +
             suffix)
                .c_str(),
               failures);
        const bool r24TableStyleVersion =
            version == DRW::AC1024 || version == DRW::AC1027
            || version == DRW::AC1032;
        expect(version <= DRW::AC1021 || r24TableStyleVersion
                   ? writeIface.wroteTableStyle()
                   : writeIface.rejectedUnsupportedTableStyle(),
               ("local DWG TABLESTYLE capability gate" + suffix).c_str(),
               failures);
        expect(version <= DRW::AC1021 || r24TableStyleVersion
                   ? writeIface.rejectedMalformedTableStyle()
                   : true,
               ("local DWG writer rejected malformed TABLESTYLE transaction" +
                suffix)
                   .c_str(),
               failures);
        expect(r24TableStyleVersion
                   ? writeIface.retriedTableStyleAfterCountRefusal()
                   : true,
               ("local DWG TABLESTYLE same-handle corrected retry after count refusal" +
                suffix).c_str(),
               failures);
        expect(version <= DRW::AC1021 || r24TableStyleVersion
                   ? writeIface.rejectedUnsupportedTableStyleColor()
                   : true,
               ("local DWG writer rejects unsupported TABLESTYLE CMC method" +
                suffix)
                   .c_str(),
               failures);
        expect(r24TableStyleVersion
                   ? writeIface.retriedTableStyleAfterCmcRefusal()
                   : true,
               ("local DWG TABLESTYLE same-handle corrected retry after CMC refusal" +
                suffix).c_str(),
               failures);
        expect(version == DRW::AC1021
                   ? writeIface.wroteCellStyleMap()
                   : writeIface.rejectedUnsupportedCellStyleMap(),
               ("local DWG CELLSTYLEMAP version gate" + suffix).c_str(),
               failures);
        expect(version == DRW::AC1021
                   ? writeIface.rejectedMalformedCellStyleMapGraph()
                   : !writeIface.rejectedMalformedCellStyleMapGraph(),
               ("local DWG CELLSTYLEMAP graph rejects malformed owner/key "
                "targets" +
                suffix)
                   .c_str(),
               failures);
        expect(version == DRW::AC1021
                   ? writeIface.rejectedMalformedCellStyleMap()
                   : true,
               ("local DWG writer rejected malformed CELLSTYLEMAP transaction" +
                suffix)
                   .c_str(),
               failures);
        expect(
            writeIface.rejectedMalformedSpatialFilter(),
            ("local DWG writer rejected malformed SPATIAL_FILTER transaction" +
             suffix)
                .c_str(),
               failures);
        expect(writeIface.wroteGeoData(),
               ("local DWG writer emitted GEODATA object" + suffix).c_str(),
               failures);
        expect(writeIface.wroteGeoDataV2(),
               ("local DWG writer emitted GEODATA v2 object" + suffix).c_str(),
               failures);
        expect(writeIface.geoDataV2DomainRetrySucceeded(),
               ("local DWG GEODATA coordinate-type refusal preserves identity "
                "and supports same-writer retry" +
                suffix)
                   .c_str(),
               failures);
        expect(
            writeIface.rejectedMalformedGeoData(),
            ("local DWG writer rejected malformed GEODATA transaction" + suffix)
                .c_str(),
               failures);
        expect(writeIface.wrotePdfUnderlay(),
               ("local DWG writer emitted PDFDEFINITION" + suffix).c_str(), failures);
        expect(writeIface.wroteDgnUnderlay(),
               ("local DWG writer emitted DGNDEFINITION" + suffix).c_str(), failures);
        expect(writeIface.wroteDwfUnderlay(),
               ("local DWG writer emitted DWFDEFINITION" + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedUnderlay(),
               ("local DWG writer rejected malformed UNDERLAYDEFINITION transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wrotePointCloudDefinition(),
               ("local DWG writer emitted POINTCLOUDDEFINITION" + suffix).c_str(),
               failures);
        expect(writeIface.wrotePointCloudDefinitionEx(),
               ("local DWG writer emitted POINTCLOUDDEFINITIONEX" + suffix).c_str(),
               failures);
        expect(writeIface.wrotePointCloudReactor(),
               ("local DWG writer emitted POINTCLOUDDEFREACTOR" + suffix).c_str(),
               failures);
        expect(writeIface.wrotePointCloudReactorEx(),
               ("local DWG writer emitted POINTCLOUDDEFREACTOREX" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedPointCloud(),
               ("local DWG writer rejected malformed POINTCLOUDDEFINITION transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wrotePointCloudColorMap(),
               ("local DWG writer emitted POINTCLOUDCOLORMAP" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedPointCloudColorMap(),
               ("local DWG writer rejected malformed POINTCLOUDCOLORMAP transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wroteNavisworksModelDef(),
               ("local DWG writer emitted NAVISWORKSMODELDEF" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedNavisworksModelDef(),
               ("local DWG writer rejected malformed NAVISWORKSMODELDEF transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wroteSunStudy(),
               ("local DWG writer emitted SUNSTUDY" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedSunStudy(),
               ("local DWG writer rejected malformed SUNSTUDY transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wroteMotionPath(),
               ("local DWG writer emitted MOTIONPATH" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedMotionPath(),
               ("local DWG writer rejected malformed MOTIONPATH transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wroteCurvePath(),
               ("local DWG writer emitted CURVEPATH" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedCurvePath(),
               ("local DWG writer rejected malformed CURVEPATH transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wrotePointPath(),
               ("local DWG writer emitted POINTPATH" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedPointPath(),
               ("local DWG writer rejected malformed POINTPATH transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wroteObjectPtr(),
               ("local DWG writer emitted OBJECT_PTR" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedObjectPtr(),
               ("local DWG writer rejected malformed OBJECT_PTR transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wrotePartialViewingIndex(),
               ("local DWG writer emitted PARTIAL_VIEWING_INDEX" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedPartialViewingIndex(),
               ("local DWG writer rejected malformed PARTIAL_VIEWING_INDEX transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wroteBackgrounds(),
               ("local DWG writer emitted all BACKGROUND kinds" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedBackground(),
               ("local DWG writer rejected malformed BACKGROUND transaction" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1021
                   ? writeIface.wroteSectionManager()
                   : writeIface.rejectedUnsupportedSection(),
               ("local DWG SECTION_MANAGER capability gate" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1021
                   ? writeIface.wroteSectionSettings()
                   : writeIface.rejectedUnsupportedSection(),
               ("local DWG SECTION_SETTINGS capability gate" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1021
                   ? writeIface.rejectedMalformedSection()
                   : true,
               ("local DWG writer rejected malformed SECTION transaction" + suffix).c_str(),
               failures);
        expect(writeIface.wroteTvDeviceProperties(),
               ("local DWG writer emitted TVDEVICEPROPERTIES" + suffix).c_str(),
               failures);
        expect(writeIface.wroteVxControl(),
               ("local DWG writer emitted VXCONTROL" + suffix).c_str(),
               failures);
        expect(writeIface.wroteVxTableRecord(),
               ("local DWG writer emitted VXTABLERECORD" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedTvDeviceProperties(),
               ("local DWG writer rejected malformed TVDEVICEPROPERTIES transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedVxControl(),
               ("local DWG writer rejected malformed VXCONTROL transaction" + suffix).c_str(),
               failures);
        expect(writeIface.rejectedMalformedVxTableRecord(),
               ("local DWG writer rejected malformed VXTABLERECORD transaction" + suffix).c_str(),
               failures);
        expect(version < DRW::AC1018
                   ? !writeIface.wroteImage()
                   : writeIface.wroteImage(),
               ("local DWG IMAGE capability gate" + suffix).c_str(), failures);
        expect(writeIface.rejectedMalformedImage(),
               ("local DWG writer rejected malformed IMAGE transaction" + suffix).c_str(),
               failures);
        expect(std::filesystem::exists(output),
               ("local DWG output is published" + suffix).c_str(), failures);

        if (version == DRW::AC1024) {
            const Ac1024ClassesIntegrityReceipt classes =
                inspectAc1024ClassesIntegrity(output);
            expect(classes.valid,
                   "AC1024 independent CLASSES raw parser succeeds", failures);
            expect(classes.maxClassNumber == 1328u,
                   "AC1024 CLASSES reaches class 1328", failures);
            // The generated modern class inventory omits authored MATERIAL;
            // this exact bit count is independently decoded from the footer
            // and must also match complete consumption of the class strings.
            expect(classes.usedExtendedStringSize &&
                       classes.stringBitSize == 536374u &&
                       classes.completeStreams && classes.recordCount == 829u,
                   "AC1024 CLASSES extended footer covers exact text bits with "
                   "no rounded padding",
                   failures);
            expect(classes.declaredCrcOffset == classes.footerCrcOffset,
                   "AC1024 CLASSES RL and footer identify the same CRC byte",
                   failures);
            expect(classes.storedCrc != 0u &&
                       classes.calculatedCrc == classes.storedCrc,
                   "AC1024 CLASSES stored CRC matches independent ODA CRC",
                   failures);
        }

        dwgRW reader(output.string().c_str());
        LocalDwgInterface readIface(nullptr, version, true,
                                    writeIface.outerAnnotativeAppIdHandle());
        readIface.setTableStyleExpected(version <= DRW::AC1021 ||
                                        r24TableStyleVersion);
        readIface.setCellStyleMapExpected(version == DRW::AC1021);
        readIface.setExpectedPolylineHandleChains(
            writeIface.writtenPolylineHandleChains());
        const bool readOk = reader.read(&readIface, false);
        expect(readOk, ("local DWG reader self-read succeeds" + suffix).c_str(),
               failures);
        expect(readIface.readNamedObjectDictionarySeen(),
               ("local DWG self-read publishes the exact HEADER-selected root" +
                suffix)
                   .c_str(),
               failures);
        expect(reader.getVersion() == version,
               ("local DWG self-read preserves version" + suffix).c_str(),
               failures);
        if (version >= DRW::AC1021) {
            expect(reader.getClassesCrcMismatch() == 0u,
                 ("local DWG self-read has no CLASSES CRC mismatch" + suffix)
                     .c_str(),
                   failures);
            const std::vector<DwgIntegrityDiagnostic> diagnostics =
                reader.getIntegrityDiagnostics();
            const bool hasClassesCrc = std::any_of(
                diagnostics.cbegin(), diagnostics.cend(),
                [](const DwgIntegrityDiagnostic& diagnostic) {
                    return diagnostic.kind == DwgIntegrityCheckKind::ClassesCrc;
                });
            expect(!hasClassesCrc,
                 ("local DWG self-read has no CLASSES CRC diagnostic" + suffix)
                     .c_str(),
                   failures);
        }
        if (version == DRW::AC1024) {
            expect(reader.getIntegrityDiagnosticsDropped() == 0u,
                   "AC1024 self-read drops no integrity diagnostics", failures);
        }
        expect(readIface.readLineSeen(),
               ("local DWG self-read publishes a line" + suffix).c_str(), failures);
        expect(readIface.readSimpleEntitiesSeen(),
               ("local DWG self-read publishes simple entity set" + suffix).c_str(),
               failures);
        expect(readIface.readAdvancedEntitiesSeen(),
               ("local DWG self-read publishes advanced entity set" + suffix).c_str(),
               failures);
        expect(readIface.readOldPolylineSeen(),
               ("local DWG self-read publishes POLYLINE" + suffix).c_str(), failures);
        expect(readIface.readStagingGrowthPolylineSeen(),
               ("local DWG self-read publishes all 512 ordered POLYLINE vertices"
                + suffix).c_str(), failures);
        expect(readIface.readPolylineHandleChainsMatchExpected(),
               ("reader traverses block and modelspace POLYLINE parent/vertex/SEQEND chains"
                + suffix).c_str(), failures);
        expect(readIface.readPolylineFrameCoverageMatchesExpected(),
               ("production frame publications match source HANDLES coverage for every POLYLINE chain member"
                + suffix).c_str(), failures);
        expect(readIface.readSplineSeen(),
               ("local DWG self-read publishes SPLINE" + suffix).c_str(), failures);
        expect(version > DRW::AC1024
                   ? readIface.readSplineR2013Fields()
                   : true,
               ("local DWG R2013+ SPLINE fields stay cursor-aligned" + suffix).c_str(),
               failures);
        expect(readIface.readHelixSeen(),
               ("local DWG self-read publishes HELIX" + suffix).c_str(), failures);
        expect(version >= DRW::AC1018
                   ? readIface.readCameraSeen()
                   : !readIface.readCameraSeen(),
               ("local DWG self-read CAMERA capability gate" + suffix).c_str(), failures);
        expect(version >= DRW::AC1027
                   ? readIface.readGeoPositionMarkerSeen()
                   : !readIface.readGeoPositionMarkerSeen(),
               ("local DWG self-read GEOPOSITIONMARKER capability gate" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1018
                   ? readIface.readShapeSeen()
                   : !readIface.readShapeSeen(),
               ("local DWG self-read SHAPE capability gate" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1018
                   ? readIface.readMLineSeen()
                   : !readIface.readMLineSeen(),
               ("local DWG self-read MLINE capability gate" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1021
                   ? readIface.readLightSeen()
                   : !readIface.readLightSeen(),
               ("local DWG self-read LIGHT capability gate" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1018
                   ? readIface.readMeshSeen()
                   : !readIface.readMeshSeen(),
               ("local DWG self-read MESH capability gate" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1018
                   ? readIface.readWipeoutSeen()
                   : !readIface.readWipeoutSeen(),
               ("local DWG self-read WIPEOUT capability gate" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1018
                   ? readIface.readNavisworksModelSeen()
                   : !readIface.readNavisworksModelSeen(),
               ("local DWG self-read NAVISWORKSMODEL capability gate"
                + suffix).c_str(), failures);
        expect(version >= DRW::AC1018
                   ? readIface.readUnderlaySeen()
                   : !readIface.readUnderlaySeen(),
               ("local DWG self-read UNDERLAY capability gate"
                + suffix).c_str(), failures);
        expect(version >= DRW::AC1018
                   ? readIface.readDgnUnderlayEntitySeen()
                   : !readIface.readDgnUnderlayEntitySeen(),
               ("local DWG self-read DGNUNDERLAY capability gate"
                + suffix).c_str(), failures);
        expect(version >= DRW::AC1018
                   ? readIface.readDwfUnderlayEntitySeen()
                   : !readIface.readDwfUnderlayEntitySeen(),
               ("local DWG self-read DWFUNDERLAY capability gate"
                + suffix).c_str(), failures);
        expect(version >= DRW::AC1021
                   ? readIface.readSurfaceSetSeen()
                   : !readIface.readSurfaceSetSeen(),
               ("local DWG self-read SURFACE variant capability gate"
                + suffix).c_str(), failures);
        expect(version > DRW::AC1018
                   ? readIface.readPointCloudSeen()
                   : !readIface.readPointCloudSeen(),
               ("local DWG POINTCLOUD capability-gated self-read" + suffix).c_str(),
               failures);
        expect(version > DRW::AC1024
                   ? readIface.readPointCloudExSeen()
                   : !readIface.readPointCloudExSeen(),
               ("local DWG POINTCLOUDEX capability-gated self-read" + suffix).c_str(),
               failures);
        expect(readIface.readHatchSeen(),
               ("local DWG self-read publishes HATCH" + suffix).c_str(), failures);
        expect(readIface.readLeaderSeen(),
               ("local DWG self-read publishes LEADER" + suffix).c_str(), failures);
        expect(readIface.readActiveVportDefaultSeen(),
               ("local DWG self-read preserves default active VPORT color" + suffix).c_str(),
               failures);
        expect(version == DRW::AC1024
                   ? readIface.readCallerVportColorSeen()
                   : !readIface.readCallerVportColorSeen(),
               ("local DWG self-read preserves caller VPORT color" + suffix).c_str(),
               failures);
        expect(version <= DRW::AC1021
                   ? (readIface.readLeaderMetricsSeen()
                      && readIface.readToleranceSeen())
                   : !readIface.readLeaderMetricsSeen(),
               ("local DWG LEADER metrics and following TOLERANCE alignment"
                + suffix).c_str(), failures);
        expect(readIface.readToleranceSeen(),
               ("local DWG self-read publishes TOLERANCE" + suffix).c_str(), failures);
        expect(readIface.readRTextSeen(),
               ("local DWG self-read publishes RTEXT" + suffix).c_str(), failures);
        expect(readIface.readArcAlignedTextSeen(),
               ("local DWG self-read publishes ARCALIGNEDTEXT" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1021
                   ? readIface.readDimensionAssociationSeen()
                   : !readIface.readDimensionAssociationSeen(),
               ("local DWG self-read publishes DIMASSOC" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1021
                   ? readIface.readEvaluationGraphSeen()
                   : !readIface.readEvaluationGraphSeen(),
               ("local DWG self-read publishes EVALUATION_GRAPH" + suffix).c_str(),
               failures);
        expect(readIface.readBlockRepresentationDataSeen(),
               ("local DWG self-read publishes BLOCKREPRESENTATIONDATA" + suffix).c_str(),
               failures);
        expect(readIface.readInsertSeen(),
               ("local DWG self-read publishes INSERT" + suffix).c_str(), failures);
        expect(readIface.readAttribSeen(),
               ("local DWG self-read publishes ATTRIB" + suffix).c_str(), failures);
        expect(version == DRW::AC1032
                   ? readIface.readOuterAnnotativeAttdefSeen()
                       && readIface.readLineAfterOuterAnnotativeAttdefSeen()
                   : !readIface.readOuterAnnotativeAttdefSeen()
                       && !readIface.readLineAfterOuterAnnotativeAttdefSeen(),
               ("local DWG self-read resolves R2018 ATTDEF APPID and following LINE"
                + suffix).c_str(), failures);
        expect(readIface.readGroupSeen(),
               ("local DWG self-read publishes GROUP" + suffix).c_str(), failures);
        expect(readIface.readGroupDictionarySeen(),
               ("local DWG ACAD_GROUP dictionary owns the named GROUP" + suffix)
                   .c_str(), failures);
        const dx_data& adapterData = readIface.capturedData();
        const bool concreteGroupIdentityMatches = adapterData.groups.size() == 1u
                   && !adapterData.groupCaptureFailed
                   && !adapterData.groupNameResolutionFailed
                   && adapterData.groups.front().name.empty()
               && adapterData.groups.front().m_description == "GROUP_DESCRIPTION_IS_DISTINCT"
               && adapterData.groups.front().parentHandle
                   == DRW::DwgAcadGroupDictionaryHandle
               && !adapterData.groups.front().m_isUnnamed
               && adapterData.groups.front().m_selectable
               && adapterData.groups.front().m_entityHandles.size() == 1u;
        if (!concreteGroupIdentityMatches) {
            std::cerr << "GROUP adapter identity mismatch for version "
                      << static_cast<int>(version)
                      << ": groups=" << adapterData.groups.size()
                      << " captureFailed=" << adapterData.groupCaptureFailed
                      << " nameResolutionFailed="
                      << adapterData.groupNameResolutionFailed;
            if (!adapterData.groups.empty()) {
                const DRW_Group& group = adapterData.groups.front();
                std::cerr << " name=" << group.name
                          << " description=" << group.m_description
                          << " handle=" << group.handle
                          << " owner=" << group.parentHandle
                          << " unnamed=" << group.m_isUnnamed
                          << " selectable=" << group.m_selectable
                          << " members=" << group.m_entityHandles.size();
            }
            std::cerr << '\n';
        }
        expect(concreteGroupIdentityMatches,
               ("concrete adapter resolves generated DWG GROUP identity"
                + suffix).c_str(), failures);
        expect(readIface.readObjectSetSeen(),
               ("local DWG self-read publishes object carrier set" + suffix).c_str(),
               failures);
        expect(readIface.readObjectRawCarrierSetSeen(),
               ("local DWG self-read pairs typed OBJECTS with valid raw carriers"
                + suffix).c_str(), failures);
        expect(readIface.readTvDevicePropertiesSeen(),
               ("local DWG self-read publishes TVDEVICEPROPERTIES" + suffix).c_str(),
               failures);
        expect(readIface.readVxControlSeen(),
               ("local DWG self-read publishes VXCONTROL" + suffix).c_str(),
               failures);
        expect(readIface.readVxTableRecordSeen(),
               ("local DWG self-read publishes VXTABLERECORD" + suffix).c_str(),
               failures);
        expect(readIface.readVisualStyleSeen(),
               ("local DWG self-read publishes VISUALSTYLE" + suffix).c_str(),
               failures);
        expect(readIface.readRenderSettingsSeen(),
               ("local DWG self-read publishes RENDERSETTINGS" + suffix).c_str(),
               failures);
        expect(readIface.readRenderEnvironmentSeen(),
               ("local DWG self-read publishes Environment RENDERSETTINGS" + suffix).c_str(),
               failures);
        expect(readIface.readRenderGlobalSeen(),
               ("local DWG self-read publishes Global RENDERSETTINGS" + suffix).c_str(),
               failures);
        expect(readIface.readRenderEntrySeen(),
               ("local DWG self-read publishes Entry RENDERSETTINGS" + suffix).c_str(),
               failures);
        expect(readIface.readRenderRapidSeen(),
               ("local DWG self-read publishes RapidRT RENDERSETTINGS" + suffix).c_str(),
               failures);
        expect(version > DRW::AC1018 ? !readIface.readMaterialSeen()
                                     : readIface.readMaterialSeen(),
               ("local DWG self-read follows MATERIAL authored-profile gate" + suffix).c_str(),
               failures);
        expect(version == DRW::AC1015
                   ? !readIface.readDbColorSeen()
                   : readIface.readDbColorSeen(),
               ("local DWG DBCOLOR version-gated self-read" + suffix).c_str(),
               failures);
        expect(readIface.readLightListSeen(),
               ("local DWG self-read publishes LIGHTLIST" + suffix).c_str(),
               failures);
        expect(readIface.readScaleSeen(),
               ("local DWG self-read publishes SCALE" + suffix).c_str(),
               failures);
        expect(readIface.readIDBufferSeen(),
               ("local DWG self-read publishes IDBUFFER" + suffix).c_str(),
               failures);
        expect(readIface.readLayerIndexSeen(),
               ("local DWG self-read publishes LAYER_INDEX" + suffix).c_str(),
               failures);
        expect(readIface.readSpatialIndexSeen(),
               ("local DWG self-read publishes SPATIAL_INDEX" + suffix).c_str(),
               failures);
        expect(version <= DRW::AC1021 || r24TableStyleVersion
                   ? readIface.readTableStyleSeen()
                   : !readIface.readTableStyleSeen(),
               ("local DWG TABLESTYLE capability-gated self-read" + suffix).c_str(),
               failures);
        expect(r24TableStyleVersion
                   ? readIface.readCorrectedTableStyleAfterCountSeen()
                   : !readIface.readCorrectedTableStyleAfterCountSeen(),
               ("local DWG TABLESTYLE count-refusal corrected retry self-read" +
                suffix).c_str(),
               failures);
        expect(r24TableStyleVersion
                   ? readIface.readRetriedTableStyleSeen()
                   : !readIface.readRetriedTableStyleSeen(),
               ("local DWG TABLESTYLE corrected retry self-read" + suffix).c_str(),
               failures);
        expect(version == DRW::AC1021
                   ? readIface.readTableStyleCellStyleMapGraphSeen()
                   : !readIface.readTableStyleCellStyleMapGraphSeen(),
               ("local DWG TABLESTYLE extension DICTIONARY closes CELLSTYLEMAP graph"
                + suffix).c_str(), failures);
        expect(readIface.readSpatialFilterSeen(),
               ("local DWG self-read publishes SPATIAL_FILTER" + suffix).c_str(),
               failures);
        expect(readIface.readGeoDataSeen(),
               ("local DWG self-read publishes GEODATA" + suffix).c_str(), failures);
        expect(readIface.readGeoDataV2Seen(),
               ("local DWG self-read publishes GEODATA v2" + suffix).c_str(), failures);
        expect(readIface.readPdfUnderlaySeen(),
               ("local DWG self-read publishes PDFDEFINITION" + suffix).c_str(), failures);
        expect(readIface.readDgnUnderlaySeen(),
               ("local DWG self-read publishes DGNDEFINITION" + suffix).c_str(), failures);
        expect(readIface.readDwfUnderlaySeen(),
               ("local DWG self-read publishes DWFDEFINITION" + suffix).c_str(), failures);
        expect(readIface.readPointCloudDefinitionSeen(),
               ("local DWG self-read publishes POINTCLOUDDEFINITION" + suffix).c_str(),
               failures);
        expect(readIface.readPointCloudDefinitionExSeen(),
               ("local DWG self-read publishes POINTCLOUDDEFINITIONEX" + suffix).c_str(),
               failures);
        expect(readIface.readPointCloudReactorSeen(),
               ("local DWG self-read publishes POINTCLOUDDEFREACTOR" + suffix).c_str(),
               failures);
        expect(readIface.readPointCloudReactorExSeen(),
               ("local DWG self-read publishes POINTCLOUDDEFREACTOREX" + suffix).c_str(),
               failures);
        expect(readIface.readPointCloudColorMapSeen(),
               ("local DWG self-read publishes POINTCLOUDCOLORMAP" + suffix).c_str(),
               failures);
        expect(readIface.readNavisworksModelDefSeen(),
               ("local DWG self-read publishes NAVISWORKSMODELDEF" + suffix).c_str(),
               failures);
        expect(readIface.readSunStudySeen(),
               ("local DWG self-read publishes SUNSTUDY" + suffix).c_str(),
               failures);
        expect(readIface.readMotionPathSeen(),
               ("local DWG self-read publishes MOTIONPATH" + suffix).c_str(),
               failures);
        expect(readIface.readCurvePathSeen(),
               ("local DWG self-read publishes CURVEPATH" + suffix).c_str(),
               failures);
        expect(readIface.readPointPathSeen(),
               ("local DWG self-read publishes POINTPATH" + suffix).c_str(),
               failures);
        expect(readIface.readObjectPtrSeen(),
               ("local DWG self-read publishes OBJECT_PTR" + suffix).c_str(),
               failures);
        expect(readIface.readPartialViewingIndexSeen(),
               ("local DWG self-read publishes PARTIAL_VIEWING_INDEX" + suffix).c_str(),
               failures);
        expect(readIface.readBackgroundsSeen(),
               ("local DWG self-read publishes all BACKGROUND kinds" + suffix).c_str(),
               failures);
        expect(version >= DRW::AC1021
                   ? readIface.readSectionSetSeen()
                   : !readIface.readSectionManagerSeen()
                       && !readIface.readSectionSettingsSeen(),
               ("local DWG SECTION capability-gated self-read" + suffix).c_str(),
               failures);
        expect(version < DRW::AC1018 || readIface.readImageSeen(),
               ("local DWG self-read publishes IMAGE" + suffix).c_str(), failures);
        expect(version < DRW::AC1018 || readIface.readImageDefSeen(),
               ("local DWG self-read publishes IMAGEDEF" + suffix).c_str(), failures);
        expect(version < DRW::AC1018 || readIface.readImageReactorSeen(),
               ("local DWG self-read publishes IMAGEDEF_REACTOR" + suffix).c_str(), failures);
        verifyLocalDwgMalformedRollback(readIface, version, suffix, failures);
        if (!keepOutputs)
            std::filesystem::remove(output, ec);
    }
}

void runLocalDwgMissingOuterAnnotativeAppId(
    const std::filesystem::path& directory, int& failures) {
    {
        const std::uint64_t nonce = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        const std::filesystem::path output = directory
            / ("libdxfrw-missing-outer-annotative-appid-"
               + std::to_string(nonce) + ".dwg");
        const std::string sentinel = "preserve destination when APPID unresolved\n";
        {
            std::ofstream previous(output, std::ios::binary | std::ios::trunc);
            previous << sentinel;
            expect(static_cast<bool>(previous),
                   "R2018 missing-APPID test seeds destination sentinel", failures);
        }
        dwgRW writer(output.string().c_str());
        LocalDwgInterface source(&writer, DRW::AC1032,
                                 false, 0u, false);
        const bool rejected = !writer.write(&source, DRW::AC1032, true);
        std::ifstream previous(output, std::ios::binary);
        const std::string after((std::istreambuf_iterator<char>{previous}),
                                std::istreambuf_iterator<char>{});
        expect(rejected && !source.outerAnnotativeAppIdRegistered()
                   && !source.wroteInsert()
                   && source.outerAnnotativeAttribSourceHandlePreserved()
                   && after == sentinel,
               "R2018 multiline ATTRIB refuses unresolved APPID and preserves caller/destination state",
               failures);
        if (!(rejected && !source.outerAnnotativeAppIdRegistered()
              && !source.wroteInsert()
              && source.outerAnnotativeAttribSourceHandlePreserved()
              && after == sentinel))
            std::cerr << "R2018 unresolved APPID refusal: rejected="
                      << rejected << " registered="
                      << source.outerAnnotativeAppIdRegistered()
                      << " insert=" << source.wroteInsert()
                      << " sourceHandleRestored="
                      << source.outerAnnotativeAttribSourceHandlePreserved()
                      << " destinationPreserved=" << (after == sentinel)
                      << "\n";
        previous.close();
        std::error_code ec;
        std::filesystem::remove(output, ec);
    }
}

void runLocalDwgDxfGeometryRoundTrips(
    const std::filesystem::path& directory, bool keepOutputs,
    int& failures) {
    expect(runDwgMeshOverrideRefusal(directory),
           "DWG MESH property overrides abort the save with diagnostic and preserve destination",
           failures);
    expect(runDxfArcDimensionFlags(false, directory, keepOutputs),
           "local DXF ASCII ARC_DIMENSION independent partial/leader flags", failures);
    expect(runDxfArcDimensionFlags(true, directory, keepOutputs),
           "local DXF binary ARC_DIMENSION independent partial/leader flags", failures);
    expect(runDxfDimensionFrames(false, directory, keepOutputs),
           "local DXF ASCII DIMENSION mixed coordinate frames in both read modes", failures);
    expect(runDxfDimensionFrames(true, directory, keepOutputs),
           "local DXF binary DIMENSION mixed coordinate frames in both read modes", failures);
    expect(dwgCommonDimensionPicturePlacementMatches(),
           "DWG common DIMENSION anonymous-block placement raw fields across versions",
           failures);
    expect(dimensionPicturePlacementStateLifecycleMatches(),
           "DWG DIMENSION anonymous-block placement reset/copy state",
           failures);
    expect(dimensionPicturePlacementRejectsNonFiniteWithoutWriting(),
           "DWG DIMENSION anonymous-block placement rejects non-finite values before encoding",
           failures);
    expect(runDxfDimensionPicturePlacementPolicy(directory, keepOutputs),
           "DXF DIMENSION refuses unrepresented DWG anonymous-block placement transactionally",
           failures);
    expect(runDwgDimensionCloneElevation(directory),
           "generated AC1015 DWG DIMENSION clone elevation and picture placement in both read modes",
           failures);
    expect(runDxfSurfaceRoundTrip(false, directory, keepOutputs),
           "local DXF ASCII SURFACE subtype semantic round-trip", failures);
    expect(runDxfSurfaceRoundTrip(true, directory, keepOutputs),
           "local DXF binary SURFACE subtype semantic round-trip", failures);
    expect(runDxfSurfaceRejectsMalformed(directory),
           "local DXF SURFACE rejects malformed size, boolean, and matrix fields",
           failures);
    expect(runDxfSplineSurfaceRejectsInvalidPayload(directory),
           "local DXF HELIX/SPLINE/SURFACE writers reject invalid field values",
           failures);
    expect(runDxfSplineImplicitUnitWeights(false, directory, keepOutputs),
           "local DXF ASCII SPLINE implicit and explicit unit weights agree",
           failures);
    expect(runDxfSplineImplicitUnitWeights(true, directory, keepOutputs),
           "local DXF binary SPLINE implicit and explicit unit weights agree",
           failures);
    expect(runDxfHatchSplineWeights(false, directory, keepOutputs),
           "local DXF ASCII HATCH/MPOLYGON spline optional weights and bounded layouts",
           failures);
    expect(runDxfHatchSplineWeights(true, directory, keepOutputs),
           "local DXF binary HATCH/MPOLYGON spline optional weights and bounded layouts",
           failures);
    expect(runHatchPatternPredicateControls(),
           "HATCH pattern retention predicates reject field/count/order mutations", failures);
    expect(runDxfHatchPatternPreservation(false, directory, keepOutputs),
           "local DXF ASCII explicit HATCH patterns and named BLOCK remain untransformed", failures);
    expect(runDxfHatchPatternPreservation(true, directory, keepOutputs),
           "local DXF binary explicit HATCH patterns and named BLOCK remain untransformed", failures);
    expect(runDxfMPolygonMetadata(false, directory, keepOutputs),
           "local DXF ASCII MPOLYGON pixel/seed metadata and boundary compatibility", failures);
    expect(runDxfMPolygonMetadata(true, directory, keepOutputs),
           "local DXF binary MPOLYGON pixel/seed metadata and boundary compatibility", failures);
    expect(runDxfMPolygonHeader(false, directory, keepOutputs),
           "local DXF ASCII MPOLYGON version/fill and OCS/bulge fields", failures);
    expect(runDxfMPolygonHeader(true, directory, keepOutputs),
           "local DXF binary MPOLYGON version/fill and OCS/bulge fields", failures);
    expect(runDxfHatchTangents(false, directory, keepOutputs),
           "local DXF ASCII HATCH zero-fit tangent state and completed edges", failures);
    expect(runDxfHatchTangents(true, directory, keepOutputs),
           "local DXF binary HATCH zero-fit tangent state and completed edges", failures);
    expect(runDxfNurbsKnotDomains(false, directory, keepOutputs),
           "local DXF ASCII completed NURBS knot order and active domains", failures);
    expect(runDxfNurbsKnotDomains(true, directory, keepOutputs),
           "local DXF binary completed NURBS knot order and active domains", failures);
    expect(runDxfSplineFitOnlyInput(false, directory, keepOutputs),
           "local DXF ASCII literal fit-only SPLINE followed by LINE and raw writer tags",
           failures);
    expect(runDxfSplineFitOnlyInput(true, directory, keepOutputs),
           "local DXF binary literal fit-only SPLINE followed by LINE and raw writer tags",
           failures);
    expect(runDxfSplineHelixRoundTrip(false, directory, keepOutputs),
           "local DXF ASCII SPLINE fit/control and HELIX semantic round-trip",
           failures);
    expect(runDxfSplineHelixRoundTrip(true, directory, keepOutputs),
           "local DXF binary SPLINE fit/control and HELIX semantic round-trip",
           failures);
    expect(runDxfTopologyRoundTrip(false, directory, keepOutputs),
           "local DXF ASCII 3D topology and OCS/WCS round-trip", failures);
    expect(runDxfTopologyRoundTrip(true, directory, keepOutputs),
           "local DXF binary 3D topology and OCS/WCS round-trip", failures);
    expect(runDxfPolygonMeshModes(false, directory, keepOutputs),
           "local DXF ASCII polygon-mesh parent/grid modes and caller state", failures);
    expect(runDxfPolygonMeshModes(true, directory, keepOutputs),
           "local DXF binary polygon-mesh parent/grid modes and caller state", failures);
    expect(runDxfPolyfaceCompletedPool(false, directory, keepOutputs),
           "local DXF ASCII POLYFACE completed-pool indices and canonical output",
           failures);
    expect(runDxfPolyfaceCompletedPool(true, directory, keepOutputs),
           "local DXF binary POLYFACE completed-pool indices and canonical output",
           failures);
    expect(runDxfLegacyEllipseDowngrade(directory, keepOutputs),
           "local DXF R12 ellipse downgrade preserves 3D geometry", failures);
    expect(runDxfEllipseRejectsInvalidGeometry(directory),
           "local DXF ELLIPSE rejects undefined extrusion normals",
           failures);
    expect(runDxfNonUnitExtrusionPolicy(false, directory, keepOutputs),
           "local DXF ASCII accepted normals use a temporary unit conversion basis",
           failures);
    expect(runDxfNonUnitExtrusionPolicy(true, directory, keepOutputs),
           "local DXF binary accepted normals use a temporary unit conversion basis",
           failures);
    expect(runDxfArcCircleThicknessRoundTrip(false, directory),
           "local DXF ASCII ARC/CIRCLE preserves thickness independently of OCS projection",
           failures);
    expect(runDxfArcCircleThicknessRoundTrip(true, directory),
           "local DXF binary ARC/CIRCLE preserves thickness independently of OCS projection",
           failures);
    expect(runDxfRejectsInvalidFaceFlags(false, directory),
           "local DXF ASCII writer rejects invalid 3DFACE edge flags", failures);
    expect(runDxfRejectsInvalidFaceFlags(true, directory),
           "local DXF binary writer rejects invalid 3DFACE edge flags", failures);
    expect(runDxfInsertTransformRoundTrip(false, directory, keepOutputs),
           "local DXF ASCII nested INSERT/MINSERT transform fields", failures);
    expect(runDxfInsertTransformRoundTrip(true, directory, keepOutputs),
           "local DXF binary nested INSERT/MINSERT transform fields", failures);
    expect(runDxfInsertRejectsInvalidPayload(),
           "local DXF INSERT rejects out-of-range MINSERT counts", failures);
}

void runLocalDwgModelerAndHatchRoundTrips(
    const std::filesystem::path& directory, bool keepOutputs,
    int& failures) {
    const std::vector<std::uint8_t> sabPayload = makeLocalSabPayload();
    expect(runAcisSabFastCheck(), "local ACIS SAB parser fast check", failures);
    const std::vector<std::uint8_t> textCarrier {
        'A', 'C', 'I', 'S', ' ', 'S', 'A', 'T', ' ', 'L', 'O', 'C', 'A', 'L'};
    const std::vector<std::uint8_t> longTextCarrier =
        makeLongTextModelerCarrier();
    expect(runDxfModelerCarrierRoundTrip(DRW::AC1018, textCarrier, "text", false),
           "local DXF AC1018 text modeler carrier round-trip", failures);
    expect(runDxfModelerCarrierRoundTrip(DRW::AC1015, textCarrier, "ac1015", false),
           "local DXF AC1015 SAT text modeler carrier round-trip", failures);
    expect(runDxfModelerCarrierRoundTrip(DRW::AC1021, textCarrier, "ac1021", true),
           "local DXF AC1021 binary-file SAT text modeler carrier round-trip", failures);
    expect(runDxfModelerCarrierRoundTrip(DRW::AC1024, textCarrier, "ac1024", false),
           "local DXF AC1024 SAT text modeler carrier round-trip", failures);
    expect(runDxfModelerCarrierRoundTrip(DRW::AC1018, longTextCarrier,
                                         "text-multichunk-ascii", false),
           "local DXF ASCII multi-chunk modeler carrier readback retains final payload sentinel",
           failures);
    expect(runDxfModelerCarrierRoundTrip(DRW::AC1021, longTextCarrier,
                                         "text-multichunk-binary", true),
           "local DXF binary multi-chunk modeler carrier readback retains final payload sentinel",
           failures);
    expect(runDxfModelerEnvelopeRoundTrip(false, directory, keepOutputs),
           "local DXF AC1027 modeler shell fields and history-handle remap",
           failures);
    expect(runDxfModelerEnvelopeRoundTrip(true, directory, keepOutputs),
           "local binary DXF AC1027 modeler shell fields and history-handle remap",
           failures);
    expect(runDxfDimstyleRejectsInvalidBooleans(directory),
           "local ASCII/binary DXF writers reject invalid DIMSTYLE booleans",
           failures);
    expect(runDxfViewportLightingRoundTrip(false, directory),
           "local ASCII DXF viewport lighting round-trip", failures);
    expect(runDxfViewportLightingRoundTrip(true, directory),
           "local binary DXF viewport boolean-width round-trip", failures);
    expect(runDxfRayXlineRoundTrip(false, directory),
           "local ASCII DXF RAY/XLINE WCS round-trip", failures);
    expect(runDxfRayXlineRoundTrip(true, directory),
           "local binary DXF RAY/XLINE WCS round-trip", failures);
    expect(runDxfAcdsModelerOwnerRemap(false, directory, keepOutputs),
           "local ASCII DXF AC1027 ACDSDATA ASM_Data owner remap and second pass",
           failures);
    expect(runDxfAcdsModelerOwnerRemap(true, directory, keepOutputs),
           "local binary DXF AC1027 ACDSDATA ASM_Data owner remap and second pass",
           failures);
    expect(runDxfAcdsDataStorageProjection(false, directory, keepOutputs),
           "local ASCII DWG DataStorage to AC1027 ACDSDATA projection",
           failures);
    expect(runDxfAcdsDataStorageProjection(true, directory, keepOutputs),
           "local binary DWG DataStorage to AC1027 ACDSDATA projection",
           failures);
    expect(runDxfAcdsDataStorageProjection(false, directory, keepOutputs,
                                           false, false, false, true),
           "local ASCII AC1027 ACDSDATA modeler with explicit paperspace owner",
           failures);
    expect(runDxfAcdsDataStorageProjection(true, directory, keepOutputs,
                                           false, false, false, true),
           "local binary AC1027 ACDSDATA modeler with explicit paperspace owner",
           failures);
    expect(runDxfAcdsBlockModelerProjection(false, directory, keepOutputs),
           "local ASCII AC1027 ACDSDATA carrier follows block owner and INSERT",
           failures);
    expect(runDxfAcdsBlockModelerProjection(true, directory, keepOutputs),
           "local binary AC1027 ACDSDATA carrier follows block owner and INSERT",
           failures);
    expect(runDxfAcdsBlockModelerRejectsOrphanAssociation(
               false, directory),
           "local ASCII AC1027 block modeler rejects orphan ACDSDATA owner and preserves destination",
           failures);
    expect(runDxfAcdsBlockModelerRejectsOrphanAssociation(
               true, directory),
           "local binary AC1027 block modeler rejects orphan ACDSDATA owner and preserves destination",
           failures);
    expect(runDxfAcdsBlockModelerRejectsMismatchedOwner(
               false, directory),
           "local ASCII AC1027 block modeler rejects owner mismatch and preserves destination",
           failures);
    expect(runDxfAcdsBlockModelerRejectsMismatchedOwner(
               true, directory),
           "local binary AC1027 block modeler rejects owner mismatch and preserves destination",
           failures);
    expect(runDxfAcdsBlockModelerRejectsMismatchedOwner(
               false, directory, true),
           "local ASCII AC1027 modelspace modeler rejects foreign owner and preserves destination",
           failures);
    expect(runDxfAcdsBlockModelerRejectsMismatchedOwner(
               true, directory, true),
           "local binary AC1027 modelspace modeler rejects foreign owner and preserves destination",
           failures);
    expect(runDxfAcdsBlockModelerRejectsMismatchedOwner(
               false, directory, false, DRW::REGION),
           "local ASCII AC1027 block REGION rejects owner mismatch transactionally",
           failures);
    expect(runDxfAcdsBlockModelerRejectsMismatchedOwner(
               true, directory, false, DRW::REGION),
           "local binary AC1027 block REGION rejects owner mismatch transactionally",
           failures);
    expect(runDxfAcdsRegionWithoutHistoryProjection(false, directory,
                                                    keepOutputs),
           "local ASCII AC1027 REGION ACDSDATA projection without history",
           failures);
    expect(runDxfAcdsRegionWithoutHistoryProjection(true, directory,
                                                    keepOutputs),
           "local binary AC1027 REGION ACDSDATA projection without history",
           failures);
    expect(runDxfAcdsMultipleDataStorageProjection(
               false, directory, keepOutputs),
           "local ASCII multi-modeler ACDS projection with thumbnails",
           failures);
    expect(runDxfAcdsMultipleDataStorageProjection(
               true, directory, keepOutputs),
           "local binary multi-modeler ACDS projection with thumbnails",
           failures);
    expect(runAcdsHistoryCallbackCapture(),
           "local typed ACIS history/evaluation callback retention",
           failures);
    expect(runDxfAcShExtrusionProjectionCapture(directory, false),
           "local DXF ACSH extrusion projection captures fixed fields atomically",
           failures);
    expect(runDxfAcShExtrusionProjectionCapture(directory, true),
           "local DXF ACSH extrusion projection declines malformed transform count",
           failures);
    expect(runDxfAcShExtrusionProjectionCapture(directory, false, 0, 128),
           "local DXF ACSH extrusion projection accepts int16 miter options",
           failures);
    expect(runDxfAcShExtrusionProjectionCapture(directory, false, 4, 2),
           "local DXF ACSH extrusion projection rejects unknown alignment options",
           failures);
    expect(runDxfTypedAcdsPrimitiveRoundTrip(false, directory, keepOutputs),
           "local ASCII typed ACDS BOX closure round-trip", failures);
    expect(runDxfTypedAcdsPrimitiveRoundTrip(true, directory, keepOutputs),
           "local binary typed ACDS BOX closure round-trip", failures);
    expect(runDxfTypedAcdsPrimitiveRoundTrip(false, directory, false, 1),
           "local ASCII typed ACDS BOX refuses unsupported CMC method atomically",
           failures);
    expect(runDxfTypedAcdsPrimitiveRoundTrip(true, directory, false, 2),
           "local binary typed ACDS BOX refuses unknown CMC flags atomically",
           failures);
    expect(runDxfTypedAcdsPrimitiveRoundTrip(false, directory, false, 3),
           "local ASCII typed ACDS BOX refuses nonzero reserved CMC index atomically",
           failures);
    expect(runDxfEvaluationGraphRoundTrip(false, directory, keepOutputs),
           "local ASCII EvaluationGraph typed writer and handle remap",
           failures);
    expect(runDxfEvaluationGraphRoundTrip(true, directory, keepOutputs),
           "local binary EvaluationGraph typed writer and handle remap",
           failures);
    expect(runDxfAcdsDataStorageProjection(false, directory, keepOutputs,
                                           false, false, true),
           "local AC1027 ACDS projection accepts ODA-reassigned DWG class IDs",
           failures);
    expect(runDxfAcdsDataStorageProjection(false, directory, keepOutputs,
                                           true),
           "local ASCII AC1027 ACDS projection with reversed object callbacks",
           failures);
    expect(runDxfAcdsDataStorageProjection(true, directory, keepOutputs,
                                           true),
           "local binary AC1027 ACDS projection with reversed object callbacks",
           failures);
    expect(runDxfAcdsDataStorageProjection(false, directory, keepOutputs,
                                           false, true),
           "local ASCII AC1027 ACDS projection with reversed entity order",
           failures);
    expect(runDxfAcdsDataStorageProjection(true, directory, keepOutputs,
                                           false, true),
           "local binary AC1027 ACDS projection with reversed entity order",
           failures);
    expect(runDxfAcdsHistoryClosureRejectsAmbiguity(directory, true),
           "local DWG ACDS projection rejects duplicate history proxies",
           failures);
    expect(runDxfAcdsHistoryClosureRejectsAmbiguity(directory, false),
           "local DWG ACDS projection rejects ambiguous material dictionaries",
           failures);
    expect(runDxfAcdsHistoryClosureRejectsMixedClasses(directory),
           "local DWG ACDS projection rejects unrelated custom classes and raw proxies",
           failures);
    expect(runDxfAcdsSchemaFingerprintRejectsMismatch(directory),
           "local DWG ACDS projection rejects unqualified schema fingerprints",
           failures);
    expect(runDxfAcdsHistoryClosureRejectsMalformedEdges(directory),
           "local DWG ACDS projection rejects malformed history closure edges",
           failures);
    expect(runDxfAcdsModelerOwnerRejectsMalformed(false, false, "FC20"),
           "local DXF rejects ASM_Data association without an owner key",
           failures);
    expect(runDxfAcdsModelerOwnerRejectsMalformed(true, true, "FC20"),
           "local DXF rejects ambiguous duplicate ASM_Data owner keys",
           failures);
    expect(runDxfAcdsModelerOwnerRejectsMalformed(true, false, "FC99"),
           "local DXF rejects orphan ASM_Data owner keys",
           failures);
    expect(runDxfAcdsModelerOwnerRejectsMalformed(true, false, "FC20", true),
           "local DXF rejects ASM_Data keys ambiguous across modeler entities",
           failures);
    expect(runDxfAcdsModelerOwnerRejectsMalformed(true, false, "ZZ"),
           "local DXF rejects malformed ASM_Data owner handles",
           failures);
    expect(runDxfModelerRejectsUnassociatedSab(sabPayload),
           "local DXF rejects unassociated AC1027 SAB entity payload", failures);
    expect(runDxfAc1027BodyAcdsProfileRefusal(directory, false),
           "local ASCII DXF keeps modern BODY AcDs association unqualified and preserves destination",
           failures);
    expect(runDxfAc1027BodyAcdsProfileRefusal(directory, true),
           "local binary DXF keeps modern BODY AcDs association unqualified and preserves destination",
           failures);
    expect(runDxfModelerRejectsDwgFramePayload(),
           "local DXF rejects DWG modeler frame bytes as ACIS", failures);
    expect(runModelerPayloadStatusTests(),
           "modeler carrier status distinguishes unknown/empty/present/missing/contradictory evidence",
           failures);
    expect(runDxfSurfaceSatCarrierRoundTrip(),
           "local DXF AC1024 surface SAT text carrier round-trip", failures);
    expect(runDxfSurfaceRejectsUnassociatedSab(sabPayload),
           "local DXF rejects unassociated AC1027 surface SAB payload", failures);
    expect(runDxfMalformedModelerCarrier("ABC"),
           "local malformed DXF modeler odd hex rejection", failures);
    expect(runDxfMalformedModelerCarrier("GG"),
           "local malformed DXF modeler non-hex rejection", failures);
    expect(runDxfMixedModelerCarrierChunks(),
           "local mixed DXF modeler carrier chunk identity", failures);
    expect(runRawDwgReplayContract(),
           "local DWG raw-object/raw-section replay contract", failures);
    expect(runDwgReadOutcomeControls(directory),
           "bounded DWG partial/opaque/clean import observations and reset", failures);
    expect(runDwgReadReportBounds(),
           "DWG observation report bounds binary prefixes and optional stream failure", failures);
    expect(runXRecordRawReplayVersionContract(),
           "opaque XRECORD replay binds source version and preserves a rejected destination",
           failures);
    expect(runDwgLtypeTextAreaContract(directory, keepOutputs),
           "DWG LTYPE fixed text areas preserve empty/boundary text and reject overflow transactionally",
           failures);
    expect(runModelerDwgVersionValidation(),
           "local DWG modeler version range and empty-body validation", failures);
    expect(runModelerDwgSatV1Extraction(),
           "local AC1015/AC1018 SAT v1 extraction and same-revision ASCII/Binary DXF carriers",
           failures);
    expect(runModelerAc1021RelativeHistory(),
           "AC1021 relative modeler history refusal and retry", failures);
    expect(runModelerDxfWriterMatrix(directory, keepOutputs),
           "DXF modeler version/entity schema, SAT boundary and history matrix",
           failures);
    expect(runModelerBlockCensusTests(),
           "modeler stored block identity/owner/reachability census sensitivity",
           failures);
    expect(runModelerBlockCodecTests(directory, keepOutputs),
           "modeler raw and typed block/owner/carrier/INSERT codec handoff",
           failures);
    expect(runModelerBlockFailureTests(directory, keepOutputs),
           "modeler converter required-target/carrier rejection and fresh-data reuse",
           failures);
    expect(runHatchReferenceTests(directory, keepOutputs),
           "HATCH source-reference remap and multi-path wire ordering",
           failures);
    expect(runHatchAdmissionTests(directory),
           "HATCH adapter boundary identity and logical-owner admission",
           failures);
    expect(runHatchAdapterTests(directory),
           "HATCH adapter early identities and incoming reference composition",
           failures);
    expect(runHatchPublicationTests(directory),
           "HATCH adapter actual identity/type/owner publication proof",
           failures);
    expect(runHatchSameDataTests(directory),
           "HATCH same-data source identity, child lifetime and late-failure retry",
           failures);
    expect(runDwgHatchGradientCmc(directory),
           "DWG HATCH gradient CMC read/write projection and independent wire contract",
           failures);
}

LocalDwgInterface::LocalDwgInterface(dwgRW* writer, DRW::Version expectedVersion, bool registerOuterAnnotativeAppId, std::uint32_t expectedOuterAnnotativeAppIdHandle, bool writeOuterAnnotativeAttdef)
        : writer_(writer), expectedVersion_(expectedVersion),
          registerOuterAnnotativeAppId_(registerOuterAnnotativeAppId),
          expectedOuterAnnotativeAppIdHandle_(
              expectedOuterAnnotativeAppIdHandle),
          writeOuterAnnotativeAttdef_(writeOuterAnnotativeAttdef) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }

void LocalDwgInterface::writeHeader(DRW_Header& data)  {
        // Keep the locally generated case independent of external files while
        // still exercising the production header encoder.
        data.vars.clear();
    }

void LocalDwgInterface::writeDwgClasses()  {
        if (writer_ != nullptr) {
            registeredGroup_ = writer_->registerDwgGroupDictionaryEntry(
                "LOCAL_GROUP", 0xA600u);
            registeredDictionary_ = writer_->registerDwgNamedObjectDictionaryEntry(
                "LOCAL_DICTIONARY", 0xA601u);
            registeredLayoutDictionary_ =
                writer_->registerDwgNamedObjectDictionaryEntry(
                    "ACAD_LAYOUT", kLayoutDictionaryHandle);
            registeredPlotSettingsDictionary_ =
                writer_->registerDwgNamedObjectDictionaryEntry(
                    "ACAD_PLOTSETTINGS", kPlotSettingsDictionaryHandle);
            registeredPlotSettings_ = registeredPlotSettingsDictionary_
                && writer_->registerPlotSettingsObjectClass(0xA603u);
            DRW_MLeaderStyle mleaderRegistration;
            mleaderRegistration.handle = 0xA900u;
            registeredMLeaderStyle_ = writer_->registerMLeaderStyleObjectClass(
                &mleaderRegistration);
            DRW_DictionaryVar dictionaryVarRegistration;
            dictionaryVarRegistration.handle = 0xB000u;
            registeredDictionaryVar_ = writer_->registerDictionaryVarObjectClass(
                &dictionaryVarRegistration);
            DRW_DictionaryWithDefault dictionaryWithDefaultRegistration;
            dictionaryWithDefaultRegistration.handle = 0xB100u;
            registeredDictionaryWithDefault_ =
                writer_->registerDictionaryWithDefaultObjectClass(
                    &dictionaryWithDefaultRegistration);
            DRW_SortEntsTable sortEntsRegistration;
            sortEntsRegistration.handle = 0xB200u;
            registeredSortEntsTable_ = writer_->registerSortEntsTableObjectClass(
                &sortEntsRegistration);
            DRW_FieldList fieldListRegistration;
            fieldListRegistration.handle = 0xB300u;
            registeredFieldList_ = writer_->registerFieldListObjectClass(
                &fieldListRegistration);
            DRW_Field fieldRegistration;
            fieldRegistration.handle = 0xB400u;
            registeredField_ = writer_->registerFieldObjectClass(
                &fieldRegistration);
            DRW_RasterVariables rasterRegistration;
            rasterRegistration.handle = 0xB500u;
            registeredRasterVariables_ = writer_->registerRasterVariablesObjectClass(
                &rasterRegistration);
            DRW_WipeoutVariables wipeoutRegistration;
            wipeoutRegistration.handle = 0xB600u;
            registeredWipeoutVariables_ = writer_->registerWipeoutVariablesObjectClass(
                &wipeoutRegistration);
            DRW_VisualStyle visualStyleRegistration;
            visualStyleRegistration.handle = 0xC000u;
            registeredVisualStyle_ = writer_->registerVisualStyleObjectClass(
                &visualStyleRegistration);
            DRW_RenderSettings renderSettingsRegistration;
            renderSettingsRegistration.handle = 0xC100u;
            registeredRenderSettings_ = writer_->registerRenderSettingsObjectClass(
                &renderSettingsRegistration);
            DRW_RenderSettings renderEnvironmentRegistration;
            renderEnvironmentRegistration.handle = 0xC200u;
            renderEnvironmentRegistration.m_kind = DRW_RenderSettings::Environment;
            registeredRenderEnvironment_ = writer_->registerRenderSettingsObjectClass(
                &renderEnvironmentRegistration);
            DRW_RenderSettings renderGlobalRegistration;
            renderGlobalRegistration.handle = 0xC300u;
            renderGlobalRegistration.m_kind = DRW_RenderSettings::Global;
            registeredRenderGlobal_ = writer_->registerRenderSettingsObjectClass(
                &renderGlobalRegistration);
            DRW_RenderSettings renderEntryRegistration;
            renderEntryRegistration.handle = 0xC400u;
            renderEntryRegistration.m_kind = DRW_RenderSettings::Entry;
            registeredRenderEntry_ = writer_->registerRenderSettingsObjectClass(
                &renderEntryRegistration);
            DRW_RenderSettings renderRapidRegistration;
            renderRapidRegistration.handle = 0xC600u;
            renderRapidRegistration.m_kind = DRW_RenderSettings::RapidRT;
            registeredRenderRapid_ = writer_->registerRenderSettingsObjectClass(
                &renderRapidRegistration);
            DRW_RenderSettings renderMentalRegistration;
            renderMentalRegistration.handle = 0xC700u;
            renderMentalRegistration.m_kind = DRW_RenderSettings::MentalRay;
            registeredRenderMental_ = writer_->registerRenderSettingsObjectClass(
                &renderMentalRegistration);
            if (expectedVersion_ <= DRW::AC1018) {
                DRW_Material materialRegistration;
                materialRegistration.handle = 0xC800u;
                registeredMaterial_ = writer_->registerMaterialObjectClass(
                    &materialRegistration);
            }
            if (writer_->getVersion() >= DRW::AC1018) {
                DRW_DbColor dbColorRegistration;
                dbColorRegistration.handle = 0xC900u;
                registeredDbColor_ = writer_->registerDbColorObjectClass(
                    &dbColorRegistration);
            }
            DRW_LightList lightListRegistration;
            lightListRegistration.handle = 0xCA00u;
            registeredLightList_ = writer_->registerLightListObjectClass(
                &lightListRegistration);
            DRW_Scale scaleRegistration;
            scaleRegistration.handle = 0xCB00u;
            registeredScale_ = writer_->registerScaleObjectClass(&scaleRegistration);
            DRW_IDBuffer idBufferRegistration;
            idBufferRegistration.handle = 0xCC00u;
            registeredIDBuffer_ = writer_->registerIDBufferObjectClass(
                &idBufferRegistration);
            DRW_LayerIndex layerIndexRegistration;
            layerIndexRegistration.handle = 0xCD00u;
            registeredLayerIndex_ = writer_->registerLayerIndexObjectClass(
                &layerIndexRegistration);
            DRW_SpatialIndex spatialIndexRegistration;
            spatialIndexRegistration.handle = 0xCE00u;
            registeredSpatialIndex_ = writer_->registerSpatialIndexObjectClass(
                &spatialIndexRegistration);
            if (writer_->getVersion() <= DRW::AC1021
                || writer_->getVersion() == DRW::AC1024
                || writer_->getVersion() == DRW::AC1027
                || writer_->getVersion() == DRW::AC1032) {
                DRW_TableStyle tableStyleRegistration;
                tableStyleRegistration.handle = 0xCF00u;
                registeredTableStyle_ = writer_->registerTableStyleObjectClass(
                    &tableStyleRegistration);
                if (writer_->getVersion() == DRW::AC1024
                    || writer_->getVersion() == DRW::AC1027
                    || writer_->getVersion() == DRW::AC1032) {
                    tableStyleRegistration.handle = 0xCF01u;
                    registeredTableStyle_ =
                        writer_->registerTableStyleObjectClass(
                            &tableStyleRegistration)
                        && registeredTableStyle_;
                    tableStyleRegistration.handle = 0xCF02u;
                    registeredTableStyle_ =
                        writer_->registerTableStyleObjectClass(
                            &tableStyleRegistration)
                        && registeredTableStyle_;
                }
            }
            if (writer_->getVersion() == DRW::AC1021) {
                DRW_CellStyleMap cellStyleMapRegistration;
                cellStyleMapRegistration.handle = 0xCF10u;
                registeredCellStyleMap_ =
                    writer_->registerCellStyleMapObjectClass(
                        &cellStyleMapRegistration);
            }
            DRW_SpatialFilter spatialFilterRegistration;
            spatialFilterRegistration.handle = 0xD000u;
            registeredSpatialFilter_ = writer_->registerSpatialFilterObjectClass(
                &spatialFilterRegistration);
            DRW_GeoData geoDataRegistration;
            geoDataRegistration.handle = 0xD100u;
            registeredGeoData_ = writer_->registerGeoDataObjectClass(
                &geoDataRegistration);
            DRW_GeoData geoDataV2Registration;
            geoDataV2Registration.handle = 0xD200u;
            registeredGeoDataV2_ = writer_->registerGeoDataObjectClass(
                &geoDataV2Registration);
            DRW_UnderlayDefinition pdfUnderlayRegistration;
            pdfUnderlayRegistration.handle = 0xD300u;
            pdfUnderlayRegistration.kind = DRW_UnderlayDefinition::PDF;
            registeredPdfUnderlay_ =
                writer_->registerUnderlayDefinitionObjectClass(
                    &pdfUnderlayRegistration);
            DRW_UnderlayDefinition dgnUnderlayRegistration;
            dgnUnderlayRegistration.handle = 0xD400u;
            dgnUnderlayRegistration.kind = DRW_UnderlayDefinition::DGN;
            registeredDgnUnderlay_ =
                writer_->registerUnderlayDefinitionObjectClass(
                    &dgnUnderlayRegistration);
            DRW_UnderlayDefinition dwfUnderlayRegistration;
            dwfUnderlayRegistration.handle = 0xD500u;
            dwfUnderlayRegistration.kind = DRW_UnderlayDefinition::DWF;
            registeredDwfUnderlay_ =
                writer_->registerUnderlayDefinitionObjectClass(
                    &dwfUnderlayRegistration);
            if (writer_->getVersion() >= DRW::AC1021) {
                DRW_PlaneSurface planeSurfaceRegistration;
                DRW_ExtrudedSurface extrudedSurfaceRegistration;
                DRW_RevolvedSurface revolvedSurfaceRegistration;
                DRW_SweptSurface sweptSurfaceRegistration;
                DRW_LoftedSurface loftedSurfaceRegistration;
                DRW_NurbsSurface nurbsSurfaceRegistration;
                planeSurfaceRegistration.handle = 0xFB00u;
                extrudedSurfaceRegistration.handle = 0xFB01u;
                revolvedSurfaceRegistration.handle = 0xFB02u;
                sweptSurfaceRegistration.handle = 0xFB03u;
                loftedSurfaceRegistration.handle = 0xFB04u;
                nurbsSurfaceRegistration.handle = 0xFB05u;
                registeredSurfaceClasses_ =
                    writer_->registerSurfaceEntityClass(
                        &planeSurfaceRegistration)
                    && writer_->registerDwgEntityClassInstance(
                        planeSurfaceRegistration.getDwgClassNum(),
                        planeSurfaceRegistration.handle)
                    && writer_->registerSurfaceEntityClass(
                        &extrudedSurfaceRegistration)
                    && writer_->registerDwgEntityClassInstance(
                        extrudedSurfaceRegistration.getDwgClassNum(),
                        extrudedSurfaceRegistration.handle)
                    && writer_->registerSurfaceEntityClass(
                        &revolvedSurfaceRegistration)
                    && writer_->registerDwgEntityClassInstance(
                        revolvedSurfaceRegistration.getDwgClassNum(),
                        revolvedSurfaceRegistration.handle)
                    && writer_->registerSurfaceEntityClass(
                        &sweptSurfaceRegistration)
                    && writer_->registerDwgEntityClassInstance(
                        sweptSurfaceRegistration.getDwgClassNum(),
                        sweptSurfaceRegistration.handle)
                    && writer_->registerSurfaceEntityClass(
                        &loftedSurfaceRegistration)
                    && writer_->registerDwgEntityClassInstance(
                        loftedSurfaceRegistration.getDwgClassNum(),
                        loftedSurfaceRegistration.handle)
                    && writer_->registerSurfaceEntityClass(
                        &nurbsSurfaceRegistration)
                    && writer_->registerDwgEntityClassInstance(
                        nurbsSurfaceRegistration.getDwgClassNum(),
                        nurbsSurfaceRegistration.handle);
            }
            DRW_PointCloudDef pointCloudRegistration;
            pointCloudRegistration.handle = 0xD600u;
            pointCloudRegistration.m_kind = DRW_PointCloudDef::Definition;
            registeredPointCloudDefinition_ =
                writer_->registerPointCloudDefObjectClass(
                    &pointCloudRegistration);
            DRW_PointCloudDef pointCloudExRegistration;
            pointCloudExRegistration.handle = 0xD601u;
            pointCloudExRegistration.m_kind = DRW_PointCloudDef::DefinitionEx;
            registeredPointCloudDefinitionEx_ =
                writer_->registerPointCloudDefObjectClass(
                    &pointCloudExRegistration);
            DRW_PointCloudDef pointCloudReactorRegistration;
            pointCloudReactorRegistration.handle = 0xD602u;
            pointCloudReactorRegistration.m_kind = DRW_PointCloudDef::Reactor;
            registeredPointCloudReactor_ =
                writer_->registerPointCloudDefObjectClass(
                    &pointCloudReactorRegistration);
            DRW_PointCloudDef pointCloudReactorExRegistration;
            pointCloudReactorExRegistration.handle = 0xD603u;
            pointCloudReactorExRegistration.m_kind = DRW_PointCloudDef::ReactorEx;
            registeredPointCloudReactorEx_ =
                writer_->registerPointCloudDefObjectClass(
                    &pointCloudReactorExRegistration);
            DRW_PointCloudColorMap colorMapRegistration;
            colorMapRegistration.handle = 0xD800u;
            registeredPointCloudColorMap_ =
                writer_->registerPointCloudColorMapObjectClass(
                    &colorMapRegistration);
            DRW_NavisworksModelDef navisworksRegistration;
            navisworksRegistration.handle = 0xD900u;
            registeredNavisworksModelDef_ =
                writer_->registerNavisworksModelDefObjectClass(
                    &navisworksRegistration);
            DRW_SunStudy sunStudyRegistration;
            sunStudyRegistration.handle = 0xDA00u;
            registeredSunStudy_ = writer_->registerSunStudyObjectClass(
                &sunStudyRegistration);
            DRW_MotionPath motionPathRegistration;
            motionPathRegistration.handle = 0xDB00u;
            registeredMotionPath_ = writer_->registerMotionPathObjectClass(
                &motionPathRegistration);
            DRW_CurvePath curvePathRegistration;
            curvePathRegistration.handle = 0xDC00u;
            registeredCurvePath_ = writer_->registerCurvePathObjectClass(
                &curvePathRegistration);
            DRW_PointPath pointPathRegistration;
            pointPathRegistration.handle = 0xDD00u;
            registeredPointPath_ = writer_->registerPointPathObjectClass(
                &pointPathRegistration);
            DRW_ObjectPtr objectPtrRegistration;
            objectPtrRegistration.handle = 0xDE00u;
            registeredObjectPtr_ = writer_->registerObjectPtrObjectClass(
                &objectPtrRegistration);
            DRW_PartialViewingIndex partialViewingIndexRegistration;
            partialViewingIndexRegistration.handle = 0xDF00u;
            registeredPartialViewingIndex_ =
                writer_->registerPartialViewingIndexObjectClass(
                    &partialViewingIndexRegistration);
            DRW_Background solidBackgroundRegistration;
            solidBackgroundRegistration.handle = 0xE000u;
            solidBackgroundRegistration.m_kind = DRW_Background::Solid;
            registeredSolidBackground_ = writer_->registerBackgroundObjectClass(
                &solidBackgroundRegistration);
            DRW_Background gradientBackgroundRegistration;
            gradientBackgroundRegistration.handle = 0xE100u;
            gradientBackgroundRegistration.m_kind = DRW_Background::Gradient;
            registeredGradientBackground_ =
                writer_->registerBackgroundObjectClass(
                    &gradientBackgroundRegistration);
            DRW_Background groundPlaneBackgroundRegistration;
            groundPlaneBackgroundRegistration.handle = 0xE200u;
            groundPlaneBackgroundRegistration.m_kind =
                DRW_Background::GroundPlane;
            registeredGroundPlaneBackground_ =
                writer_->registerBackgroundObjectClass(
                    &groundPlaneBackgroundRegistration);
            DRW_Background imageBackgroundRegistration;
            imageBackgroundRegistration.handle = 0xE300u;
            imageBackgroundRegistration.m_kind = DRW_Background::Image;
            registeredImageBackground_ =
                writer_->registerBackgroundObjectClass(
                    &imageBackgroundRegistration);
            DRW_Background iblBackgroundRegistration;
            iblBackgroundRegistration.handle = 0xE400u;
            iblBackgroundRegistration.m_kind = DRW_Background::Ibl;
            registeredIblBackground_ = writer_->registerBackgroundObjectClass(
                &iblBackgroundRegistration);
            DRW_Background skylightBackgroundRegistration;
            skylightBackgroundRegistration.handle = 0xE500u;
            skylightBackgroundRegistration.m_kind = DRW_Background::Skylight;
            registeredSkylightBackground_ =
                writer_->registerBackgroundObjectClass(
                    &skylightBackgroundRegistration);
            DRW_TvDeviceProperties tvDeviceRegistration;
            tvDeviceRegistration.handle = 0xEA00u;
            registeredTvDeviceProperties_ =
                writer_->registerTvDevicePropertiesObjectClass(
                    &tvDeviceRegistration);
            DRW_VxControl vxControlRegistration;
            vxControlRegistration.handle = 0xEB00u;
            registeredVxControl_ = writer_->registerVxControlObjectClass(
                &vxControlRegistration);
            DRW_VxTableRecord vxTableRecordRegistration;
            vxTableRecordRegistration.handle = 0xEC00u;
            registeredVxTableRecord_ =
                writer_->registerVxTableRecordObjectClass(
                    &vxTableRecordRegistration);
            // RTEXT and ARCALIGNEDTEXT are already part of the writer's
            // typed class manifest.  Stage their fixed entity handles with
            // the entity-instance ledger before CLASSES is serialized; raw
            // class registration here would create a second identity and
            // remap the wire class number.
            registeredRText_ = writer_->registerDwgEntityClassInstance(
                DRW_RText::kDwgClassNum, 0xED00u);
            registeredArcAlignedText_ =
                writer_->registerDwgEntityClassInstance(
                    DRW_ArcAlignedText::kDwgClassNum, 0xED01u);
            // HELIX is a typed custom entity (class 503) already present in
            // the writer's class manifest. Stage its fixed instance before
            // CLASSES so the entity object map and class identity agree.
            registeredHelix_ = writer_->registerDwgEntityClassInstance(
                DRW_Helix::kDwgClassNum, 0xEE00u);
            if (expectedVersion_ >= DRW::AC1018) {
                registeredCamera_ = writer_->registerDwgEntityClassInstance(
                    DRW_Camera::kDwgClassNum, 0xEF00u);
            }
            if (expectedVersion_ >= DRW::AC1021) {
                registeredLight_ = writer_->registerDwgEntityClassInstance(
                    DRW_Light::kDwgClassNum, 0xF600u);
            }
            if (expectedVersion_ >= DRW::AC1018) {
                registeredMesh_ = writer_->registerDwgEntityClassInstance(
                    DRW_Mesh::kDwgClassNum, 0xF700u);
            }
            if (expectedVersion_ >= DRW::AC1021) {
                DRW_DimensionAssociation dimAssocRegistration;
                dimAssocRegistration.handle = 0xF000u;
                registeredDimensionAssociation_ =
                    writer_->registerDimensionAssociationObjectClass(
                        &dimAssocRegistration);
                DRW_EvaluationGraph evaluationGraphRegistration;
                evaluationGraphRegistration.handle = 0xF100u;
                registeredEvaluationGraph_ =
                    writer_->registerEvaluationGraphObjectClass(
                        &evaluationGraphRegistration);
            }
            if (expectedVersion_ >= DRW::AC1021) {
                DRW_Section sectionManagerRegistration;
                sectionManagerRegistration.handle = 0xE700u;
                sectionManagerRegistration.m_kind = DRW_Section::Manager;
                registeredSectionManager_ = writer_->registerSectionObjectClass(
                    &sectionManagerRegistration);
                DRW_Section sectionSettingsRegistration;
                sectionSettingsRegistration.handle = 0xE800u;
                sectionSettingsRegistration.m_kind = DRW_Section::Settings;
                registeredSectionSettings_ = writer_->registerSectionObjectClass(
                    &sectionSettingsRegistration);
            }
        }
    }
}
