// SPDX-License-Identifier: GPL-2.0-or-later
#line 2202 "tests/dimassoc_dwg_encoder_allocation_tests.cpp"
namespace {

LayerIndexProbe makeLayerIndex() {
    LayerIndexProbe object;
    object.handle = 0xB700u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.timestamp1 = 2461000u;
    object.timestamp2 = 43210u;
    object.entries = {
        {0, "0", 0x31u},
        {1, "LOCAL_LAYER", 0x32u}
    };
    return object;
}

SpatialIndexProbe makeSpatialIndex() {
    SpatialIndexProbe object;
    object.handle = 0xB800u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.timestamp1 = 2461000u;
    object.timestamp2 = 43210u;
    return object;
}

template <typename Probe>
bool sweepIndexObject(const char* name, const Probe& object,
                      ImageDefinitionStreams mode,
                      DRW::Version inlineVersion = DRW::AC1012) {
    const DRW::Version version =
        mode == ImageDefinitionStreams::R13InlineSeparateArguments
            ? inlineVersion
            : mode == ImageDefinitionStreams::R2004DetachedHandles
                ? DRW::AC1018 : DRW::AC1021;
    const auto encode = [&object](DRW::Version v, dwgBufferW* body,
                                  dwgBufferW* strings, dwgBufferW* handles) {
        return object.encodeDwg(v, body, strings, handles);
    };
    const auto outputs = [mode](dwgBufferW& body, dwgBufferW& strings,
                                dwgBufferW& handles) {
        dwgBufferW* stringOutput = nullptr;
        dwgBufferW* handleOutput = nullptr;
        switch (mode) {
        case ImageDefinitionStreams::R13InlineSeparateArguments:
        case ImageDefinitionStreams::R2004DetachedHandles:
        case ImageDefinitionStreams::Separate:
            stringOutput = &strings;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SharedStringAndHandle:
            stringOutput = &strings;
            handleOutput = &strings;
            break;
        case ImageDefinitionStreams::AllBody:
            break;
        case ImageDefinitionStreams::BodyStringDetachedHandles:
            stringOutput = &body;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SeparateStringBodyHandles:
            stringOutput = &strings;
            handleOutput = &body;
            break;
        }
        return EncoderOutputs{stringOutput, handleOutput};
    };
    static const char* const names[] = {
        "inline-separate-arguments", "AC1018-detached-handles", "separate",
        "shared-string-handle", "all-body", "body-string-detached-handles",
        "separate-string-body-handles"
    };
    return sweepTransactionalEncoder(name,
        names[static_cast<std::size_t>(mode)], version, encode, outputs);
}

ObjectPtrProbe makeObjectPtr() {
    ObjectPtrProbe object;
    object.handle = 0xB900u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    return object;
}

PartialViewingIndexProbe makePartialViewingIndex() {
    PartialViewingIndexProbe object;
    object.handle = 0xBA00u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.m_entries = {
        {{0.0, 1.0, 2.0}, {3.0, 4.0, 5.0}, 0x31u},
        {{6.0, 7.0, 8.0}, {9.0, 10.0, 11.0}, 0x32u}
    };
    return object;
}

PointCloudDefProbe makePointCloudDefinition(DRW_PointCloudDef::Kind kind) {
    PointCloudDefProbe object;
    object.handle = 0xBB00u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.m_kind = kind;
    object.m_classVersion = 3;
    object.m_sourceFilename = "point-cloud-transaction-source.rcs";
    object.m_isLoaded = true;
    object.m_pointCount = 0x123456789u;
    object.m_extentsMin = DRW_Coord{-10.0, -20.0, -30.0};
    object.m_extentsMax = DRW_Coord{10.0, 20.0, 30.0};
    return object;
}

NavisworksModelDefProbe makeNavisworksModelDef() {
    NavisworksModelDefProbe object;
    object.handle = 0xBC00u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.m_flags = 0x1234;
    object.m_path = "models/transaction-probe.nwd";
    object.m_status = true;
    object.m_minExtent = DRW_Coord{-12.0, -23.0, -34.0};
    object.m_maxExtent = DRW_Coord{12.0, 23.0, 34.0};
    object.m_hostDrawingVisibility = true;
    return object;
}

PointCloudColorMapProbe makePointCloudColorMap() {
    PointCloudColorMapProbe object;
    object.handle = 0xBD00u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.m_classVersion = 4;
    object.m_defaultIntensityColorScheme = "intensity-spectrum";
    object.m_defaultElevationColorScheme = "elevation-gradient";
    object.m_defaultClassificationColorScheme = "classification-palette";
    object.m_colorRampCount = 2u;
    object.m_colorRamps = {
        {2, 2u, {"ground", "canopy"}},
        {5, 1u, {"water"}}
    };
    object.m_classificationColorRampCount = 1u;
    object.m_classificationColorRamps = {{3, 2u, {"road", "rail"}}};
    return object;
}

SunStudyProbe makeSunStudy() {
    SunStudyProbe object;
    object.handle = 0xBE00u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.m_classVersion = 2;
    object.m_setupName = "transaction study";
    object.m_description = "generated allocation rollback";
    object.m_sheetSetName = "sheet set";
    object.m_sheetSubsetName = "subset";
    object.m_outputType = 0;
    object.m_useSubset = true;
    object.m_selectDatesFromCalendar = true;
    object.m_dates = {{2451545, 1000}, {2451546, 2000}};
    object.m_selectRangeOfDates = true;
    object.m_startTime = 10;
    object.m_endTime = 20;
    object.m_interval = 2;
    object.m_hours = {true, false, true, true};
    object.m_shadePlotType = 3;
    object.m_viewportCount = 2;
    object.m_rowCount = 1;
    object.m_columnCount = 2;
    object.m_spacing = 0.5;
    object.m_lockViewports = true;
    object.m_labelViewports = false;
    object.m_pageSetupWizardHandle = 0x31u;
    object.m_viewHandle = 0x32u;
    object.m_visualStyleHandle = 0x33u;
    object.m_textStyleHandle = 0x34u;
    return object;
}

RenderSettingsProbe makeRenderSettings() {
    RenderSettingsProbe object;
    object.handle = 0xBF00u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.m_kind = DRW_RenderSettings::Settings;
    object.m_classVersion = 2;
    object.m_name = "transaction render preset";
    object.m_longs = {2, 7};
    object.m_strings = {object.m_name, "preview.png", "receipt text"};
    object.m_bools = {true, false, true, false};
    object.m_displayIndex = 7;
    object.m_fogEnabled = true;
    object.m_backfacesEnabled = true;
    return object;
}

SectionProbe makeSectionManager() {
    SectionProbe object;
    object.handle = 0xC000u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.m_kind = DRW_Section::Manager;
    object.m_isLive = true;
    object.m_sectionHandles = {0x31u, 0x32u, 0x33u};
    return object;
}

SectionProbe makeSectionSettings() {
    SectionProbe object;
    object.handle = 0xC010u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.m_kind = DRW_Section::Settings;
    object.m_classVersion = 2;
    object.m_sectionType = 1;
    object.m_generationOptions = 3;
    object.m_currentType = 1;
    object.m_typeCount = 1;
    DRW_SectionTypeSettings type;
    type.m_type = 1;
    type.m_generation = 2;
    type.m_numSources = 1;
    type.m_sourceHandles = {0x31u};
    type.m_destinationBlockHandle = 0x32u;
    type.m_destinationFile = "section-output.dwg";
    type.m_numGeometrySettings = 1;
    DRW_SectionGeometrySettings geometry;
    geometry.m_numGeometries = 2;
    geometry.m_hexIndex = 4;
    geometry.m_flags = 3;
    geometry.m_color = 5;
    geometry.m_layer = "SECTION_LAYER";
    geometry.m_lineType = "Continuous";
    geometry.m_lineTypeScale = 1.25;
    geometry.m_plotStyle = "Normal";
    geometry.m_lineWeight = 25;
    geometry.m_hatchPattern = "SOLID";
    geometry.m_hatchAngle = 0.25;
    geometry.m_hatchSpacing = 0.5;
    geometry.m_hatchScale = 1.0;
    type.m_geometry.push_back(geometry);
    object.m_types.push_back(type);
    return object;
}

MotionPathProbe makeMotionPath() {
    MotionPathProbe object;
    object.handle = 0xC100u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.m_classVersion = 3;
    object.m_cameraPathHandle = 0x31u;
    object.m_targetPathHandle = 0x32u;
    object.m_viewTableHandle = 0x33u;
    object.m_frames = 120;
    object.m_frameRate = 24;
    object.m_cornerDeceleration = true;
    return object;
}

CurvePathProbe makeCurvePath() {
    CurvePathProbe object;
    object.handle = 0xC200u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.m_classVersion = 4;
    object.m_entityHandle = 0x31u;
    return object;
}

PointPathProbe makePointPath() {
    PointPathProbe object;
    object.handle = 0xC300u;
    object.parentHandle = 0x20u;
    object.reactorHandles = {0x21u, 0x22u};
    object.setDwgCommonObjectState(2, 1u, false);
    object.xDictHandle = 0x23u;
    object.m_classVersion = 5;
    object.m_point = DRW_Coord{1.25, -2.5, 3.75};
    return object;
}

GeoDataProbe makeGeoData(DRW::Version targetVersion) {
    GeoDataProbe geo;
    geo.handle = 0xA900u;
    geo.parentHandle = 0x20u;
    geo.reactorHandles = {0x21u, 0x22u};
    geo.setDwgCommonObjectState(2, 1u, false);
    geo.xDictHandle = 0x23u;
    geo.m_version = targetVersion >= DRW::AC1021 ? 2 : 1;
    geo.m_hostBlockHandle = 0x30u;
    geo.m_coordinatesType = 2;
    geo.m_designPoint = DRW_Coord{100.0, 200.0, 300.0};
    geo.m_referencePoint = DRW_Coord{10.0, 20.0, 30.0};
    geo.m_upDirection = DRW_Coord{0.0, 0.0, 1.0};
    geo.m_northDirection = DRW_Coord{0.0, 1.0, 0.0};
    geo.m_horizontalUnitScale = 1.5;
    geo.m_verticalUnitScale = 2.5;
    geo.m_horizontalUnits = 2;
    geo.m_verticalUnits = 3;
    geo.m_scaleEstimationMethod = 1;
    geo.m_userSpecifiedScaleFactor = 1.25;
    geo.m_enableSeaLevelCorrection = true;
    geo.m_seaLevelElevation = 4.5;
    geo.m_coordinateProjectionRadius = 6.5;
    geo.m_coordinateSystemDefinition = "local coordinate system";
    geo.m_geoRssTag = "geo rss tag";
    geo.m_observationFromTag = "observation source";
    geo.m_observationToTag = "observation destination";
    geo.m_observationCoverageTag = "observation coverage";
    geo.m_points = {
        {{1.0, 2.0, 3.0}, {4.0, 5.0, 6.0}},
        {{7.0, 8.0, 9.0}, {10.0, 11.0, 12.0}}
    };
    geo.m_faces = {{0, 1, 0}};
    if (targetVersion == DRW::AC1021 || targetVersion == DRW::AC1024) {
        geo.m_civilTail.m_northDirectionDegrees = 30.0;
        geo.m_civilTail.m_northDirectionRadians = 0.5235987755982988;
        geo.m_civilTail.m_scaleEstimationMethod = 2;
        geo.m_civilTail.m_userSpecifiedScaleFactor = 2.0;
        geo.m_civilTail.m_enableSeaLevelCorrection = true;
        geo.m_civilTail.m_seaLevelElevation = 7.0;
        geo.m_civilTail.m_coordinateProjectionRadius = 8.0;
    }
    return geo;
}

bool sweepGeoData(ImageDefinitionStreams mode) {
    const DRW::Version version =
        mode == ImageDefinitionStreams::R13InlineSeparateArguments
            ? DRW::AC1012
            : mode == ImageDefinitionStreams::R2004DetachedHandles
                ? DRW::AC1018 : DRW::AC1021;
    const GeoDataProbe geo = makeGeoData(version);
    const auto encode = [&geo](DRW::Version v, dwgBufferW* body,
                               dwgBufferW* strings, dwgBufferW* handles) {
        return geo.encodeDwg(v, body, strings, handles);
    };
    const auto outputs = [mode](dwgBufferW& body, dwgBufferW& strings,
                                dwgBufferW& handles) {
        dwgBufferW* stringOutput = nullptr;
        dwgBufferW* handleOutput = nullptr;
        switch (mode) {
        case ImageDefinitionStreams::R13InlineSeparateArguments:
        case ImageDefinitionStreams::R2004DetachedHandles:
        case ImageDefinitionStreams::Separate:
            stringOutput = &strings;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SharedStringAndHandle:
            stringOutput = &strings;
            handleOutput = &strings;
            break;
        case ImageDefinitionStreams::AllBody:
            break;
        case ImageDefinitionStreams::BodyStringDetachedHandles:
            stringOutput = &body;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SeparateStringBodyHandles:
            stringOutput = &strings;
            handleOutput = &body;
            break;
        }
        return EncoderOutputs{stringOutput, handleOutput};
    };
    static const char* const names[] = {
        "AC1012-inline", "AC1018-detached-handles", "separate",
        "shared-string-handle", "all-body", "body-string-detached-handles",
        "separate-string-body-handles"
    };
    return sweepTransactionalEncoder("GEODATA",
        names[static_cast<std::size_t>(mode)], version, encode, outputs);
}

bool sweepImageDefinition(ImageDefinitionStreams mode) {
    const DRW::Version version = mode == ImageDefinitionStreams::R13InlineSeparateArguments
        ? DRW::AC1012
        : mode == ImageDefinitionStreams::R2004DetachedHandles
            ? DRW::AC1018 : DRW::AC1021;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    const ImageDefinitionProbe definition = makeImageDefinition();
    dwgBufferW cleanBody(&codec), cleanStrings(&codec), cleanHandles(&codec);
    seed(cleanBody, cleanStrings, cleanHandles);
    const auto outputs = [mode](dwgBufferW& body, dwgBufferW& strings,
                                dwgBufferW& handles) {
        dwgBufferW* stringOutput = nullptr;
        dwgBufferW* handleOutput = nullptr;
        switch (mode) {
        case ImageDefinitionStreams::R13InlineSeparateArguments:
        case ImageDefinitionStreams::R2004DetachedHandles:
            stringOutput = &strings;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::Separate:
            stringOutput = &strings;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SharedStringAndHandle:
            stringOutput = &strings;
            handleOutput = &strings;
            break;
        case ImageDefinitionStreams::AllBody:
            break;
        case ImageDefinitionStreams::BodyStringDetachedHandles:
            stringOutput = &body;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SeparateStringBodyHandles:
            stringOutput = &strings;
            handleOutput = &body;
            break;
        }
        return std::pair<dwgBufferW*, dwgBufferW*>(stringOutput, handleOutput);
    };
    const auto cleanOutputs = outputs(cleanBody, cleanStrings, cleanHandles);
    if (!definition.encodeDwg(version, &cleanBody, cleanOutputs.first,
                              cleanOutputs.second))
        return false;

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    seed(body, strings, handles);
    const auto output = outputs(body, strings, handles);
    allocationsBeforeFailure.store(1000000, std::memory_order_relaxed);
    const unsigned long beforeCalibration =
        failedAllocations.load(std::memory_order_relaxed);
    const bool calibrated = definition.encodeDwg(
        version, &body, output.first, output.second);
    const long allocations = 1000000
        - allocationsBeforeFailure.load(std::memory_order_relaxed);
    allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
    if (!calibrated || allocations <= 0
        || failedAllocations.load(std::memory_order_relaxed)
            != beforeCalibration)
        return false;

    for (long offset = 0; offset < allocations; ++offset) {
        dwgBufferW failedBody(&codec), failedStrings(&codec), failedHandles(&codec);
        seed(failedBody, failedStrings, failedHandles);
        const auto failedOutput = outputs(failedBody, failedStrings, failedHandles);
        const dwgBufferW originalBody = failedBody;
        const dwgBufferW originalStrings = failedStrings;
        const dwgBufferW originalHandles = failedHandles;
        const unsigned long beforeFailure =
            failedAllocations.load(std::memory_order_relaxed);
        allocationsBeforeFailure.store(offset, std::memory_order_relaxed);
        const bool encoded = definition.encodeDwg(
            version, &failedBody, failedOutput.first, failedOutput.second);
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
        if (encoded
            || failedAllocations.load(std::memory_order_relaxed)
                != beforeFailure + 1u
            || !same(failedBody, originalBody)
            || !same(failedStrings, originalStrings)
            || !same(failedHandles, originalHandles))
            return false;
        if (!definition.encodeDwg(version, &failedBody, failedOutput.first,
                                  failedOutput.second)
            || !same(failedBody, cleanBody)
            || !same(failedStrings, cleanStrings)
            || !same(failedHandles, cleanHandles))
            return false;
    }
    static const char* const names[] = {
        "AC1012-inline", "AC1018-detached-handles", "separate",
        "shared-string-handle", "all-body", "body-string-detached-handles",
        "separate-string-body-handles"
    };
    std::cout << "IMAGEDEF DWG encoder version=" << static_cast<int>(version)
              << ' ' << names[static_cast<std::size_t>(mode)]
              << ": allocation offsets=" << allocations
              << ", rollback/retry=PASS\n";
    return true;
}

PlotSettingsProbe makePlotSettings() {
    PlotSettingsProbe settings;
    settings.handle = 0xF100u;
    settings.parentHandle = 0x20u;
    settings.reactorHandles = {0x21u, 0x22u};
    settings.xDictHandle = 0x23u;
    settings.setDwgCommonObjectState(2, 1u, false);
    settings.pageSetupName = "layout setup";
    settings.printerConfig = "printer driver.pc3";
    settings.plotLayoutFlags = 3;
    settings.marginLeft = 0.25;
    settings.marginBottom = 0.5;
    settings.marginRight = 0.75;
    settings.marginTop = 1.0;
    settings.paperWidth = 210.0;
    settings.paperHeight = 297.0;
    settings.paperSize = "ISO A4";
    settings.plotOriginX = 1.5;
    settings.plotOriginY = -2.5;
    settings.paperUnits = 1;
    settings.plotRotation = 2;
    settings.plotType = 5;
    settings.windowMinX = -10.0;
    settings.windowMinY = -20.0;
    settings.windowMaxX = 30.0;
    settings.windowMaxY = 40.0;
    settings.plotViewName = "legacy plot view";
    settings.realWorldUnits = 2.0;
    settings.drawingUnits = 3.0;
    settings.currentStyleSheet = "monochrome.ctb";
    settings.scaleType = 4;
    settings.scaleFactor = 1.25;
    settings.paperImageOriginX = 0.125;
    settings.paperImageOriginY = 0.25;
    settings.shadePlotMode = 2;
    settings.shadePlotResLevel = 4;
    settings.shadePlotCustomDPI = 300;
    settings.plotViewHandle.ref = 0x34u;
    settings.shadePlotHandle.ref = 0x35u;
    return settings;
}

bool sweepPlotSettings(ImageDefinitionStreams mode) {
    const DRW::Version version = mode == ImageDefinitionStreams::R13InlineSeparateArguments
        ? DRW::AC1012
        : mode == ImageDefinitionStreams::R2004DetachedHandles
            ? DRW::AC1018 : DRW::AC1021;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    const PlotSettingsProbe settings = makePlotSettings();
    dwgBufferW cleanBody(&codec), cleanStrings(&codec), cleanHandles(&codec);
    seed(cleanBody, cleanStrings, cleanHandles);
    const auto outputs = [mode](dwgBufferW& body, dwgBufferW& strings,
                                dwgBufferW& handles) {
        dwgBufferW* stringOutput = nullptr;
        dwgBufferW* handleOutput = nullptr;
        switch (mode) {
        case ImageDefinitionStreams::R13InlineSeparateArguments:
        case ImageDefinitionStreams::R2004DetachedHandles:
        case ImageDefinitionStreams::Separate:
            stringOutput = &strings;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SharedStringAndHandle:
            stringOutput = &strings;
            handleOutput = &strings;
            break;
        case ImageDefinitionStreams::AllBody:
            break;
        case ImageDefinitionStreams::BodyStringDetachedHandles:
            stringOutput = &body;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SeparateStringBodyHandles:
            stringOutput = &strings;
            handleOutput = &body;
            break;
        }
        return std::pair<dwgBufferW*, dwgBufferW*>(stringOutput, handleOutput);
    };
    const auto cleanOutputs = outputs(cleanBody, cleanStrings, cleanHandles);
    if (!settings.encodeDwg(version, &cleanBody, cleanOutputs.first,
                            cleanOutputs.second))
        return false;

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    seed(body, strings, handles);
    const auto output = outputs(body, strings, handles);
    allocationsBeforeFailure.store(1000000, std::memory_order_relaxed);
    const unsigned long beforeCalibration =
        failedAllocations.load(std::memory_order_relaxed);
    const bool calibrated = settings.encodeDwg(
        version, &body, output.first, output.second);
    const long allocations = 1000000
        - allocationsBeforeFailure.load(std::memory_order_relaxed);
    allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
    if (!calibrated || allocations <= 0
        || failedAllocations.load(std::memory_order_relaxed)
            != beforeCalibration)
        return false;

    for (long offset = 0; offset < allocations; ++offset) {
        dwgBufferW failedBody(&codec), failedStrings(&codec), failedHandles(&codec);
        seed(failedBody, failedStrings, failedHandles);
        const auto failedOutput = outputs(failedBody, failedStrings, failedHandles);
        const dwgBufferW originalBody = failedBody;
        const dwgBufferW originalStrings = failedStrings;
        const dwgBufferW originalHandles = failedHandles;
        const unsigned long beforeFailure =
            failedAllocations.load(std::memory_order_relaxed);
        allocationsBeforeFailure.store(offset, std::memory_order_relaxed);
        const bool encoded = settings.encodeDwg(
            version, &failedBody, failedOutput.first, failedOutput.second);
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
        if (encoded
            || failedAllocations.load(std::memory_order_relaxed)
                != beforeFailure + 1u
            || !same(failedBody, originalBody)
            || !same(failedStrings, originalStrings)
            || !same(failedHandles, originalHandles))
            return false;
        if (!settings.encodeDwg(version, &failedBody, failedOutput.first,
                                failedOutput.second)
            || !same(failedBody, cleanBody)
            || !same(failedStrings, cleanStrings)
            || !same(failedHandles, cleanHandles))
            return false;
    }
    static const char* const names[] = {
        "AC1012-inline", "AC1018-detached-handles", "separate",
        "shared-string-handle", "all-body", "body-string-detached-handles",
        "separate-string-body-handles"
    };
    std::cout << "PLOTSETTINGS DWG encoder version="
              << static_cast<int>(version) << ' '
              << names[static_cast<std::size_t>(mode)]
              << ": allocation offsets=" << allocations
              << ", rollback/retry=PASS\n";
    return true;
}

LayoutProbe makeLayout() {
    LayoutProbe layout;
    layout.handle = 0xF180u;
    layout.parentHandle = 0x20u;
    layout.reactorHandles = {0x21u, 0x22u};
    layout.xDictHandle = 0x23u;
    layout.setDwgCommonObjectState(2, 1u, false);
    layout.pageSetupName = "layout setup";
    layout.printerConfig = "printer driver.pc3";
    layout.plotLayoutFlags = 3;
    layout.marginLeft = 0.25;
    layout.marginBottom = 0.5;
    layout.marginRight = 0.75;
    layout.marginTop = 1.0;
    layout.paperWidth = 210.0;
    layout.paperHeight = 297.0;
    layout.paperSize = "ISO A4";
    layout.plotOriginX = 1.5;
    layout.plotOriginY = -2.5;
    layout.paperUnits = 1;
    layout.plotRotation = 2;
    layout.plotType = 5;
    layout.windowMinX = -10.0;
    layout.windowMinY = -20.0;
    layout.windowMaxX = 30.0;
    layout.windowMaxY = 40.0;
    layout.plotViewName = "legacy plot view";
    layout.realWorldUnits = 2.0;
    layout.drawingUnits = 3.0;
    layout.currentStyleSheet = "monochrome.ctb";
    layout.scaleType = 4;
    layout.scaleFactor = 1.25;
    layout.paperImageOriginX = 0.125;
    layout.paperImageOriginY = 0.25;
    layout.shadePlotMode = 2;
    layout.shadePlotResLevel = 4;
    layout.shadePlotCustomDPI = 300;
    layout.name = "MODEL";
    layout.tabOrder = 2;
    layout.layoutFlags = 1;
    layout.ucsOrigin = DRW_Coord{1.0, 2.0, 3.0};
    layout.limMinX = -100.0;
    layout.limMinY = -200.0;
    layout.limMaxX = 100.0;
    layout.limMaxY = 200.0;
    layout.insPoint = DRW_Coord{4.0, 5.0, 6.0};
    layout.ucsXAxis = DRW_Coord{1.0, 0.0, 0.0};
    layout.ucsYAxis = DRW_Coord{0.0, 1.0, 0.0};
    layout.elevation = 7.0;
    layout.orthoViewType = 3;
    layout.extMin = DRW_Coord{-10.0, -20.0, -30.0};
    layout.extMax = DRW_Coord{10.0, 20.0, 30.0};
    layout.viewportCount = 2;
    layout.viewportHandles = {0x31u, 0x32u};
    layout.plotViewHandle.ref = 0x34u;
    layout.shadePlotHandle.ref = 0x35u;
    layout.paperSpaceBlockRecordHandle.ref = 0x36u;
    layout.lastActiveViewportHandle.ref = 0x37u;
    layout.baseUcsHandle.ref = 0x38u;
    layout.namedUcsHandle.ref = 0x39u;
    return layout;
}

bool sweepLayout(ImageDefinitionStreams mode) {
    const DRW::Version version = mode == ImageDefinitionStreams::R13InlineSeparateArguments
        ? DRW::AC1012
        : mode == ImageDefinitionStreams::R2004DetachedHandles
            ? DRW::AC1018 : DRW::AC1021;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    const LayoutProbe layout = makeLayout();
    const auto outputs = [mode](dwgBufferW& body, dwgBufferW& strings,
                                dwgBufferW& handles) {
        dwgBufferW* stringOutput = nullptr;
        dwgBufferW* handleOutput = nullptr;
        switch (mode) {
        case ImageDefinitionStreams::R13InlineSeparateArguments:
        case ImageDefinitionStreams::R2004DetachedHandles:
        case ImageDefinitionStreams::Separate:
            stringOutput = &strings;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SharedStringAndHandle:
            stringOutput = &strings;
            handleOutput = &strings;
            break;
        case ImageDefinitionStreams::AllBody:
            break;
        case ImageDefinitionStreams::BodyStringDetachedHandles:
            stringOutput = &body;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SeparateStringBodyHandles:
            stringOutput = &strings;
            handleOutput = &body;
            break;
        }
        return std::pair<dwgBufferW*, dwgBufferW*>(stringOutput, handleOutput);
    };

    dwgBufferW cleanBody(&codec), cleanStrings(&codec), cleanHandles(&codec);
    seed(cleanBody, cleanStrings, cleanHandles);
    const auto cleanOutput = outputs(cleanBody, cleanStrings, cleanHandles);
    if (!layout.encodeDwg(version, &cleanBody, cleanOutput.first,
                          cleanOutput.second))
        return false;

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    seed(body, strings, handles);
    const auto output = outputs(body, strings, handles);
    allocationsBeforeFailure.store(1000000, std::memory_order_relaxed);
    const unsigned long beforeCalibration =
        failedAllocations.load(std::memory_order_relaxed);
    const bool calibrated = layout.encodeDwg(
        version, &body, output.first, output.second);
    const long allocations = 1000000
        - allocationsBeforeFailure.load(std::memory_order_relaxed);
    allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
    if (!calibrated || allocations <= 0
        || failedAllocations.load(std::memory_order_relaxed)
            != beforeCalibration)
        return false;

    for (long offset = 0; offset < allocations; ++offset) {
        dwgBufferW failedBody(&codec), failedStrings(&codec), failedHandles(&codec);
        seed(failedBody, failedStrings, failedHandles);
        const auto failedOutput = outputs(
            failedBody, failedStrings, failedHandles);
        const dwgBufferW originalBody = failedBody;
        const dwgBufferW originalStrings = failedStrings;
        const dwgBufferW originalHandles = failedHandles;
        const unsigned long beforeFailure =
            failedAllocations.load(std::memory_order_relaxed);
        allocationsBeforeFailure.store(offset, std::memory_order_relaxed);
        const bool encoded = layout.encodeDwg(
            version, &failedBody, failedOutput.first, failedOutput.second);
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
        if (encoded
            || failedAllocations.load(std::memory_order_relaxed)
                != beforeFailure + 1u
            || !same(failedBody, originalBody)
            || !same(failedStrings, originalStrings)
            || !same(failedHandles, originalHandles))
            return false;
        if (!layout.encodeDwg(version, &failedBody, failedOutput.first,
                              failedOutput.second)
            || !same(failedBody, cleanBody)
            || !same(failedStrings, cleanStrings)
            || !same(failedHandles, cleanHandles))
            return false;
    }
    std::cout << "LAYOUT DWG encoder version=" << static_cast<int>(version)
              << " stream mode=" << static_cast<int>(mode)
              << ": allocation offsets=" << allocations
              << ", rollback/retry=PASS\n";
    return true;
}

DictionaryProbe makeDictionary() {
    DictionaryProbe dictionary;
    dictionary.handle = 0xF1A0u;
    dictionary.parentHandle = 0x20u;
    dictionary.reactorHandles = {0x21u, 0x22u};
    dictionary.xDictHandle = 0x23u;
    dictionary.cloning = 2;
    dictionary.hardOwner = 1;
    dictionary.m_entries = {
        {"ACAD_GROUP", 0x31u},
        {"ACAD_MLINESTYLE", 0x32u},
        {"ACAD_PLOTSETTINGS", 0x33u}
    };
    return dictionary;
}

bool sweepDictionary(DRW::Version version, ImageDefinitionStreams mode) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    const DictionaryProbe dictionary = makeDictionary();
    const auto outputs = [mode](dwgBufferW& body, dwgBufferW& strings,
                                dwgBufferW& handles) {
        dwgBufferW* stringOutput = nullptr;
        dwgBufferW* handleOutput = nullptr;
        switch (mode) {
        case ImageDefinitionStreams::R13InlineSeparateArguments:
        case ImageDefinitionStreams::R2004DetachedHandles:
        case ImageDefinitionStreams::Separate:
            stringOutput = &strings;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SharedStringAndHandle:
            stringOutput = &strings;
            handleOutput = &strings;
            break;
        case ImageDefinitionStreams::AllBody:
            break;
        case ImageDefinitionStreams::BodyStringDetachedHandles:
            stringOutput = &body;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SeparateStringBodyHandles:
            stringOutput = &strings;
            handleOutput = &body;
            break;
        }
        return std::pair<dwgBufferW*, dwgBufferW*>(stringOutput, handleOutput);
    };

