namespace {
void runMaterialCrossEncodingProfiles(
        TestContext& t, bool binary, const std::filesystem::path& directory,
        dx_data& data, const MaterialRawCaptureExpectations& expected) {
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
                        == expected.expectedColors[0]
                 && crossData.materials.front().m_diffuseColorValue
                        == expected.expectedColors[1]
                 && crossData.materials.front().m_specularColorValue
                        == expected.expectedColors[2]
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

}

template <typename RootEntryIterator>
void runMaterialGraphRefusalProfiles(
        TestContext& t, bool binary, const std::filesystem::path& projected,
        const std::filesystem::path& path, dx_iface& importer, dx_data& data,
        const DRW_RawDxfObject& raw, RootEntryIterator materialRootEntry) {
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

void runMaterialRawCaptureGraphProfiles(
    TestContext& t, MaterialRawCaptureState& state,
    const MaterialRawCaptureExpectations& expected) {
    if (!state.imported || state.data.materials.size() != 1u
        || state.data.rawMaterialObjects.size() != 1u)
        return;
    const bool binary = state.binary;
    const std::string& encoding = state.encoding;
    const std::filesystem::path& path = state.path;
    const std::filesystem::path& directory = state.path.parent_path();
    const bool imported = state.imported;
    dx_iface& importer = state.importer;
    dx_data& data = state.data;
    const DRW_Material& material = data.materials.front();
    const DRW_RawDxfObject& raw = data.rawMaterialObjects.front();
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
                 && outputMaterialCodes == expected.expectedCodes
                 && outputColorMethods == expected.expectedColorMethods
                 && outputColorFactors == expected.expectedColorFactors
                 && outputDiffuseValues
                        == std::vector<double>{0.25, 0.75}
                 && outputSpecularGlossValues
                        == expected.expectedSpecularGlossValues
                 && outputColorValues == expected.expectedColors
                 && outputMapperValues == expected.expectedMapperValues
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
                 && outputMapNames == expected.expectedMapNames
                 && outputMapSources == expected.expectedMapSources
                 && outputMapProjections == expected.expectedMapProjections
                 && outputMapTilings == expected.expectedMapTilings
                 && outputMapAutoTransforms
                        == expected.expectedMapAutoTransforms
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

    runMaterialCrossEncodingProfiles(t, binary, directory, data, expected);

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

    runMaterialGraphRefusalProfiles(
        t, binary, projected, path, importer, data, raw, materialRootEntry);
}
}
