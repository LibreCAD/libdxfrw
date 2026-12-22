namespace {
void runMaterialGenericProcedureInputProfiles(
    TestContext& t, const std::filesystem::path& directory,
    bool binary, const std::string& encoding) {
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

}

void runMaterialInputProjectionFallbackProfiles(
    TestContext& t, const std::filesystem::path& directory,
    bool binary, const std::string& encoding) {
    // Exercise the producer spelling after a complete diffuse transform.
    // The documented 76 spelling remains the writer's canonical form.
    for (const int fault : {0, 1}) {
        const auto path = directory
            / ("specular-73-" + std::to_string(fault) + "-" + encoding + ".dxf");
        const bool written = writeMaterialRawCaptureControl(
            path, binary, false, false, 16, fault, 0, 16, 0, 16,
            0, 16, 0, 16, 0, 16, 0, 16, false, 73);
        dx_iface importer;
        dx_data data;
        const bool imported = written && importer.fileImport(path.string(), &data, false);
        const bool matches = imported && data.materials.size() == 1u
            && data.materials.front().m_hasSpecularColorMethod
            && data.materials.front().m_specularColorMethod == 1u
            && data.materials.front().m_specularColorFactor == 0.8
            && data.materials.front().m_specularColorValue == 0xFEDCBA98u
            && data.materials.front().m_diffuseMapProjection == 2u;
        t.expect(written && (fault == 0 ? matches
                     : !imported && data.materials.empty() && data.rawMaterialObjects.empty()),
                 "MATERIAL accepts a bounded specular 73 method and rejects invalid values");
    }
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
}

void runMaterialRawCaptureInputProfiles(
    TestContext& t, MaterialRawCaptureState& state,
    const MaterialRawCaptureExpectations& expected) {
    const bool binary = state.binary;
    const std::filesystem::path& directory = state.path.parent_path();
    dx_iface& importer = state.importer;
    dx_data& data = state.data;
    const std::string encoding = binary ? "binary" : "ascii";
    const auto path = directory / (encoding + ".dxf");
    t.expect(writeMaterialRawCaptureControl(path, binary),
             "scratch-generated MATERIAL source is written");

    runMaterialGenericProcedureInputProfiles(t, directory, binary, encoding);

    const bool imported = importer.fileImport(path.string(), &data, false);
    state.imported = imported;
    t.expect(imported && data.materials.size() == 1u
                 && data.rawMaterialObjects.size() == 1u,
             "default adapter retains one typed and one raw MATERIAL record");
    t.expect(imported && data.hasSingleSuccessfulMaterialImport()
                 && data.materialImport.generation == 1u
                 && data.materialImport.sourceFormat == dx_source_format::DXF
                 && data.materialImport.rawCallbacks == 1u
                 && data.materialImport.rawGroupCount
                     == expected.expectedCodes.size()
                 && data.materialImport.retainedBytes != 0u
                 && !data.materialImport.captureFailed
                 && !data.materialImport.resourceLimitExceeded,
             "MATERIAL receipt binds bounded raw capture to one successful import generation");
    runMaterialInputProjectionFallbackProfiles(t, directory, binary, encoding);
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

}
}