    dwgBufferW cleanBody(&codec), cleanStrings(&codec), cleanHandles(&codec);
    seed(cleanBody, cleanStrings, cleanHandles);
    const auto cleanOutput = outputs(cleanBody, cleanStrings, cleanHandles);
    if (!dictionary.encodeDwg(version, &cleanBody, cleanOutput.first,
                              cleanOutput.second))
        return false;

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    seed(body, strings, handles);
    const auto output = outputs(body, strings, handles);
    allocationsBeforeFailure.store(1000000, std::memory_order_relaxed);
    const unsigned long beforeCalibration =
        failedAllocations.load(std::memory_order_relaxed);
    const bool calibrated = dictionary.encodeDwg(
        version, &body, output.first, output.second);
    const long allocations = 1000000
        - allocationsBeforeFailure.load(std::memory_order_relaxed);
    allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
    if (!calibrated || allocations <= 0
        || failedAllocations.load(std::memory_order_relaxed)
            != beforeCalibration)
        return false;

    for (long offset = 0; offset < allocations; ++offset) {
        dwgBufferW failedBody(&codec), failedStrings(&codec), failedHandles(&codec);
        seed(failedBody, failedStrings, failedHandles);
        const auto failedOutput = outputs(
            failedBody, failedStrings, failedHandles);
        const dwgBufferW originalBody = failedBody;
        const dwgBufferW originalStrings = failedStrings;
        const dwgBufferW originalHandles = failedHandles;
        const unsigned long beforeFailure =
            failedAllocations.load(std::memory_order_relaxed);
        allocationsBeforeFailure.store(offset, std::memory_order_relaxed);
        const bool encoded = dictionary.encodeDwg(
            version, &failedBody, failedOutput.first, failedOutput.second);
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
        if (encoded
            || failedAllocations.load(std::memory_order_relaxed)
                != beforeFailure + 1u
            || !same(failedBody, originalBody)
            || !same(failedStrings, originalStrings)
            || !same(failedHandles, originalHandles))
            return false;
        if (!dictionary.encodeDwg(version, &failedBody, failedOutput.first,
                                  failedOutput.second)
            || !same(failedBody, cleanBody)
            || !same(failedStrings, cleanStrings)
            || !same(failedHandles, cleanHandles))
            return false;
    }
    std::cout << "DICTIONARY DWG encoder version="
              << static_cast<int>(version)
              << " stream mode=" << static_cast<int>(mode)
              << ": allocation offsets=" << allocations
              << ", rollback/retry=PASS\n";
    return true;
}

