namespace {
void testMaterialRawCapture(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-material-raw-capture-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary MATERIAL capture directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    std::vector<int> expectedCodes{
        5, 330, 100, 1, 2, 70, 40, 90, 71, 41, 91,
        42, 72, 3, 73, 74, 75};
    expectedCodes.insert(expectedCodes.end(), 16, 43);
    expectedCodes.insert(expectedCodes.end(), {44, 76, 45, 92});
    expectedCodes.insert(expectedCodes.end(), {46, 77, 4, 78, 79, 170});
    expectedCodes.insert(expectedCodes.end(), 16, 47);
    expectedCodes.insert(expectedCodes.end(), {48, 171, 6, 172, 173, 174});
    expectedCodes.insert(expectedCodes.end(), 16, 49);
    expectedCodes.insert(expectedCodes.end(), {140, 141, 175, 7, 176, 177, 178});
    expectedCodes.insert(expectedCodes.end(), 16, 142);
    expectedCodes.insert(expectedCodes.end(), {143, 179, 8, 270, 271, 272});
    expectedCodes.insert(expectedCodes.end(), 16, 144);
    expectedCodes.insert(expectedCodes.end(),
                         {145, 146, 273, 9, 274, 275, 276});
    expectedCodes.insert(expectedCodes.end(), 16, 147);
    expectedCodes.insert(expectedCodes.end(),
                         {460, 461, 462, 463, 290, 464, 270, 271, 465,
                          273, 42, 72, 3, 73, 74, 75});
    expectedCodes.insert(expectedCodes.end(), 16, 43);
    const std::vector<std::int32_t> expectedColorMethods{1, 1, 1};
    const std::vector<double> expectedColorFactors{0.8, 0.6, 0.8};
    const std::vector<std::uint32_t> expectedColors{
        0xFFFFFFFFu, 0x80000001u, 0xFEDCBA98u};
    const std::vector<double> expectedSpecularGlossValues{0.65};
    const std::vector<double> expectedSpecularMapBlendFactors{0.45};
    const std::vector<double> expectedReflectionMapBlendFactors{0.35};
    const std::vector<double> expectedOpacityPercents{0.7};
    const std::vector<double> expectedOpacityMapBlendFactors{0.4};
    const std::vector<double> expectedBumpMapBlendFactors{0.5};
    const std::vector<double> expectedRefractionIndices{1.33};
    const std::vector<double> expectedRefractionMapBlendFactors{0.45};
    const std::vector<double> expectedPhysicalScales{
        0.6, 0.7, 0.8, 0.9};
    const std::vector<std::int32_t> expectedSpecularMapSources{1};
    const std::vector<std::int32_t> expectedSpecularMapProjections{3};
    const std::vector<std::int32_t> expectedSpecularMapTilings{2};
    const std::vector<std::int32_t> expectedSpecularMapAutoTransforms{6};
    const std::vector<std::string> expectedSpecularMapFileNames{
        "specular-map.hdr"};
    const std::vector<std::string> expectedReflectionMapFileNames{
        "reflection-map.exr"};
    const std::vector<std::string> expectedOpacityMapFileNames{
        "opacity-map.png"};
    const std::vector<std::string> expectedBumpMapFileNames{"bump-map.png"};
    const std::vector<std::string> expectedRefractionMapFileNames{
        "refraction-map.exr"};
    const std::vector<std::string> expectedNormalMapFileNames{
        "normal-map.png"};
    const std::vector<std::int32_t> expectedMapSources{1, 0};
    const std::vector<std::int32_t> expectedMapProjections{2, 4};
    const std::vector<std::int32_t> expectedMapTilings{3, 2};
    const std::vector<std::int32_t> expectedMapAutoTransforms{3, 4};
    std::vector<double> expectedMapperValues;
    for (int index = 0; index < 16; ++index)
        expectedMapperValues.push_back(100.0 + index);
    for (int index = 0; index < 16; ++index)
        expectedMapperValues.push_back(200.0 + index);
    const std::vector<double> expectedDiffuseMapperValues(
        expectedMapperValues.begin(), expectedMapperValues.begin() + 16);
    std::vector<double> expectedSpecularMapperValues;
    for (int index = 0; index < 16; ++index)
        expectedSpecularMapperValues.push_back(300.0 + index);
    std::vector<double> expectedReflectionMapperValues;
    for (int index = 0; index < 16; ++index)
        expectedReflectionMapperValues.push_back(500.0 + index);
    std::vector<double> expectedOpacityMapperValues;
    for (int index = 0; index < 16; ++index)
        expectedOpacityMapperValues.push_back(700.0 + index);
    std::vector<double> expectedBumpMapperValues;
    for (int index = 0; index < 16; ++index)
        expectedBumpMapperValues.push_back(900.0 + index);
    std::vector<double> expectedRefractionMapperValues;
    for (int index = 0; index < 16; ++index)
        expectedRefractionMapperValues.push_back(1100.0 + index);
    std::vector<double> expectedNormalMapperValues;
    for (int index = 0; index < 16; ++index)
        expectedNormalMapperValues.push_back(200.0 + index);
    const std::vector<std::string> expectedMapNames{
        "diffuse-map.png", "normal-map.png"};
    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const auto path = directory / (encoding + ".dxf");
        t.expect(writeMaterialRawCaptureControl(path, binary),
                 "scratch-generated MATERIAL source is written");

        const auto genericProcPath = directory
            / ("generic-procedure-" + encoding + ".dxf");
        dx_iface genericProcImporter;
        dx_data genericProcData;
        const bool genericProcWritten = writeMaterialGenProcCaptureControl(
            genericProcPath, binary);
        const bool genericProcImported = genericProcWritten
            && genericProcImporter.fileImport(genericProcPath.string(),
                                              &genericProcData, false);
        bool genericProcRawTailMatches = false;
        if (genericProcImported && genericProcData.materials.size() == 1u
            && genericProcData.rawMaterialObjects.size() == 1u) {
            bool inGenProcTable = false;
            std::vector<int> procedureCodes;
            std::vector<std::int32_t> procedureIntegers;
            std::vector<std::int64_t> procedureRawScalars;
            for (const DRW_Variant& group :
                 genericProcData.rawMaterialObjects.front().groups) {
                if (group.code() == 300)
                    inGenProcTable = true;
                if (!inGenProcTable)
                    continue;
                procedureCodes.push_back(group.code());
                if (group.code() == 271
                    && group.type() == DRW_Variant::INTEGER)
                    procedureIntegers.push_back(group.i_val());
                else if (group.code() == 90
                         && group.type() == DRW_Variant::INTEGER64)
                    procedureRawScalars.push_back(group.i64_val());
            }
            const DRW_Material& genericProcMaterial =
                genericProcData.materials.front();
            genericProcRawTailMatches =
                genericProcMaterial.m_normalMapMethod == 2
                && genericProcMaterial.m_ambientColorValue == 0xFFFFFFFFu
                && genericProcMaterial.m_materialsAnonymous
                && genericProcMaterial.m_globalIlluminationMode == 2
                && genericProcMaterial.m_finalGatherMode == 3
                && genericProcMaterial.m_genProcTableEnd
                && genericProcMaterial.m_mapUTile == 4
                && genericProcMaterial.m_translucence == 0.33
                && genericProcMaterial.m_reflectivity == 0.77
                && genericProcMaterial.m_illuminationModel == 17
                && genericProcMaterial.m_channelFlags == 0x00102030
                && genericProcMaterial.m_hasMaterialsAnonymous
                && genericProcMaterial.m_hasGlobalIlluminationMode
                && genericProcMaterial.m_hasFinalGatherMode
                && genericProcMaterial.m_hasGenProcTableEnd
                && genericProcMaterial.m_hasMapUTile
                && genericProcMaterial.m_hasTranslucence
                && genericProcMaterial.m_hasReflectivity
                && genericProcMaterial.m_hasIlluminationModel
                && genericProcMaterial.m_hasChannelFlags
                && procedureCodes == std::vector<int>{
                       300, 291, 271, 469, 301, 62, 420, 430, 292,
                       270, 148, 90, 468, 93, 94}
                && procedureIntegers == std::vector<std::int32_t>{123}
                && procedureRawScalars
                    == std::vector<std::int64_t>{123456789};
        }
        t.expect(genericProcImported && genericProcRawTailMatches,
                 "MATERIAL generic procedure group 300 keeps reused 271/90 values raw after the Normal Map block");
        if (!binary) {
            for (const int invalidBooleanCode : {293, 292}) {
                const auto invalidTailPath = directory
                    / ("invalid-material-tail-" + std::to_string(invalidBooleanCode)
                       + ".dxf");
                bool invalidTailWritten = writeMaterialGenProcCaptureControl(
                    invalidTailPath, false);
                if (invalidTailWritten)
                    invalidTailWritten = replaceAsciiDxfGroupValue(
                        invalidTailPath, invalidBooleanCode, "2");
                dx_iface invalidTailImporter;
                dx_data invalidTailData;
                const bool invalidTailImported = invalidTailWritten
                    && invalidTailImporter.fileImport(
                        invalidTailPath.string(), &invalidTailData, false);
                t.expect(invalidTailWritten && !invalidTailImported
                             && invalidTailData.materials.empty()
                             && invalidTailData.rawMaterialObjects.empty(),
                         "MATERIAL Boolean tail fields reject values outside the DXF Boolean domain before publication");
            }
            for (const int nonFiniteTailCode : {148, 468}) {
                const auto nonFiniteTailPath = directory
                    / ("nonfinite-material-tail-"
                       + std::to_string(nonFiniteTailCode) + ".dxf");
                bool nonFiniteTailWritten = writeMaterialGenProcCaptureControl(
                    nonFiniteTailPath, false);
                if (nonFiniteTailWritten)
                    nonFiniteTailWritten = replaceAsciiDxfGroupValue(
                        nonFiniteTailPath, nonFiniteTailCode, "nan");
                dx_iface nonFiniteTailImporter;
                dx_data nonFiniteTailData;
                const bool nonFiniteTailImported = nonFiniteTailWritten
                    && nonFiniteTailImporter.fileImport(
                        nonFiniteTailPath.string(), &nonFiniteTailData, false);
                t.expect(nonFiniteTailWritten && !nonFiniteTailImported
                             && nonFiniteTailData.materials.empty()
                             && nonFiniteTailData.rawMaterialObjects.empty(),
                         "MATERIAL late physical scalars reject non-finite ASCII values before publication");
            }
        }

        dx_iface importer;
        dx_data data;
        const bool imported = importer.fileImport(path.string(), &data, false);
        t.expect(imported && data.materials.size() == 1u
                     && data.rawMaterialObjects.size() == 1u,
                 "default adapter retains one typed and one raw MATERIAL record");
        t.expect(imported && data.hasSingleSuccessfulMaterialImport()
                     && data.materialImport.generation == 1u
                     && data.materialImport.sourceFormat == dx_source_format::DXF
                     && data.materialImport.rawCallbacks == 1u
                     && data.materialImport.rawGroupCount
                         == expectedCodes.size()
                     && data.materialImport.retainedBytes != 0u
                     && !data.materialImport.captureFailed
                     && !data.materialImport.resourceLimitExceeded,
                 "MATERIAL receipt binds bounded raw capture to one successful import generation");
        const auto invalidPath = directory
            / ("invalid-projection-" + encoding + ".dxf");
        t.expect(writeMaterialRawCaptureControl(
                     invalidPath, binary, true),
                 "scratch-generated invalid MATERIAL projection source is written");
        dx_iface invalidImporter;
        dx_data invalidData;
        const bool invalidImported = invalidImporter.fileImport(
            invalidPath.string(), &invalidData, false);
        t.expect(!invalidImported && invalidData.materials.empty()
                     && invalidData.rawMaterialObjects.empty(),
                 "invalid diffuse-map projection is rejected before typed/raw MATERIAL publication");
        const auto fallbackPath = directory
            / ("normal-map-strength-delimiter-" + encoding + ".dxf");
        t.expect(writeMaterialRawCaptureControl(
                     fallbackPath, binary, false, true),
                 "scratch-generated MATERIAL source without luminance delimiter is written");
        dx_iface fallbackImporter;
        dx_data fallbackData;
        const bool fallbackImported = fallbackImporter.fileImport(
            fallbackPath.string(), &fallbackData, false);
        t.expect(fallbackImported && fallbackData.materials.size() == 1u
                     && fallbackData.materials.front().m_diffuseMapBlendFactor
                         == 0.25
                     && fallbackData.materials.front().m_diffuseMapSource == 1u
                     && fallbackData.materials.front().m_diffuseMapFileName
                         == "diffuse-map.png"
                     && fallbackData.materials.front().m_diffuseMapProjection
                         == 2u
                     && fallbackData.materials.front().m_diffuseMapTiling == 3u
                     && fallbackData.materials.front().m_diffuseMapAutoTransform
                         == 3u
                     && fallbackData.materials.front().m_reflectionMapFileName
                         == "reflection-map.exr"
                     && fallbackData.materials.front().m_reflectionMapTransform[15]
                         == 515.0
                     && fallbackData.materials.front().m_opacityMapFileName
                         == "opacity-map.png"
                     && fallbackData.materials.front().m_opacityMapTransform[15]
                         == 715.0
                     && fallbackData.materials.front().m_bumpMapFileName
                         == "bump-map.png"
                     && fallbackData.materials.front().m_bumpMapTransform[15]
                         == 915.0
                     && fallbackData.materials.front().m_refractionMapFileName
                         == "refraction-map.exr"
                     && fallbackData.materials.front().m_refractionMapSource
                         == 1u
                     && fallbackData.materials.front().m_refractionMapTransform[15]
                         == 1115.0,
                 "Normal Map strength seals later reused codes after retaining reflection, opacity, and bump map blocks when luminance is omitted");
        for (const int invalidMatrixCount : {15, 17}) {
            const auto invalidMatrixPath = directory
                / ("invalid-mapper-count-" + std::to_string(invalidMatrixCount)
                   + "-" + encoding + ".dxf");
            t.expect(writeMaterialRawCaptureControl(
                         invalidMatrixPath, binary, false, false,
                         invalidMatrixCount),
                     "scratch-generated invalid MATERIAL mapper source is written");
            dx_iface invalidMatrixImporter;
            dx_data invalidMatrixData;
            const bool invalidMatrixImported = invalidMatrixImporter.fileImport(
                invalidMatrixPath.string(), &invalidMatrixData, false);
            t.expect(!invalidMatrixImported
                         && invalidMatrixData.materials.empty()
                         && invalidMatrixData.rawMaterialObjects.empty(),
                     "MATERIAL mapper rejects short/long matrices before publication");
        }
        for (const int specularFault : {1, 2, 3, 4}) {
            if (specularFault >= 3 && binary)
                continue;
            const auto invalidSpecularPath = directory
                / ("invalid-specular-" + std::to_string(specularFault)
                   + "-" + encoding + ".dxf");
            bool invalidSpecularSourceWritten = writeMaterialRawCaptureControl(
                invalidSpecularPath, binary, false, false, 16,
                specularFault <= 2 ? specularFault : 0);
            if (invalidSpecularSourceWritten && specularFault == 3)
                invalidSpecularSourceWritten = replaceAsciiDxfGroupValue(
                    invalidSpecularPath, 92, "4294967296");
            else if (invalidSpecularSourceWritten && specularFault == 4)
                invalidSpecularSourceWritten = replaceAsciiDxfGroupValue(
                    invalidSpecularPath, 44, "nan");
            t.expect(invalidSpecularSourceWritten,
                     "scratch-generated invalid MATERIAL specular source is written");
            dx_iface invalidSpecularImporter;
            dx_data invalidSpecularData;
            const bool invalidSpecularImported =
                invalidSpecularImporter.fileImport(
                    invalidSpecularPath.string(), &invalidSpecularData, false);
            t.expect(!invalidSpecularImported
                         && invalidSpecularData.materials.empty()
                         && invalidSpecularData.rawMaterialObjects.empty(),
                     "invalid MATERIAL specular method, factor, or unsigned value is rejected before publication");
        }
        for (const int specularMapFault : {1, 2, 3, 4, 5}) {
            if (specularMapFault == 5 && binary)
                continue;
            const auto invalidMapPath = directory
                / ("invalid-specular-map-" + std::to_string(specularMapFault)
                   + "-" + encoding + ".dxf");
            bool invalidMapSourceWritten = writeMaterialRawCaptureControl(
                invalidMapPath, binary, false, false, 16, 0,
                specularMapFault <= 4 ? specularMapFault : 0);
            if (invalidMapSourceWritten && specularMapFault == 5)
                invalidMapSourceWritten = replaceAsciiDxfGroupValue(
                    invalidMapPath, 46, "nan");
            t.expect(invalidMapSourceWritten,
                     "scratch-generated invalid MATERIAL specular-map source is written");
            dx_iface invalidMapImporter;
            dx_data invalidMapData;
            const bool invalidMapImported = invalidMapImporter.fileImport(
                invalidMapPath.string(), &invalidMapData, false);
            t.expect(!invalidMapImported && invalidMapData.materials.empty()
                         && invalidMapData.rawMaterialObjects.empty(),
                     "invalid MATERIAL specular-map source/projection/tiling/flags is rejected before publication");
        }
        for (const int specularMapperValueCount : {15, 17}) {
            const auto invalidMapMatrixPath = directory
                / ("invalid-specular-map-matrix-"
                   + std::to_string(specularMapperValueCount) + "-"
                   + encoding + ".dxf");
            t.expect(writeMaterialRawCaptureControl(
                         invalidMapMatrixPath, binary, false, false, 16, 0,
                         0, specularMapperValueCount),
                     "scratch-generated invalid MATERIAL specular mapper source is written");
            dx_iface invalidMapMatrixImporter;
            dx_data invalidMapMatrixData;
            const bool invalidMapMatrixImported =
                invalidMapMatrixImporter.fileImport(
                    invalidMapMatrixPath.string(), &invalidMapMatrixData, false);
            t.expect(!invalidMapMatrixImported
                         && invalidMapMatrixData.materials.empty()
                         && invalidMapMatrixData.rawMaterialObjects.empty(),
                     "MATERIAL specular mapper rejects short/long matrices before publication");
        }
        for (const int reflectionFault : {1, 2, 3, 4, 5, 6}) {
            if (reflectionFault >= 5 && binary)
                continue;
            const auto invalidReflectionPath = directory
                / ("invalid-reflection-map-" + std::to_string(reflectionFault)
                   + "-" + encoding + ".dxf");
            bool invalidReflectionWritten = writeMaterialRawCaptureControl(
                invalidReflectionPath, binary, false, false, 16, 0, 0, 16,
                reflectionFault <= 4 ? reflectionFault : 0);
            if (invalidReflectionWritten && reflectionFault == 5)
                invalidReflectionWritten = replaceAsciiDxfGroupValue(
                    invalidReflectionPath, 48, "nan");
            else if (invalidReflectionWritten && reflectionFault == 6)
                invalidReflectionWritten = replaceAsciiDxfGroupValue(
                    invalidReflectionPath, 49, "nan", 0u);
            t.expect(invalidReflectionWritten,
                     "scratch-generated invalid MATERIAL reflection-map source is written");
            dx_iface invalidReflectionImporter;
            dx_data invalidReflectionData;
            const bool invalidReflectionImported =
                invalidReflectionImporter.fileImport(
                    invalidReflectionPath.string(), &invalidReflectionData,
                    false);
            t.expect(!invalidReflectionImported
                         && invalidReflectionData.materials.empty()
                         && invalidReflectionData.rawMaterialObjects.empty(),
                     "invalid MATERIAL reflection-map domain or non-finite blend/transform is rejected before publication");
        }
        for (const int reflectionMapperValueCount : {15, 17}) {
            const auto invalidReflectionMatrixPath = directory
                / ("invalid-reflection-map-matrix-"
                   + std::to_string(reflectionMapperValueCount) + "-"
                   + encoding + ".dxf");
            t.expect(writeMaterialRawCaptureControl(
                         invalidReflectionMatrixPath, binary, false, false,
                         16, 0, 0, 16, 0, reflectionMapperValueCount),
                     "scratch-generated invalid MATERIAL reflection mapper source is written");
            dx_iface invalidReflectionMatrixImporter;
            dx_data invalidReflectionMatrixData;
            const bool invalidReflectionMatrixImported =
                invalidReflectionMatrixImporter.fileImport(
                    invalidReflectionMatrixPath.string(),
                    &invalidReflectionMatrixData, false);
            t.expect(!invalidReflectionMatrixImported
                         && invalidReflectionMatrixData.materials.empty()
                         && invalidReflectionMatrixData.rawMaterialObjects.empty(),
                     "MATERIAL reflection mapper rejects short/long matrices before publication");
        }
        for (const int opacityFault : {1, 2, 3, 4, 5, 6, 7}) {
            if (opacityFault >= 5 && binary)
                continue;
            const auto invalidOpacityPath = directory
                / ("invalid-opacity-map-" + std::to_string(opacityFault)
                   + "-" + encoding + ".dxf");
            bool invalidOpacityWritten = writeMaterialRawCaptureControl(
                invalidOpacityPath, binary, false, false, 16, 0, 0, 16, 0,
                16, opacityFault <= 4 ? opacityFault : 0);
            if (invalidOpacityWritten && opacityFault == 5)
                invalidOpacityWritten = replaceAsciiDxfGroupValue(
                    invalidOpacityPath, 140, "nan");
            else if (invalidOpacityWritten && opacityFault == 6)
                invalidOpacityWritten = replaceAsciiDxfGroupValue(
                    invalidOpacityPath, 141, "nan");
            else if (invalidOpacityWritten && opacityFault == 7)
                invalidOpacityWritten = replaceAsciiDxfGroupValue(
                    invalidOpacityPath, 142, "nan", 0u);
            t.expect(invalidOpacityWritten,
                     "scratch-generated invalid MATERIAL opacity-map source is written");
            dx_iface invalidOpacityImporter;
            dx_data invalidOpacityData;
            const bool invalidOpacityImported =
                invalidOpacityImporter.fileImport(
                    invalidOpacityPath.string(), &invalidOpacityData, false);
            t.expect(!invalidOpacityImported
                         && invalidOpacityData.materials.empty()
                         && invalidOpacityData.rawMaterialObjects.empty(),
                     "invalid MATERIAL opacity-map domain or non-finite value is rejected before publication");
        }
        for (const int opacityMapperValueCount : {15, 17}) {
            const auto invalidOpacityMatrixPath = directory
                / ("invalid-opacity-map-matrix-"
                   + std::to_string(opacityMapperValueCount) + "-"
                   + encoding + ".dxf");
            t.expect(writeMaterialRawCaptureControl(
                         invalidOpacityMatrixPath, binary, false, false, 16,
                         0, 0, 16, 0, 16, 0, opacityMapperValueCount),
                     "scratch-generated invalid MATERIAL opacity mapper source is written");
            dx_iface invalidOpacityMatrixImporter;
            dx_data invalidOpacityMatrixData;
            const bool invalidOpacityMatrixImported =
                invalidOpacityMatrixImporter.fileImport(
                    invalidOpacityMatrixPath.string(),
                    &invalidOpacityMatrixData, false);
            t.expect(!invalidOpacityMatrixImported
                         && invalidOpacityMatrixData.materials.empty()
                         && invalidOpacityMatrixData.rawMaterialObjects.empty(),
                     "MATERIAL opacity mapper rejects short/long matrices before publication");
        }
        for (const int bumpFault : {1, 2, 3, 4, 5, 6}) {
            if (bumpFault >= 5 && binary)
                continue;
            const auto invalidBumpPath = directory
                / ("invalid-bump-map-" + std::to_string(bumpFault)
                   + "-" + encoding + ".dxf");
            bool invalidBumpWritten = writeMaterialRawCaptureControl(
                invalidBumpPath, binary, false, false, 16, 0, 0, 16, 0, 16,
                0, 16, bumpFault <= 4 ? bumpFault : 0);
            if (invalidBumpWritten && bumpFault == 5)
                invalidBumpWritten = replaceAsciiDxfGroupValue(
                    invalidBumpPath, 143, "nan");
            else if (invalidBumpWritten && bumpFault == 6)
                invalidBumpWritten = replaceAsciiDxfGroupValue(
                    invalidBumpPath, 144, "nan", 0u);
            t.expect(invalidBumpWritten,
                     "scratch-generated invalid MATERIAL bump-map source is written");
            dx_iface invalidBumpImporter;
            dx_data invalidBumpData;
            const bool invalidBumpImported = invalidBumpImporter.fileImport(
                invalidBumpPath.string(), &invalidBumpData, false);
            t.expect(!invalidBumpImported && invalidBumpData.materials.empty()
                         && invalidBumpData.rawMaterialObjects.empty(),
                     "invalid MATERIAL bump-map domain or non-finite value is rejected before publication");
        }
        for (const int bumpMapperValueCount : {15, 17}) {
            const auto invalidBumpMatrixPath = directory
                / ("invalid-bump-map-matrix-"
                   + std::to_string(bumpMapperValueCount) + "-"
                   + encoding + ".dxf");
            t.expect(writeMaterialRawCaptureControl(
                         invalidBumpMatrixPath, binary, false, false, 16,
                         0, 0, 16, 0, 16, 0, 16, 0,
                         bumpMapperValueCount),
                     "scratch-generated invalid MATERIAL bump mapper source is written");
            dx_iface invalidBumpMatrixImporter;
            dx_data invalidBumpMatrixData;
            const bool invalidBumpMatrixImported =
                invalidBumpMatrixImporter.fileImport(
                    invalidBumpMatrixPath.string(), &invalidBumpMatrixData,
                    false);
            t.expect(!invalidBumpMatrixImported
                         && invalidBumpMatrixData.materials.empty()
                         && invalidBumpMatrixData.rawMaterialObjects.empty(),
                     "MATERIAL bump mapper rejects short/long matrices before publication");
        }
        for (const int refractionFault : {1, 2, 3, 4, 5, 6, 7}) {
            if (refractionFault >= 5 && binary)
                continue;
            const auto invalidRefractionPath = directory
                / ("invalid-refraction-map-" + std::to_string(refractionFault)
                   + "-" + encoding + ".dxf");
            bool invalidRefractionWritten = writeMaterialRawCaptureControl(
                invalidRefractionPath, binary, false, false, 16, 0, 0, 16,
                0, 16, 0, 16, 0, 16,
                refractionFault <= 4 ? refractionFault : 0);
            if (invalidRefractionWritten && refractionFault == 5)
                invalidRefractionWritten = replaceAsciiDxfGroupValue(
                    invalidRefractionPath, 145, "nan");
            else if (invalidRefractionWritten && refractionFault == 6)
                invalidRefractionWritten = replaceAsciiDxfGroupValue(
                    invalidRefractionPath, 146, "nan");
            else if (invalidRefractionWritten && refractionFault == 7)
                invalidRefractionWritten = replaceAsciiDxfGroupValue(
                    invalidRefractionPath, 147, "nan", 0u);
            t.expect(invalidRefractionWritten,
                     "scratch-generated invalid MATERIAL refraction source is written");
            dx_iface invalidRefractionImporter;
            dx_data invalidRefractionData;
            const bool invalidRefractionImported =
                invalidRefractionImporter.fileImport(
                    invalidRefractionPath.string(), &invalidRefractionData,
                    false);
            t.expect(!invalidRefractionImported
                         && invalidRefractionData.materials.empty()
                         && invalidRefractionData.rawMaterialObjects.empty(),
                     "invalid MATERIAL refraction-map domains or non-finite index/blend/transform are rejected before publication");
        }
        for (const int refractionMapperValueCount : {15, 17}) {
            const auto invalidRefractionMatrixPath = directory
                / ("invalid-refraction-map-matrix-"
                   + std::to_string(refractionMapperValueCount) + "-"
                   + encoding + ".dxf");
            t.expect(writeMaterialRawCaptureControl(
                         invalidRefractionMatrixPath, binary, false, false, 16,
                         0, 0, 16, 0, 16, 0, 16, 0, 16, 0,
                         refractionMapperValueCount),
                     "scratch-generated invalid MATERIAL refraction mapper source is written");
            dx_iface invalidRefractionMatrixImporter;
            dx_data invalidRefractionMatrixData;
            const bool invalidRefractionMatrixImported =
                invalidRefractionMatrixImporter.fileImport(
                    invalidRefractionMatrixPath.string(),
                    &invalidRefractionMatrixData, false);
            t.expect(!invalidRefractionMatrixImported
                         && invalidRefractionMatrixData.materials.empty()
                         && invalidRefractionMatrixData.rawMaterialObjects.empty(),
                     "MATERIAL refraction mapper rejects short/long matrices before publication");
        }
        for (const int normalFault : {1, 2, 3, 4, 5, 6, 7, 8}) {
            if (normalFault >= 5 && binary)
                continue;
            const auto invalidNormalPath = directory
                / ("invalid-normal-map-" + std::to_string(normalFault)
                   + "-" + encoding + ".dxf");
            bool invalidNormalWritten = writeMaterialRawCaptureControl(
                invalidNormalPath, binary, false, false, 16, 0, 0, 16,
                0, 16, 0, 16, 0, 16, 0, 16,
                normalFault <= 4 ? normalFault : 0);
            if (invalidNormalWritten && normalFault == 5)
                invalidNormalWritten = replaceAsciiDxfGroupValue(
                    invalidNormalPath, 290, "2");
            else if (invalidNormalWritten && normalFault == 6)
                invalidNormalWritten = replaceAsciiDxfGroupValue(
                    invalidNormalPath, 460, "nan");
            else if (invalidNormalWritten && normalFault == 7)
                invalidNormalWritten = replaceAsciiDxfGroupValue(
                    invalidNormalPath, 42, "nan", 1u);
            else if (invalidNormalWritten && normalFault == 8)
                invalidNormalWritten = replaceAsciiDxfGroupValue(
                    invalidNormalPath, 43, "nan", 16u);
            t.expect(invalidNormalWritten,
                     "scratch-generated invalid MATERIAL normal-map source is written");
            dx_iface invalidNormalImporter;
            dx_data invalidNormalData;
            const bool invalidNormalImported = invalidNormalImporter.fileImport(
                invalidNormalPath.string(), &invalidNormalData, false);
            t.expect(!invalidNormalImported && invalidNormalData.materials.empty()
                         && invalidNormalData.rawMaterialObjects.empty(),
                     "invalid MATERIAL normal-map domains, two-sided flag, or non-finite physical/map values are rejected before publication");
        }
        for (const int normalMapperValueCount : {15, 17}) {
            const auto invalidNormalMatrixPath = directory
                / ("invalid-normal-map-matrix-"
                   + std::to_string(normalMapperValueCount) + "-"
                   + encoding + ".dxf");
            t.expect(writeMaterialRawCaptureControl(
                         invalidNormalMatrixPath, binary, false, false, 16,
                         0, 0, 16, 0, 16, 0, 16, 0, 16, 0, 16, 0,
                         normalMapperValueCount),
                     "scratch-generated invalid MATERIAL normal mapper source is written");
            dx_iface invalidNormalMatrixImporter;
            dx_data invalidNormalMatrixData;
            const bool invalidNormalMatrixImported =
                invalidNormalMatrixImporter.fileImport(
                    invalidNormalMatrixPath.string(),
                    &invalidNormalMatrixData, false);
            t.expect(!invalidNormalMatrixImported
                         && invalidNormalMatrixData.materials.empty()
                         && invalidNormalMatrixData.rawMaterialObjects.empty(),
                     "MATERIAL normal mapper rejects short/long matrices before publication");
        }
        if (!imported || data.materials.size() != 1u
            || data.rawMaterialObjects.size() != 1u)
            continue;

        const DRW_Material& material = data.materials.front();
        const DRW_RawDxfObject& raw = data.rawMaterialObjects.front();
        std::vector<int> codes;
        std::vector<std::int32_t> colorMethods;
        std::vector<double> colorFactors;
        std::vector<double> diffuseValues;
        std::vector<double> specularGlossValues;
        std::vector<double> specularMapBlendValues;
        std::vector<double> reflectionMapBlendValues;
        std::vector<double> opacityPercentValues;
        std::vector<double> opacityMapBlendValues;
        std::vector<double> bumpMapBlendValues;
        std::vector<double> refractionIndexValues;
        std::vector<double> refractionMapBlendValues;
        std::vector<std::uint32_t> colorValues;
        std::vector<double> mapperValues;
        std::vector<double> specularMapperValues;
        std::vector<double> reflectionMapperValues;
        std::vector<double> opacityMapperValues;
        std::vector<double> bumpMapperValues;
        std::vector<double> refractionMapperValues;
        std::vector<std::string> mapNames;
        std::vector<std::string> specularMapNames;
        std::vector<std::string> reflectionMapNames;
        std::vector<std::string> opacityMapNames;
        std::vector<std::string> bumpMapNames;
        std::vector<std::string> refractionMapNames;
        std::vector<std::int32_t> mapSources;
        std::vector<std::int32_t> mapProjections;
        std::vector<std::int32_t> mapTilings;
        std::vector<std::int32_t> mapAutoTransforms;
        std::vector<std::int32_t> specularMapSources;
        std::vector<std::int32_t> specularMapProjections;
        std::vector<std::int32_t> specularMapTilings;
        std::vector<std::int32_t> specularMapAutoTransforms;
        std::vector<std::int32_t> reflectionMapSources;
        std::vector<std::int32_t> reflectionMapProjections;
        std::vector<std::int32_t> reflectionMapTilings;
        std::vector<std::int32_t> reflectionMapAutoTransforms;
        std::vector<std::int32_t> opacityMapSources;
        std::vector<std::int32_t> opacityMapProjections;
        std::vector<std::int32_t> opacityMapTilings;
        std::vector<std::int32_t> opacityMapAutoTransforms;
        std::vector<std::int32_t> bumpMapSources;
        std::vector<std::int32_t> bumpMapProjections;
        std::vector<std::int32_t> bumpMapTilings;
        std::vector<std::int32_t> bumpMapAutoTransforms;
        std::vector<std::int32_t> refractionMapSources;
        std::vector<std::int32_t> refractionMapProjections;
        std::vector<std::int32_t> refractionMapTilings;
        std::vector<std::int32_t> refractionMapAutoTransforms;
        std::vector<std::int32_t> postBoundaryGroup273Values;
        bool pastNormalMapBoundary = false;
        for (const DRW_Variant& group : raw.groups) {
            codes.push_back(group.code());
            if (group.code() == 464 || group.code() == 465)
                pastNormalMapBoundary = true;
            if ((group.code() == 70 || group.code() == 71
                    || group.code() == 76)
                && group.type() == DRW_Variant::INTEGER)
                colorMethods.push_back(group.i_val());
            if ((group.code() == 40 || group.code() == 41
                    || group.code() == 45)
                && group.type() == DRW_Variant::DOUBLE)
                colorFactors.push_back(group.d_val());
            if (group.code() == 42 && group.type() == DRW_Variant::DOUBLE)
                diffuseValues.push_back(group.d_val());
            if (group.code() == 44 && group.type() == DRW_Variant::DOUBLE)
                specularGlossValues.push_back(group.d_val());
            if (group.code() == 46 && group.type() == DRW_Variant::DOUBLE)
                specularMapBlendValues.push_back(group.d_val());
            if (group.code() == 48 && group.type() == DRW_Variant::DOUBLE)
                reflectionMapBlendValues.push_back(group.d_val());
            if (group.code() == 140 && group.type() == DRW_Variant::DOUBLE)
                opacityPercentValues.push_back(group.d_val());
            if (group.code() == 141 && group.type() == DRW_Variant::DOUBLE)
                opacityMapBlendValues.push_back(group.d_val());
            if (((group.code() != 90 || !pastNormalMapBoundary)
                    && (group.code() == 90 || group.code() == 91
                        || group.code() == 92))
                && group.type() == DRW_Variant::INTEGER64
                && group.i64_val() >= 0
                && static_cast<std::uint64_t>(group.i64_val())
                    <= std::numeric_limits<std::uint32_t>::max())
                colorValues.push_back(
                    static_cast<std::uint32_t>(group.i64_val()));
            if (group.code() == 43 && group.type() == DRW_Variant::DOUBLE)
                mapperValues.push_back(group.d_val());
            if (group.code() == 47 && group.type() == DRW_Variant::DOUBLE)
                specularMapperValues.push_back(group.d_val());
            if (group.code() == 49 && group.type() == DRW_Variant::DOUBLE)
                reflectionMapperValues.push_back(group.d_val());
            if (group.code() == 142 && group.type() == DRW_Variant::DOUBLE)
                opacityMapperValues.push_back(group.d_val());
            if (group.code() == 143 && group.type() == DRW_Variant::DOUBLE)
                bumpMapBlendValues.push_back(group.d_val());
            if (group.code() == 145 && group.type() == DRW_Variant::DOUBLE)
                refractionIndexValues.push_back(group.d_val());
            if (group.code() == 146 && group.type() == DRW_Variant::DOUBLE)
                refractionMapBlendValues.push_back(group.d_val());
            if (group.code() == 144 && group.type() == DRW_Variant::DOUBLE)
                bumpMapperValues.push_back(group.d_val());
            if (group.code() == 147 && group.type() == DRW_Variant::DOUBLE)
                refractionMapperValues.push_back(group.d_val());
            if (group.code() == 3 && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr)
                mapNames.emplace_back(group.c_str());
            if (group.code() == 4 && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr)
                specularMapNames.emplace_back(group.c_str());
            if (group.code() == 6 && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr)
                reflectionMapNames.emplace_back(group.c_str());
            if (group.code() == 7 && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr)
                opacityMapNames.emplace_back(group.c_str());
            if (group.code() == 8 && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr)
                bumpMapNames.emplace_back(group.c_str());
            if (group.code() == 9 && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr)
                refractionMapNames.emplace_back(group.c_str());
            if ((group.code() == 72 || group.code() == 73
                    || group.code() == 74 || group.code() == 75)
                && group.type() == DRW_Variant::INTEGER) {
                if (group.code() == 72)
                    mapSources.push_back(group.i_val());
                else if (group.code() == 73)
                    mapProjections.push_back(group.i_val());
                else if (group.code() == 74)
                    mapTilings.push_back(group.i_val());
                else
                    mapAutoTransforms.push_back(group.i_val());
            }
            if (group.type() == DRW_Variant::INTEGER) {
                if (group.code() == 77)
                    specularMapSources.push_back(group.i_val());
                else if (group.code() == 78)
                    specularMapProjections.push_back(group.i_val());
                else if (group.code() == 79)
                    specularMapTilings.push_back(group.i_val());
                else if (group.code() == 170)
                    specularMapAutoTransforms.push_back(group.i_val());
                else if (group.code() == 171)
                    reflectionMapSources.push_back(group.i_val());
                else if (group.code() == 172)
                    reflectionMapProjections.push_back(group.i_val());
                else if (group.code() == 173)
                    reflectionMapTilings.push_back(group.i_val());
                else if (group.code() == 174)
                    reflectionMapAutoTransforms.push_back(group.i_val());
                else if (group.code() == 175)
                    opacityMapSources.push_back(group.i_val());
                else if (group.code() == 176)
                    opacityMapProjections.push_back(group.i_val());
                else if (group.code() == 177)
                    opacityMapTilings.push_back(group.i_val());
                else if (group.code() == 178)
                    opacityMapAutoTransforms.push_back(group.i_val());
                else if (group.code() == 179)
                    bumpMapSources.push_back(group.i_val());
                else if (!pastNormalMapBoundary && group.code() == 270)
                    bumpMapProjections.push_back(group.i_val());
                else if (!pastNormalMapBoundary && group.code() == 271)
                    bumpMapTilings.push_back(group.i_val());
                else if (!pastNormalMapBoundary && group.code() == 272)
                    bumpMapAutoTransforms.push_back(group.i_val());
                else if (!pastNormalMapBoundary && group.code() == 273)
                    refractionMapSources.push_back(group.i_val());
                else if (pastNormalMapBoundary && group.code() == 273)
                    postBoundaryGroup273Values.push_back(group.i_val());
                else if (!pastNormalMapBoundary && group.code() == 274)
                    refractionMapProjections.push_back(group.i_val());
                else if (!pastNormalMapBoundary && group.code() == 275)
                    refractionMapTilings.push_back(group.i_val());
                else if (!pastNormalMapBoundary && group.code() == 276)
                    refractionMapAutoTransforms.push_back(group.i_val());
            }
        }
        const bool rawValuesValid = binary
            ? !raw.hasRawValues
            : raw.hasRawValues && raw.rawValues.size() == raw.groups.size();
        t.expect(material.handle == 0x2u && material.parentHandle == 0x1u
                     && material.m_name == "Paint"
                     && material.m_description == "Generated material"
                     && material.m_ambientColorMethod == 1u
                     && material.m_ambientColorFactor == 0.8
                     && material.m_ambientColorValue == 0xFFFFFFFFu
                     && material.m_hasAmbientColorMethod
                     && material.m_hasAmbientColorFactor
                     && material.m_hasAmbientColorValue
                     && material.m_diffuseColorMethod == 1u
                     && material.m_diffuseColorFactor == 0.6
                     && material.m_diffuseColorValue == 0x80000001u
                     && material.m_hasDiffuseColorMethod
                     && material.m_hasDiffuseColorFactor
                     && material.m_hasDiffuseColorValue
                     && material.m_diffuseMapBlendFactor == 0.25
                     && material.m_diffuseMapSource == 1u
                     && material.m_diffuseMapFileName == "diffuse-map.png"
                     && material.m_diffuseMapProjection == 2u
                     && material.m_diffuseMapTiling == 3u
                     && material.m_diffuseMapAutoTransform == 3u
                     && material.m_hasDiffuseMapBlendFactor
                     && material.m_hasDiffuseMapSource
                     && material.m_hasDiffuseMapFileName
                     && material.m_hasDiffuseMapProjection
                     && material.m_hasDiffuseMapTiling
                     && material.m_hasDiffuseMapAutoTransform
                     && material.m_hasDiffuseMapTransform
                     && std::equal(expectedDiffuseMapperValues.begin(),
                                   expectedDiffuseMapperValues.end(),
                                   material.m_diffuseMapTransform.begin())
                     && material.m_specularGlossFactor == 0.65
                     && material.m_specularColorMethod == 1u
                     && material.m_specularColorFactor == 0.8
                     && material.m_specularColorValue == 0xFEDCBA98u
                     && material.m_hasSpecularGlossFactor
                     && material.m_hasSpecularColorMethod
                     && material.m_hasSpecularColorFactor
                     && material.m_hasSpecularColorValue
                     && material.m_specularMapBlendFactor == 0.45
                     && material.m_specularMapSource == 1u
                     && material.m_specularMapFileName == "specular-map.hdr"
                     && material.m_specularMapProjection == 3u
                     && material.m_specularMapTiling == 2u
                     && material.m_specularMapAutoTransform == 6u
                     && material.m_hasSpecularMapBlendFactor
                     && material.m_hasSpecularMapSource
                     && material.m_hasSpecularMapFileName
                     && material.m_hasSpecularMapProjection
                     && material.m_hasSpecularMapTiling
                     && material.m_hasSpecularMapAutoTransform
                     && material.m_hasSpecularMapTransform
                     && std::equal(expectedSpecularMapperValues.begin(),
                                   expectedSpecularMapperValues.end(),
                                   material.m_specularMapTransform.begin())
                     && material.m_reflectionMapBlendFactor == 0.35
                     && material.m_reflectionMapSource == 1u
                     && material.m_reflectionMapFileName
                            == "reflection-map.exr"
                     && material.m_reflectionMapProjection == 2u
                     && material.m_reflectionMapTiling == 3u
                     && material.m_reflectionMapAutoTransform == 6u
                     && material.m_hasReflectionMapBlendFactor
                     && material.m_hasReflectionMapSource
                     && material.m_hasReflectionMapFileName
                     && material.m_hasReflectionMapProjection
                     && material.m_hasReflectionMapTiling
                     && material.m_hasReflectionMapAutoTransform
                     && material.m_hasReflectionMapTransform
                     && std::equal(expectedReflectionMapperValues.begin(),
                                   expectedReflectionMapperValues.end(),
                                   material.m_reflectionMapTransform.begin())
                     && material.m_opacityPercent == 0.7
                     && material.m_opacityMapBlendFactor == 0.4
                     && material.m_opacityMapSource == 1u
                     && material.m_opacityMapFileName == "opacity-map.png"
                     && material.m_opacityMapProjection == 3u
                     && material.m_opacityMapTiling == 2u
                     && material.m_opacityMapAutoTransform == 5u
                     && material.m_hasOpacityPercent
                     && material.m_hasOpacityMapBlendFactor
                     && material.m_hasOpacityMapSource
                     && material.m_hasOpacityMapFileName
                     && material.m_hasOpacityMapProjection
                     && material.m_hasOpacityMapTiling
                     && material.m_hasOpacityMapAutoTransform
                     && material.m_hasOpacityMapTransform
                     && std::equal(expectedOpacityMapperValues.begin(),
                                   expectedOpacityMapperValues.end(),
                                   material.m_opacityMapTransform.begin())
                     && material.m_bumpMapBlendFactor == 0.5
                     && material.m_bumpMapSource == 1u
                     && material.m_bumpMapFileName == "bump-map.png"
                     && material.m_bumpMapProjection == 2u
                     && material.m_bumpMapTiling == 3u
                     && material.m_bumpMapAutoTransform == 6u
                     && material.m_hasBumpMapBlendFactor
                     && material.m_hasBumpMapSource
                     && material.m_hasBumpMapFileName
                     && material.m_hasBumpMapProjection
                     && material.m_hasBumpMapTiling
                     && material.m_hasBumpMapAutoTransform
                     && material.m_hasBumpMapTransform
                     && std::equal(expectedBumpMapperValues.begin(),
                                   expectedBumpMapperValues.end(),
                                   material.m_bumpMapTransform.begin())
                     && material.m_refractionIndex == 1.33
                     && material.m_refractionMapBlendFactor == 0.45
                     && material.m_refractionMapSource == 1u
                     && material.m_refractionMapFileName
                            == "refraction-map.exr"
                     && material.m_refractionMapProjection == 3u
                     && material.m_refractionMapTiling == 2u
                     && material.m_refractionMapAutoTransform == 5u
                     && material.m_hasRefractionIndex
                     && material.m_hasRefractionMapBlendFactor
                     && material.m_hasRefractionMapSource
                     && material.m_hasRefractionMapFileName
                     && material.m_hasRefractionMapProjection
                     && material.m_hasRefractionMapTiling
                     && material.m_hasRefractionMapAutoTransform
                     && material.m_hasRefractionMapTransform
                     && std::equal(expectedRefractionMapperValues.begin(),
                                   expectedRefractionMapperValues.end(),
                                   material.m_refractionMapTransform.begin())
                     && material.m_colorBleedScale == 0.6
                     && material.m_indirectDumpScale == 0.7
                     && material.m_reflectanceScale == 0.8
                     && material.m_transmittanceScale == 0.9
                     && material.m_hasColorBleedScale
                     && material.m_hasIndirectDumpScale
                     && material.m_hasReflectanceScale
                     && material.m_hasTransmittanceScale
                     && material.m_twoSidedMaterial
                     && material.m_hasTwoSidedMaterial
                     && material.m_luminance == 0.2
                     && material.m_luminanceMode == 3
                     && material.m_normalMapMethod == 2
                     && material.m_finalGatherMode == 0
                     && material.m_normalMapStrength == 0.5
                     && material.m_hasLuminance
                     && material.m_hasLuminanceMode
                     && material.m_hasNormalMapMethod
                     && material.m_hasFinalGatherMode
                     && material.m_hasNormalMapStrength
                     && material.m_normalMapBlendFactor == 0.75
                     && material.m_normalMapSource == 0u
                     && material.m_normalMapFileName == "normal-map.png"
                     && material.m_normalMapProjection == 4u
                     && material.m_normalMapTiling == 2u
                     && material.m_normalMapAutoTransform == 4u
                     && material.m_hasNormalMapBlendFactor
                     && material.m_hasNormalMapSource
                     && material.m_hasNormalMapFileName
                     && material.m_hasNormalMapProjection
                     && material.m_hasNormalMapTiling
                     && material.m_hasNormalMapAutoTransform
                     && material.m_hasNormalMapTransform
                     && std::equal(expectedNormalMapperValues.begin(),
                                   expectedNormalMapperValues.end(),
                                   material.m_normalMapTransform.begin())
                     && raw.name == "MATERIAL" && raw.handle == material.handle
                     && raw.parentHandle == material.parentHandle
                     && raw.m_version == DRW::AC1027
                     && codes == expectedCodes
                     && colorMethods == expectedColorMethods
                     && colorFactors == expectedColorFactors
                     && diffuseValues == std::vector<double>{0.25, 0.75}
                     && specularGlossValues == expectedSpecularGlossValues
                     && specularMapBlendValues
                            == expectedSpecularMapBlendFactors
                     && reflectionMapBlendValues
                            == expectedReflectionMapBlendFactors
                     && opacityPercentValues == expectedOpacityPercents
                     && opacityMapBlendValues
                            == expectedOpacityMapBlendFactors
                     && bumpMapBlendValues == expectedBumpMapBlendFactors
                     && colorValues == expectedColors
                     && mapperValues == expectedMapperValues
                     && specularMapperValues
                            == expectedSpecularMapperValues
                     && reflectionMapperValues
                            == expectedReflectionMapperValues
                     && opacityMapperValues == expectedOpacityMapperValues
                     && bumpMapperValues == expectedBumpMapperValues
                     && mapNames == expectedMapNames
                     && specularMapNames == expectedSpecularMapFileNames
                     && reflectionMapNames
                            == expectedReflectionMapFileNames
                     && opacityMapNames == expectedOpacityMapFileNames
                     && bumpMapNames == expectedBumpMapFileNames
                     && mapSources == expectedMapSources
                     && mapProjections == expectedMapProjections
                     && mapTilings == expectedMapTilings
                     && mapAutoTransforms == expectedMapAutoTransforms
                     && specularMapSources == expectedSpecularMapSources
                     && specularMapProjections
                            == expectedSpecularMapProjections
                     && specularMapTilings == expectedSpecularMapTilings
                     && specularMapAutoTransforms
                            == expectedSpecularMapAutoTransforms
                     && reflectionMapSources == std::vector<std::int32_t>{1}
                     && reflectionMapProjections
                            == std::vector<std::int32_t>{2}
                     && reflectionMapTilings == std::vector<std::int32_t>{3}
                     && reflectionMapAutoTransforms
                            == std::vector<std::int32_t>{6}
                     && opacityMapSources == std::vector<std::int32_t>{1}
                     && opacityMapProjections == std::vector<std::int32_t>{3}
                     && opacityMapTilings == std::vector<std::int32_t>{2}
                     && opacityMapAutoTransforms
                            == std::vector<std::int32_t>{5}
                     && bumpMapSources == std::vector<std::int32_t>{1}
                     && bumpMapProjections == std::vector<std::int32_t>{2}
                     && bumpMapTilings == std::vector<std::int32_t>{3}
                     && bumpMapAutoTransforms == std::vector<std::int32_t>{6}
                     && refractionIndexValues == expectedRefractionIndices
                     && refractionMapBlendValues
                            == expectedRefractionMapBlendFactors
                     && refractionMapSources == std::vector<std::int32_t>{1}
                     && refractionMapProjections
                            == std::vector<std::int32_t>{3}
                     && refractionMapTilings == std::vector<std::int32_t>{2}
                     && refractionMapAutoTransforms
                            == std::vector<std::int32_t>{5}
                     && postBoundaryGroup273Values
                            == std::vector<std::int32_t>{0}
                     && refractionMapNames == expectedRefractionMapFileNames
                     && refractionMapperValues
                            == expectedRefractionMapperValues
                     && rawValuesValid,
                 "typed/raw MATERIAL pairing preserves diffuse-map fields separately from repeated normal-map tags, plus colors, matrices, order, and ASCII spellings");
        DRW_Material copiedMaterial(material);
        DRW_Material assignedMaterial;
        assignedMaterial = material;
        const bool copiedFields = copiedMaterial.m_hasAmbientColorMethod
            && copiedMaterial.m_ambientColorMethod == 1u
            && copiedMaterial.m_ambientColorFactor == 0.8
            && copiedMaterial.m_ambientColorValue == 0xFFFFFFFFu
            && assignedMaterial.m_hasDiffuseColorMethod
            && assignedMaterial.m_diffuseColorMethod == 1u
            && assignedMaterial.m_diffuseColorFactor == 0.6
            && assignedMaterial.m_diffuseColorValue == 0x80000001u
            && copiedMaterial.m_hasDiffuseMapFileName
            && copiedMaterial.m_diffuseMapFileName == "diffuse-map.png"
            && copiedMaterial.m_diffuseMapSource == 1u
            && assignedMaterial.m_hasDiffuseMapAutoTransform
            && assignedMaterial.m_diffuseMapAutoTransform == 3u
            && copiedMaterial.m_hasDiffuseMapTransform
            && copiedMaterial.m_diffuseMapTransform[15] == 115.0
            && copiedMaterial.m_hasSpecularGlossFactor
            && copiedMaterial.m_specularGlossFactor == 0.65
            && assignedMaterial.m_hasSpecularColorMethod
            && assignedMaterial.m_specularColorMethod == 1u
            && assignedMaterial.m_specularColorFactor == 0.8
            && assignedMaterial.m_specularColorValue == 0xFEDCBA98u
            && copiedMaterial.m_hasSpecularMapFileName
            && copiedMaterial.m_specularMapFileName == "specular-map.hdr"
            && copiedMaterial.m_specularMapSource == 1u
            && assignedMaterial.m_hasSpecularMapAutoTransform
            && assignedMaterial.m_specularMapAutoTransform == 6u
            && copiedMaterial.m_hasSpecularMapTransform
            && copiedMaterial.m_specularMapTransform[15] == 315.0
            && copiedMaterial.m_hasReflectionMapBlendFactor
            && copiedMaterial.m_reflectionMapBlendFactor == 0.35
            && copiedMaterial.m_hasReflectionMapFileName
            && copiedMaterial.m_reflectionMapFileName
                == "reflection-map.exr"
            && assignedMaterial.m_hasReflectionMapAutoTransform
            && assignedMaterial.m_reflectionMapAutoTransform == 6u
            && copiedMaterial.m_hasReflectionMapTransform
            && copiedMaterial.m_reflectionMapTransform[15] == 515.0
            && copiedMaterial.m_hasOpacityPercent
            && copiedMaterial.m_opacityPercent == 0.7
            && copiedMaterial.m_hasOpacityMapFileName
            && copiedMaterial.m_opacityMapFileName == "opacity-map.png"
            && assignedMaterial.m_hasOpacityMapAutoTransform
            && assignedMaterial.m_opacityMapAutoTransform == 5u
            && copiedMaterial.m_hasOpacityMapTransform
            && copiedMaterial.m_opacityMapTransform[15] == 715.0
            && copiedMaterial.m_hasBumpMapBlendFactor
            && copiedMaterial.m_bumpMapBlendFactor == 0.5
            && copiedMaterial.m_hasBumpMapFileName
            && copiedMaterial.m_bumpMapFileName == "bump-map.png"
            && assignedMaterial.m_hasBumpMapAutoTransform
            && assignedMaterial.m_bumpMapAutoTransform == 6u
            && copiedMaterial.m_hasBumpMapTransform
            && copiedMaterial.m_bumpMapTransform[15] == 915.0
            && copiedMaterial.m_hasRefractionIndex
            && copiedMaterial.m_refractionIndex == 1.33
            && assignedMaterial.m_hasRefractionMapFileName
            && assignedMaterial.m_refractionMapFileName
                == "refraction-map.exr"
            && assignedMaterial.m_hasRefractionMapAutoTransform
            && assignedMaterial.m_refractionMapAutoTransform == 5u
            && copiedMaterial.m_hasRefractionMapTransform
            && copiedMaterial.m_refractionMapTransform[15] == 1115.0
            && copiedMaterial.m_hasColorBleedScale
            && copiedMaterial.m_colorBleedScale == 0.6
            && assignedMaterial.m_hasTwoSidedMaterial
            && assignedMaterial.m_twoSidedMaterial
            && copiedMaterial.m_hasLuminanceMode
            && copiedMaterial.m_luminanceMode == 3
            && assignedMaterial.m_hasFinalGatherMode
            && assignedMaterial.m_finalGatherMode == 0
            && assignedMaterial.m_hasNormalMapMethod
            && assignedMaterial.m_normalMapMethod == 2
            && copiedMaterial.m_hasNormalMapFileName
            && copiedMaterial.m_normalMapFileName == "normal-map.png"
            && assignedMaterial.m_hasNormalMapAutoTransform
            && assignedMaterial.m_normalMapAutoTransform == 4u
            && copiedMaterial.m_hasNormalMapTransform
            && copiedMaterial.m_normalMapTransform[15] == 215.0;
        assignedMaterial.reset();
        t.expect(copiedFields && !assignedMaterial.m_hasAmbientColorMethod
                     && !assignedMaterial.m_hasAmbientColorFactor
                     && !assignedMaterial.m_hasAmbientColorValue
                     && !assignedMaterial.m_hasDiffuseColorMethod
                     && !assignedMaterial.m_hasDiffuseColorFactor
                     && !assignedMaterial.m_hasDiffuseColorValue
                     && assignedMaterial.m_ambientColorMethod == 0u
                     && assignedMaterial.m_ambientColorFactor == 1.0
                     && assignedMaterial.m_ambientColorValue == 0u
                     && assignedMaterial.m_diffuseColorMethod == 0u
                     && assignedMaterial.m_diffuseColorFactor == 1.0
                     && assignedMaterial.m_diffuseColorValue == 0u
                     && !assignedMaterial.m_hasDiffuseMapBlendFactor
                     && !assignedMaterial.m_hasDiffuseMapSource
                     && !assignedMaterial.m_hasDiffuseMapFileName
                     && !assignedMaterial.m_hasDiffuseMapProjection
                     && !assignedMaterial.m_hasDiffuseMapTiling
                     && !assignedMaterial.m_hasDiffuseMapAutoTransform
                     && assignedMaterial.m_diffuseMapBlendFactor == 1.0
                     && assignedMaterial.m_diffuseMapSource == 1u
                     && assignedMaterial.m_diffuseMapFileName.empty()
                     && assignedMaterial.m_diffuseMapProjection == 1u
                     && assignedMaterial.m_diffuseMapTiling == 1u
                     && assignedMaterial.m_diffuseMapAutoTransform == 1u
                     && !assignedMaterial.m_hasDiffuseMapTransform
                     && assignedMaterial.m_diffuseMapTransform[0] == 1.0
                     && assignedMaterial.m_diffuseMapTransform[5] == 1.0
                     && assignedMaterial.m_diffuseMapTransform[10] == 1.0
                     && assignedMaterial.m_diffuseMapTransform[15] == 1.0
                     && !assignedMaterial.m_hasSpecularGlossFactor
                     && !assignedMaterial.m_hasSpecularColorMethod
                     && !assignedMaterial.m_hasSpecularColorFactor
                     && !assignedMaterial.m_hasSpecularColorValue
                     && assignedMaterial.m_specularGlossFactor == 0.5
                     && assignedMaterial.m_specularColorMethod == 0u
                     && assignedMaterial.m_specularColorFactor == 1.0
                     && assignedMaterial.m_specularColorValue == 0u
                     && !assignedMaterial.m_hasSpecularMapBlendFactor
                     && !assignedMaterial.m_hasSpecularMapSource
                     && !assignedMaterial.m_hasSpecularMapFileName
                     && !assignedMaterial.m_hasSpecularMapProjection
                     && !assignedMaterial.m_hasSpecularMapTiling
                     && !assignedMaterial.m_hasSpecularMapAutoTransform
                     && assignedMaterial.m_specularMapBlendFactor == 1.0
                     && assignedMaterial.m_specularMapSource == 1u
                     && assignedMaterial.m_specularMapFileName.empty()
                     && assignedMaterial.m_specularMapProjection == 1u
                     && assignedMaterial.m_specularMapTiling == 1u
                     && assignedMaterial.m_specularMapAutoTransform == 1u
                     && !assignedMaterial.m_hasSpecularMapTransform
                     && assignedMaterial.m_specularMapTransform[0] == 1.0
                     && assignedMaterial.m_specularMapTransform[5] == 1.0
                     && assignedMaterial.m_specularMapTransform[10] == 1.0
                     && assignedMaterial.m_specularMapTransform[15] == 1.0
                     && !assignedMaterial.m_hasReflectionMapBlendFactor
                     && !assignedMaterial.m_hasReflectionMapSource
                     && !assignedMaterial.m_hasReflectionMapFileName
                     && !assignedMaterial.m_hasReflectionMapProjection
                     && !assignedMaterial.m_hasReflectionMapTiling
                     && !assignedMaterial.m_hasReflectionMapAutoTransform
                     && assignedMaterial.m_reflectionMapBlendFactor == 1.0
                     && assignedMaterial.m_reflectionMapSource == 1u
                     && assignedMaterial.m_reflectionMapFileName.empty()
                     && assignedMaterial.m_reflectionMapProjection == 1u
                     && assignedMaterial.m_reflectionMapTiling == 1u
                     && assignedMaterial.m_reflectionMapAutoTransform == 1u
                     && !assignedMaterial.m_hasReflectionMapTransform
                     && assignedMaterial.m_reflectionMapTransform[0] == 1.0
                     && assignedMaterial.m_reflectionMapTransform[5] == 1.0
                     && assignedMaterial.m_reflectionMapTransform[10] == 1.0
                     && assignedMaterial.m_reflectionMapTransform[15] == 1.0
                     && !assignedMaterial.m_hasOpacityPercent
                     && !assignedMaterial.m_hasOpacityMapBlendFactor
                     && !assignedMaterial.m_hasOpacityMapSource
                     && !assignedMaterial.m_hasOpacityMapFileName
                     && !assignedMaterial.m_hasOpacityMapProjection
                     && !assignedMaterial.m_hasOpacityMapTiling
                     && !assignedMaterial.m_hasOpacityMapAutoTransform
                     && assignedMaterial.m_opacityPercent == 1.0
                     && assignedMaterial.m_opacityMapBlendFactor == 1.0
                     && assignedMaterial.m_opacityMapSource == 1u
                     && assignedMaterial.m_opacityMapFileName.empty()
                     && assignedMaterial.m_opacityMapProjection == 1u
                     && assignedMaterial.m_opacityMapTiling == 1u
                     && assignedMaterial.m_opacityMapAutoTransform == 1u
                     && !assignedMaterial.m_hasOpacityMapTransform
                     && assignedMaterial.m_opacityMapTransform[0] == 1.0
                     && assignedMaterial.m_opacityMapTransform[5] == 1.0
                     && assignedMaterial.m_opacityMapTransform[10] == 1.0
                     && assignedMaterial.m_opacityMapTransform[15] == 1.0
                     && !assignedMaterial.m_hasBumpMapBlendFactor
                     && !assignedMaterial.m_hasBumpMapSource
                     && !assignedMaterial.m_hasBumpMapFileName
                     && !assignedMaterial.m_hasBumpMapProjection
                     && !assignedMaterial.m_hasBumpMapTiling
                     && !assignedMaterial.m_hasBumpMapAutoTransform
                     && assignedMaterial.m_bumpMapBlendFactor == 1.0
                     && assignedMaterial.m_bumpMapSource == 1u
                     && assignedMaterial.m_bumpMapFileName.empty()
                     && assignedMaterial.m_bumpMapProjection == 1u
                     && assignedMaterial.m_bumpMapTiling == 1u
                     && assignedMaterial.m_bumpMapAutoTransform == 1u
                     && !assignedMaterial.m_hasBumpMapTransform
                     && assignedMaterial.m_bumpMapTransform[0] == 1.0
                     && assignedMaterial.m_bumpMapTransform[5] == 1.0
                     && assignedMaterial.m_bumpMapTransform[10] == 1.0
                     && assignedMaterial.m_bumpMapTransform[15] == 1.0
                     && !assignedMaterial.m_hasRefractionIndex
                     && !assignedMaterial.m_hasRefractionMapBlendFactor
                     && !assignedMaterial.m_hasRefractionMapSource
                     && !assignedMaterial.m_hasRefractionMapFileName
                     && !assignedMaterial.m_hasRefractionMapProjection
                     && !assignedMaterial.m_hasRefractionMapTiling
                     && !assignedMaterial.m_hasRefractionMapAutoTransform
                     && assignedMaterial.m_refractionIndex == 1.0
                     && assignedMaterial.m_refractionMapBlendFactor == 1.0
                     && assignedMaterial.m_refractionMapSource == 1u
                     && assignedMaterial.m_refractionMapFileName.empty()
                     && assignedMaterial.m_refractionMapProjection == 1u
                     && assignedMaterial.m_refractionMapTiling == 1u
                     && assignedMaterial.m_refractionMapAutoTransform == 1u
                     && !assignedMaterial.m_hasRefractionMapTransform
                     && assignedMaterial.m_refractionMapTransform[0] == 1.0
                     && assignedMaterial.m_refractionMapTransform[5] == 1.0
                     && assignedMaterial.m_refractionMapTransform[10] == 1.0
                     && assignedMaterial.m_refractionMapTransform[15] == 1.0
                     && assignedMaterial.m_colorBleedScale == 0.0
                     && assignedMaterial.m_indirectDumpScale == 0.0
                     && assignedMaterial.m_reflectanceScale == 0.0
                     && assignedMaterial.m_transmittanceScale == 0.0
                     && !assignedMaterial.m_hasColorBleedScale
                     && !assignedMaterial.m_hasIndirectDumpScale
                     && !assignedMaterial.m_hasReflectanceScale
                     && !assignedMaterial.m_hasTransmittanceScale
                     && !assignedMaterial.m_twoSidedMaterial
                     && !assignedMaterial.m_hasTwoSidedMaterial
                     && assignedMaterial.m_luminance == 0.0
                     && assignedMaterial.m_luminanceMode == 0
                     && assignedMaterial.m_normalMapMethod == 0
                     && assignedMaterial.m_normalMapStrength == 0.0
                     && !assignedMaterial.m_hasLuminance
                     && !assignedMaterial.m_hasLuminanceMode
                     && !assignedMaterial.m_hasNormalMapMethod
                     && !assignedMaterial.m_hasMaterialsAnonymous
                     && !assignedMaterial.m_hasGlobalIlluminationMode
                     && !assignedMaterial.m_hasFinalGatherMode
                     && !assignedMaterial.m_hasGenProcTableEnd
                     && !assignedMaterial.m_hasMapUTile
                     && !assignedMaterial.m_hasTranslucence
                     && !assignedMaterial.m_hasReflectivity
                     && !assignedMaterial.m_hasIlluminationModel
                     && !assignedMaterial.m_hasChannelFlags
                     && !assignedMaterial.m_hasNormalMapStrength
                     && assignedMaterial.m_normalMapBlendFactor == 1.0
                     && assignedMaterial.m_normalMapSource == 1u
                     && assignedMaterial.m_normalMapFileName.empty()
                     && assignedMaterial.m_normalMapProjection == 1u
                     && assignedMaterial.m_normalMapTiling == 1u
                     && assignedMaterial.m_normalMapAutoTransform == 1u
                     && !assignedMaterial.m_hasNormalMapBlendFactor
                     && !assignedMaterial.m_hasNormalMapSource
                     && !assignedMaterial.m_hasNormalMapFileName
                     && !assignedMaterial.m_hasNormalMapProjection
                     && !assignedMaterial.m_hasNormalMapTiling
                     && !assignedMaterial.m_hasNormalMapAutoTransform
                     && !assignedMaterial.m_hasNormalMapTransform
                     && assignedMaterial.m_normalMapTransform[0] == 1.0
                     && assignedMaterial.m_normalMapTransform[5] == 1.0
                     && assignedMaterial.m_normalMapTransform[10] == 1.0
                     && assignedMaterial.m_normalMapTransform[15] == 1.0,
                 "MATERIAL color, physical, and map controls copy and reset with explicit presence defaults");
        if (!binary && raw.hasRawValues && raw.rawValues.size() == raw.groups.size()) {
            const auto firstDiffuse = std::find_if(
                raw.groups.begin(), raw.groups.end(),
                [](const DRW_Variant& group) { return group.code() == 42; });
            const std::size_t index = static_cast<std::size_t>(
                std::distance(raw.groups.begin(), firstDiffuse));
            t.expect(index < raw.rawValues.size()
                         && raw.rawValues[index] == "0.25",
                     "ASCII MATERIAL carrier retains the source numeric spelling");
        }

        const auto materialRootEntry = std::find_if(
            data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MATERIAL";
            });
        const auto materialDictionary = std::find_if(
            data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == 0x1u;
            });
        t.expect(imported && data.hasNamedObjectDictionary
                     && materialRootEntry
                            != data.namedObjectDictionary.m_entries.end()
                     && materialRootEntry->m_handle == 0x1u
                     && materialDictionary != data.dictionaries.end()
                     && materialDictionary->parentHandle
                            == data.namedObjectDictionary.handle
                     && materialDictionary->m_entries.size() == 1u
                     && materialDictionary->m_entries.front().m_name == "Paint"
                     && materialDictionary->m_entries.front().m_handle == 0x2u
                     && data.mBlock != nullptr && data.mBlock->ent.size() == 1u
                     && data.mBlock->ent.front()->material == 0x2u,
                 "scratch-generated MATERIAL graph includes rooted dictionary and entity group-347 reference");

        const auto projected = directory / ("projected-" + encoding + ".dxf");
        dx_iface exporter;
        const bool exported = imported && exporter.fileExport(
            projected.string(), DRW::AC1027, binary, &data, false);
        dx_iface outputReader;
        dx_data outputData;
        const bool outputRead = exported && outputReader.fileImport(
            projected.string(), &outputData, false);
        const auto outputRootEntry = std::find_if(
            outputData.namedObjectDictionary.m_entries.begin(),
            outputData.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MATERIAL";
            });
        const std::size_t outputRootEntryCount =
            static_cast<std::size_t>(std::count_if(
                outputData.namedObjectDictionary.m_entries.begin(),
                outputData.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_MATERIAL";
                }));
        const auto outputDictionary = outputRootEntry
                == outputData.namedObjectDictionary.m_entries.end()
            ? outputData.dictionaries.end()
            : std::find_if(outputData.dictionaries.begin(),
                           outputData.dictionaries.end(),
                [&outputRootEntry](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == outputRootEntry->m_handle;
                });
        std::vector<int> outputMaterialCodes;
        std::vector<std::int32_t> outputColorMethods;
        std::vector<double> outputColorFactors;
        std::vector<double> outputDiffuseValues;
        std::vector<double> outputSpecularGlossValues;
        std::vector<std::uint32_t> outputColorValues;
        std::vector<double> outputMapperValues;
        std::vector<std::string> outputMapNames;
        std::vector<std::int32_t> outputMapSources;
        std::vector<std::int32_t> outputMapProjections;
        std::vector<std::int32_t> outputMapTilings;
        std::vector<std::int32_t> outputMapAutoTransforms;
        const DRW_RawDxfObject* outputRawMaterial =
            outputData.rawMaterialObjects.empty()
                ? nullptr : &outputData.rawMaterialObjects.front();
        if (!outputData.rawMaterialObjects.empty()) {
            for (const DRW_Variant& group :
                 outputData.rawMaterialObjects.front().groups) {
                outputMaterialCodes.push_back(group.code());
                if ((group.code() == 70 || group.code() == 71
                        || group.code() == 76)
                    && group.type() == DRW_Variant::INTEGER)
                    outputColorMethods.push_back(group.i_val());
                if ((group.code() == 40 || group.code() == 41
                        || group.code() == 45)
                    && group.type() == DRW_Variant::DOUBLE)
                    outputColorFactors.push_back(group.d_val());
                if (group.code() == 42 && group.type() == DRW_Variant::DOUBLE)
                    outputDiffuseValues.push_back(group.d_val());
                if (group.code() == 44 && group.type() == DRW_Variant::DOUBLE)
                    outputSpecularGlossValues.push_back(group.d_val());
                if ((group.code() == 90 || group.code() == 91
                        || group.code() == 92)
                    && group.type() == DRW_Variant::INTEGER64
                    && group.i64_val() >= 0
                    && static_cast<std::uint64_t>(group.i64_val())
                        <= std::numeric_limits<std::uint32_t>::max())
                    outputColorValues.push_back(
                        static_cast<std::uint32_t>(group.i64_val()));
                if (group.code() == 43 && group.type() == DRW_Variant::DOUBLE)
                    outputMapperValues.push_back(group.d_val());
                if (group.code() == 3 && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr)
                    outputMapNames.emplace_back(group.c_str());
                if ((group.code() == 72 || group.code() == 73
                        || group.code() == 74 || group.code() == 75)
                    && group.type() == DRW_Variant::INTEGER) {
                    if (group.code() == 72)
                        outputMapSources.push_back(group.i_val());
                    else if (group.code() == 73)
                        outputMapProjections.push_back(group.i_val());
                    else if (group.code() == 74)
                        outputMapTilings.push_back(group.i_val());
                    else
                        outputMapAutoTransforms.push_back(group.i_val());
                }
            }
        }
        const auto orderedMaterialPayloadMatches = [&]() {
            if (outputRawMaterial == nullptr
                || outputData.materials.empty()
                || outputDictionary == outputData.dictionaries.end()
                || raw.groups.size() != outputRawMaterial->groups.size()
                || raw.hasRawValues != outputRawMaterial->hasRawValues
                || (raw.hasRawValues
                    && raw.rawValues.size() != outputRawMaterial->rawValues.size()))
                return false;
            for (std::size_t index = 0; index < raw.groups.size(); ++index) {
                const DRW_Variant& sourceGroup = raw.groups[index];
                const DRW_Variant& outputGroup =
                    outputRawMaterial->groups[index];
                if (sourceGroup.code() != outputGroup.code()
                    || sourceGroup.type() != outputGroup.type())
                    return false;
                if (sourceGroup.code() != 5 && sourceGroup.code() != 330) {
                    switch (sourceGroup.type()) {
                    case DRW_Variant::STRING:
                        if (sourceGroup.c_str() == nullptr
                            || outputGroup.c_str() == nullptr
                            || std::string(sourceGroup.c_str())
                                != outputGroup.c_str())
                            return false;
                        break;
                    case DRW_Variant::INTEGER:
                        if (sourceGroup.i_val() != outputGroup.i_val())
                            return false;
                        break;
                    case DRW_Variant::INTEGER64:
                        if (sourceGroup.i64_val() != outputGroup.i64_val())
                            return false;
                        break;
                    case DRW_Variant::DOUBLE:
                        if (sourceGroup.d_val() != outputGroup.d_val())
                            return false;
                        break;
                    case DRW_Variant::COORD: {
                        const DRW_Coord* sourceCoord = sourceGroup.coord();
                        const DRW_Coord* outputCoord = outputGroup.coord();
                        if (sourceCoord == nullptr || outputCoord == nullptr
                            || sourceCoord->x != outputCoord->x
                            || sourceCoord->y != outputCoord->y
                            || sourceCoord->z != outputCoord->z)
                            return false;
                        break;
                    }
                    case DRW_Variant::BINARY:
                        if (sourceGroup.binary() == nullptr
                            || outputGroup.binary() == nullptr
                            || *sourceGroup.binary() != *outputGroup.binary())
                            return false;
                        break;
                    default:
                        return false;
                    }
                    if (raw.hasRawValues
                        && raw.rawValues[index]
                            != outputRawMaterial->rawValues[index])
                        return false;
                }
            }
            return outputRawMaterial->handle
                    == outputData.materials.front().handle
                && outputRawMaterial->parentHandle == outputDictionary->handle;
        };
        t.expect(exported && outputRead
                     && outputData.rawMaterialObjects.size() == 1u
                     && outputData.materials.size() == 1u
                     && orderedMaterialPayloadMatches()
                     && outputData.materials.front().handle != 0x2u
                     && outputMaterialCodes == expectedCodes
                     && outputColorMethods == expectedColorMethods
                     && outputColorFactors == expectedColorFactors
                     && outputDiffuseValues
                            == std::vector<double>{0.25, 0.75}
                     && outputSpecularGlossValues
                            == expectedSpecularGlossValues
                     && outputColorValues == expectedColors
                     && outputMapperValues == expectedMapperValues
                     && outputData.materials.front().m_specularMapBlendFactor
                            == 0.45
                     && outputData.materials.front().m_specularMapSource == 1u
                     && outputData.materials.front().m_specularMapFileName
                            == "specular-map.hdr"
                     && outputData.materials.front().m_specularMapProjection
                            == 3u
                     && outputData.materials.front().m_specularMapTiling == 2u
                     && outputData.materials.front().m_specularMapAutoTransform
                            == 6u
                     && outputData.materials.front().m_hasSpecularMapTransform
                     && outputData.materials.front().m_specularMapTransform[15]
                            == 315.0
                     && outputData.materials.front().m_reflectionMapBlendFactor
                            == 0.35
                     && outputData.materials.front().m_reflectionMapSource == 1u
                     && outputData.materials.front().m_reflectionMapFileName
                            == "reflection-map.exr"
                     && outputData.materials.front().m_reflectionMapProjection
                            == 2u
                     && outputData.materials.front().m_reflectionMapTiling == 3u
                     && outputData.materials.front().m_reflectionMapAutoTransform
                            == 6u
                     && outputData.materials.front().m_hasReflectionMapTransform
                     && outputData.materials.front().m_reflectionMapTransform[15]
                            == 515.0
                     && outputData.materials.front().m_opacityPercent == 0.7
                     && outputData.materials.front().m_opacityMapBlendFactor
                            == 0.4
                     && outputData.materials.front().m_opacityMapSource == 1u
                     && outputData.materials.front().m_opacityMapFileName
                            == "opacity-map.png"
                     && outputData.materials.front().m_opacityMapProjection == 3u
                     && outputData.materials.front().m_opacityMapTiling == 2u
                     && outputData.materials.front().m_opacityMapAutoTransform
                            == 5u
                     && outputData.materials.front().m_hasOpacityMapTransform
                     && outputData.materials.front().m_opacityMapTransform[15]
                            == 715.0
                     && outputData.materials.front().m_bumpMapBlendFactor
                            == 0.5
                     && outputData.materials.front().m_bumpMapSource == 1u
                     && outputData.materials.front().m_bumpMapFileName
                            == "bump-map.png"
                     && outputData.materials.front().m_bumpMapProjection == 2u
                     && outputData.materials.front().m_bumpMapTiling == 3u
                     && outputData.materials.front().m_bumpMapAutoTransform
                            == 6u
                     && outputData.materials.front().m_hasBumpMapTransform
                     && outputData.materials.front().m_bumpMapTransform[15]
                            == 915.0
                     && outputData.materials.front().m_refractionIndex == 1.33
                     && outputData.materials.front().m_refractionMapBlendFactor
                            == 0.45
                     && outputData.materials.front().m_refractionMapSource == 1u
                     && outputData.materials.front().m_refractionMapFileName
                            == "refraction-map.exr"
                     && outputData.materials.front().m_refractionMapProjection
                            == 3u
                     && outputData.materials.front().m_refractionMapTiling == 2u
                     && outputData.materials.front().m_refractionMapAutoTransform
                            == 5u
                     && outputData.materials.front().m_hasRefractionMapTransform
                     && outputData.materials.front().m_refractionMapTransform[15]
                            == 1115.0
                     && outputData.materials.front().m_colorBleedScale == 0.6
                     && outputData.materials.front().m_indirectDumpScale == 0.7
                     && outputData.materials.front().m_reflectanceScale == 0.8
                     && outputData.materials.front().m_transmittanceScale == 0.9
                     && outputData.materials.front().m_twoSidedMaterial
                     && outputData.materials.front().m_luminance == 0.2
                     && outputData.materials.front().m_luminanceMode == 3
                     && outputData.materials.front().m_normalMapMethod == 2
                     && outputData.materials.front().m_normalMapStrength == 0.5
                     && outputData.materials.front().m_normalMapBlendFactor
                            == 0.75
                     && outputData.materials.front().m_normalMapSource == 0u
                     && outputData.materials.front().m_normalMapFileName
                            == "normal-map.png"
                     && outputData.materials.front().m_normalMapProjection
                            == 4u
                     && outputData.materials.front().m_normalMapTiling == 2u
                     && outputData.materials.front().m_normalMapAutoTransform
                            == 4u
                     && outputData.materials.front().m_hasNormalMapTransform
                     && outputData.materials.front().m_normalMapTransform[15]
                            == 215.0
                     && outputMapNames == expectedMapNames
                     && outputMapSources == expectedMapSources
                     && outputMapProjections == expectedMapProjections
                     && outputMapTilings == expectedMapTilings
                     && outputMapAutoTransforms
                            == expectedMapAutoTransforms
                     && outputRootEntry
                            != outputData.namedObjectDictionary.m_entries.end()
                     && outputRootEntryCount == 1u
                     && outputDictionary != outputData.dictionaries.end()
                     && outputDictionary->handle != 0x1u
                     && outputDictionary->parentHandle
                            == outputData.namedObjectDictionary.handle
                     && outputDictionary->m_entries.size() == 1u
                     && outputDictionary->m_entries.front().m_name == "Paint"
                     && outputDictionary->m_entries.front().m_handle
                            == outputData.materials.front().handle
                     && outputData.mBlock != nullptr
                     && outputData.mBlock->ent.size() == 1u
                     && outputData.mBlock->ent.front()->material
                            == outputData.materials.front().handle,
                 "ASCII/binary MATERIAL projection preserves payload, rooted dictionary, and remapped group-347 target");

        const auto crossEncoding = directory / (binary
            ? "binary-to-ascii.dxf" : "ascii-to-binary.dxf");
        dx_iface crossExporter;
        const bool crossExported = crossExporter.fileExport(
            crossEncoding.string(), DRW::AC1027, !binary, &data, false);
        dx_iface crossReader;
        dx_data crossData;
        const bool crossRead = crossExported
            && crossReader.fileImport(crossEncoding.string(), &crossData,
                                      false);
        t.expect(crossRead && crossData.materials.size() == 1u
                     && crossData.materials.front().m_ambientColorValue
                            == expectedColors[0]
                     && crossData.materials.front().m_diffuseColorValue
                            == expectedColors[1]
                     && crossData.materials.front().m_specularColorValue
                            == expectedColors[2]
                     && crossData.materials.front().m_specularMapFileName
                            == "specular-map.hdr"
                     && crossData.materials.front().m_specularMapTransform[15]
                            == 315.0
                     && crossData.materials.front().m_reflectionMapBlendFactor
                            == 0.35
                     && crossData.materials.front().m_reflectionMapFileName
                            == "reflection-map.exr"
                     && crossData.materials.front().m_reflectionMapTransform[15]
                            == 515.0
                     && crossData.materials.front().m_opacityPercent == 0.7
                     && crossData.materials.front().m_opacityMapBlendFactor
                            == 0.4
                     && crossData.materials.front().m_opacityMapFileName
                            == "opacity-map.png"
                     && crossData.materials.front().m_opacityMapTransform[15]
                            == 715.0
                     && crossData.materials.front().m_bumpMapBlendFactor
                            == 0.5
                     && crossData.materials.front().m_bumpMapFileName
                            == "bump-map.png"
                     && crossData.materials.front().m_bumpMapTransform[15]
                            == 915.0
                     && crossData.materials.front().m_refractionIndex == 1.33
                     && crossData.materials.front().m_refractionMapBlendFactor
                            == 0.45
                     && crossData.materials.front().m_refractionMapSource == 1u
                     && crossData.materials.front().m_refractionMapFileName
                            == "refraction-map.exr"
                     && crossData.materials.front().m_refractionMapProjection
                            == 3u
                     && crossData.materials.front().m_refractionMapTiling == 2u
                     && crossData.materials.front().m_refractionMapAutoTransform
                            == 5u
                     && crossData.materials.front().m_refractionMapTransform[15]
                            == 1115.0
                     && crossData.materials.front().m_colorBleedScale == 0.6
                     && crossData.materials.front().m_indirectDumpScale == 0.7
                     && crossData.materials.front().m_reflectanceScale == 0.8
                     && crossData.materials.front().m_transmittanceScale == 0.9
                     && crossData.materials.front().m_twoSidedMaterial
                     && crossData.materials.front().m_luminance == 0.2
                     && crossData.materials.front().m_luminanceMode == 3
                     && crossData.materials.front().m_normalMapMethod == 2
                     && crossData.materials.front().m_normalMapStrength == 0.5
                     && crossData.materials.front().m_normalMapBlendFactor
                            == 0.75
                     && crossData.materials.front().m_normalMapSource == 0u
                     && crossData.materials.front().m_normalMapFileName
                            == "normal-map.png"
                     && crossData.materials.front().m_normalMapProjection == 4u
                     && crossData.materials.front().m_normalMapTiling == 2u
                     && crossData.materials.front().m_normalMapAutoTransform
                            == 4u
                     && crossData.materials.front().m_normalMapTransform[15]
                            == 215.0,
                 binary
                     ? "binary MATERIAL colors, physical controls, and all map families project to ASCII without loss"
                     : "ASCII MATERIAL colors, physical controls, and all map families project to Binary without loss");

        std::vector<DxfObjectsRecordOrderEntry> objectOrder;
        bool materialOwnerOrder = outputRead
            && readDxfObjectsRecordOrder(projected, binary, objectOrder)
            && outputData.hasNamedObjectDictionary
            && outputDictionary != outputData.dictionaries.end()
            && outputData.materials.size() == 1u
            && !objectOrder.empty();
        if (materialOwnerOrder) {
            const std::uint32_t nodHandle =
                outputData.namedObjectDictionary.handle;
            const std::uint32_t dictionaryHandle =
                outputDictionary->handle;
            const std::uint32_t materialHandle =
                outputData.materials.front().handle;
            std::unordered_set<std::uint32_t> emittedObjectHandles;
            std::size_t nodIndex = objectOrder.size();
            std::size_t dictionaryIndex = objectOrder.size();
            std::size_t materialIndex = objectOrder.size();
            std::size_t nodMatches = 0;
            std::size_t dictionaryMatches = 0;
            std::size_t materialMatches = 0;
            for (std::size_t index = 0; index < objectOrder.size(); ++index) {
                const DxfObjectsRecordOrderEntry& record = objectOrder[index];
                materialOwnerOrder = materialOwnerOrder
                    && record.hasHandle
                    && emittedObjectHandles.insert(record.handle).second;
                if (record.handle == nodHandle) {
                    ++nodMatches;
                    nodIndex = index;
                    materialOwnerOrder = materialOwnerOrder
                        && record.type == "DICTIONARY"
                        && record.hasOwner && record.owner == 0u;
                }
                if (record.handle == dictionaryHandle) {
                    ++dictionaryMatches;
                    dictionaryIndex = index;
                    materialOwnerOrder = materialOwnerOrder
                        && record.type == "DICTIONARY"
                        && record.hasOwner && record.owner == nodHandle;
                }
                if (record.handle == materialHandle) {
                    ++materialMatches;
                    materialIndex = index;
                    materialOwnerOrder = materialOwnerOrder
                        && record.type == "MATERIAL"
                        && record.hasOwner
                        && record.owner == dictionaryHandle;
                }
            }
            materialOwnerOrder = materialOwnerOrder
                && objectOrder.front().handle == nodHandle
                && nodIndex == 0u && nodMatches == 1u
                && dictionaryMatches == 1u && materialMatches == 1u
                && dictionaryIndex > nodIndex
                && materialIndex > dictionaryIndex;
        }
        t.expect(materialOwnerOrder,
                 binary
                     ? "binary MATERIAL OBJECTS order is NOD, rooted dictionary, then owned MATERIAL"
                     : "ASCII MATERIAL OBJECTS order is NOD, rooted dictionary, then owned MATERIAL");

        const std::string sentinel = "MATERIAL-GRAPH-SENTINEL";
        {
            std::ofstream output(projected, std::ios::binary | std::ios::trunc);
            output << sentinel;
        }
        const std::uint32_t originalMaterialHandle =
            data.mBlock->ent.front()->material;
        data.mBlock->ent.front()->material = 0x999u;
        dx_iface rejectedExporter;
        const bool rejected = !rejectedExporter.fileExport(
            projected.string(), DRW::AC1027, binary, &data, false);
        std::ifstream preservedFile(projected, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedFile)),
            std::istreambuf_iterator<char>());
        t.expect(rejected && preserved == sentinel,
                 "dangling group-347 reference fails before replacing destination");
        data.mBlock->ent.front()->material = originalMaterialHandle;

        const bool correctedRetry = rejectedExporter.fileExport(
            projected.string(), DRW::AC1027, binary, &data, false);
        t.expect(correctedRetry,
                 "same adapter retries successfully after correcting a dangling material reference");

        const DRW_Dictionary::Entry savedRootEntry = *materialRootEntry;
        const auto rootToRemove = std::find_if(
            data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MATERIAL";
            });
        data.namedObjectDictionary.m_entries.erase(rootToRemove);
        {
            std::ofstream output(projected, std::ios::binary | std::ios::trunc);
            output << sentinel;
        }
        const bool missingRootRejected = !rejectedExporter.fileExport(
            projected.string(), DRW::AC1027, binary, &data, false);
        std::ifstream missingRootPreservedFile(projected, std::ios::binary);
        const std::string missingRootPreserved(
            (std::istreambuf_iterator<char>(missingRootPreservedFile)),
            std::istreambuf_iterator<char>());
        t.expect(missingRootRejected && missingRootPreserved == sentinel,
                 "missing ACAD_MATERIAL root fails before replacing destination");
        data.namedObjectDictionary.m_entries.push_back(savedRootEntry);
        const bool missingRootRetry = rejectedExporter.fileExport(
            projected.string(), DRW::AC1027, binary, &data, false);
        t.expect(missingRootRetry,
                 "same adapter retries after restoring the ACAD_MATERIAL root");

        const auto rejectRootMutation = [&](const char* key,
                                             const char* description) {
            {
                std::ofstream output(projected,
                                     std::ios::binary | std::ios::trunc);
                output << sentinel;
            }
            data.namedObjectDictionary.m_entries.push_back(
                {key, savedRootEntry.m_handle});
            const bool rejectedRoot = !rejectedExporter.fileExport(
                projected.string(), DRW::AC1027, binary, &data, false);
            std::ifstream preservedRootFile(projected, std::ios::binary);
            const std::string preservedRoot(
                (std::istreambuf_iterator<char>(preservedRootFile)),
                std::istreambuf_iterator<char>());
            data.namedObjectDictionary.m_entries.pop_back();
            const bool correctedRootRetry = rejectedExporter.fileExport(
                projected.string(), DRW::AC1027, binary, &data, false);
            t.expect(rejectedRoot && preservedRoot == sentinel
                         && correctedRootRetry,
                     description);
        };
        rejectRootMutation(
            "ACAD_MATERIAL",
            "duplicate ACAD_MATERIAL root is refused atomically and retries after correction");
        rejectRootMutation(
            "GENERATED_MATERIAL_ALIAS",
            "ACAD_MATERIAL dictionary alias is refused atomically and retries after correction");

        const DRW_Dictionary::Entry duplicateTarget{"PaintAlias", 0x2u};
        auto dictionaryToCorrupt = std::find_if(
            data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == 0x1u;
            });
        dictionaryToCorrupt->m_entries.push_back(duplicateTarget);
        {
            std::ofstream output(projected, std::ios::binary | std::ios::trunc);
            output << sentinel;
        }
        const bool duplicateTargetRejected = !rejectedExporter.fileExport(
            projected.string(), DRW::AC1027, binary, &data, false);
        std::ifstream duplicateTargetPreservedFile(projected,
                                                    std::ios::binary);
        const std::string duplicateTargetPreserved(
            (std::istreambuf_iterator<char>(duplicateTargetPreservedFile)),
            std::istreambuf_iterator<char>());
        t.expect(duplicateTargetRejected
                     && duplicateTargetPreserved == sentinel,
                 "duplicate ACAD_MATERIAL target fails before replacing destination");
        dictionaryToCorrupt->m_entries.pop_back();
        const bool duplicateTargetRetry = rejectedExporter.fileExport(
            projected.string(), DRW::AC1027, binary, &data, false);
        t.expect(duplicateTargetRetry,
                 "same adapter retries after correcting a duplicate material target");

        auto& rawMaterial = data.rawMaterialObjects.front();
        const auto rawOwnerGroup = std::find_if(
            rawMaterial.groups.begin(), rawMaterial.groups.end(),
            [](const DRW_Variant& group) { return group.code() == 330; });
        const std::size_t rawOwnerIndex = static_cast<std::size_t>(
            std::distance(rawMaterial.groups.begin(), rawOwnerGroup));
        const DRW_Variant savedRawOwnerGroup = *rawOwnerGroup;
        const std::string savedRawOwnerSpelling = rawMaterial.hasRawValues
            ? rawMaterial.rawValues[rawOwnerIndex] : std::string();
        *rawOwnerGroup = DRW_Variant(330, std::string("C"));
        if (rawMaterial.hasRawValues)
            rawMaterial.rawValues[rawOwnerIndex] = "C";
        {
            std::ofstream output(projected, std::ios::binary | std::ios::trunc);
            output << sentinel;
        }
        const bool rawOwnerRejected = !rejectedExporter.fileExport(
            projected.string(), DRW::AC1027, binary, &data, false);
        std::ifstream rawOwnerPreservedFile(projected, std::ios::binary);
        const std::string rawOwnerPreserved(
            (std::istreambuf_iterator<char>(rawOwnerPreservedFile)),
            std::istreambuf_iterator<char>());
        t.expect(rawOwnerRejected && rawOwnerPreserved == sentinel,
                 "raw MATERIAL owner group must match the rooted dictionary before publication");
        *rawOwnerGroup = savedRawOwnerGroup;
        if (rawMaterial.hasRawValues)
            rawMaterial.rawValues[rawOwnerIndex] = savedRawOwnerSpelling;
        const bool rawOwnerRetry = rejectedExporter.fileExport(
            projected.string(), DRW::AC1027, binary, &data, false);
        t.expect(rawOwnerRetry,
                 "same adapter retries after restoring raw MATERIAL owner identity");

        const std::uint32_t rawOwner = raw.parentHandle;
        data.rawMaterialObjects.front().parentHandle = rawOwner + 1u;
        t.expect(!data.hasSingleSuccessfulMaterialImport(),
                 "MATERIAL receipt rejects a raw/typed owner mismatch");
        data.rawMaterialObjects.front().parentHandle = rawOwner;
        const std::uint32_t typedHandle = data.materials.front().handle;
        data.materials.front().handle = typedHandle + 1u;
        t.expect(!data.hasSingleSuccessfulMaterialImport(),
                 "MATERIAL receipt rejects a raw/typed handle mismatch");
        data.materials.front().handle = typedHandle;
        t.expect(data.hasSingleSuccessfulMaterialImport(),
                 "restoring captured identity and owner restores the source receipt");

        t.expect(importer.fileImport(path.string(), &data, false)
                     && data.materialImport.generation == 2u
                     && data.materials.size() == 2u
                     && data.rawMaterialObjects.size() == 2u
                     && !data.hasSingleSuccessfulMaterialImport(),
                 "MATERIAL capture receipt refuses a reused multi-generation container");
    }

    class TypedMaterialWriter final : public dx_iface {
    public:
        DRW_Material material;
        bool emitted {false};

        void writeObjects() override {
            if (dxfW != nullptr)
                emitted = dxfW->writeMaterial(&material);
        }
    };
    for (const bool binary : {false, true}) {
        const auto path = directory / (binary
            ? "typed-fields-binary.dxf" : "typed-fields-ascii.dxf");
        TypedMaterialWriter writer;
        writer.material.handle = 0x700u;
        writer.material.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        writer.material.m_name = "Typed fields";
        writer.material.m_description = "Generated typed MATERIAL";
        writer.material.m_ambientColorMethod = 0u;
        writer.material.m_ambientColorFactor = 1.0;
        writer.material.m_ambientColorValue = 0xFFFFFFFFu;
        writer.material.m_hasAmbientColorMethod = true;
        writer.material.m_hasAmbientColorFactor = true;
        writer.material.m_hasAmbientColorValue = true;
        writer.material.m_diffuseColorMethod = 1u;
        writer.material.m_diffuseColorFactor = 0.75;
        writer.material.m_diffuseColorValue = 0u;
        writer.material.m_hasDiffuseColorMethod = true;
        writer.material.m_hasDiffuseColorFactor = true;
        writer.material.m_hasDiffuseColorValue = true;
        writer.material.m_specularGlossFactor = 0.65;
        writer.material.m_specularColorMethod = 1u;
        writer.material.m_specularColorFactor = 0.8;
        writer.material.m_specularColorValue = 0xFEDCBA98u;
        writer.material.m_hasSpecularGlossFactor = true;
        writer.material.m_hasSpecularColorMethod = true;
        writer.material.m_hasSpecularColorFactor = true;
        writer.material.m_hasSpecularColorValue = true;
        writer.material.m_specularMapBlendFactor = 0.45;
        writer.material.m_specularMapSource = 1u;
        writer.material.m_specularMapFileName = "typed-specular.hdr";
        writer.material.m_specularMapProjection = 3u;
        writer.material.m_specularMapTiling = 2u;
        writer.material.m_specularMapAutoTransform = 6u;
        writer.material.m_hasSpecularMapBlendFactor = true;
        writer.material.m_hasSpecularMapSource = true;
        writer.material.m_hasSpecularMapFileName = true;
        writer.material.m_hasSpecularMapProjection = true;
        writer.material.m_hasSpecularMapTiling = true;
        writer.material.m_hasSpecularMapAutoTransform = true;
        for (std::size_t index = 0;
             index < writer.material.m_specularMapTransform.size(); ++index) {
            writer.material.m_specularMapTransform[index]
                = 400.0 + static_cast<double>(index);
        }
        writer.material.m_hasSpecularMapTransform = true;
        writer.material.m_reflectionMapBlendFactor = 0.35;
        writer.material.m_reflectionMapSource = 0u;
        writer.material.m_reflectionMapFileName = "typed-reflection.exr";
        writer.material.m_reflectionMapProjection = 2u;
        writer.material.m_reflectionMapTiling = 3u;
        writer.material.m_reflectionMapAutoTransform = 6u;
        writer.material.m_hasReflectionMapBlendFactor = true;
        writer.material.m_hasReflectionMapSource = true;
        writer.material.m_hasReflectionMapFileName = true;
        writer.material.m_hasReflectionMapProjection = true;
        writer.material.m_hasReflectionMapTiling = true;
        writer.material.m_hasReflectionMapAutoTransform = true;
        for (std::size_t index = 0;
             index < writer.material.m_reflectionMapTransform.size(); ++index) {
            writer.material.m_reflectionMapTransform[index]
                = 600.0 + static_cast<double>(index);
        }
        writer.material.m_hasReflectionMapTransform = true;
        writer.material.m_opacityPercent = 0.55;
        writer.material.m_opacityMapBlendFactor = 0.25;
        writer.material.m_opacityMapSource = 0u;
        writer.material.m_opacityMapFileName = "typed-opacity.png";
        writer.material.m_opacityMapProjection = 4u;
        writer.material.m_opacityMapTiling = 1u;
        writer.material.m_opacityMapAutoTransform = 7u;
        writer.material.m_hasOpacityPercent = true;
        writer.material.m_hasOpacityMapBlendFactor = true;
        writer.material.m_hasOpacityMapSource = true;
        writer.material.m_hasOpacityMapFileName = true;
        writer.material.m_hasOpacityMapProjection = true;
        writer.material.m_hasOpacityMapTiling = true;
        writer.material.m_hasOpacityMapAutoTransform = true;
        for (std::size_t index = 0;
             index < writer.material.m_opacityMapTransform.size(); ++index) {
            writer.material.m_opacityMapTransform[index]
                = 800.0 + static_cast<double>(index);
        }
        writer.material.m_hasOpacityMapTransform = true;
        writer.material.m_bumpMapBlendFactor = 0.5;
        writer.material.m_bumpMapSource = 0u;
        writer.material.m_bumpMapFileName = "typed-bump.png";
        writer.material.m_bumpMapProjection = 4u;
        writer.material.m_bumpMapTiling = 1u;
        writer.material.m_bumpMapAutoTransform = 7u;
        writer.material.m_hasBumpMapBlendFactor = true;
        writer.material.m_hasBumpMapSource = true;
        writer.material.m_hasBumpMapFileName = true;
        writer.material.m_hasBumpMapProjection = true;
        writer.material.m_hasBumpMapTiling = true;
        writer.material.m_hasBumpMapAutoTransform = true;
        for (std::size_t index = 0;
             index < writer.material.m_bumpMapTransform.size(); ++index) {
            writer.material.m_bumpMapTransform[index]
                = 900.0 + static_cast<double>(index);
        }
        writer.material.m_hasBumpMapTransform = true;
        writer.material.m_refractionIndex = 1.33;
        writer.material.m_refractionMapBlendFactor = 0.45;
        writer.material.m_refractionMapSource = 0u;
        writer.material.m_refractionMapFileName = "typed-refraction.exr";
        writer.material.m_refractionMapProjection = 4u;
        writer.material.m_refractionMapTiling = 1u;
        writer.material.m_refractionMapAutoTransform = 7u;
        writer.material.m_hasRefractionIndex = true;
        writer.material.m_hasRefractionMapBlendFactor = true;
        writer.material.m_hasRefractionMapSource = true;
        writer.material.m_hasRefractionMapFileName = true;
        writer.material.m_hasRefractionMapProjection = true;
        writer.material.m_hasRefractionMapTiling = true;
        writer.material.m_hasRefractionMapAutoTransform = true;
        for (std::size_t index = 0;
             index < writer.material.m_refractionMapTransform.size(); ++index) {
            writer.material.m_refractionMapTransform[index]
                = 1200.0 + static_cast<double>(index);
        }
        writer.material.m_hasRefractionMapTransform = true;
        writer.material.m_colorBleedScale = 0.61;
        writer.material.m_indirectDumpScale = 0.62;
        writer.material.m_reflectanceScale = 0.63;
        writer.material.m_transmittanceScale = 0.64;
        writer.material.m_hasColorBleedScale = true;
        writer.material.m_hasIndirectDumpScale = true;
        writer.material.m_hasReflectanceScale = true;
        writer.material.m_hasTransmittanceScale = true;
        writer.material.m_twoSidedMaterial = true;
        writer.material.m_hasTwoSidedMaterial = true;
        writer.material.m_luminance = 0.65;
        writer.material.m_luminanceMode = 3;
        writer.material.m_normalMapMethod = 2;
        writer.material.m_normalMapStrength = 0.55;
        writer.material.m_hasLuminance = true;
        writer.material.m_hasLuminanceMode = true;
        writer.material.m_hasNormalMapMethod = true;
        writer.material.m_hasNormalMapStrength = true;
        writer.material.m_normalMapBlendFactor = 0.75;
        writer.material.m_normalMapSource = 0u;
        writer.material.m_normalMapFileName = "typed-normal.png";
        writer.material.m_normalMapProjection = 4u;
        writer.material.m_normalMapTiling = 2u;
        writer.material.m_normalMapAutoTransform = 4u;
        writer.material.m_hasNormalMapBlendFactor = true;
        writer.material.m_hasNormalMapSource = true;
        writer.material.m_hasNormalMapFileName = true;
        writer.material.m_hasNormalMapProjection = true;
        writer.material.m_hasNormalMapTiling = true;
        writer.material.m_hasNormalMapAutoTransform = true;
        for (std::size_t index = 0;
             index < writer.material.m_normalMapTransform.size(); ++index) {
            writer.material.m_normalMapTransform[index]
                = 1300.0 + static_cast<double>(index);
        }
        writer.material.m_hasNormalMapTransform = true;
        writer.material.m_materialsAnonymous = true;
        writer.material.m_globalIlluminationMode = 2;
        writer.material.m_finalGatherMode = 3;
        writer.material.m_genProcTableEnd = true;
        writer.material.m_mapUTile = 4;
        writer.material.m_translucence = 0.33;
        writer.material.m_reflectivity = 0.77;
        writer.material.m_illuminationModel = 17;
        writer.material.m_channelFlags = 0x00102030;
        writer.material.m_hasMaterialsAnonymous = true;
        writer.material.m_hasGlobalIlluminationMode = true;
        writer.material.m_hasFinalGatherMode = true;
        writer.material.m_hasGenProcTableEnd = true;
        writer.material.m_hasMapUTile = true;
        writer.material.m_hasTranslucence = true;
        writer.material.m_hasReflectivity = true;
        writer.material.m_hasIlluminationModel = true;
        writer.material.m_hasChannelFlags = true;
        writer.material.m_diffuseMapBlendFactor = 0.375;
        writer.material.m_diffuseMapSource = 0u;
        writer.material.m_diffuseMapFileName = "typed-diffuse.png";
        writer.material.m_diffuseMapProjection = 4u;
        writer.material.m_diffuseMapTiling = 2u;
        writer.material.m_diffuseMapAutoTransform = 7u;
        writer.material.m_hasDiffuseMapBlendFactor = true;
        writer.material.m_hasDiffuseMapSource = true;
        writer.material.m_hasDiffuseMapFileName = true;
        writer.material.m_hasDiffuseMapProjection = true;
        writer.material.m_hasDiffuseMapTiling = true;
        writer.material.m_hasDiffuseMapAutoTransform = true;
        for (std::size_t index = 0;
             index < writer.material.m_diffuseMapTransform.size(); ++index) {
            writer.material.m_diffuseMapTransform[index]
                = 1000.0 + static_cast<double>(index);
        }
        writer.material.m_hasDiffuseMapTransform = true;
        dx_data source;
        const bool exported = writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        FixtureInterface reader;
        dx_data imported;
        const bool reread = exported
            && reader.fileImport(path.string(), &imported, false);
        const DRW_Material* material = reader.materials.empty()
            ? nullptr : &reader.materials.front();
        std::vector<int> typedWriterMaterialCodes;
        const auto typedWriterRawMaterial = std::find_if(
            reader.rawObjects.begin(), reader.rawObjects.end(),
            [](const DRW_RawDxfObject& raw) { return raw.name == "MATERIAL"; });
        if (typedWriterRawMaterial != reader.rawObjects.end()) {
            for (const DRW_Variant& group :
                 typedWriterRawMaterial->groups)
                typedWriterMaterialCodes.push_back(group.code());
        }
        std::vector<int> expectedTypedSpecularOrder{
            44, 76, 45, 92, 46, 77, 4, 78, 79, 170};
        expectedTypedSpecularOrder.insert(expectedTypedSpecularOrder.end(),
                                          16, 47);
        expectedTypedSpecularOrder.insert(expectedTypedSpecularOrder.end(),
                                          {48, 171, 6, 172, 173, 174});
        expectedTypedSpecularOrder.insert(expectedTypedSpecularOrder.end(),
                                          16, 49);
        expectedTypedSpecularOrder.insert(expectedTypedSpecularOrder.end(),
                                          {140, 141, 175, 7, 176, 177, 178});
        expectedTypedSpecularOrder.insert(expectedTypedSpecularOrder.end(),
                                          16, 142);
        expectedTypedSpecularOrder.insert(expectedTypedSpecularOrder.end(),
                                          {143, 179, 8, 270, 271, 272});
        expectedTypedSpecularOrder.insert(expectedTypedSpecularOrder.end(),
                                          16, 144);
        expectedTypedSpecularOrder.insert(expectedTypedSpecularOrder.end(),
                                          {145, 146, 273, 9, 274, 275, 276});
        expectedTypedSpecularOrder.insert(expectedTypedSpecularOrder.end(),
                                          16, 147);
        expectedTypedSpecularOrder.insert(expectedTypedSpecularOrder.end(),
            {460, 461, 462, 463, 290, 464, 270, 271, 465, 42, 72, 3, 73, 74, 75});
        expectedTypedSpecularOrder.insert(expectedTypedSpecularOrder.end(),
                                          16, 43);
        expectedTypedSpecularOrder.insert(expectedTypedSpecularOrder.end(),
            {293, 272, 273, 292, 270, 148, 468, 93, 94});
        const auto typedSpecularOrder = std::search(
            typedWriterMaterialCodes.begin(), typedWriterMaterialCodes.end(),
            expectedTypedSpecularOrder.begin(), expectedTypedSpecularOrder.end());
        t.expect(exported && writer.emitted && reread && material != nullptr
                     && typedSpecularOrder != typedWriterMaterialCodes.end()
                     && material->m_ambientColorMethod == 0u
                     && material->m_ambientColorFactor == 1.0
                     && material->m_ambientColorValue == 0xFFFFFFFFu
                     && material->m_hasAmbientColorMethod
                     && material->m_hasAmbientColorFactor
                     && material->m_hasAmbientColorValue
                     && material->m_diffuseColorMethod == 1u
                     && material->m_diffuseColorFactor == 0.75
                     && material->m_diffuseColorValue == 0u
                     && material->m_hasDiffuseColorMethod
                     && material->m_hasDiffuseColorFactor
                     && material->m_hasDiffuseColorValue
                     && material->m_specularGlossFactor == 0.65
                     && material->m_specularColorMethod == 1u
                     && material->m_specularColorFactor == 0.8
                     && material->m_specularColorValue == 0xFEDCBA98u
                     && material->m_hasSpecularGlossFactor
                     && material->m_hasSpecularColorMethod
                     && material->m_hasSpecularColorFactor
                     && material->m_hasSpecularColorValue
                     && material->m_specularMapBlendFactor == 0.45
                     && material->m_specularMapSource == 1u
                     && material->m_specularMapFileName == "typed-specular.hdr"
                     && material->m_specularMapProjection == 3u
                     && material->m_specularMapTiling == 2u
                     && material->m_specularMapAutoTransform == 6u
                     && material->m_hasSpecularMapBlendFactor
                     && material->m_hasSpecularMapSource
                     && material->m_hasSpecularMapFileName
                     && material->m_hasSpecularMapProjection
                     && material->m_hasSpecularMapTiling
                     && material->m_hasSpecularMapAutoTransform
                     && material->m_hasSpecularMapTransform
                     && material->m_specularMapTransform[0] == 400.0
                     && material->m_specularMapTransform[15] == 415.0
                     && material->m_reflectionMapBlendFactor == 0.35
                     && material->m_reflectionMapSource == 0u
                     && material->m_reflectionMapFileName
                            == "typed-reflection.exr"
                     && material->m_reflectionMapProjection == 2u
                     && material->m_reflectionMapTiling == 3u
                     && material->m_reflectionMapAutoTransform == 6u
                     && material->m_hasReflectionMapBlendFactor
                     && material->m_hasReflectionMapSource
                     && material->m_hasReflectionMapFileName
                     && material->m_hasReflectionMapProjection
                     && material->m_hasReflectionMapTiling
                     && material->m_hasReflectionMapAutoTransform
                     && material->m_hasReflectionMapTransform
                     && material->m_reflectionMapTransform[0] == 600.0
                     && material->m_reflectionMapTransform[15] == 615.0
                     && material->m_opacityPercent == 0.55
                     && material->m_opacityMapBlendFactor == 0.25
                     && material->m_opacityMapSource == 0u
                     && material->m_opacityMapFileName == "typed-opacity.png"
                     && material->m_opacityMapProjection == 4u
                     && material->m_opacityMapTiling == 1u
                     && material->m_opacityMapAutoTransform == 7u
                     && material->m_hasOpacityPercent
                     && material->m_hasOpacityMapBlendFactor
                     && material->m_hasOpacityMapSource
                     && material->m_hasOpacityMapFileName
                     && material->m_hasOpacityMapProjection
                     && material->m_hasOpacityMapTiling
                     && material->m_hasOpacityMapAutoTransform
                     && material->m_hasOpacityMapTransform
                     && material->m_opacityMapTransform[0] == 800.0
                     && material->m_opacityMapTransform[15] == 815.0
                     && material->m_bumpMapBlendFactor == 0.5
                     && material->m_bumpMapSource == 0u
                     && material->m_bumpMapFileName == "typed-bump.png"
                     && material->m_bumpMapProjection == 4u
                     && material->m_bumpMapTiling == 1u
                     && material->m_bumpMapAutoTransform == 7u
                     && material->m_hasBumpMapBlendFactor
                     && material->m_hasBumpMapSource
                     && material->m_hasBumpMapFileName
                     && material->m_hasBumpMapProjection
                     && material->m_hasBumpMapTiling
                     && material->m_hasBumpMapAutoTransform
                     && material->m_hasBumpMapTransform
                     && material->m_bumpMapTransform[0] == 900.0
                     && material->m_bumpMapTransform[15] == 915.0
                     && material->m_refractionIndex == 1.33
                     && material->m_refractionMapBlendFactor == 0.45
                     && material->m_refractionMapSource == 0u
                     && material->m_refractionMapFileName
                            == "typed-refraction.exr"
                     && material->m_refractionMapProjection == 4u
                     && material->m_refractionMapTiling == 1u
                     && material->m_refractionMapAutoTransform == 7u
                     && material->m_hasRefractionIndex
                     && material->m_hasRefractionMapBlendFactor
                     && material->m_hasRefractionMapSource
                     && material->m_hasRefractionMapFileName
                     && material->m_hasRefractionMapProjection
                     && material->m_hasRefractionMapTiling
                     && material->m_hasRefractionMapAutoTransform
                     && material->m_hasRefractionMapTransform
                     && material->m_refractionMapTransform[0] == 1200.0
                     && material->m_refractionMapTransform[15] == 1215.0
                     && material->m_colorBleedScale == 0.61
                     && material->m_indirectDumpScale == 0.62
                     && material->m_reflectanceScale == 0.63
                     && material->m_transmittanceScale == 0.64
                     && material->m_hasColorBleedScale
                     && material->m_hasIndirectDumpScale
                     && material->m_hasReflectanceScale
                     && material->m_hasTransmittanceScale
                     && material->m_twoSidedMaterial
                     && material->m_hasTwoSidedMaterial
                     && material->m_luminance == 0.65
                     && material->m_luminanceMode == 3
                     && material->m_normalMapMethod == 2
                     && material->m_normalMapStrength == 0.55
                     && material->m_hasLuminance
                     && material->m_hasLuminanceMode
                     && material->m_hasNormalMapMethod
                     && material->m_hasNormalMapStrength
                     && material->m_normalMapBlendFactor == 0.75
                     && material->m_normalMapSource == 0u
                     && material->m_normalMapFileName == "typed-normal.png"
                     && material->m_normalMapProjection == 4u
                     && material->m_normalMapTiling == 2u
                     && material->m_normalMapAutoTransform == 4u
                     && material->m_hasNormalMapBlendFactor
                     && material->m_hasNormalMapSource
                     && material->m_hasNormalMapFileName
                     && material->m_hasNormalMapProjection
                     && material->m_hasNormalMapTiling
                     && material->m_hasNormalMapAutoTransform
                     && material->m_hasNormalMapTransform
                     && material->m_normalMapTransform[0] == 1300.0
                     && material->m_normalMapTransform[15] == 1315.0
                     && material->m_materialsAnonymous
                     && material->m_globalIlluminationMode == 2
                     && material->m_finalGatherMode == 3
                     && material->m_genProcTableEnd
                     && material->m_mapUTile == 4
                     && material->m_translucence == 0.33
                     && material->m_reflectivity == 0.77
                     && material->m_illuminationModel == 17
                     && material->m_channelFlags == 0x00102030
                     && material->m_hasMaterialsAnonymous
                     && material->m_hasGlobalIlluminationMode
                     && material->m_hasFinalGatherMode
                     && material->m_hasGenProcTableEnd
                     && material->m_hasMapUTile
                     && material->m_hasTranslucence
                     && material->m_hasReflectivity
                     && material->m_hasIlluminationModel
                     && material->m_hasChannelFlags
                     && material->m_diffuseMapBlendFactor == 0.375
                     && material->m_diffuseMapSource == 0u
                     && material->m_diffuseMapFileName == "typed-diffuse.png"
                     && material->m_diffuseMapProjection == 4u
                     && material->m_diffuseMapTiling == 2u
                     && material->m_diffuseMapAutoTransform == 7u
                     && material->m_hasDiffuseMapBlendFactor
                     && material->m_hasDiffuseMapSource
                     && material->m_hasDiffuseMapFileName
                     && material->m_hasDiffuseMapProjection
                     && material->m_hasDiffuseMapTiling
                     && material->m_hasDiffuseMapAutoTransform
                     && material->m_hasDiffuseMapTransform
                     && std::equal(material->m_diffuseMapTransform.begin(),
                                   material->m_diffuseMapTransform.end(),
                                   writer.material.m_diffuseMapTransform.begin()),
                 binary
                     ? "binary typed MATERIAL writer emits present colors, physical controls, and all map families in schema order"
                     : "ASCII typed MATERIAL writer emits present colors, physical controls, and all map families in schema order");

        const std::string sentinel = "MATERIAL-INVALID-FACTOR-SENTINEL";
        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            output << sentinel;
        }
        writer.material.m_ambientColorFactor = 1.01;
        writer.emitted = false;
        const bool invalidRejected = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream preservedFile(path, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedFile)),
            std::istreambuf_iterator<char>());
        writer.material.m_ambientColorFactor = 1.0;
        const bool correctedRetry = writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        t.expect(invalidRejected && preserved == sentinel && correctedRetry,
                 binary
                     ? "binary typed MATERIAL writer rejects out-of-range factors without replacing output and retries"
                     : "ASCII typed MATERIAL writer rejects out-of-range factors without replacing output and retries");

        const auto refusesInvalidMaterialControls =
                [&](auto invalidate, auto repair) {
            {
                std::ofstream output(path, std::ios::binary | std::ios::trunc);
                output << sentinel;
            }
            invalidate();
            writer.emitted = false;
            const bool invalidControlsRejected = !writer.fileExport(
                path.string(), DRW::AC1027, binary, &source, false);
            std::ifstream invalidControlsPreservedFile(
                path, std::ios::binary);
            const std::string invalidControlsPreserved(
                (std::istreambuf_iterator<char>(invalidControlsPreservedFile)),
                std::istreambuf_iterator<char>());
            repair();
            const bool correctedControlsRetry = writer.fileExport(
                path.string(), DRW::AC1027, binary, &source, false);
            t.expect(invalidControlsRejected
                         && invalidControlsPreserved == sentinel
                         && correctedControlsRetry,
                     binary
                         ? "binary typed MATERIAL writer rejects invalid controls transactionally and retries"
                         : "ASCII typed MATERIAL writer rejects invalid controls transactionally and retries");
        };
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_specularColorFactor = 1.01; },
            [&]() { writer.material.m_specularColorFactor = 0.8; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_specularColorMethod = 2u; },
            [&]() { writer.material.m_specularColorMethod = 1u; });
        refusesInvalidMaterialControls(
            [&]() {
                writer.material.m_specularGlossFactor =
                    std::numeric_limits<double>::quiet_NaN();
            },
            [&]() { writer.material.m_specularGlossFactor = 0.65; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_specularMapBlendFactor =
                        std::numeric_limits<double>::infinity(); },
            [&]() { writer.material.m_specularMapBlendFactor = 0.45; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_specularMapSource = 2u; },
            [&]() { writer.material.m_specularMapSource = 1u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_specularMapProjection = 5u; },
            [&]() { writer.material.m_specularMapProjection = 3u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_specularMapTiling = 4u; },
            [&]() { writer.material.m_specularMapTiling = 2u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_specularMapAutoTransform = 8u; },
            [&]() { writer.material.m_specularMapAutoTransform = 6u; });
        refusesInvalidMaterialControls(
            [&]() {
                writer.material.m_specularMapTransform[7]
                    = std::numeric_limits<double>::quiet_NaN();
            },
            [&]() { writer.material.m_specularMapTransform[7] = 407.0; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_reflectionMapBlendFactor =
                        std::numeric_limits<double>::infinity(); },
            [&]() { writer.material.m_reflectionMapBlendFactor = 0.35; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_reflectionMapSource = 2u; },
            [&]() { writer.material.m_reflectionMapSource = 0u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_reflectionMapProjection = 5u; },
            [&]() { writer.material.m_reflectionMapProjection = 2u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_reflectionMapTiling = 4u; },
            [&]() { writer.material.m_reflectionMapTiling = 3u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_reflectionMapAutoTransform = 8u; },
            [&]() { writer.material.m_reflectionMapAutoTransform = 6u; });
        refusesInvalidMaterialControls(
            [&]() {
                writer.material.m_reflectionMapTransform[7]
                    = std::numeric_limits<double>::quiet_NaN();
            },
            [&]() { writer.material.m_reflectionMapTransform[7] = 607.0; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_opacityPercent =
                        std::numeric_limits<double>::quiet_NaN(); },
            [&]() { writer.material.m_opacityPercent = 0.55; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_opacityMapBlendFactor =
                        std::numeric_limits<double>::infinity(); },
            [&]() { writer.material.m_opacityMapBlendFactor = 0.25; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_opacityMapSource = 2u; },
            [&]() { writer.material.m_opacityMapSource = 0u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_opacityMapProjection = 5u; },
            [&]() { writer.material.m_opacityMapProjection = 4u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_opacityMapTiling = 4u; },
            [&]() { writer.material.m_opacityMapTiling = 1u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_opacityMapAutoTransform = 8u; },
            [&]() { writer.material.m_opacityMapAutoTransform = 7u; });
        refusesInvalidMaterialControls(
            [&]() {
                writer.material.m_opacityMapTransform[7]
                    = std::numeric_limits<double>::quiet_NaN();
            },
            [&]() { writer.material.m_opacityMapTransform[7] = 807.0; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_bumpMapBlendFactor =
                        std::numeric_limits<double>::infinity(); },
            [&]() { writer.material.m_bumpMapBlendFactor = 0.5; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_bumpMapSource = 2u; },
            [&]() { writer.material.m_bumpMapSource = 0u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_bumpMapProjection = 5u; },
            [&]() { writer.material.m_bumpMapProjection = 4u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_bumpMapTiling = 4u; },
            [&]() { writer.material.m_bumpMapTiling = 1u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_bumpMapAutoTransform = 8u; },
            [&]() { writer.material.m_bumpMapAutoTransform = 7u; });
        refusesInvalidMaterialControls(
            [&]() {
                writer.material.m_bumpMapTransform[7]
                    = std::numeric_limits<double>::quiet_NaN();
            },
            [&]() { writer.material.m_bumpMapTransform[7] = 907.0; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_refractionIndex =
                        std::numeric_limits<double>::quiet_NaN(); },
            [&]() { writer.material.m_refractionIndex = 1.33; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_refractionMapBlendFactor =
                        std::numeric_limits<double>::infinity(); },
            [&]() { writer.material.m_refractionMapBlendFactor = 0.45; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_refractionMapSource = 2u; },
            [&]() { writer.material.m_refractionMapSource = 0u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_refractionMapProjection = 5u; },
            [&]() { writer.material.m_refractionMapProjection = 4u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_refractionMapTiling = 4u; },
            [&]() { writer.material.m_refractionMapTiling = 1u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_refractionMapAutoTransform = 8u; },
            [&]() { writer.material.m_refractionMapAutoTransform = 7u; });
        refusesInvalidMaterialControls(
            [&]() {
                writer.material.m_refractionMapTransform[7]
                    = std::numeric_limits<double>::quiet_NaN();
            },
            [&]() { writer.material.m_refractionMapTransform[7] = 1207.0; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_colorBleedScale =
                        std::numeric_limits<double>::quiet_NaN(); },
            [&]() { writer.material.m_colorBleedScale = 0.61; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_luminance =
                        std::numeric_limits<double>::infinity(); },
            [&]() { writer.material.m_luminance = 0.65; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_normalMapStrength =
                        std::numeric_limits<double>::quiet_NaN(); },
            [&]() { writer.material.m_normalMapStrength = 0.55; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_normalMapBlendFactor =
                        std::numeric_limits<double>::infinity(); },
            [&]() { writer.material.m_normalMapBlendFactor = 0.75; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_normalMapSource = 2u; },
            [&]() { writer.material.m_normalMapSource = 0u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_normalMapProjection = 5u; },
            [&]() { writer.material.m_normalMapProjection = 4u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_normalMapTiling = 4u; },
            [&]() { writer.material.m_normalMapTiling = 2u; });
        refusesInvalidMaterialControls(
            [&]() { writer.material.m_normalMapAutoTransform = 8u; },
            [&]() { writer.material.m_normalMapAutoTransform = 4u; });
        refusesInvalidMaterialControls(
            [&]() {
                writer.material.m_normalMapTransform[7]
                    = std::numeric_limits<double>::quiet_NaN();
            },
            [&]() { writer.material.m_normalMapTransform[7] = 1307.0; });

        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            output << sentinel;
        }
        writer.material.m_diffuseMapProjection = 5u;
        const bool invalidProjectionRejected = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream invalidProjectionPreservedFile(path, std::ios::binary);
        const std::string invalidProjectionPreserved(
            (std::istreambuf_iterator<char>(invalidProjectionPreservedFile)),
            std::istreambuf_iterator<char>());
        writer.material.m_diffuseMapProjection = 4u;
        const bool correctedProjectionRetry = writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        t.expect(invalidProjectionRejected
                     && invalidProjectionPreserved == sentinel
                     && correctedProjectionRetry,
                 binary
                     ? "binary typed MATERIAL writer rejects invalid diffuse-map projection transactionally and retries"
                     : "ASCII typed MATERIAL writer rejects invalid diffuse-map projection transactionally and retries");

        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            output << sentinel;
        }
        writer.material.m_diffuseMapTransform[7]
            = std::numeric_limits<double>::quiet_NaN();
        const bool invalidTransformRejected = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream invalidTransformPreservedFile(path, std::ios::binary);
        const std::string invalidTransformPreserved(
            (std::istreambuf_iterator<char>(invalidTransformPreservedFile)),
            std::istreambuf_iterator<char>());
        writer.material.m_diffuseMapTransform[7] = 1007.0;
        const bool correctedTransformRetry = writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        t.expect(invalidTransformRejected
                     && invalidTransformPreserved == sentinel
                     && correctedTransformRetry,
                 binary
                     ? "binary typed MATERIAL writer rejects non-finite mapper transforms transactionally and retries"
                     : "ASCII typed MATERIAL writer rejects non-finite mapper transforms transactionally and retries");
    }
}
}
