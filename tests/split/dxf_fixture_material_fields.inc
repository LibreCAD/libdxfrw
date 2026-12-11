namespace {
bool materialTypedFieldsMatch(
    const DRW_Material& material,
    const MaterialRawCaptureExpectations& expected) {
    return material.handle == 0x2u && material.parentHandle == 0x1u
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
                 && std::equal(expected.expectedDiffuseMapperValues.begin(),
                               expected.expectedDiffuseMapperValues.end(),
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
                 && std::equal(expected.expectedSpecularMapperValues.begin(),
                               expected.expectedSpecularMapperValues.end(),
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
                 && std::equal(expected.expectedReflectionMapperValues.begin(),
                               expected.expectedReflectionMapperValues.end(),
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
                 && std::equal(expected.expectedOpacityMapperValues.begin(),
                               expected.expectedOpacityMapperValues.end(),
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
                 && std::equal(expected.expectedBumpMapperValues.begin(),
                               expected.expectedBumpMapperValues.end(),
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
                 && std::equal(expected.expectedRefractionMapperValues.begin(),
                               expected.expectedRefractionMapperValues.end(),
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
                 && std::equal(expected.expectedNormalMapperValues.begin(),
                               expected.expectedNormalMapperValues.end(),
                               material.m_normalMapTransform.begin());
}

void verifyMaterialCopyAndReset(TestContext& t,
                                const DRW_Material& material) {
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

}

void runMaterialRawCaptureFieldProfiles(
    TestContext& t, MaterialRawCaptureState& state,
    const MaterialRawCaptureExpectations& expected) {
    if (!state.imported || state.data.materials.size() != 1u
        || state.data.rawMaterialObjects.size() != 1u)
        return;
    const bool binary = state.binary;
    const std::string& encoding = state.encoding;
    const std::filesystem::path& path = state.path;
    const bool imported = state.imported;
    dx_data& data = state.data;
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
    t.expect(materialTypedFieldsMatch(material, expected)
                 && raw.name == "MATERIAL" && raw.handle == material.handle
                 && raw.parentHandle == material.parentHandle
                 && raw.m_version == DRW::AC1027
                 && codes == expected.expectedCodes
                 && colorMethods == expected.expectedColorMethods
                 && colorFactors == expected.expectedColorFactors
                 && diffuseValues == std::vector<double>{0.25, 0.75}
                 && specularGlossValues == expected.expectedSpecularGlossValues
                 && specularMapBlendValues
                        == expected.expectedSpecularMapBlendFactors
                 && reflectionMapBlendValues
                        == expected.expectedReflectionMapBlendFactors
                 && opacityPercentValues == expected.expectedOpacityPercents
                 && opacityMapBlendValues
                        == expected.expectedOpacityMapBlendFactors
                 && bumpMapBlendValues == expected.expectedBumpMapBlendFactors
                 && colorValues == expected.expectedColors
                 && mapperValues == expected.expectedMapperValues
                 && specularMapperValues
                        == expected.expectedSpecularMapperValues
                 && reflectionMapperValues
                        == expected.expectedReflectionMapperValues
                 && opacityMapperValues == expected.expectedOpacityMapperValues
                 && bumpMapperValues == expected.expectedBumpMapperValues
                 && mapNames == expected.expectedMapNames
                 && specularMapNames == expected.expectedSpecularMapFileNames
                 && reflectionMapNames
                        == expected.expectedReflectionMapFileNames
                 && opacityMapNames == expected.expectedOpacityMapFileNames
                 && bumpMapNames == expected.expectedBumpMapFileNames
                 && mapSources == expected.expectedMapSources
                 && mapProjections == expected.expectedMapProjections
                 && mapTilings == expected.expectedMapTilings
                 && mapAutoTransforms == expected.expectedMapAutoTransforms
                 && specularMapSources == expected.expectedSpecularMapSources
                 && specularMapProjections
                        == expected.expectedSpecularMapProjections
                 && specularMapTilings == expected.expectedSpecularMapTilings
                 && specularMapAutoTransforms
                        == expected.expectedSpecularMapAutoTransforms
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
                 && refractionIndexValues == expected.expectedRefractionIndices
                 && refractionMapBlendValues
                        == expected.expectedRefractionMapBlendFactors
                 && refractionMapSources == std::vector<std::int32_t>{1}
                 && refractionMapProjections
                        == std::vector<std::int32_t>{3}
                 && refractionMapTilings == std::vector<std::int32_t>{2}
                 && refractionMapAutoTransforms
                        == std::vector<std::int32_t>{5}
                 && postBoundaryGroup273Values
                        == std::vector<std::int32_t>{0}
                 && refractionMapNames == expected.expectedRefractionMapFileNames
                 && refractionMapperValues
                        == expected.expectedRefractionMapperValues
                 && rawValuesValid,
             "typed/raw MATERIAL pairing preserves diffuse-map fields separately from repeated normal-map tags, plus colors, matrices, order, and ASCII spellings");
    verifyMaterialCopyAndReset(t, material);

}
}