bool sweepDictionaryWithDefault(DRW::Version version,
                                ImageDefinitionStreams mode) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    DictionaryWithDefaultProbe dictionary;
    dictionary.handle = 0xF1A8u;
    dictionary.parentHandle = 0x20u;
    dictionary.reactorHandles = {0x21u, 0x22u};
    dictionary.xDictHandle = 0x23u;
    dictionary.cloning = 2;
    dictionary.hardOwner = 1;
    dictionary.m_defaultEntryHandle = 0x34u;
    dictionary.m_entries = {
        {"ACAD_MATERIAL", 0x31u},
        {"ACAD_PLOTSTYLENAME", 0x32u}
    };
    const auto outputs = [mode](dwgBufferW& body, dwgBufferW& strings,
                                dwgBufferW& handles) {
        dwgBufferW* stringOutput = nullptr;
        dwgBufferW* handleOutput = nullptr;
        switch (mode) {
        case ImageDefinitionStreams::R13InlineSeparateArguments:
        case ImageDefinitionStreams::R2004DetachedHandles:
        case ImageDefinitionStreams::Separate:
            stringOutput = &strings;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SharedStringAndHandle:
            stringOutput = &strings;
            handleOutput = &strings;
            break;
        case ImageDefinitionStreams::AllBody:
            break;
        case ImageDefinitionStreams::BodyStringDetachedHandles:
            stringOutput = &body;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SeparateStringBodyHandles:
            stringOutput = &strings;
            handleOutput = &body;
            break;
        }
        return std::pair<dwgBufferW*, dwgBufferW*>(stringOutput, handleOutput);
    };

    dwgBufferW cleanBody(&codec), cleanStrings(&codec), cleanHandles(&codec);
    seed(cleanBody, cleanStrings, cleanHandles);
    const auto cleanOutput = outputs(cleanBody, cleanStrings, cleanHandles);
    if (!dictionary.encodeDwg(version, &cleanBody, cleanOutput.first,
                              cleanOutput.second))
        return false;

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    seed(body, strings, handles);
    const auto output = outputs(body, strings, handles);
    allocationsBeforeFailure.store(1000000, std::memory_order_relaxed);
    const unsigned long beforeCalibration =
        failedAllocations.load(std::memory_order_relaxed);
    const bool calibrated = dictionary.encodeDwg(
        version, &body, output.first, output.second);
    const long allocations = 1000000
        - allocationsBeforeFailure.load(std::memory_order_relaxed);
    allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
    if (!calibrated || allocations <= 0
        || failedAllocations.load(std::memory_order_relaxed)
            != beforeCalibration)
        return false;

    for (long offset = 0; offset < allocations; ++offset) {
        dwgBufferW failedBody(&codec), failedStrings(&codec), failedHandles(&codec);
        seed(failedBody, failedStrings, failedHandles);
        const auto failedOutput = outputs(
            failedBody, failedStrings, failedHandles);
        const dwgBufferW originalBody = failedBody;
        const dwgBufferW originalStrings = failedStrings;
        const dwgBufferW originalHandles = failedHandles;
        const unsigned long beforeFailure =
            failedAllocations.load(std::memory_order_relaxed);
        allocationsBeforeFailure.store(offset, std::memory_order_relaxed);
        const bool encoded = dictionary.encodeDwg(
            version, &failedBody, failedOutput.first, failedOutput.second);
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
        if (encoded
            || failedAllocations.load(std::memory_order_relaxed)
                != beforeFailure + 1u
            || !same(failedBody, originalBody)
            || !same(failedStrings, originalStrings)
            || !same(failedHandles, originalHandles))
            return false;
        if (!dictionary.encodeDwg(version, &failedBody, failedOutput.first,
                                  failedOutput.second)
            || !same(failedBody, cleanBody)
            || !same(failedStrings, cleanStrings)
            || !same(failedHandles, cleanHandles))
            return false;
    }
    std::cout << "DICTIONARYWDFLT DWG encoder version="
              << static_cast<int>(version)
              << " stream mode=" << static_cast<int>(mode)
              << ": allocation offsets=" << allocations
              << ", rollback/retry=PASS\n";
    return true;
}

