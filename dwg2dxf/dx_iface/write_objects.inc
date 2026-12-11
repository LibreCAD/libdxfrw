#include "../dx_iface.h"

bool dx_iface::writeObjectsDictionaryRecords(const char*& objectWritePhase, std::uint32_t layoutDictionaryHandle,
        std::unordered_set<std::uint32_t>& emittedDictionaryHandles) {
        objectWritePhase = "extension dictionaries";
        for (std::uint32_t handle : m_extensionDictionaryHandles) {
            if (handle == layoutDictionaryHandle
                || handle == m_pointCloudClassicDictionaryHandle
                || !emittedDictionaryHandles.insert(handle).second)
                continue;
            // The graph validates this subtree, but the named-dictionary
            // codec plan is its sole emitter. Do not emit its root twice.
            if (std::any_of(m_dxfMaterialWriteDictionaries.begin(), m_dxfMaterialWriteDictionaries.end(),
                    [handle](const DRW_Dictionary& dictionary) { return dictionary.handle == handle; })) continue;
            for (DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != handle)
                    continue;
                const auto sortProjection =
                    m_sortDictionaryOutputs.find(handle);
                if (sortProjection != m_sortDictionaryOutputs.end()) {
                    if (!dxfW->writeDictionary(&sortProjection->second))
                        return false;
                    break;
                }
                if (m_selectedDwgAssociativeSource == cData) {
                    const auto projection =
                        m_selectedDwgAssociativeDictionaryOutputs.find(handle);
                    if (projection
                            != m_selectedDwgAssociativeDictionaryOutputs.end()) {
                        if (!hasUnchangedSelectedDwgAssociativeNetworks()
                            || !dxfW->writeDictionary(&projection->second))
                            return false;
                        break;
                    }
                }
                if (!dxfW->writeDictionary(&dictionary))
                    return false;
                break;
            }
        }
        objectWritePhase = "classic POINTCLOUD root dictionary";
        if (m_pointCloudClassicDictionaryHandle != 0u
            && emittedDictionaryHandles.insert(
                   m_pointCloudClassicDictionaryHandle).second) {
            DRW_Dictionary* selected = nullptr;
            std::size_t matches = 0u;
            for (DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != m_pointCloudClassicDictionaryHandle)
                    continue;
                selected = &dictionary;
                ++matches;
            }
            if (matches != 1u || selected == nullptr
                || !dxfW->writeDictionary(selected))
                return false;
        }
        objectWritePhase = "POINTCLOUDDEFINITION/POINTCLOUDDEFREACTOR";
        const auto writeClassicPointCloudObject = [this](
                std::uint32_t handle,
                DRW_PointCloudDef::Kind expectedKind) {
            DRW_PointCloudDef* selected = nullptr;
            std::size_t matches = 0u;
            for (DRW_PointCloudDef& object : cData->pointCloudDefinitions) {
                if (object.handle != handle)
                    continue;
                selected = &object;
                ++matches;
            }
            if (matches != 1u || selected == nullptr
                || selected->m_kind != expectedKind
                || !dxfW->writePointCloudDef(selected))
                return false;
            return true;
        };
        for (const std::uint32_t handle :
             m_pointCloudClassicDefinitionHandles) {
            if (!writeClassicPointCloudObject(
                    handle, DRW_PointCloudDef::Definition)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        for (const std::uint32_t handle :
             m_pointCloudClassicReactorHandles) {
            if (!writeClassicPointCloudObject(
                    handle, DRW_PointCloudDef::Reactor)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "POINTCLOUDDEFINITIONEX/REACTOREX";
        const auto writePointCloudObject = [this](
                std::uint32_t handle,
                DRW_PointCloudDef::Kind expectedKind) {
            DRW_PointCloudDef* selected = nullptr;
            std::size_t matches = 0u;
            for (DRW_PointCloudDef& object : cData->pointCloudDefinitions) {
                if (object.handle != handle)
                    continue;
                selected = &object;
                ++matches;
            }
            if (matches != 1u || selected == nullptr
                || selected->m_kind != expectedKind
                || !dxfW->writePointCloudDef(selected))
                return false;
            return true;
        };
        for (const std::uint32_t handle :
             m_pointCloudExDefinitionHandles) {
            if (!writePointCloudObject(
                    handle, DRW_PointCloudDef::DefinitionEx)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        for (const std::uint32_t handle : m_pointCloudExReactorHandles) {
            if (!writePointCloudObject(
                    handle, DRW_PointCloudDef::ReactorEx)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        std::unordered_set<std::uint32_t> dictionaryWithDefaultHandles;
        std::unordered_set<std::uint32_t> placeholderHandles;
        objectWritePhase = "dictionary-with-default records";
        if (!hasUnchangedLegacyPlot()) { dxfW->writeRawDxfObject(nullptr); return false; }
        for (const std::uint32_t handle :
             m_extensionDictionaryWithDefaultHandles) {
            std::size_t rawMatches = 0;
            std::size_t typedMatches = 0;
            DRW_RawDxfObject* raw = nullptr;
            DRW_DictionaryWithDefault* typed = nullptr;
            for (DRW_RawDxfObject& object :
                 cData->rawDictionaryWithDefaults) {
                if (object.handle != handle)
                    continue;
                ++rawMatches;
                raw = &object;
            }
            for (DRW_DictionaryWithDefault& dictionary :
                 cData->dictionaryWithDefaults) {
                if (dictionary.handle != handle)
                    continue;
                ++typedMatches;
                typed = &dictionary;
            }
            if (!dictionaryWithDefaultHandles.insert(handle).second
                || typedMatches != 1u || typed == nullptr
                || !cData->hasSingleSuccessfulDictionaryDefaultImport()) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (cData->sourceFormat == dx_source_format::DWG) {
                if (rawMatches != 0u) return false;
                if (usesAc1027DefaultLayerProfile()) {
                    DRW_Ac1027BoundDictionary projection(*typed);
                    if (!dxfW->writeDictionaryWithDefault(&projection)) return false;
                } else if ((cData->sourceVersion == DRW::AC1015
                            || cData->sourceVersion == DRW::AC1024)
                           && m_dwgDictionaryDefaultOutputSources.count(handle) == 1u) {
                    // The source-bound pair must use the documented DXF name;
                    // the legacy alias is not recognized by all DXF readers.
                    DRW_SourceBoundDictionary projection(*typed, dxfW->getVersion());
                    if (!dxfW->writeDictionaryWithDefault(&projection)) return false;
                } else if (!dxfW->writeDictionaryWithDefault(typed)) return false;
            } else if (m_dxfLayerMaterialState.defaultPlotSourceActive
                       && handle
                           == m_dxfLayerMaterialState.defaultPlotDictionarySource) {
                if (rawMatches != 1u || raw == nullptr
                    || !dxfW->writeDictionaryWithDefault(typed)) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
            } else if (rawMatches != 1u || raw == nullptr
                       || !dxfW->writeRawDxfObject(raw)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        for (const std::uint32_t handle : m_extensionPlaceholderHandles) {
            std::size_t rawMatches = 0;
            std::size_t typedMatches = 0;
            DRW_RawDxfObject* raw = nullptr;
            DRW_AcDbPlaceholder* typed = nullptr;
            for (DRW_RawDxfObject& object : cData->rawPlaceholders) {
                if (object.handle != handle)
                    continue;
                ++rawMatches;
                raw = &object;
            }
            for (DRW_AcDbPlaceholder& placeholder : cData->placeholders) {
                if (placeholder.handle != handle)
                    continue;
                ++typedMatches;
                typed = &placeholder;
            }
            if (!placeholderHandles.insert(handle).second
                || !cData->hasSingleSuccessfulDictionaryDefaultImport()) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (cData->sourceFormat == dx_source_format::DWG) {
                if (rawMatches != 0u || typedMatches != 1u || typed == nullptr
                    || !dxfW->writeAcDbPlaceholder(typed))
                    return false;
            } else if (m_dxfLayerMaterialState.legacyPlotCrossVersion && rawMatches == 1u && typedMatches == 0u && raw != nullptr) {
                DRW_AcDbPlaceholder projected; projected.handle=raw->handle; projected.parentHandle=raw->parentHandle;
                if (!dxfW->writeAcDbPlaceholder(&projected)) return false;
            } else if (rawMatches != 1u || typedMatches != 0u || raw == nullptr
                       || !dxfW->writeRawDxfObject(raw)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        return true;
}

bool dx_iface::writeObjectsStyleRecords(const char*& objectWritePhase, std::uint32_t layoutDictionaryHandle,
        std::unordered_set<std::uint32_t>& emittedDictionaryHandles) {
        objectWritePhase = "plot settings";
        for (std::uint32_t handle : m_extensionPlotSettingsHandles) {
            for (DRW_PlotSettings& settings : cData->plotSettings) {
                if (settings.handle != handle)
                    continue;
                if (!dxfW->writePlotSettings(&settings))
                    return false;
                break;
            }
        }
        objectWritePhase = "GEODATA";
        for (const std::uint32_t handle : m_extensionGeoDataHandles) {
            const dx_data::GeoDataKey key{cData->importGeneration, handle};
            const auto geoData = cData->geoDataObjects.find(key);
            if (geoData == cData->geoDataObjects.end()) {
                std::cerr << "GEODATA output binding lost before emission\n";
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (!dxfW->writeGeoData(&geoData->second)) {
                std::cerr << "GEODATA writer refused source handle "
                          << handle << '\n';
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (!recordOpaqueDwgOutputQualification(handle)) {
                std::cerr << "GEODATA output frame qualification failed for handle "
                          << handle << '\n';
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "RASTERVARIABLES";
        for (const std::uint32_t handle : m_extensionRasterVariablesHandles) {
            const dx_data::RasterVariablesKey key{
                cData->importGeneration, handle};
            DRW_RasterVariables* variables = nullptr;
            if (cData->sourceFormat == dx_source_format::DWG) {
                const auto source = cData->dwgRasterVariables.find(key);
                if (source != cData->dwgRasterVariables.end())
                    variables = &source->second;
            } else if (cData->sourceFormat == dx_source_format::DXF) {
                const auto source = cData->dxfRasterVariables.find(key);
                if (source != cData->dxfRasterVariables.end())
                    variables = &source->second;
            }
            if (variables == nullptr) {
                std::cerr << "RASTERVARIABLES output binding lost before emission\n";
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (!dxfW->writeRasterVariables(variables)) {
                std::cerr << "RASTERVARIABLES writer refused source handle "
                          << handle << '\n';
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (cData->sourceFormat == dx_source_format::DWG
                && !recordOpaqueDwgOutputQualification(handle)) {
                std::cerr << "RASTERVARIABLES output frame qualification failed for handle "
                          << handle << '\n';
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "DBCOLOR";
        for (const std::uint32_t handle : m_extensionDbColorHandles) {
            const dx_data::DwgDbColorKey key{cData->importGeneration, handle};
            if (cData->sourceFormat == dx_source_format::DWG) {
                const auto color = cData->dwgDbColorObjects.find(key);
                if (color == cData->dwgDbColorObjects.end()
                    || !dxfW->writeDbColor(&color->second, "DBCOLOR")) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
                if (!recordOpaqueDwgOutputQualification(handle)) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
            } else if (cData->sourceFormat == dx_source_format::DXF) {
                const auto raw = cData->dxfDbColorRawObjects.find(key);
                if (raw == cData->dxfDbColorRawObjects.end()
                    || !cData->hasUnchangedDxfDbColorRawObjects()
                    || raw->second.handle != handle
                    || !dxfW->writeRawDxfObject(&raw->second)) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
            } else {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "WIPEOUTVARIABLES";
        for (const std::uint32_t handle : m_extensionWipeoutVariablesHandles) {
            const dx_data::WipeoutVariablesKey key{
                cData->importGeneration, handle};
            const auto variables = cData->dwgWipeoutVariables.find(key);
            if (variables == cData->dwgWipeoutVariables.end()) {
                std::cerr << "WIPEOUTVARIABLES output binding lost before emission\n";
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (!dxfW->writeWipeoutVariables(&variables->second)) {
                std::cerr << "WIPEOUTVARIABLES writer refused source handle "
                          << handle << '\n';
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (!recordOpaqueDwgOutputQualification(handle)) {
                std::cerr << "WIPEOUTVARIABLES output frame qualification failed for handle "
                          << handle << '\n';
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "SUNSTUDY";
        for (const std::uint32_t handle : m_extensionSunStudyHandles) {
            if (!hasUnchangedSunStudyOutputGraph()) { dxfW->writeRawDxfObject(nullptr); return false; }
            auto found = std::find_if(cData->sunStudies.begin(), cData->sunStudies.end(),
                [handle](const DRW_SunStudy& study) { return study.handle == handle; });
            if (found == cData->sunStudies.end() || !dxfW->writeSunStudy(&*found)) {
                dxfW->writeRawDxfObject(nullptr); return false;
            }
        }
        objectWritePhase = "underlay definitions";
        std::unordered_set<std::uint32_t> underlayHandles;
        for (const dx_data::UnderlayDefinitionKey& key :
             m_underlayDefinitionKeysToWrite) {
            const auto definition = cData->underlayDefinitions.find(key);
            if (key.first != cData->importGeneration
                || definition == cData->underlayDefinitions.end()
                || definition->second.handle != key.second
                || !underlayHandles.insert(key.second).second
                || !dxfW->writeUnderlayDefinition(&definition->second)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "render settings";
        if (!hasUnchangedDxfRenderPresetSources()) {
            dxfW->writeRawDxfObject(nullptr);
            return false;
        }
        if (cData->sourceFormat == dx_source_format::DWG) {
            if (!m_extensionRenderSettingsHandles.empty() && !writeDwgRenderSettings())
                return false;
        } else {
            std::unordered_set<std::uint32_t> renderSettingsHandles;
            for (std::uint32_t handle : m_extensionRenderSettingsHandles) {
                std::size_t matches = 0;
                for (DRW_RawDxfObject& object : cData->rawRenderSettingsObjects) {
                    if (object.handle != handle)
                        continue;
                    ++matches;
                    if (!writeDxfRenderPreset(object))
                        return false;
                }
                if (matches != 1u
                    || !renderSettingsHandles.insert(handle).second) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
            }
        }
        objectWritePhase = "background objects";
        std::unordered_set<std::uint32_t> backgroundHandles;
        for (std::uint32_t handle : dxfW->resolvedBackgroundHandles()) {
            std::size_t matches = 0;
            for (DRW_RawDxfObject& object : cData->rawBackgroundObjects) {
                if (object.handle != handle)
                    continue;
                ++matches;
                if (!dxfW->writeRawDxfObject(&object))
                    return false;
            }
            if (matches != 1u || !backgroundHandles.insert(handle).second) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "sun objects";
        std::unordered_set<std::uint32_t> sunHandles;
        if (cData->sourceFormat == dx_source_format::DWG) {
            for (std::uint32_t handle : dxfW->resolvedSunHandles()) {
                std::size_t matches = 0;
                for (DRW_Sun& sun : cData->suns) {
                    if (sun.handle != handle)
                        continue;
                    ++matches;
                    if (!dxfW->writeSun(&sun))
                        return false;
                }
                if (matches != 1u || !sunHandles.insert(handle).second) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
            }
        } else {
            for (std::uint32_t handle : dxfW->resolvedSunHandles()) {
                std::size_t matches = 0;
                for (DRW_RawDxfObject& object : cData->rawSunObjects) {
                    if (object.handle != handle)
                        continue;
                    ++matches;
                    if (!dxfW->writeRawDxfObject(&object, object.parentHandle))
                        return false;
                }
                if (matches != 1u || !sunHandles.insert(handle).second) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
            }
        }
        objectWritePhase = "sort dictionaries and layouts";
        std::unordered_set<std::uint32_t> sortDictionaries(
            m_sortDictionaryHandles.begin(), m_sortDictionaryHandles.end());
        for (DRW_Dictionary& dictionary : cData->dictionaries) {
            if (sortDictionaries.erase(dictionary.handle) == 0)
                continue;
            if (!emittedDictionaryHandles.insert(dictionary.handle).second)
                continue;
            const auto projection =
                m_sortDictionaryOutputs.find(dictionary.handle);
            DRW_Dictionary* output = projection
                    == m_sortDictionaryOutputs.end()
                ? &dictionary : &projection->second;
            if (!dxfW->writeDictionary(output))
                return false;
        }
        if (!sortDictionaries.empty()) {
            dxfW->writeRawDxfObject(nullptr);
            return false;
        }
        if (layoutDictionaryHandle != 0) {
            std::size_t matchingDictionaries = 0;
            for (DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle != layoutDictionaryHandle)
                    continue;
                ++matchingDictionaries;
                if (!dxfW->writeDictionary(&dictionary))
                    return false;
            }
            if (matchingDictionaries != 1u) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            for (DRW_Layout& layout : cData->layouts) {
                const auto frozen = m_dwgLayoutOutputSources.find(
                    layout.handle);
                if (frozen == m_dwgLayoutOutputSources.end()) {
                    if (!dxfW->writeLayout(&layout))
                        return false;
                } else {
                    if (!hasUnchangedDwgLayoutOutputSources())
                        return false;
                    DRW_Layout output = frozen->second.model;
                    if (!dxfW->writeLayout(&output))
                        return false;
                }
            }
        }
        objectWritePhase = "XRECORDs";
        for (std::uint32_t handle : m_extensionXRecordHandles) {
            for (DRW_XRecord& record : cData->xRecords) {
                if (record.handle == handle) {
                    bool useAdskMaterialCompatibility = false;
                    bool useDwgCompatibility = false;
                    bool hasDwgCompatibilityCode = false;
                    bool hasLayerStateCompatibilityCode = false;
                    const bool written = writeXRecordWithSourceCompatibility(
                        record, &useAdskMaterialCompatibility,
                        &useDwgCompatibility, &hasDwgCompatibilityCode,
                        &hasLayerStateCompatibilityCode);
                    if (!written) {
                        std::cerr << "XRECORD write failure: handle="
                                  << record.handle << " compatibility="
                                  << (useDwgCompatibility ? 1 : 0)
                                  << " source-version="
                                  << static_cast<int>(cData->sourceVersion)
                                  << " target-version="
                                  << static_cast<int>(dxfW->getVersion())
                                  << " dwg-compatibility="
                                  << (hasDwgCompatibilityCode ? 1 : 0)
                                  << " layerstate-370="
                                  << (hasLayerStateCompatibilityCode ? 1 : 0)
                                  << " adsk-material="
                                  << (useAdskMaterialCompatibility ? 1 : 0)
                                  << " raw-data-valid="
                                  << (record.m_rawDataValid ? 1 : 0)
                                  << " dwg-raw-source="
                                  << (record.hasDwgRawDataSourceRecord() ? 1 : 0)
                                  << '\n';
                        return false;
                    }
                    break;
                }
            }
        }
        objectWritePhase = "spatial filters";
        std::unordered_set<std::uint32_t> spatialFilterHandles;
        for (const std::uint32_t handle : m_spatialFilterHandlesToWrite) {
            std::size_t matches = 0;
            for (DRW_SpatialFilter& filter : cData->spatialFilters) {
                if (filter.handle != handle)
                    continue;
                ++matches;
                if (!dxfW->writeSpatialFilter(&filter))
                    return false;
            }
            if (matches != 1u
                || !spatialFilterHandles.insert(handle).second) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        std::unordered_set<std::uint32_t> dictionaryVarHandles;
        const auto isDictionaryVarName = [](std::string name) {
            for (char& character : name) {
                if (character >= 'a' && character <= 'z')
                    character = static_cast<char>(character - 'a' + 'A');
            }
            return name == "DICTIONARYVAR";
        };
        const auto isScaleName = [](std::string name) {
            for (char& character : name) {
                if (character >= 'a' && character <= 'z')
                    character = static_cast<char>(character - 'a' + 'A');
            }
            return name == "SCALE";
        };
        objectWritePhase = "DICTIONARYVAR records";
        for (std::uint32_t handle : m_extensionDictionaryVarHandles) {
            std::size_t rawMatches = 0;
            std::size_t typedMatches = 0;
            DRW_RawDxfObject* rawVar = nullptr;
            DRW_DictionaryVar* typedVar = nullptr;
            for (DRW_RawDxfObject& object : cData->rawNamedResourceObjects) {
                if (!isDictionaryVarName(object.name)
                    || object.handle != handle)
                    continue;
                ++rawMatches;
                rawVar = &object;
            }
            for (DRW_DictionaryVar& value : cData->dictionaryVars) {
                if (value.handle != handle)
                    continue;
                ++typedMatches;
                typedVar = &value;
            }
            if (!dictionaryVarHandles.insert(handle).second) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (cData->sourceFormat == dx_source_format::DWG) {
                const auto frozen =
                    m_dwgDictionaryVarOutputSources.find(handle);
                if (rawMatches != 0u || typedMatches != 1u
                    || typedVar == nullptr
                    || frozen == m_dwgDictionaryVarOutputSources.end()
                    || !hasUnchangedDwgDictionaryVars()
                    || !dxfW->writeDictionaryVar(&frozen->second.model))
                    return false;
            } else if (m_dxfDictionaryVars.count(handle) != 0u) {
                if (!hasUnchangedDxfDictionaryVars()) return false;
                auto& source=m_dxfDictionaryVars.at(handle);
                if (source.stringOverrides.empty()
                    ? !dxfW->writeRawDxfObject(&source.output)
                    : !dxfW->writeRawDxfObjectWithStringOverrides(&source.output,source.stringOverrides)) return false;
            } else if (rawMatches != 1u || typedMatches != 1u
                       || rawVar == nullptr
                       || !dxfW->writeRawDxfObject(rawVar)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "SCALE records";
        std::unordered_set<std::uint32_t> scaleHandles;
        for (std::uint32_t handle : m_extensionScaleHandles) {
            if (cData->sourceFormat == dx_source_format::DXF) {
                const auto source = m_dxfScales.find(handle);
                if (source == m_dxfScales.end()) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
                auto& plan = source->second;
                if (plan.stringOverrides.empty()
                    ? !dxfW->writeRawDxfObject(&plan.output)
                    : !dxfW->writeRawDxfObjectWithStringOverrides(&plan.output, plan.stringOverrides)) return false;
                continue;
            }
            std::size_t rawMatches = 0;
            std::size_t typedMatches = 0;
            DRW_RawDxfObject* rawScale = nullptr;
            DRW_Scale* typedScale = nullptr;
            for (DRW_RawDxfObject& object : cData->rawNamedResourceObjects) {
                if (!isScaleName(object.name) || object.handle != handle)
                    continue;
                ++rawMatches;
                rawScale = &object;
            }
            for (DRW_Scale& value : cData->scales) {
                if (value.handle != handle)
                    continue;
                ++typedMatches;
                typedScale = &value;
            }
            if (!scaleHandles.insert(handle).second) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (cData->sourceFormat == dx_source_format::DWG) {
                const auto frozen = m_dwgScaleOutputSources.find(handle);
                if (rawMatches != 0u || typedMatches != 1u
                    || typedScale == nullptr
                    || frozen == m_dwgScaleOutputSources.end()
                    || !hasUnchangedDwgScales()
                    || !dxfW->writeScale(&frozen->second.model))
                    return false;
            } else if (rawMatches != 1u || typedMatches != 1u
                       || rawScale == nullptr
                       || !dxfW->writeRawDxfObject(rawScale)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        std::unordered_set<std::uint32_t> mlineStyleHandles;
        const auto isMLineStyleName = [](std::string name) {
            for (char& character : name) {
                if (character >= 'a' && character <= 'z')
                    character = static_cast<char>(character - 'a' + 'A');
            }
            return name == "MLINESTYLE";
        };
        objectWritePhase = "MLINESTYLE records";
        for (std::uint32_t handle : m_extensionMLineStyleHandles) {
            if (cData->sourceFormat == dx_source_format::DXF) {
                const auto source=m_dxfMLineStyles.find(handle);
                if (source==m_dxfMLineStyles.end()) { dxfW->writeRawDxfObject(nullptr); return false; }
                auto& plan=source->second;
                if (plan.stringOverrides.empty()
                    ? !dxfW->writeRawDxfObject(&plan.output)
                    : !dxfW->writeRawDxfObjectWithStringOverrides(&plan.output,plan.stringOverrides)) return false;
                continue;
            }
            std::size_t rawMatches = 0;
            std::size_t typedMatches = 0;
            DRW_RawDxfObject* rawStyle = nullptr;
            DRW_MLineStyle* typedStyle = nullptr;
            for (DRW_RawDxfObject& object : cData->rawNamedResourceObjects) {
                if (!isMLineStyleName(object.name) || object.handle != handle)
                    continue;
                ++rawMatches;
                rawStyle = &object;
            }
            for (DRW_MLineStyle& style : cData->mLineStyles) {
                if (style.handle != handle)
                    continue;
                ++typedMatches;
                typedStyle = &style;
            }
            if (!mlineStyleHandles.insert(handle).second) {
                DRW_DBG("DXF MLINESTYLE output has duplicate selected handle ");
                DRW_DBG(handle);
                DRW_DBG("\n");
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (cData->sourceFormat == dx_source_format::DWG) {
                if (rawMatches != 0u || typedMatches != 1u
                    || typedStyle == nullptr) {
                    DRW_DBG("DXF MLINESTYLE source binding mismatch handle/raw/typed=");
                    DRW_DBG(handle); DRW_DBG("/"); DRW_DBG(rawMatches);
                    DRW_DBG("/"); DRW_DBG(typedMatches); DRW_DBG("\n");
                    return false;
                }
                if (!cData->hasSingleSuccessfulNamedResourceImport()) {
                    DRW_DBG("DXF MLINESTYLE has no unique successful named-resource import handle=");
                    DRW_DBG(handle); DRW_DBG("\n");
                    return false;
                }
                const auto frozen = m_dwgMLineStyleOutputSources.find(handle);
                DRW_MLineStyle frozenStyle;
                DRW_MLineStyle* outputStyle = typedStyle;
                if (frozen != m_dwgMLineStyleOutputSources.end()) {
                    if (!hasUnchangedDwgMLineStyleOutputSources())
                        return false;
                    frozenStyle = frozen->second.model;
                    outputStyle = &frozenStyle;
                }
                if (!dxfW->writeMLineStyle(outputStyle)) {
                    DRW_DBG("DXF MLINESTYLE writer rejected handle=");
                    DRW_DBG(handle); DRW_DBG(" name=");
                    DRW_DBG(typedStyle->name.c_str()); DRW_DBG("\n");
                    return false;
                }
            } else if (rawMatches != 1u || typedMatches != 1u
                       || rawStyle == nullptr
                       || !cData->hasSingleSuccessfulNamedResourceImport()
                       || !dxfW->writeRawDxfObject(rawStyle)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        std::unordered_set<std::uint32_t> mleaderStyleHandles;
        const auto isMLeaderStyleName = [](std::string name) {
            for (char& character : name) {
                if (character >= 'a' && character <= 'z')
                    character = static_cast<char>(character - 'a' + 'A');
            }
            return name == "MLEADERSTYLE";
        };
        objectWritePhase = "MLEADERSTYLE records";
        for (std::uint32_t handle : m_extensionMLeaderStyleHandles) {
            std::size_t rawMatches = 0;
            std::size_t typedMatches = 0;
            DRW_RawDxfObject* rawStyle = nullptr;
            DRW_MLeaderStyle* typedStyle = nullptr;
            for (DRW_RawDxfObject& object : cData->rawNamedResourceObjects) {
                if (!isMLeaderStyleName(object.name) || object.handle != handle)
                    continue;
                ++rawMatches;
                rawStyle = &object;
            }
            for (DRW_MLeaderStyle& style : cData->mLeaderStyles) {
                if (style.handle != handle)
                    continue;
                ++typedMatches;
                typedStyle = &style;
            }
            if (!mleaderStyleHandles.insert(handle).second) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (cData->sourceFormat == dx_source_format::DWG) {
                if (rawMatches != 0u || typedMatches != 1u
                    || typedStyle == nullptr
                    || !cData->hasSingleSuccessfulNamedResourceImport()
                    || !dxfW->writeMLeaderStyle(typedStyle))
                    return false;
            } else {
                const auto prepared = m_dxfMLeaderStyles.find(handle);
                DRW_RawDxfObject* outputStyle = rawStyle;
                if (prepared != m_dxfMLeaderStyles.end())
                    outputStyle = &prepared->second.output;
                if (rawMatches != 1u || typedMatches != 1u
                    || rawStyle == nullptr
                    || !cData->hasSingleSuccessfulNamedResourceImport()
                    || !dxfW->writeRawDxfObject(outputStyle)) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
            }
        }
        objectWritePhase = "VISUALSTYLE records";
        std::unordered_set<std::uint32_t> visualStyleHandles;
        for (std::uint32_t handle : m_extensionVisualStyleHandles) {
            if (cData->sourceFormat == dx_source_format::DWG) {
                std::size_t rawMatches = 0u;
                std::size_t typedMatches = 0u;
                const DRW_VisualStyle* typed = nullptr;
                for (DRW_RawDxfObject& object :
                     cData->rawVisualStyleObjects) {
                    rawMatches += object.handle == handle ? 1u : 0u;
                }
                for (const DRW_VisualStyle& style : cData->visualStyles) {
                    if (style.handle != handle)
                        continue;
                    ++typedMatches;
                    typed = &style;
                }
                if (rawMatches != 0u || typedMatches != 1u
                    || typed == nullptr
                    || !cData->hasCompleteDwgVisualStyleSourceProfile()
                    || dxfW->getVersion() != cData->sourceVersion
                    || !writeVisualStyleRaw(nullptr, typed))
                    return false;
            } else {
                std::size_t matches = 0u;
                for (DRW_RawDxfObject& object :
                     cData->rawVisualStyleObjects) {
                    if (object.handle != handle)
                        continue;
                    ++matches;
                    if (!dxfW->writeRawDxfObject(&object)) {
                        const DRW_OperationDiagnostic diagnostic =
                            dxfW->getLastDiagnostic();
                        std::cerr << "DXF-origin VISUALSTYLE raw replay failed: handle="
                                  << handle << " code=" << diagnostic.code
                                  << " message=" << diagnostic.message << '\n';
                        return false;
                    }
                }
                if (matches != 1u) {
                    std::cerr << "DXF-origin VISUALSTYLE raw replay identity mismatch: handle="
                              << handle << " matches=" << matches << '\n';
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
            }
            if (!visualStyleHandles.insert(handle).second) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "TABLESTYLE records";
        std::unordered_set<std::uint32_t> tableStyleHandles;
        for (std::uint32_t handle : m_extensionTableStyleHandles) {
            std::size_t rawMatches = 0;
            std::size_t typedMatches = 0;
            DRW_RawDxfObject* rawStyle = nullptr;
            DRW_TableStyle* typedStyle = nullptr;
            for (DRW_RawDxfObject& object : cData->rawTableStyles) {
                if (object.handle != handle)
                    continue;
                ++rawMatches;
                rawStyle = &object;
            }
            for (DRW_TableStyle& style : cData->tableStyles) {
                if (style.handle != handle)
                    continue;
                ++typedMatches;
                typedStyle = &style;
            }
            if (!tableStyleHandles.insert(handle).second) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (cData->sourceFormat == dx_source_format::DWG) {
                const auto frozen = m_dwgTableStyleOutputSources.find(handle);
                if (rawMatches != 0u || typedMatches != 1u
                    || typedStyle == nullptr
                    || (frozen != m_dwgTableStyleOutputSources.end()
                        ? !hasUnchangedDwgTableStyleOutputSources()
                            || !dxfW->writeTableStyle(
                                &frozen->second, cData->textStyles)
                        : !dxfW->writeTableStyle(
                            typedStyle, cData->textStyles)))
                    return false;
            } else if (rawMatches != 1u || typedMatches != 1u
                       || rawStyle == nullptr
                       || !writeTableStyleRaw(rawStyle, typedStyle)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "CELLSTYLEMAP records";
        std::unordered_set<std::uint32_t> cellStyleMapHandles;
        for (std::uint32_t handle : m_extensionCellStyleMapHandles) {
            if (!cellStyleMapHandles.insert(handle).second) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            std::size_t matches = 0;
            DRW_CellStyleMap* cellStyleMap = nullptr;
            for (DRW_CellStyleMap& candidate : cData->cellStyleMaps) {
                if (candidate.handle != handle)
                    continue;
                ++matches;
                cellStyleMap = &candidate;
            }
            if (matches != 1u || cellStyleMap == nullptr)
                return false;
            if (cData->sourceFormat == dx_source_format::DXF) {
                if (!writeCellStyleMapRaw(
                        handle, cellStyleMap, dxfW->getVersion())) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
            } else if (cData->sourceFormat != dx_source_format::DWG
                       || !dxfW->writeCellStyleMap(cellStyleMap)) {
                return false;
            }
        }
        objectWritePhase = "detail-view style records";
        std::unordered_set<std::uint32_t> detailViewStyleHandles;
        for (std::uint32_t handle : m_extensionDetailViewStyleHandles) {
            std::size_t rawMatches = 0;
            std::size_t typedMatches = 0;
            DRW_RawDxfObject* rawStyle = nullptr;
            DRW_DetailViewStyle* typedStyle = nullptr;
            for (DRW_RawDxfObject& object : cData->rawDetailViewStyles) {
                if (object.handle != handle)
                    continue;
                ++rawMatches;
                rawStyle = &object;
            }
            for (DRW_DetailViewStyle& style : cData->detailViewStyles) {
                if (style.handle == handle) {
                    ++typedMatches;
                    typedStyle = &style;
                }
            }
            const bool typedDwgStyle =
                cData->sourceFormat == dx_source_format::DWG;
            const bool dxfCarrierStyle =
                cData->sourceFormat == dx_source_format::DXF
                && rawMatches == 1u && rawStyle != nullptr;
            const bool styleImportValid =
                cData->hasSingleSuccessfulModelDocViewStyleImport();
            if ((!typedDwgStyle && !dxfCarrierStyle)
                || !detailViewStyleHandles.insert(handle).second
                || (typedDwgStyle && rawMatches != 0u)
                || typedMatches != 1u || typedStyle == nullptr
                || !styleImportValid
                || !writeDetailViewStyleRaw(
                    typedDwgStyle ? nullptr : rawStyle, typedStyle)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "section-view style records";
        std::unordered_set<std::uint32_t> sectionViewStyleHandles;
        for (std::uint32_t handle : m_extensionSectionViewStyleHandles) {
            std::size_t rawMatches = 0;
            std::size_t typedMatches = 0;
            DRW_RawDxfObject* rawStyle = nullptr;
            DRW_SectionViewStyle* typedStyle = nullptr;
            for (DRW_RawDxfObject& object : cData->rawSectionViewStyles) {
                if (object.handle != handle)
                    continue;
                ++rawMatches;
                rawStyle = &object;
            }
            for (DRW_SectionViewStyle& style : cData->sectionViewStyles) {
                if (style.handle == handle) {
                    ++typedMatches;
                    typedStyle = &style;
                }
            }
            const bool typedDwgStyle =
                cData->sourceFormat == dx_source_format::DWG;
            const bool dxfCarrierStyle =
                cData->sourceFormat == dx_source_format::DXF
                && rawMatches == 1u && rawStyle != nullptr;
            if ((!typedDwgStyle && !dxfCarrierStyle)
                || !sectionViewStyleHandles.insert(handle).second
                || (typedDwgStyle && rawMatches != 0u)
                || typedMatches != 1u || typedStyle == nullptr
                || !cData->hasSingleSuccessfulModelDocViewStyleImport()
                || !writeSectionViewStyleRaw(
                    typedDwgStyle ? nullptr : rawStyle, typedStyle)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        return true;
}

bool dx_iface::writeObjectsProxyAndAcdsRecords(
        const char*& objectWritePhase,
        std::unordered_set<std::uint32_t>& rawProxyHandles) {
        for (DRW_RawDxfObject& object : cData->rawProxyObjects) {
            if (object.handle == 0
                || !rawProxyHandles.insert(object.handle).second
                || !dxfW->writeRawDxfObject(&object)) {
                return false;
            }
        }
        objectWritePhase = "ACDS records";
        if (!cData->dataStorageSections.empty()
            || !m_acdsTypedHistoryObjects.empty()) {
            if (!m_acdsTypedHistoryObjects.empty()) {
                for (DRW_RawDxfObject& object : m_acdsTypedHistoryObjects) {
                    if (object.handle == 0
                        || !rawProxyHandles.insert(object.handle).second
                        || !dxfW->writeRawDxfObject(&object)) {
                        return false;
                    }
                }
                for (DRW_EvaluationGraph& graph :
                     m_acdsTypedEvaluationGraphs) {
                    if (graph.handle == 0
                        || !rawProxyHandles.insert(graph.handle).second
                        || !dxfW->writeEvaluationGraph(
                            &graph, "ACAD_EVALUATION_GRAPH")) {
                        return false;
                    }
                }
            } else {
                for (DRW_RawDxfObject& object : m_acdsHistoryObjects) {
                    if (rawProxyHandles.count(object.handle) != 0
                        || !dxfW->writeRawDxfObject(&object)
                        || (cData->sourceFormat == dx_source_format::DWG
                            && cData->dwgReadOutcome.attempted
                            && !recordOpaqueDwgOutputQualification(
                                object.handle))) {
                        return false;
                    }
                }
            }
            for (std::uint32_t handle : m_acdsMaterialHandles) {
                std::size_t matches = 0;
                for (DRW_Material& material : cData->materials) {
                    if (material.handle != handle)
                        continue;
                    ++matches;
                    if (!dxfW->writeMaterial(&material)) {
                        return false;
                    }
                }
                if (matches != 1u) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
            }
        }
    return true;
}

bool dx_iface::writeObjectsFieldAndTableContentRecords(
        const char*& objectWritePhase,
        std::unordered_set<std::uint32_t>& tableFieldHandles) {
        if (!cData->fields.empty()) {
            if (!hasTableContentFieldOutputProfile(
                    *cData, dxfW->getVersion())) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            try {
                tableFieldHandles.reserve(cData->fields.size());
                for (const DRW_Field& field : cData->fields) {
                    if (!tableFieldHandles.insert(field.handle).second) {
                        dxfW->writeRawDxfObject(nullptr);
                        return false;
                    }
                }
            } catch (...) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            for (DRW_Field& field : cData->fields) {
                if (!dxfW->writeField(&field))
                    return false;
            }
            for (DRW_FieldList& fieldList : cData->fieldLists) {
                if (!dxfW->writeFieldList(&fieldList))
                    return false;
            }
        }
        objectWritePhase = "TABLECONTENT records";
        for (DRW_TableContentObject& content : cData->tableContents) {
            if (!tableContentDirectReferencesClosed(
                    content, tableFieldHandles)) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            if (!dxfW->writeTableContent(&content))
                return false;
        }
        objectWritePhase = "TABLEGEOMETRY records";
        for (DRW_TableGeometry& geometry : cData->tableGeometries) {
            if (!dxfW->writeTableGeometry(&geometry))
                return false;
        }
    return true;
}

bool dx_iface::writeObjectsRemainingRecords(const char*& objectWritePhase) {
        objectWritePhase = "proxy records";
        std::unordered_set<std::uint32_t> rawProxyHandles;
        if (!writeObjectsProxyAndAcdsRecords(
                objectWritePhase, rawProxyHandles))
            return false;
        objectWritePhase = "MATERIAL records";
        for (const std::uint32_t handle : m_extensionMaterialHandles) {
            std::size_t matches = 0u;
            for (DRW_Material& material : cData->materials) {
                if (material.handle != handle)
                    continue;
                ++matches;
                if (!dxfW->writeMaterial(&material))
                    return false;
            }
            if (matches != 1u) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "DXF-origin MATERIAL records";
        for (const std::uint32_t handle : m_dxfMaterialHandles) {
            if(!writeDxfMaterialSource(handle)) {
                dxfW->writeRawDxfObject(nullptr);return false;
            }
        }
        objectWritePhase = "evaluation graph records";
        // The bounded typed EvaluationGraph writer is independently usable
        // for ordinary DXF input. AC1027 DataStorage closures stay on their
        // stricter proxy-graph gate until ACSH field serialization is complete.
        if (cData->dataStorageSections.empty()
            && m_acdsDxfHistoryObjects.empty()
            && m_acdsTypedHistoryObjects.empty()) {
            for (DRW_EvaluationGraph& graph : cData->evaluationGraphs) {
                if (!dxfW->writeEvaluationGraph(
                        &graph, "ACAD_EVALUATION_GRAPH")) {
                    return false;
                }
            }
        }
        objectWritePhase = "dynamic-block object records";
        if (m_dxfDynamicReplayPrepared) {
            std::unordered_set<std::uint32_t>
                typedBlockRepresentationHandles;
            try {
                typedBlockRepresentationHandles.reserve(
                    m_extensionBlockRepresentationDataHandles.size());
                typedBlockRepresentationHandles.insert(
                    m_extensionBlockRepresentationDataHandles.begin(),
                    m_extensionBlockRepresentationDataHandles.end());
            } catch (...) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            for (DxfDynamicBlockReplaySource& source :
                 m_dxfDynamicBlockReplaySources) {
                if (source.hasBlockRepresentationModel
                    && typedBlockRepresentationHandles.count(
                        source.raw.handle) != 0u)
                    continue;
                if (!dxfW->writeRawDxfObject(&source.raw))
                    return false;
            }
        } else {
            for (DRW_DynamicBlockObject& object : cData->dynamicBlockObjects) {
                if (!dxfW->writeDynamicBlockObject(&object)) {
                    DRW_DBG("dynamic-block writer rejected record="
                            + object.m_recordName + " handle="
                            + std::to_string(object.handle) + " kind="
                            + std::to_string(static_cast<int>(object.m_kind)));
                    return false;
                }
            }
        }
        objectWritePhase = "block representation data records";
        for (const std::uint32_t handle :
             m_extensionBlockRepresentationDataHandles) {
            std::size_t matches = 0u;
            for (DRW_BlockRepresentationData& object :
                 cData->blockRepresentationData) {
                if (object.handle != handle)
                    continue;
                ++matches;
                if (!dxfW->writeBlockRepresentationData(&object))
                    return false;
            }
            if (matches != 1u) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        objectWritePhase = "sort-entity tables and data links";
        for (DRW_SortEntsTable& table : m_sortEmissionTables) {
            if (!dxfW->writeSortEntsTable(&table))
                return false;
        }
        for (DRW_DataLink& dataLink : cData->dataLinks) {
            if (!dxfW->writeDataLink(&dataLink))
                return false;
        }
        objectWritePhase = "FIELD and FIELDLIST records";
        std::unordered_set<std::uint32_t> tableFieldHandles;
        if (!writeObjectsFieldAndTableContentRecords(
                objectWritePhase, tableFieldHandles))
            return false;
        objectWritePhase = "associative records";
        if (m_dxfAssociativeReplayPrepared) {
            for (DxfAssociativeReplaySource& source :
                 m_dxfAssociativeReplaySources) {
                if (!dxfW->writeRawDxfObject(&source.raw))
                    return false;
            }
        }
        std::unordered_set<std::uint32_t> associativeHandles;
        if (!m_dxfAssociativeReplayPrepared) {
        for (const std::uint32_t handle : m_extensionAssociativeHandles) {
            if (!associativeHandles.insert(handle).second) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            std::size_t matches = 0u;
            DRW_AssociativeObject* object = nullptr;
            for (DRW_AssociativeObject& candidate :
                 cData->dwgAssociativeObjects) {
                if (candidate.handle != handle)
                    continue;
                ++matches;
                object = &candidate;
            }
            if (cData->sourceFormat != dx_source_format::DWG
                || matches != 1u || object == nullptr) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            bool written = false;
            if (object->m_recordName == "ACDBASSOCNETWORK") {
                DRW_AssociativeObject* networkOutput = object;
                if (m_selectedDwgAssociativeSource == cData
                    && handle == m_selectedDwgAssociativeRootHandle) {
                    if (!hasUnchangedSelectedDwgAssociativeNetworks()) {
                        dxfW->writeRawDxfObject(nullptr);
                        return false;
                    }
                    networkOutput = &m_selectedDwgAssociativeRootOutput;
                }
                written = dxfW->writeAssociativeNetwork(networkOutput);
            }
            else if (object->m_recordName
                     == "ACDBASSOC2DCONSTRAINTGROUP")
                written = dxfW->writeAssociativeConstraintGroup(object);
            else if (object->m_recordName == "ACDBASSOCVARIABLE")
                written = dxfW->writeAssociativeVariable(object);
            else if (object->m_recordName
                         == "ACDBASSOCDIMDEPENDENCYBODY"
                     || object->m_recordName
                         == "ASSOCDIMDEPENDENCYBODY")
                written = dxfW->writeAssociativeDependencyBody(object);
            else if (object->m_recordName == "ACDBASSOCDEPENDENCY"
                     || object->m_recordName == "ACDBASSOCGEOMDEPENDENCY"
                     || object->m_recordName
                         == "ACDBASSOCVALUEDEPENDENCY")
                written = dxfW->writeAssociativeDependency(object);
            if (!written) {
                DRW_DBG("DXF OBJECTS associative writer failed: record=");
                DRW_DBG(object->m_recordName.c_str());
                DRW_DBG(" handle=");
                DRW_DBG(object->handle);
                DRW_DBG("\n");
                return false;
            }
        }
        }
        objectWritePhase = "SECTIONMANAGER/SECTIONSETTINGS records";
        for (DRW_Section& section : cData->sectionRecords) {
            const char* recordName = section.m_kind == DRW_Section::Manager
                ? "SECTIONMANAGER" : "SECTIONSETTINGS";
            if (!dxfW->writeSection(&section, recordName))
                return false;
        }
        objectWritePhase = "DWG DIMASSOC records";
        const auto currentDimensionAssociationBegin =
            cData->dwgDimensionAssociations.lower_bound(
                {cData->importGeneration, 0u});
        const bool hasCurrentDimensionAssociations =
            currentDimensionAssociationBegin
                != cData->dwgDimensionAssociations.end()
            && currentDimensionAssociationBegin->first.first
                == cData->importGeneration;
        if (cData->dimensionAssociationCaptureFailed) {
            dxfW->writeRawDxfObject(nullptr);
            return false;
        }
        if (hasCurrentDimensionAssociations) {
            if (cData->sourceFormat != dx_source_format::DWG
                || !cData->dwgReadOutcome.attempted
                || cData->importGeneration == 0u
                || dxfW->getVersion() != cData->sourceVersion) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
            try {
                std::unordered_map<std::uint32_t, DRW::ETYPE> entityTypes;
                std::size_t entityCount = 0u;
                const auto countEntities = [&entityCount](
                        const dx_ifaceBlock* block) {
                    if (block == nullptr)
                        return true;
                    if (block->ent.size()
                        > DRW::kMaxDxfTypedTableRecords - entityCount)
                        return false;
                    entityCount += block->ent.size();
                    return true;
                };
                if (!countEntities(cData->mBlock)) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
                for (const dx_ifaceBlock* block : cData->blocks) {
                    if (!countEntities(block)) {
                        dxfW->writeRawDxfObject(nullptr);
                        return false;
                    }
                }
                entityTypes.reserve(entityCount);
                const auto indexEntities = [&entityTypes](
                        const dx_ifaceBlock* block) {
                    if (block == nullptr)
                        return true;
                    for (const DRW_Entity* entity : block->ent) {
                        if (entity == nullptr || entity->handle == 0u
                            || entity->handle == DRW::NoHandle
                            || !entityTypes.emplace(
                                entity->handle, entity->eType).second)
                            return false;
                    }
                    return true;
                };
                if (!indexEntities(cData->mBlock)) {
                    dxfW->writeRawDxfObject(nullptr);
                    return false;
                }
                for (const dx_ifaceBlock* block : cData->blocks) {
                    if (!indexEntities(block)) {
                        dxfW->writeRawDxfObject(nullptr);
                        return false;
                    }
                }
                const auto isAssociativeAnnotationEntityType =
                    [](DRW::ETYPE type) {
                    switch (type) {
                    case DRW::DIMENSION:
                    case DRW::DIMALIGNED:
                    case DRW::DIMLINEAR:
                    case DRW::DIMRADIAL:
                    case DRW::DIMDIAMETRIC:
                    case DRW::DIMANGULAR:
                    case DRW::DIMANGULAR3P:
                    case DRW::DIMORDINATE:
                    case DRW::DIMARC:
                    // Autodesk describes AcDbDimAssoc as updating a
                    // dimension or leader; physical DWGs also bind it to
                    // AcDbMLeader targets.
                    case DRW::LEADER:
                    case DRW::MLEADER:
                        return true;
                    default:
                        return false;
                    }
                };
                for (auto item = currentDimensionAssociationBegin;
                     item != cData->dwgDimensionAssociations.end()
                         && item->first.first == cData->importGeneration;
                     ++item) {
                    const std::uint32_t sourceHandle = item->first.second;
                    const DRW_DimensionAssociation& source = item->second;
                    const dx_data::StandardDwgFrameKey frameKey{
                        cData->importGeneration, sourceHandle};
                    const auto rawFrame = cData->m_opaqueDwgSourceFrames.find(
                        frameKey);
                    const auto dimension = entityTypes.find(
                        source.m_dimensionHandle);
                    if (item->first.first != cData->importGeneration
                        || source.handle != sourceHandle
                        || cData->m_opaqueDwgSourceFrameIdentities.count(
                               frameKey) != 1u
                        || rawFrame == cData->m_opaqueDwgSourceFrames.end()
                        || dimension == entityTypes.end()
                        || !isAssociativeAnnotationEntityType(
                               dimension->second)) {
                        dxfW->writeRawDxfObject(nullptr);
                        return false;
                    }
                    const auto hasEmittedDictionaryTarget = [this](
                            std::uint32_t handle) {
                        if (handle == 0u || handle == DRW::NoHandle)
                            return true;
                        const std::uint32_t emitted =
                            dxfW->remapHandle(handle);
                        return emitted != 0u && emitted != DRW::NoHandle
                            && dxfW->dxfWriteRecordHandleCount(emitted) == 1u
                            && dxfW->dxfWriteRecordHasIdentity(
                                emitted, "DICTIONARY", "OBJECTS");
                    };
                    if (!hasEmittedDictionaryTarget(
                            static_cast<std::uint32_t>(source.parentHandle))
                        || source.reactorCount() < 0
                        || static_cast<std::size_t>(source.reactorCount())
                            != source.reactorHandles.size()
                        || !hasEmittedDictionaryTarget(source.xDictHandle)) {
                        dxfW->writeRawDxfObject(nullptr);
                        return false;
                    }
                    std::unordered_set<std::uint32_t> reactorHandles;
                    reactorHandles.reserve(source.reactorHandles.size());
                    for (const std::uint32_t reactor :
                         source.reactorHandles) {
                        if (!reactorHandles.insert(reactor).second
                            || reactor == 0u || reactor == DRW::NoHandle
                            || !hasEmittedDictionaryTarget(reactor)) {
                            dxfW->writeRawDxfObject(nullptr);
                            return false;
                        }
                    }
                    const auto hasEntityTarget = [&entityTypes](
                            std::uint32_t handle) {
                        return handle != 0u && handle != DRW::NoHandle
                            && entityTypes.count(handle) == 1u;
                    };
                    for (const DRW_DimensionAssociationOsnapRef& ref :
                         source.m_osnapRefs) {
                        if (ref.m_objectHandles.empty()) {
                            if (!hasEntityTarget(ref.m_objectHandle)) {
                                dxfW->writeRawDxfObject(nullptr);
                                return false;
                            }
                        } else {
                            for (const std::uint32_t handle :
                                 ref.m_objectHandles) {
                                if (!hasEntityTarget(handle)) {
                                    dxfW->writeRawDxfObject(nullptr);
                                    return false;
                                }
                            }
                        }
                        if (ref.m_hasIntersectionObjectHandle
                            && !hasEntityTarget(
                                ref.m_intersectionObjectHandle)) {
                            dxfW->writeRawDxfObject(nullptr);
                            return false;
                        }
                    }

                    DRW_DimensionAssociation output = source;
                    if (!dxfW->writeDimensionAssociation(&output)) {
                        std::cerr << "DIMASSOC writer refusal handle="
                                  << sourceHandle << " dimension="
                                  << source.m_dimensionHandle << " eType="
                                  << static_cast<int>(dimension->second)
                                  << " refs=" << source.m_osnapRefs.size()
                                  << '\n';
                        dxfW->writeRawDxfObject(nullptr);
                        return false;
                    }
                    const std::uint32_t emittedHandle =
                        dxfW->remapHandle(sourceHandle);
                    if (emittedHandle == 0u
                        || emittedHandle == DRW::NoHandle
                        || dxfW->dxfWriteRecordHandleCount(emittedHandle) != 1u
                        || !dxfW->dxfWriteRecordHasIdentity(
                            emittedHandle, "DIMASSOC", "OBJECTS")
                        || !recordOpaqueDwgOutputQualification(sourceHandle)) {
                        std::cerr << "DIMASSOC output identity refusal source="
                                  << sourceHandle << " emitted="
                                  << emittedHandle << " handleCount="
                                  << dxfW->dxfWriteRecordHandleCount(
                                         emittedHandle)
                                  << " identity="
                                  << dxfW->dxfWriteRecordHasIdentity(
                                         emittedHandle, "DIMASSOC", "OBJECTS")
                                  << '\n';
                        dxfW->writeRawDxfObject(nullptr);
                        return false;
                    }
                }
            } catch (...) {
                dxfW->writeRawDxfObject(nullptr);
                return false;
            }
        }
        return true;
}

void dx_iface::writeObjects() {
        // dwgRW also invokes this interface callback.  This implementation
        // emits DXF object records only; during DWG writes dxfW is
        // intentionally null because the DWG writer owns its object stream.
        if (dxfW == nullptr)
            return;

        const char* objectWritePhase = "source snapshot validation";
        bool objectWriteCompleted = false;
        struct ObjectWriteDiagnostic {
            const char*& phase;
            bool& completed;
            dxfRW* writer;
            ~ObjectWriteDiagnostic() {
                if (!completed) {
                    // DRW_Interface::writeObjects() has no return value. A
                    // bare return from this callback must therefore latch a
                    // failure on dxfRW, or the enclosing OBJECTS transaction
                    // can commit a truncated section. A null raw object is
                    // the writer's established failure signal.
                    writer->writeRawDxfObject(nullptr);
                    std::cerr << "DXF OBJECTS callback aborted in "
                              << phase << '\n';
                }
            }
        } objectWriteDiagnostic{objectWritePhase, objectWriteCompleted, dxfW};

        if (!hasUnchangedDwgIdBufferOutputSources()) return;
        for (auto& selected : m_dwgIdBufferState.outputs)
            if (!dxfW->writeRawDxfObject(&selected.object)) return;

        if (!hasUnchangedAcdsDxfHistorySources()) {
            objectWritePhase = "ACDS history source snapshot";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (!hasUnchangedDxfMaterialSources()) {
            objectWritePhase = "DXF MATERIAL source snapshot";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (!hasUnchangedDxfAssociativeGeometrySources()
            || !hasUnchangedDxfAssociativeValueSources()) {
            objectWritePhase = "DXF associative source snapshots";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (!hasUnchangedExtensionDictionaryOwnerSources()) {
            objectWritePhase = "extension dictionary owner snapshots";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (!hasUnchangedDwgGeoDataGraphs()) {
            objectWritePhase = "DWG GEODATA source snapshots";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (cData->sourceFormat == dx_source_format::DWG
            && !m_extensionDbColorHandles.empty()
            && !hasUnchangedDwgDbColorEedDependencies(*cData)) {
            objectWritePhase = "DWG DBCOLOR EED source snapshots";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (cData->sourceFormat == dx_source_format::DXF
            && !cData->hasUnchangedDxfDbColorRawObjects()) {
            objectWritePhase = "DXF DBCOLOR raw source snapshots";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (!hasUnchangedDynamicBlockOutputProfile()) {
            objectWritePhase = "dynamic-block source snapshots";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (!hasUnchangedExtensionMaterialSources()) {
            objectWritePhase = "extension MATERIAL source snapshots";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (!hasUnchangedDxfDictionaryVars() || !hasUnchangedDxfScales()) {
            objectWritePhase = "DXF DICTIONARYVAR/SCALE source snapshots";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (!hasUnchangedDwgDictionaryVars() || !hasUnchangedDwgScales()) {
            objectWritePhase = "DWG DICTIONARYVAR/SCALE source snapshots";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (!hasUnchangedDwgLayoutOutputSources()
            || !hasUnchangedDwgPlotSettingsSources()) {
            objectWritePhase = "DWG LAYOUT/PLOTSETTINGS source snapshots";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (!hasUnchangedVerifiedSourceObservations(*cData)) {
            objectWritePhase = "verified source observation snapshots";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        if (!hasUnchangedDxfMLineStyles()
            || !hasUnchangedDxfMLineConsumers()) {
            objectWritePhase = "DXF MLINE source snapshots";
            dxfW->writeRawDxfObject(nullptr);
            return;
        }
        objectWritePhase = "ACDS history records";
        for (auto& record : m_acdsDxfHistoryObjects) {
            if (!dxfW->writeRawDxfObject(&record)) return;
        }

        std::uint32_t layoutDictionaryHandle = 0;
        if (cData->hasNamedObjectDictionary) {
            for (const DRW_Dictionary::Entry& entry :
                 cData->namedObjectDictionary.m_entries) {
                std::string key = entry.m_name;
                for (char& character : key) {
                    if (character >= 'a' && character <= 'z')
                        character = static_cast<char>(character - 'a' + 'A');
                }
                if (key == "ACAD_LAYOUT") {
                    layoutDictionaryHandle = entry.m_handle;
                    break;
                }
            }
        }
        std::unordered_set<std::uint32_t> emittedDictionaryHandles;
        if (!writeObjectsDictionaryRecords(objectWritePhase, layoutDictionaryHandle,
                emittedDictionaryHandles))
            return;
        if (!writeObjectsStyleRecords(objectWritePhase, layoutDictionaryHandle,
                emittedDictionaryHandles))
            return;
        if (!writeObjectsRemainingRecords(objectWritePhase))
            return;
        objectWriteCompleted = true;
    }
