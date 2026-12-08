namespace {
void runTypedMaterialWriterProfiles(
    TestContext& t, const std::filesystem::path& directory) {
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