bool sweepDictionaryVar(DRW::Version version, ImageDefinitionStreams mode) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    DictionaryVarProbe variable;
    variable.handle = 0xF1B0u;
    variable.parentHandle = 0x20u;
    variable.reactorHandles = {0x21u, 0x22u};
    variable.xDictHandle = 0x23u;
    variable.m_schema = 3;
    variable.m_value = "ACAD_VARIABLE_VALUE_WITH_HEAP_BACKED_TEXT";
    const auto outputs = [mode](dwgBufferW& body, dwgBufferW& strings,
                                dwgBufferW& handles) {
        dwgBufferW* stringOutput = nullptr;
        dwgBufferW* handleOutput = nullptr;
        switch (mode) {
        case ImageDefinitionStreams::R13InlineSeparateArguments:
        case ImageDefinitionStreams::R2004DetachedHandles:
        case ImageDefinitionStreams::Separate:
            stringOutput = &strings;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SharedStringAndHandle:
            stringOutput = &strings;
            handleOutput = &strings;
            break;
        case ImageDefinitionStreams::AllBody:
            break;
        case ImageDefinitionStreams::BodyStringDetachedHandles:
            stringOutput = &body;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SeparateStringBodyHandles:
            stringOutput = &strings;
            handleOutput = &body;
            break;
        }
        return std::pair<dwgBufferW*, dwgBufferW*>(stringOutput, handleOutput);
    };

    dwgBufferW cleanBody(&codec), cleanStrings(&codec), cleanHandles(&codec);
    seed(cleanBody, cleanStrings, cleanHandles);
    const auto cleanOutput = outputs(cleanBody, cleanStrings, cleanHandles);
    if (!variable.encodeDwg(version, &cleanBody, cleanOutput.first,
                            cleanOutput.second))
        return false;

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    seed(body, strings, handles);
    const auto output = outputs(body, strings, handles);
    allocationsBeforeFailure.store(1000000, std::memory_order_relaxed);
    const unsigned long beforeCalibration =
        failedAllocations.load(std::memory_order_relaxed);
    const bool calibrated = variable.encodeDwg(
        version, &body, output.first, output.second);
    const long allocations = 1000000
        - allocationsBeforeFailure.load(std::memory_order_relaxed);
    allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
    if (!calibrated || allocations <= 0
        || failedAllocations.load(std::memory_order_relaxed)
            != beforeCalibration)
        return false;

    for (long offset = 0; offset < allocations; ++offset) {
        dwgBufferW failedBody(&codec), failedStrings(&codec), failedHandles(&codec);
        seed(failedBody, failedStrings, failedHandles);
        const auto failedOutput = outputs(
            failedBody, failedStrings, failedHandles);
        const dwgBufferW originalBody = failedBody;
        const dwgBufferW originalStrings = failedStrings;
        const dwgBufferW originalHandles = failedHandles;
        const unsigned long beforeFailure =
            failedAllocations.load(std::memory_order_relaxed);
        allocationsBeforeFailure.store(offset, std::memory_order_relaxed);
        const bool encoded = variable.encodeDwg(
            version, &failedBody, failedOutput.first, failedOutput.second);
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
        if (encoded
            || failedAllocations.load(std::memory_order_relaxed)
                != beforeFailure + 1u
            || !same(failedBody, originalBody)
            || !same(failedStrings, originalStrings)
            || !same(failedHandles, originalHandles))
            return false;
        if (!variable.encodeDwg(version, &failedBody, failedOutput.first,
                                failedOutput.second)
            || !same(failedBody, cleanBody)
            || !same(failedStrings, cleanStrings)
            || !same(failedHandles, cleanHandles))
            return false;
    }
    std::cout << "DICTIONARYVAR DWG encoder version="
              << static_cast<int>(version)
              << " stream mode=" << static_cast<int>(mode)
              << ": allocation offsets=" << allocations
              << ", rollback/retry=PASS\n";
    return true;
}

bool sweepXRecord(DRW::Version version, bool separateHandles) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    XRecordProbe record;
    record.handle = 0xF1C0u;
    record.parentHandle = 0x20u;
    record.reactorHandles = {0x21u, 0x22u};
    record.xDictHandle = 0x23u;
    record.m_cloning = 2;
    record.m_values.emplace_back(1, UTF8STRING(
        "A long XRECORD string value that allocates while being encoded"));
    record.m_values.emplace_back(40, 1.25);
    record.m_values.emplace_back(10, DRW_Coord{1.0, 2.0, 3.0});
    record.m_values.emplace_back(310, std::vector<std::uint8_t>(300, 0xA5u));
    record.m_handleValues.emplace_back(0, 0x41u);
    record.m_handleValues.emplace_back(331, 0x42u);

    dwgBufferW cleanBody(&codec), cleanStrings(&codec), cleanHandles(&codec);
    seed(cleanBody, cleanStrings, cleanHandles);
    if (!record.encodeDwg(version, &cleanBody, &cleanStrings,
                          separateHandles ? &cleanHandles : nullptr))
        return false;

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    seed(body, strings, handles);
    allocationsBeforeFailure.store(1000000, std::memory_order_relaxed);
    const unsigned long beforeCalibration =
        failedAllocations.load(std::memory_order_relaxed);
    const bool calibrated = record.encodeDwg(
        version, &body, &strings,
        separateHandles ? &handles : nullptr);
    const long allocations = 1000000
        - allocationsBeforeFailure.load(std::memory_order_relaxed);
    allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
    if (!calibrated || allocations <= 0
        || failedAllocations.load(std::memory_order_relaxed)
            != beforeCalibration)
        return false;

    for (long offset = 0; offset < allocations; ++offset) {
        dwgBufferW failedBody(&codec), failedStrings(&codec), failedHandles(&codec);
        seed(failedBody, failedStrings, failedHandles);
        const dwgBufferW originalBody = failedBody;
        const dwgBufferW originalStrings = failedStrings;
        const dwgBufferW originalHandles = failedHandles;
        const unsigned long beforeFailure =
            failedAllocations.load(std::memory_order_relaxed);
        allocationsBeforeFailure.store(offset, std::memory_order_relaxed);
        const bool encoded = record.encodeDwg(
            version, &failedBody, &failedStrings,
            separateHandles ? &failedHandles : nullptr);
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
        if (encoded
            || failedAllocations.load(std::memory_order_relaxed)
                != beforeFailure + 1u
            || !same(failedBody, originalBody)
            || !same(failedStrings, originalStrings)
            || !same(failedHandles, originalHandles))
            return false;
        if (!record.encodeDwg(version, &failedBody, &failedStrings,
                              separateHandles ? &failedHandles : nullptr)
            || !same(failedBody, cleanBody)
            || !same(failedStrings, cleanStrings)
            || !same(failedHandles, cleanHandles))
            return false;
    }
    std::cout << "XRECORD DWG encoder version="
              << static_cast<int>(version) << ' '
              << (separateHandles ? "detached" : "body-aliased")
              << " handles: allocation offsets=" << allocations
              << ", rollback/retry=PASS\n";
    return true;
}

ScaleProbe makeScale() {
    ScaleProbe scale;
    scale.handle = 0xF200u;
    scale.name = "detail scale";
    scale.flag = 1u;
    scale.paperUnits = 1.0;
    scale.drawingUnits = 24.0;
    scale.isUnitScale = false;
    return scale;
}

bool sweepScale(DRW::Version version, bool separateStringStream,
                bool passBodyAsStringStream) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    const ScaleProbe scale = makeScale();
    dwgBufferW cleanBody(&codec), cleanStrings(&codec), cleanHandles(&codec);
    seed(cleanBody, cleanStrings, cleanHandles);
    dwgBufferW* cleanStringOutput = separateStringStream
        ? &cleanStrings : (passBodyAsStringStream ? &cleanBody : nullptr);
    if (!scale.encodeDwg(version, &cleanBody, cleanStringOutput))
        return false;

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    seed(body, strings, handles);
    dwgBufferW* stringOutput = separateStringStream
        ? &strings : (passBodyAsStringStream ? &body : nullptr);
    allocationsBeforeFailure.store(1000000, std::memory_order_relaxed);
    const unsigned long beforeCalibration =
        failedAllocations.load(std::memory_order_relaxed);
    const bool calibrated = scale.encodeDwg(version, &body, stringOutput);
    const long allocations = 1000000
        - allocationsBeforeFailure.load(std::memory_order_relaxed);
    allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
    if (!calibrated || allocations <= 0
        || failedAllocations.load(std::memory_order_relaxed)
            != beforeCalibration)
        return false;

    for (long offset = 0; offset < allocations; ++offset) {
        dwgBufferW failedBody(&codec), failedStrings(&codec), failedHandles(&codec);
        seed(failedBody, failedStrings, failedHandles);
        dwgBufferW* failedStringOutput = separateStringStream
            ? &failedStrings
            : (passBodyAsStringStream ? &failedBody : nullptr);
        const dwgBufferW originalBody = failedBody;
        const dwgBufferW originalStrings = failedStrings;
        const dwgBufferW originalHandles = failedHandles;
        const unsigned long beforeFailure =
            failedAllocations.load(std::memory_order_relaxed);
        allocationsBeforeFailure.store(offset, std::memory_order_relaxed);
        const bool encoded = scale.encodeDwg(
            version, &failedBody, failedStringOutput);
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
        if (encoded
            || failedAllocations.load(std::memory_order_relaxed)
                != beforeFailure + 1u
            || !same(failedBody, originalBody)
            || !same(failedStrings, originalStrings)
            || !same(failedHandles, originalHandles))
            return false;
        if (!scale.encodeDwg(version, &failedBody, failedStringOutput)
            || !same(failedBody, cleanBody)
            || !same(failedStrings, cleanStrings)
            || !same(failedHandles, cleanHandles))
            return false;
    }
    const char* const mode = separateStringStream ? "separate-string"
        : passBodyAsStringStream ? "explicit-body-alias" : "inline-string";
    std::cout << "SCALE DWG encoder version=" << static_cast<int>(version)
              << ' ' << mode << ": allocation offsets=" << allocations
              << ", rollback/retry=PASS\n";
    return true;
}

GroupProbe makeGroup() {
    GroupProbe group;
    group.handle = 0xF300u;
    group.parentHandle = 0x20u;
    group.reactorHandles = {0x21u};
    group.xDictHandle = 0x22u;
    group.setDwgCommonObjectState(1, 1u, false);
    group.m_description = "three selected entities";
    group.m_isUnnamed = false;
    group.m_selectable = true;
    group.m_entityHandles = {0x40u, 0x44u, 0x48u};
    return group;
}

bool sweepGroup(ImageDefinitionStreams mode) {
    const DRW::Version version = mode == ImageDefinitionStreams::R13InlineSeparateArguments
        ? DRW::AC1012
        : mode == ImageDefinitionStreams::R2004DetachedHandles
            ? DRW::AC1018 : DRW::AC1021;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    const GroupProbe group = makeGroup();
    dwgBufferW cleanBody(&codec), cleanStrings(&codec), cleanHandles(&codec);
    seed(cleanBody, cleanStrings, cleanHandles);
    const auto outputs = [mode](dwgBufferW& body, dwgBufferW& strings,
                                dwgBufferW& handles) {
        dwgBufferW* stringOutput = nullptr;
        dwgBufferW* handleOutput = nullptr;
        switch (mode) {
        case ImageDefinitionStreams::R13InlineSeparateArguments:
        case ImageDefinitionStreams::R2004DetachedHandles:
        case ImageDefinitionStreams::Separate:
            stringOutput = &strings;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SharedStringAndHandle:
            stringOutput = &strings;
            handleOutput = &strings;
            break;
        case ImageDefinitionStreams::AllBody:
            break;
        case ImageDefinitionStreams::BodyStringDetachedHandles:
            stringOutput = &body;
            handleOutput = &handles;
            break;
        case ImageDefinitionStreams::SeparateStringBodyHandles:
            stringOutput = &strings;
            handleOutput = &body;
            break;
        }
        return std::pair<dwgBufferW*, dwgBufferW*>(stringOutput, handleOutput);
    };
    const auto cleanOutputs = outputs(cleanBody, cleanStrings, cleanHandles);
    if (!group.encodeDwg(version, &cleanBody, cleanOutputs.first,
                         cleanOutputs.second))
        return false;

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    seed(body, strings, handles);
    const auto output = outputs(body, strings, handles);
    allocationsBeforeFailure.store(1000000, std::memory_order_relaxed);
    const unsigned long beforeCalibration =
        failedAllocations.load(std::memory_order_relaxed);
    const bool calibrated = group.encodeDwg(
        version, &body, output.first, output.second);
    const long allocations = 1000000
        - allocationsBeforeFailure.load(std::memory_order_relaxed);
    allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
    if (!calibrated || allocations <= 0
        || failedAllocations.load(std::memory_order_relaxed)
            != beforeCalibration)
        return false;

    for (long offset = 0; offset < allocations; ++offset) {
        dwgBufferW failedBody(&codec), failedStrings(&codec), failedHandles(&codec);
        seed(failedBody, failedStrings, failedHandles);
        const auto failedOutput = outputs(failedBody, failedStrings, failedHandles);
        const dwgBufferW originalBody = failedBody;
        const dwgBufferW originalStrings = failedStrings;
        const dwgBufferW originalHandles = failedHandles;
        const unsigned long beforeFailure =
            failedAllocations.load(std::memory_order_relaxed);
        allocationsBeforeFailure.store(offset, std::memory_order_relaxed);
        const bool encoded = group.encodeDwg(
            version, &failedBody, failedOutput.first, failedOutput.second);
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
        if (encoded
            || failedAllocations.load(std::memory_order_relaxed)
                != beforeFailure + 1u
            || !same(failedBody, originalBody)
            || !same(failedStrings, originalStrings)
            || !same(failedHandles, originalHandles))
            return false;
        if (!group.encodeDwg(version, &failedBody, failedOutput.first,
                             failedOutput.second)
            || !same(failedBody, cleanBody)
            || !same(failedStrings, cleanStrings)
            || !same(failedHandles, cleanHandles))
            return false;
    }
    static const char* const names[] = {
        "AC1012-inline", "AC1018-detached-handles", "separate",
        "shared-string-handle", "all-body", "body-string-detached-handles",
        "separate-string-body-handles"
    };
    std::cout << "GROUP DWG encoder version=" << static_cast<int>(version)
              << ' ' << names[static_cast<std::size_t>(mode)]
              << ": allocation offsets=" << allocations
              << ", rollback/retry=PASS\n";
    return true;
}
} // namespace

void* operator new(std::size_t size) {
    long remaining = allocationsBeforeFailure.load(std::memory_order_relaxed);
    if (remaining == 0) {
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
        failedAllocations.fetch_add(1, std::memory_order_relaxed);
        throw std::bad_alloc();
    }
    if (remaining > 0)
        allocationsBeforeFailure.fetch_sub(1, std::memory_order_relaxed);
    if (void* memory = std::malloc(size == 0 ? 1 : size))
        return memory;
    throw std::bad_alloc();
}

void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

static bool indexAndGroupAllocationSweepFailed() {
    return !sweepIndexObject("IDBUFFER", makeIdBuffer(),
            ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepIndexObject("IDBUFFER", makeIdBuffer(),
            ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepIndexObject("IDBUFFER", makeIdBuffer(),
            ImageDefinitionStreams::Separate)
        || !sweepIndexObject("IDBUFFER", makeIdBuffer(),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("IDBUFFER", makeIdBuffer(),
            ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("IDBUFFER", makeIdBuffer(),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("IDBUFFER", makeIdBuffer(),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepIndexObject("LAYER_INDEX", makeLayerIndex(),
            ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepIndexObject("LAYER_INDEX", makeLayerIndex(),
            ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepIndexObject("LAYER_INDEX", makeLayerIndex(),
            ImageDefinitionStreams::Separate)
        || !sweepIndexObject("LAYER_INDEX", makeLayerIndex(),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("LAYER_INDEX", makeLayerIndex(),
            ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("LAYER_INDEX", makeLayerIndex(),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("LAYER_INDEX", makeLayerIndex(),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepIndexObject("SPATIAL_INDEX", makeSpatialIndex(),
            ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepIndexObject("SPATIAL_INDEX", makeSpatialIndex(),
            ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepIndexObject("SPATIAL_INDEX", makeSpatialIndex(),
            ImageDefinitionStreams::Separate)
        || !sweepIndexObject("SPATIAL_INDEX", makeSpatialIndex(),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("SPATIAL_INDEX", makeSpatialIndex(),
            ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("SPATIAL_INDEX", makeSpatialIndex(),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("SPATIAL_INDEX", makeSpatialIndex(),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepIndexObject("OBJECT_PTR", makeObjectPtr(),
            ImageDefinitionStreams::R13InlineSeparateArguments,
            DRW::AC1015)
        || !sweepIndexObject("OBJECT_PTR", makeObjectPtr(),
            ImageDefinitionStreams::R2004DetachedHandles,
            DRW::AC1018)
        || !sweepIndexObject("OBJECT_PTR", makeObjectPtr(),
            ImageDefinitionStreams::Separate, DRW::AC1021)
        || !sweepIndexObject("OBJECT_PTR", makeObjectPtr(),
            ImageDefinitionStreams::SharedStringAndHandle, DRW::AC1021)
        || !sweepIndexObject("OBJECT_PTR", makeObjectPtr(),
            ImageDefinitionStreams::AllBody, DRW::AC1021)
        || !sweepIndexObject("OBJECT_PTR", makeObjectPtr(),
            ImageDefinitionStreams::BodyStringDetachedHandles,
            DRW::AC1021)
        || !sweepIndexObject("OBJECT_PTR", makeObjectPtr(),
            ImageDefinitionStreams::SeparateStringBodyHandles,
            DRW::AC1021)
        || !sweepIndexObject("PARTIAL_VIEWING_INDEX",
            makePartialViewingIndex(),
            ImageDefinitionStreams::R13InlineSeparateArguments,
            DRW::AC1015)
        || !sweepIndexObject("PARTIAL_VIEWING_INDEX",
            makePartialViewingIndex(),
            ImageDefinitionStreams::R2004DetachedHandles,
            DRW::AC1018)
        || !sweepIndexObject("PARTIAL_VIEWING_INDEX",
            makePartialViewingIndex(), ImageDefinitionStreams::Separate,
            DRW::AC1021)
        || !sweepIndexObject("PARTIAL_VIEWING_INDEX",
            makePartialViewingIndex(),
            ImageDefinitionStreams::SharedStringAndHandle, DRW::AC1021)
        || !sweepIndexObject("PARTIAL_VIEWING_INDEX",
            makePartialViewingIndex(), ImageDefinitionStreams::AllBody,
            DRW::AC1021)
        || !sweepIndexObject("PARTIAL_VIEWING_INDEX",
            makePartialViewingIndex(),
            ImageDefinitionStreams::BodyStringDetachedHandles,
            DRW::AC1021)
        || !sweepIndexObject("PARTIAL_VIEWING_INDEX",
            makePartialViewingIndex(),
            ImageDefinitionStreams::SeparateStringBodyHandles,
            DRW::AC1021)
        || !sweepIndexObject("POINTCLOUD_DEFINITION",
            makePointCloudDefinition(DRW_PointCloudDef::Definition),
            ImageDefinitionStreams::R13InlineSeparateArguments,
            DRW::AC1015)
        || !sweepIndexObject("POINTCLOUD_DEFINITION_EX",
            makePointCloudDefinition(DRW_PointCloudDef::DefinitionEx),
            ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepIndexObject("POINTCLOUD_DEFINITION_EX",
            makePointCloudDefinition(DRW_PointCloudDef::DefinitionEx),
            ImageDefinitionStreams::Separate)
        || !sweepIndexObject("POINTCLOUD_DEFINITION_EX",
            makePointCloudDefinition(DRW_PointCloudDef::DefinitionEx),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("POINTCLOUD_DEFINITION_EX",
            makePointCloudDefinition(DRW_PointCloudDef::DefinitionEx),
            ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("POINTCLOUD_DEFINITION_EX",
            makePointCloudDefinition(DRW_PointCloudDef::DefinitionEx),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("POINTCLOUD_DEFINITION_EX",
            makePointCloudDefinition(DRW_PointCloudDef::DefinitionEx),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepIndexObject("POINTCLOUD_REACTOR",
            makePointCloudDefinition(DRW_PointCloudDef::Reactor),
            ImageDefinitionStreams::Separate)
        || !sweepIndexObject("POINTCLOUD_REACTOR_EX",
            makePointCloudDefinition(DRW_PointCloudDef::ReactorEx),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("NAVISWORKSMODELDEF",
            makeNavisworksModelDef(),
            ImageDefinitionStreams::R13InlineSeparateArguments,
            DRW::AC1015)
        || !sweepIndexObject("NAVISWORKSMODELDEF",
            makeNavisworksModelDef(),
            ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepIndexObject("NAVISWORKSMODELDEF",
            makeNavisworksModelDef(), ImageDefinitionStreams::Separate)
        || !sweepIndexObject("NAVISWORKSMODELDEF",
            makeNavisworksModelDef(),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("NAVISWORKSMODELDEF",
            makeNavisworksModelDef(), ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("NAVISWORKSMODELDEF",
            makeNavisworksModelDef(),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("NAVISWORKSMODELDEF",
            makeNavisworksModelDef(),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepIndexObject("POINTCLOUDCOLORMAP",
            makePointCloudColorMap(),
            ImageDefinitionStreams::R13InlineSeparateArguments,
            DRW::AC1015)
        || !sweepIndexObject("POINTCLOUDCOLORMAP",
            makePointCloudColorMap(),
            ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepIndexObject("POINTCLOUDCOLORMAP",
            makePointCloudColorMap(), ImageDefinitionStreams::Separate)
        || !sweepIndexObject("POINTCLOUDCOLORMAP",
            makePointCloudColorMap(),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("POINTCLOUDCOLORMAP",
            makePointCloudColorMap(), ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("POINTCLOUDCOLORMAP",
            makePointCloudColorMap(),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("POINTCLOUDCOLORMAP",
            makePointCloudColorMap(),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepIndexObject("SUNSTUDY", makeSunStudy(),
            ImageDefinitionStreams::R13InlineSeparateArguments,
            DRW::AC1015)
        || !sweepIndexObject("SUNSTUDY", makeSunStudy(),
            ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepIndexObject("SUNSTUDY", makeSunStudy(),
            ImageDefinitionStreams::Separate)
        || !sweepIndexObject("SUNSTUDY", makeSunStudy(),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("SUNSTUDY", makeSunStudy(),
            ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("SUNSTUDY", makeSunStudy(),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("SUNSTUDY", makeSunStudy(),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepIndexObject("RENDERSETTINGS", makeRenderSettings(),
            ImageDefinitionStreams::R13InlineSeparateArguments,
            DRW::AC1015)
        || !sweepIndexObject("RENDERSETTINGS", makeRenderSettings(),
            ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepIndexObject("RENDERSETTINGS", makeRenderSettings(),
            ImageDefinitionStreams::Separate)
        || !sweepIndexObject("RENDERSETTINGS", makeRenderSettings(),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("RENDERSETTINGS", makeRenderSettings(),
            ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("RENDERSETTINGS", makeRenderSettings(),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("RENDERSETTINGS", makeRenderSettings(),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepIndexObject("SECTION_MANAGER", makeSectionManager(),
            ImageDefinitionStreams::R13InlineSeparateArguments,
            DRW::AC1021)
        || !sweepIndexObject("SECTION_MANAGER", makeSectionManager(),
            ImageDefinitionStreams::Separate)
        || !sweepIndexObject("SECTION_MANAGER", makeSectionManager(),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("SECTION_MANAGER", makeSectionManager(),
            ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("SECTION_MANAGER", makeSectionManager(),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("SECTION_MANAGER", makeSectionManager(),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepIndexObject("SECTION_SETTINGS", makeSectionSettings(),
            ImageDefinitionStreams::R13InlineSeparateArguments,
            DRW::AC1021)
        || !sweepIndexObject("SECTION_SETTINGS", makeSectionSettings(),
            ImageDefinitionStreams::Separate)
        || !sweepIndexObject("SECTION_SETTINGS", makeSectionSettings(),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("SECTION_SETTINGS", makeSectionSettings(),
            ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("SECTION_SETTINGS", makeSectionSettings(),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("SECTION_SETTINGS", makeSectionSettings(),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepIndexObject("MOTIONPATH", makeMotionPath(),
            ImageDefinitionStreams::R13InlineSeparateArguments,
            DRW::AC1015)
        || !sweepIndexObject("MOTIONPATH", makeMotionPath(),
            ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepIndexObject("MOTIONPATH", makeMotionPath(),
            ImageDefinitionStreams::Separate)
        || !sweepIndexObject("MOTIONPATH", makeMotionPath(),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("MOTIONPATH", makeMotionPath(),
            ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("MOTIONPATH", makeMotionPath(),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("MOTIONPATH", makeMotionPath(),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepIndexObject("CURVEPATH", makeCurvePath(),
            ImageDefinitionStreams::R13InlineSeparateArguments,
            DRW::AC1015)
        || !sweepIndexObject("CURVEPATH", makeCurvePath(),
            ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepIndexObject("CURVEPATH", makeCurvePath(),
            ImageDefinitionStreams::Separate)
        || !sweepIndexObject("CURVEPATH", makeCurvePath(),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("CURVEPATH", makeCurvePath(),
            ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("CURVEPATH", makeCurvePath(),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("CURVEPATH", makeCurvePath(),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepIndexObject("POINTPATH", makePointPath(),
            ImageDefinitionStreams::R13InlineSeparateArguments,
            DRW::AC1015)
        || !sweepIndexObject("POINTPATH", makePointPath(),
            ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepIndexObject("POINTPATH", makePointPath(),
            ImageDefinitionStreams::Separate)
        || !sweepIndexObject("POINTPATH", makePointPath(),
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepIndexObject("POINTPATH", makePointPath(),
            ImageDefinitionStreams::AllBody)
        || !sweepIndexObject("POINTPATH", makePointPath(),
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepIndexObject("POINTPATH", makePointPath(),
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepGroup(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepGroup(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepGroup(ImageDefinitionStreams::Separate)
        || !sweepGroup(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepGroup(ImageDefinitionStreams::AllBody)
        || !sweepGroup(ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepGroup(ImageDefinitionStreams::SeparateStringBodyHandles);
}

int main() {
    for (int kind = static_cast<int>(DRW_Background::Solid);
         kind <= static_cast<int>(DRW_Background::Skylight); ++kind) {
        for (int layout = static_cast<int>(BackgroundStreamLayout::Separate);
             layout <= static_cast<int>(BackgroundStreamLayout::AllBody);
             ++layout) {
            if (!sweepBackground(static_cast<DRW_Background::Kind>(kind),
                                 static_cast<BackgroundStreamLayout>(layout)))
                return 1;
        }
    }
    if (!sweepDbColor(DbColorStreamLayout::Ac1018Inline)
        || !sweepDbColor(DbColorStreamLayout::Ac1018DetachedHandles)
        || !sweepDbColor(DbColorStreamLayout::Ac1021Separate)
        || !sweepDbColor(DbColorStreamLayout::Ac1021SharedStringAndHandle)
        || !sweepSun(SunStreamLayout::Separate)
        || !sweepSun(SunStreamLayout::SharedStringAndHandle)
        || !sweepSun(SunStreamLayout::SeparateStringBodyHandles)
        || !sweepVisualStyle(VisualStyleStreamLayout::Separate)
        || !sweepVisualStyle(VisualStyleStreamLayout::SharedStringAndHandle)
        || !sweepVisualStyle(VisualStyleStreamLayout::BodyStringDetachedHandles)
        || !sweepVisualStyle(VisualStyleStreamLayout::SeparateStringBodyHandles)
        || !sweepVisualStyle(VisualStyleStreamLayout::AllBody)
        || !sweepMLeaderStyle(MLeaderStyleStreamLayout::Separate)
        || !sweepMLeaderStyle(MLeaderStyleStreamLayout::SharedStringAndHandle)
        || !sweepMLeaderStyle(MLeaderStyleStreamLayout::BodyStringDetachedHandles)
        || !sweepMLeaderStyle(MLeaderStyleStreamLayout::SeparateStringBodyHandles)
        || !sweepMLeaderStyle(MLeaderStyleStreamLayout::AllBody)
        || !sweepMLeaderStyle(MLeaderStyleStreamLayout::Separate, true)
        || !sweepLightList(LightListStreamLayout::Separate)
        || !sweepLightList(LightListStreamLayout::SharedStringAndHandle)
        || !sweepLightList(LightListStreamLayout::BodyStringDetachedHandles)
        || !sweepLightList(LightListStreamLayout::SeparateStringBodyHandles)
        || !sweepLightList(LightListStreamLayout::AllBody)
        || !sweepUnderlayDefinition(UnderlayStreamLayout::Separate)
        || !sweepUnderlayDefinition(UnderlayStreamLayout::SharedStringAndHandle)
        || !sweepUnderlayDefinition(UnderlayStreamLayout::BodyStringDetachedHandles)
        || !sweepUnderlayDefinition(UnderlayStreamLayout::SeparateStringBodyHandles)
        || !sweepUnderlayDefinition(UnderlayStreamLayout::AllBody)
        || !sweepVbaProject(DRW::AC1015, false)
        || !sweepVbaProject(DRW::AC1015, true)
        || !sweepVbaProject(DRW::AC1018, false)
        || !sweepVbaProject(DRW::AC1018, true)
        || !sweepVbaProject(DRW::AC1021, false)
        || !sweepVbaProject(DRW::AC1021, true)
        || !sweepAcDbPlaceholder(DRW::AC1012, false)
        || !sweepAcDbPlaceholder(DRW::AC1012, true)
        || !sweepAcDbPlaceholder(DRW::AC1015, false)
        || !sweepAcDbPlaceholder(DRW::AC1015, true)
        || !sweepAcDbPlaceholder(DRW::AC1018, false)
        || !sweepAcDbPlaceholder(DRW::AC1018, true)
        || !sweepAcDbPlaceholder(DRW::AC1021, false)
        || !sweepAcDbPlaceholder(DRW::AC1021, true)
        || !sweepMLineStyle(DRW::AC1027, MLineStyleStreamLayout::Separate)
        || !sweepMLineStyle(DRW::AC1027, MLineStyleStreamLayout::SharedStringAndHandle)
        || !sweepMLineStyle(DRW::AC1027, MLineStyleStreamLayout::BodyStringDetachedHandles)
        || !sweepMLineStyle(DRW::AC1027, MLineStyleStreamLayout::SeparateStringBodyHandles)
        || !sweepMLineStyle(DRW::AC1027, MLineStyleStreamLayout::AllBody)
        || !sweepMLineStyle(DRW::AC1027, MLineStyleStreamLayout::Separate, true)
        || !sweepMLineStyle(DRW::AC1032, MLineStyleStreamLayout::Separate)
        || !sweepMLineStyle(DRW::AC1032, MLineStyleStreamLayout::SharedStringAndHandle)
        || !sweepMLineStyle(DRW::AC1032, MLineStyleStreamLayout::BodyStringDetachedHandles)
        || !sweepMLineStyle(DRW::AC1032, MLineStyleStreamLayout::SeparateStringBodyHandles)
        || !sweepMLineStyle(DRW::AC1032, MLineStyleStreamLayout::AllBody)
        || !sweep(StreamAlias::Separate)
        || !sweep(StreamAlias::SharedStringAndHandle)
        || !sweep(StreamAlias::AllBody)
        || !sweepEvaluationGraph(false)
        || !sweepEvaluationGraph(true)
        || !sweepBlockRepresentation(false)
        || !sweepBlockRepresentation(true)
        || !sweepImageDefinitionReactor(DRW::AC1012, false)
        || !sweepImageDefinitionReactor(DRW::AC1024, false)
        || !sweepImageDefinitionReactor(DRW::AC1024, true)
        || !sweepImageDefinition(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepImageDefinition(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepImageDefinition(ImageDefinitionStreams::Separate)
        || !sweepImageDefinition(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepImageDefinition(ImageDefinitionStreams::AllBody)
        || !sweepImageDefinition(ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepImageDefinition(ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepPlotSettings(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepPlotSettings(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepPlotSettings(ImageDefinitionStreams::Separate)
        || !sweepPlotSettings(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepPlotSettings(ImageDefinitionStreams::AllBody)
        || !sweepPlotSettings(ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepPlotSettings(ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepLayout(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepLayout(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepLayout(ImageDefinitionStreams::Separate)
        || !sweepLayout(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepLayout(ImageDefinitionStreams::AllBody)
        || !sweepLayout(ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepLayout(ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepDictionary(DRW::AC1012,
                ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepDictionary(DRW::AC1014,
                ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepDictionary(DRW::AC1015,
                ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepDictionary(DRW::AC1018,
                ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepDictionary(DRW::AC1021, ImageDefinitionStreams::Separate)
        || !sweepDictionary(DRW::AC1021,
                ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepDictionary(DRW::AC1021, ImageDefinitionStreams::AllBody)
        || !sweepDictionary(DRW::AC1021,
                ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepDictionary(DRW::AC1021,
                ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepDictionaryWithDefault(DRW::AC1012,
                ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepDictionaryWithDefault(DRW::AC1015,
                ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepDictionaryWithDefault(DRW::AC1018,
                ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepDictionaryWithDefault(DRW::AC1021,
                ImageDefinitionStreams::Separate)
        || !sweepDictionaryWithDefault(DRW::AC1021,
                ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepDictionaryWithDefault(DRW::AC1021,
                ImageDefinitionStreams::AllBody)
        || !sweepDictionaryWithDefault(DRW::AC1021,
                ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepDictionaryWithDefault(DRW::AC1021,
                ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepDictionaryVar(DRW::AC1012,
                ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepDictionaryVar(DRW::AC1018,
                ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepDictionaryVar(DRW::AC1021, ImageDefinitionStreams::Separate)
        || !sweepDictionaryVar(DRW::AC1021,
                ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepDictionaryVar(DRW::AC1021, ImageDefinitionStreams::AllBody)
        || !sweepDictionaryVar(DRW::AC1021,
                ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepDictionaryVar(DRW::AC1021,
                ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepXRecord(DRW::AC1012, false)
        || !sweepXRecord(DRW::AC1018, true)
        || !sweepXRecord(DRW::AC1021, true)
        || !sweepXRecord(DRW::AC1021, false)
        || !sweepScale(DRW::AC1012, false, false)
        || !sweepScale(DRW::AC1021, true, false)
        || !sweepScale(DRW::AC1021, false, true)
        || !sweepRasterVariables(DRW::AC1012, false)
        || !sweepRasterVariables(DRW::AC1018, false)
        || !sweepRasterVariables(DRW::AC1021, true)
        || !sweepWipeoutVariables(DRW::AC1012, false)
        || !sweepWipeoutVariables(DRW::AC1018, false)
        || !sweepWipeoutVariables(DRW::AC1021, true)
        || !sweepSortEntsTable(DRW::AC1012, false)
        || !sweepSortEntsTable(DRW::AC1018, false)
        || !sweepSortEntsTable(DRW::AC1021, true)
        || !sweepSpatialFilter(DRW::AC1012, false)
        || !sweepSpatialFilter(DRW::AC1018, false)
        || !sweepSpatialFilter(DRW::AC1021, true)
        || !sweepGeoData(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepGeoData(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepGeoData(ImageDefinitionStreams::Separate)
        || !sweepGeoData(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepGeoData(ImageDefinitionStreams::AllBody)
        || !sweepGeoData(ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepGeoData(ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepViewportEntityHeader(
            ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepViewportEntityHeader(ImageDefinitionStreams::Separate)
        || !sweepViewportEntityHeader(
            ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepViewportEntityHeader(ImageDefinitionStreams::AllBody)
        || !sweepViewportEntityHeader(
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepViewportEntityHeader(
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepVxControl(DRW::AC1015, false)
        || !sweepVxControl(DRW::AC1018, false)
        || !sweepVxControl(DRW::AC1021, false)
        || !sweepVxControl(DRW::AC1021, true)
        || !sweepVxTableRecord(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepVxTableRecord(ImageDefinitionStreams::Separate)
        || !sweepVxTableRecord(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepVxTableRecord(ImageDefinitionStreams::AllBody)
        || !sweepVxTableRecord(
            ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepVxTableRecord(
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepTvDeviceProperties(DRW::AC1015, false)
        || !sweepTvDeviceProperties(DRW::AC1018, false)
        || !sweepTvDeviceProperties(DRW::AC1021, false)
        || !sweepTvDeviceProperties(DRW::AC1021, true)
        || !sweepAppId(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepAppId(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepAppId(ImageDefinitionStreams::Separate)
        || !sweepAppId(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepAppId(ImageDefinitionStreams::AllBody)
        || !sweepAppId(ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepAppId(ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepUcs(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepUcs(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepUcs(ImageDefinitionStreams::Separate)
        || !sweepUcs(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepUcs(ImageDefinitionStreams::AllBody)
        || !sweepUcs(ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepUcs(ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepView(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepView(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepView(ImageDefinitionStreams::Separate)
        || !sweepView(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepView(ImageDefinitionStreams::AllBody)
        || !sweepView(ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepView(ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepLayer(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepLayer(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepLayer(ImageDefinitionStreams::Separate)
        || !sweepLayer(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepLayer(ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepTextstyle(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepTextstyle(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepTextstyle(ImageDefinitionStreams::Separate)
        || !sweepTextstyle(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepTextstyle(ImageDefinitionStreams::AllBody)
        || !sweepTextstyle(ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepTextstyle(
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepDimstyle(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepDimstyle(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepDimstyle(ImageDefinitionStreams::Separate)
        || !sweepDimstyle(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepDimstyle(ImageDefinitionStreams::AllBody)
        || !sweepDimstyle(ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepDimstyle(
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepVport(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepVport(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepVport(ImageDefinitionStreams::Separate)
        || !sweepVport(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepVport(ImageDefinitionStreams::AllBody)
        || !sweepVport(ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepVport(
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || !sweepLtype(ImageDefinitionStreams::R13InlineSeparateArguments)
        || !sweepLtype(ImageDefinitionStreams::R2004DetachedHandles)
        || !sweepLtype(ImageDefinitionStreams::Separate)
        || !sweepLtype(ImageDefinitionStreams::SharedStringAndHandle)
        || !sweepLtype(ImageDefinitionStreams::AllBody)
        || !sweepLtype(ImageDefinitionStreams::BodyStringDetachedHandles)
        || !sweepLtype(
            ImageDefinitionStreams::SeparateStringBodyHandles)
        || indexAndGroupAllocationSweepFailed()) {
        allocationsBeforeFailure.store(-1, std::memory_order_relaxed);
        std::cerr << "DIMASSOC DWG encoder allocation transaction failed\n";
        return 1;
    }
    if (failedAllocations.load(std::memory_order_relaxed) == 0u) {
        std::cerr << "allocation fault injector did not reach operator new\n";
        return 1;
    }
    return 0;
}
