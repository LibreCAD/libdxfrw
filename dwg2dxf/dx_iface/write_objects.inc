#include "../dx_iface.h"

namespace {
bool rejectObjectOutput(dxfRW& writer) {
    // Latch failure for the enclosing OBJECTS transaction.
    writer.writeRawDxfObject(nullptr);
    return false;
}

template<typename Record>
struct OutputRecordMatch {
    Record* unique = nullptr;
    std::size_t count = 0;
};

// Some families validate all source identities before invoking the writer.
// Preserve the count as well as uniqueness to distinguish absent raw records
// from ambiguous ones, including in MLINESTYLE diagnostics.
template<typename Records>
auto matchOutputRecord(Records& records, std::uint32_t handle, std::string_view family = {}) {
    OutputRecordMatch<typename Records::value_type> match;
    for (auto& record : records) {
        if (record.handle != handle
            || (!family.empty() && !asciiIdentifierEquals(record.name, family)))
            continue;
        ++match.count;
        match.unique = match.count == 1u ? &record : nullptr;
    }
    return match;
}

// These writers replay in source order and check cardinality after emission.
// A codec refusal takes precedence over a subsequent identity mismatch.
template<typename Handles, typename Records, typename Write>
bool writeSelectedObjects(dxfRW& writer, const Handles& handles, Records& records,
                          Write write, std::unordered_set<std::uint32_t>* emitted = nullptr) {
    for (const std::uint32_t handle : handles) {
        std::size_t matches = 0;
        for (auto& record : records) {
            if (record.handle != handle)
                continue;
            ++matches;
            if (!write(record))
                return false;
        }
        if (matches != 1u || (emitted && !emitted->insert(handle).second))
            return rejectObjectOutput(writer);
    }
    return true;
}

template<typename Plan>
bool writeRawObjectPlan(dxfRW& writer, Plan& plan) {
    return plan.stringOverrides.empty()
        ? writer.writeRawDxfObject(&plan.output)
        : writer.writeRawDxfObjectWithStringOverrides(&plan.output, plan.stringOverrides);
}
} // namespace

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
        auto* selected = matchOutputRecord(cData->dictionaries, m_pointCloudClassicDictionaryHandle).unique;
        if (!selected || !dxfW->writeDictionary(selected))
            return false;
    }
    const auto writePointCloudObjects = [this](const auto& handles, DRW_PointCloudDef::Kind kind) {
        for (const auto handle : handles) {
            auto* object = matchOutputRecord(cData->pointCloudDefinitions, handle).unique;
            if (!object || object->m_kind != kind || !dxfW->writePointCloudDef(object))
                return rejectObjectOutput(*dxfW);
        }
        return true;
    };
    objectWritePhase = "POINTCLOUDDEFINITION/POINTCLOUDDEFREACTOR";
    if (!writePointCloudObjects(m_pointCloudClassicDefinitionHandles, DRW_PointCloudDef::Definition)
        || !writePointCloudObjects(m_pointCloudClassicReactorHandles, DRW_PointCloudDef::Reactor))
        return false;
    objectWritePhase = "POINTCLOUDDEFINITIONEX/REACTOREX";
    if (!writePointCloudObjects(m_pointCloudExDefinitionHandles, DRW_PointCloudDef::DefinitionEx)
        || !writePointCloudObjects(m_pointCloudExReactorHandles, DRW_PointCloudDef::ReactorEx))
        return false;
    std::unordered_set<std::uint32_t> dictionaryWithDefaultHandles;
    std::unordered_set<std::uint32_t> placeholderHandles;
    objectWritePhase = "dictionary-with-default records";
    if (!hasUnchangedLegacyPlot())
        return rejectObjectOutput(*dxfW);
    for (const auto handle : m_extensionDictionaryWithDefaultHandles) {
        const auto raw = matchOutputRecord(cData->rawDictionaryWithDefaults, handle);
        auto* typed = matchOutputRecord(cData->dictionaryWithDefaults, handle).unique;
        if (!dictionaryWithDefaultHandles.insert(handle).second || !typed
            || !cData->hasSingleSuccessfulDictionaryDefaultImport())
            return rejectObjectOutput(*dxfW);
        if (cData->sourceFormat == dx_source_format::DWG) {
            if (raw.count != 0u) return false;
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
        } else {
            const bool project = m_dxfLayerMaterialState.defaultPlotSourceActive
                && handle == m_dxfLayerMaterialState.defaultPlotDictionarySource;
            if (!raw.unique || !(project ? dxfW->writeDictionaryWithDefault(typed)
                                         : dxfW->writeRawDxfObject(raw.unique)))
                return rejectObjectOutput(*dxfW);
        }
    }
    for (const auto handle : m_extensionPlaceholderHandles) {
        const auto raw = matchOutputRecord(cData->rawPlaceholders, handle);
        const auto typed = matchOutputRecord(cData->placeholders, handle);
        if (!placeholderHandles.insert(handle).second
            || !cData->hasSingleSuccessfulDictionaryDefaultImport())
            return rejectObjectOutput(*dxfW);
        if (cData->sourceFormat == dx_source_format::DWG) {
            if (raw.count != 0u || !typed.unique || !dxfW->writeAcDbPlaceholder(typed.unique))
                return false;
        } else if (!raw.unique || typed.count != 0u) {
            return rejectObjectOutput(*dxfW);
        } else if (m_dxfLayerMaterialState.legacyPlotCrossVersion) {
            DRW_AcDbPlaceholder projected;
            projected.handle = raw.unique->handle;
            projected.parentHandle = raw.unique->parentHandle;
            if (!dxfW->writeAcDbPlaceholder(&projected))
                return false;
        } else if (!dxfW->writeRawDxfObject(raw.unique)) {
            return rejectObjectOutput(*dxfW);
        }
    }
    return true;
}

bool dx_iface::writeObjectsScalarAndStyleRecords(const char*& objectWritePhase) {
    std::unordered_set<std::uint32_t> dictionaryVarHandles;
    objectWritePhase = "DICTIONARYVAR records";
    for (std::uint32_t handle : m_extensionDictionaryVarHandles) {
        const auto raw = matchOutputRecord(cData->rawNamedResourceObjects, handle, "DICTIONARYVAR");
        const auto typed = matchOutputRecord(cData->dictionaryVars, handle);
        if (!dictionaryVarHandles.insert(handle).second)
            return rejectObjectOutput(*dxfW);
        if (cData->sourceFormat == dx_source_format::DWG) {
            const auto frozen = m_dwgDictionaryVarOutputSources.find(handle);
            if (raw.count != 0u || !typed.unique
                || frozen == m_dwgDictionaryVarOutputSources.end()
                || !hasUnchangedDwgDictionaryVars()
                || !dxfW->writeDictionaryVar(&frozen->second.model))
                return false;
        } else if (m_dxfDictionaryVars.count(handle) != 0u) {
            if (!hasUnchangedDxfDictionaryVars()) return false;
            if (!writeRawObjectPlan(*dxfW, m_dxfDictionaryVars.at(handle)))
                return false;
        } else if (!raw.unique || !typed.unique || !dxfW->writeRawDxfObject(raw.unique)) {
            return rejectObjectOutput(*dxfW);
        }
    }
    objectWritePhase = "SCALE records";
    std::unordered_set<std::uint32_t> scaleHandles;
    for (std::uint32_t handle : m_extensionScaleHandles) {
        if (cData->sourceFormat == dx_source_format::DXF) {
            const auto source = m_dxfScales.find(handle);
            if (source == m_dxfScales.end())
                return rejectObjectOutput(*dxfW);
            if (!writeRawObjectPlan(*dxfW, source->second))
                return false;
            continue;
        }
        const auto raw = matchOutputRecord(cData->rawNamedResourceObjects, handle, "SCALE");
        const auto typed = matchOutputRecord(cData->scales, handle);
        if (!scaleHandles.insert(handle).second)
            return rejectObjectOutput(*dxfW);
        if (cData->sourceFormat == dx_source_format::DWG) {
            const auto frozen = m_dwgScaleOutputSources.find(handle);
            if (raw.count != 0u || !typed.unique
                || frozen == m_dwgScaleOutputSources.end()
                || !hasUnchangedDwgScales()
                || !dxfW->writeScale(&frozen->second.model))
                return false;
        } else if (!raw.unique || !typed.unique || !dxfW->writeRawDxfObject(raw.unique)) {
            return rejectObjectOutput(*dxfW);
        }
    }
    std::unordered_set<std::uint32_t> mlineStyleHandles;
    objectWritePhase = "MLINESTYLE records";
    for (std::uint32_t handle : m_extensionMLineStyleHandles) {
        if (cData->sourceFormat == dx_source_format::DXF) {
            const auto source = m_dxfMLineStyles.find(handle);
            if (source == m_dxfMLineStyles.end())
                return rejectObjectOutput(*dxfW);
            if (!writeRawObjectPlan(*dxfW, source->second))
                return false;
            continue;
        }
        const auto raw = matchOutputRecord(cData->rawNamedResourceObjects, handle, "MLINESTYLE");
        const auto typed = matchOutputRecord(cData->mLineStyles, handle);
        if (!mlineStyleHandles.insert(handle).second) {
            DRW_DBG("DXF MLINESTYLE output has duplicate selected handle ");
            DRW_DBG(handle);
            DRW_DBG("\n");
            return rejectObjectOutput(*dxfW);
        }
        if (cData->sourceFormat == dx_source_format::DWG) {
            if (raw.count != 0u || !typed.unique) {
                DRW_DBG("DXF MLINESTYLE source binding mismatch handle/raw/typed=");
                DRW_DBG(handle); DRW_DBG("/"); DRW_DBG(raw.count);
                DRW_DBG("/"); DRW_DBG(typed.count); DRW_DBG("\n");
                return false;
            }
            if (!cData->hasSingleSuccessfulNamedResourceImport()) {
                DRW_DBG("DXF MLINESTYLE has no unique successful named-resource import handle=");
                DRW_DBG(handle); DRW_DBG("\n");
                return false;
            }
            const auto frozen = m_dwgMLineStyleOutputSources.find(handle);
            DRW_MLineStyle frozenStyle;
            DRW_MLineStyle* outputStyle = typed.unique;
            if (frozen != m_dwgMLineStyleOutputSources.end()) {
                if (!hasUnchangedDwgMLineStyleOutputSources())
                    return false;
                frozenStyle = frozen->second.model;
                outputStyle = &frozenStyle;
            }
            if (!dxfW->writeMLineStyle(outputStyle)) {
                DRW_DBG("DXF MLINESTYLE writer rejected handle=");
                DRW_DBG(handle); DRW_DBG(" name=");
                DRW_DBG(typed.unique->name.c_str()); DRW_DBG("\n");
                return false;
            }
        } else if (!raw.unique || !typed.unique
            || !cData->hasSingleSuccessfulNamedResourceImport()
            || !dxfW->writeRawDxfObject(raw.unique)) {
            return rejectObjectOutput(*dxfW);
        }
    }
    std::unordered_set<std::uint32_t> mleaderStyleHandles;
    objectWritePhase = "MLEADERSTYLE records";
    for (std::uint32_t handle : m_extensionMLeaderStyleHandles) {
        const auto raw = matchOutputRecord(cData->rawNamedResourceObjects, handle, "MLEADERSTYLE");
        const auto typed = matchOutputRecord(cData->mLeaderStyles, handle);
        if (!mleaderStyleHandles.insert(handle).second)
            return rejectObjectOutput(*dxfW);
        if (cData->sourceFormat == dx_source_format::DWG) {
            if (raw.count != 0u || !typed.unique
                || !cData->hasSingleSuccessfulNamedResourceImport()
                || !dxfW->writeMLeaderStyle(typed.unique))
                return false;
        } else {
            const auto prepared = m_dxfMLeaderStyles.find(handle);
            auto* output = prepared == m_dxfMLeaderStyles.end() ? raw.unique : &prepared->second.output;
            if (!raw.unique || !typed.unique || !cData->hasSingleSuccessfulNamedResourceImport()
                || !dxfW->writeRawDxfObject(output))
                return rejectObjectOutput(*dxfW);
        }
    }
    return writeObjectsStyleFamilyRecords(objectWritePhase);
}

bool dx_iface::writeObjectsStyleFamilyRecords(const char*& objectWritePhase) {
    objectWritePhase = "VISUALSTYLE records";
    std::unordered_set<std::uint32_t> visualStyleHandles;
    for (std::uint32_t handle : m_extensionVisualStyleHandles) {
        if (cData->sourceFormat == dx_source_format::DWG) {
            const auto raw = matchOutputRecord(cData->rawVisualStyleObjects, handle);
            auto* typed = matchOutputRecord(cData->visualStyles, handle).unique;
            if (raw.count != 0u || !typed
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
                return rejectObjectOutput(*dxfW);
            }
        }
        if (!visualStyleHandles.insert(handle).second) {
            return rejectObjectOutput(*dxfW);
        }
    }
    objectWritePhase = "TABLESTYLE records";
    std::unordered_set<std::uint32_t> tableStyleHandles;
    for (std::uint32_t handle : m_extensionTableStyleHandles) {
        const auto raw = matchOutputRecord(cData->rawTableStyles, handle);
        auto* typedStyle = matchOutputRecord(cData->tableStyles, handle).unique;
        if (!tableStyleHandles.insert(handle).second)
            return rejectObjectOutput(*dxfW);
        if (cData->sourceFormat == dx_source_format::DWG) {
            const auto frozen = m_dwgTableStyleOutputSources.find(handle);
            if (raw.count != 0u || !typedStyle
                || (frozen != m_dwgTableStyleOutputSources.end()
                    ? !hasUnchangedDwgTableStyleOutputSources()
                        || !dxfW->writeTableStyle(
                            &frozen->second, cData->textStyles)
                    : !dxfW->writeTableStyle(
                        typedStyle, cData->textStyles)))
                return false;
        } else if (!raw.unique || !typedStyle || !writeTableStyleRaw(raw.unique, typedStyle)) {
            return rejectObjectOutput(*dxfW);
        }
    }
    objectWritePhase = "CELLSTYLEMAP records";
    std::unordered_set<std::uint32_t> cellStyleMapHandles;
    for (std::uint32_t handle : m_extensionCellStyleMapHandles) {
        if (!cellStyleMapHandles.insert(handle).second)
            return rejectObjectOutput(*dxfW);
        auto* cellStyleMap = matchOutputRecord(cData->cellStyleMaps, handle).unique;
        if (!cellStyleMap)
            return false;
        if (cData->sourceFormat == dx_source_format::DXF) {
            if (!writeCellStyleMapRaw(handle, cellStyleMap, dxfW->getVersion()))
                return rejectObjectOutput(*dxfW);
        } else if (cData->sourceFormat != dx_source_format::DWG
                   || !dxfW->writeCellStyleMap(cellStyleMap)) {
            return false;
        }
    }
    objectWritePhase = "detail-view style records";
    std::unordered_set<std::uint32_t> detailViewStyleHandles;
    for (std::uint32_t handle : m_extensionDetailViewStyleHandles) {
        const auto raw = matchOutputRecord(cData->rawDetailViewStyles, handle);
        auto* typed = matchOutputRecord(cData->detailViewStyles, handle).unique;
        const bool validImport = cData->hasSingleSuccessfulModelDocViewStyleImport();
        const bool dwg = cData->sourceFormat == dx_source_format::DWG;
        if ((!dwg && (cData->sourceFormat != dx_source_format::DXF || !raw.unique))
            || !detailViewStyleHandles.insert(handle).second
            || (dwg && raw.count != 0u) || !typed || !validImport
            || !writeDetailViewStyleRaw(dwg ? nullptr : raw.unique, typed))
            return rejectObjectOutput(*dxfW);
    }
    objectWritePhase = "section-view style records";
    std::unordered_set<std::uint32_t> sectionViewStyleHandles;
    for (std::uint32_t handle : m_extensionSectionViewStyleHandles) {
        const auto raw = matchOutputRecord(cData->rawSectionViewStyles, handle);
        auto* typed = matchOutputRecord(cData->sectionViewStyles, handle).unique;
        const bool dwg = cData->sourceFormat == dx_source_format::DWG;
        if ((!dwg && (cData->sourceFormat != dx_source_format::DXF || !raw.unique))
            || !sectionViewStyleHandles.insert(handle).second
            || (dwg && raw.count != 0u) || !typed
            || !cData->hasSingleSuccessfulModelDocViewStyleImport()
            || !writeSectionViewStyleRaw(dwg ? nullptr : raw.unique, typed))
            return rejectObjectOutput(*dxfW);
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
    const auto current = [this](auto& records, std::uint32_t handle) {
        const auto found = records.find({cData->importGeneration, handle});
        return found == records.end() ? nullptr : &found->second;
    };
    const auto writeFrame = [this, &objectWritePhase](std::uint32_t handle, auto* source,
                                                      auto write, bool qualify = true) {
        if (!source) {
            std::cerr << objectWritePhase << " output binding lost before emission\n";
        } else if (!(dxfW->*write)(source)) {
            std::cerr << objectWritePhase << " writer refused source handle " << handle << '\n';
        } else if (qualify && !recordOpaqueDwgOutputQualification(handle)) {
            std::cerr << objectWritePhase << " output frame qualification failed for handle " << handle << '\n';
        } else {
            return true;
        }
        return rejectObjectOutput(*dxfW);
    };
    objectWritePhase = "GEODATA";
    for (const auto handle : m_extensionGeoDataHandles) {
        if (!writeFrame(handle, current(cData->geoDataObjects, handle), &dxfRW::writeGeoData))
            return false;
    }
    objectWritePhase = "RASTERVARIABLES";
    for (const auto handle : m_extensionRasterVariablesHandles) {
        const bool dwg = cData->sourceFormat == dx_source_format::DWG;
        DRW_RasterVariables* variables = nullptr;
        if (dwg)
            variables = current(cData->dwgRasterVariables, handle);
        else if (cData->sourceFormat == dx_source_format::DXF)
            variables = current(cData->dxfRasterVariables, handle);
        if (!writeFrame(handle, variables, &dxfRW::writeRasterVariables, dwg))
            return false;
    }
    objectWritePhase = "DBCOLOR";
    for (const auto handle : m_extensionDbColorHandles) {
        if (cData->sourceFormat == dx_source_format::DWG) {
            auto* color = current(cData->dwgDbColorObjects, handle);
            if (!color || !dxfW->writeDbColor(color, "DBCOLOR")
                || !recordOpaqueDwgOutputQualification(handle))
                return rejectObjectOutput(*dxfW);
        } else if (cData->sourceFormat == dx_source_format::DXF) {
            auto* raw = current(cData->dxfDbColorRawObjects, handle);
            if (!raw || !cData->hasUnchangedDxfDbColorRawObjects()
                || raw->handle != handle || !dxfW->writeRawDxfObject(raw))
                return rejectObjectOutput(*dxfW);
        } else {
            return rejectObjectOutput(*dxfW);
        }
    }
    objectWritePhase = "WIPEOUTVARIABLES";
    for (const auto handle : m_extensionWipeoutVariablesHandles) {
        if (!writeFrame(handle, current(cData->dwgWipeoutVariables, handle), &dxfRW::writeWipeoutVariables))
            return false;
    }
    objectWritePhase = "SUNSTUDY";
    for (const std::uint32_t handle : m_extensionSunStudyHandles) {
        if (!hasUnchangedSunStudyOutputGraph())
            return rejectObjectOutput(*dxfW);
        auto found = std::find_if(cData->sunStudies.begin(), cData->sunStudies.end(),
            [handle](const DRW_SunStudy& study) { return study.handle == handle; });
        if (found == cData->sunStudies.end() || !dxfW->writeSunStudy(&*found)) {
            return rejectObjectOutput(*dxfW);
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
            return rejectObjectOutput(*dxfW);
        }
    }
    objectWritePhase = "render settings";
    if (!hasUnchangedDxfRenderPresetSources()) {
        return rejectObjectOutput(*dxfW);
    }
    if (cData->sourceFormat == dx_source_format::DWG) {
        if (!m_extensionRenderSettingsHandles.empty() && !writeDwgRenderSettings())
            return false;
    } else {
        std::unordered_set<std::uint32_t> renderSettingsHandles;
        if (!writeSelectedObjects(*dxfW, m_extensionRenderSettingsHandles, cData->rawRenderSettingsObjects,
                [this](auto& record) { return writeDxfRenderPreset(record); }, &renderSettingsHandles))
            return false;
    }
    objectWritePhase = "background objects";
    std::unordered_set<std::uint32_t> backgroundHandles;
    if (!writeSelectedObjects(*dxfW, dxfW->resolvedBackgroundHandles(), cData->rawBackgroundObjects,
            [this](auto& record) { return dxfW->writeRawDxfObject(&record); }, &backgroundHandles))
        return false;
    objectWritePhase = "sun objects";
    std::unordered_set<std::uint32_t> sunHandles;
    if (cData->sourceFormat == dx_source_format::DWG) {
        if (!writeSelectedObjects(*dxfW, dxfW->resolvedSunHandles(), cData->suns,
                [this](auto& sun) { return dxfW->writeSun(&sun); }, &sunHandles))
            return false;
    } else if (!writeSelectedObjects(*dxfW, dxfW->resolvedSunHandles(), cData->rawSunObjects,
                   [this](auto& raw) { return dxfW->writeRawDxfObject(&raw, raw.parentHandle); },
                   &sunHandles)) {
        return false;
    }
    return writeObjectsLayoutsAndXRecords(objectWritePhase, layoutDictionaryHandle, emittedDictionaryHandles);
}

bool dx_iface::writeObjectsLayoutsAndXRecords(const char*& objectWritePhase, std::uint32_t layoutDictionaryHandle,
        std::unordered_set<std::uint32_t>& emittedDictionaryHandles) {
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
        return rejectObjectOutput(*dxfW);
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
            return rejectObjectOutput(*dxfW);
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
    if (!writeSelectedObjects(*dxfW, m_spatialFilterHandlesToWrite, cData->spatialFilters,
            [this](auto& filter) { return dxfW->writeSpatialFilter(&filter); }, &spatialFilterHandles))
        return false;
    return writeObjectsScalarAndStyleRecords(objectWritePhase);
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
    if (!writeSelectedObjects(*dxfW, m_extensionMaterialHandles, cData->materials,
            [this](auto& material) { return dxfW->writeMaterial(&material); }))
        return false;
    objectWritePhase = "DXF-origin MATERIAL records";
    for (const std::uint32_t handle : m_dxfMaterialHandles) {
        if (!writeDxfMaterialSource(handle)) {
            return rejectObjectOutput(*dxfW);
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
            return rejectObjectOutput(*dxfW);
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
    if (!writeSelectedObjects(*dxfW, m_extensionBlockRepresentationDataHandles, cData->blockRepresentationData,
            [this](auto& object) { return dxfW->writeBlockRepresentationData(&object); }))
        return false;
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
                return rejectObjectOutput(*dxfW);
            }
            auto* object = matchOutputRecord(cData->dwgAssociativeObjects, handle).unique;
            if (cData->sourceFormat != dx_source_format::DWG || !object)
                return rejectObjectOutput(*dxfW);
            bool written = false;
            if (object->m_recordName == "ACDBASSOCNETWORK") {
                DRW_AssociativeObject* networkOutput = object;
                if (m_selectedDwgAssociativeSource == cData
                    && handle == m_selectedDwgAssociativeRootHandle) {
                    if (!hasUnchangedSelectedDwgAssociativeNetworks()) {
                        return rejectObjectOutput(*dxfW);
                    }
                    networkOutput = &m_selectedDwgAssociativeRootOutput;
                }
                written = dxfW->writeAssociativeNetwork(networkOutput);
            } else if (object->m_recordName == "ACDBASSOC2DCONSTRAINTGROUP")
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
    return writeObjectsDimensionAssociations();
}

namespace {
bool indexDimAssocEntities(const dx_data& data, std::unordered_map<std::uint32_t, DRW::ETYPE>& types) {
    const auto visit = [&data](auto inspect) {
        return inspect(data.mBlock) && std::all_of(data.blocks.begin(), data.blocks.end(), inspect);
    };
    std::size_t count = 0;
    if (!visit([&count](const dx_ifaceBlock* block) {
            if (!block) return true;
            if (block->ent.size() > DRW::kMaxDxfTypedTableRecords - count)
                return false;
            count += block->ent.size();
            return true;
        }))
        return false;
    types.reserve(count);
    return visit([&types](const dx_ifaceBlock* block) {
        if (!block) return true;
        for (const auto* entity : block->ent) {
            if (!entity || !entity->handle || entity->handle == DRW::NoHandle
                || !types.emplace(entity->handle, entity->eType).second)
                return false;
        }
        return true;
    });
}

bool isAssociativeAnnotationEntityType(DRW::ETYPE type) {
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
}
} // namespace

bool dx_iface::writeObjectsDimensionAssociations() {
    const auto first = cData->dwgDimensionAssociations.lower_bound({cData->importGeneration, 0u});
    if (cData->dimensionAssociationCaptureFailed)
        return rejectObjectOutput(*dxfW);
    if (first == cData->dwgDimensionAssociations.end() || first->first.first != cData->importGeneration)
        return true;
    if (cData->sourceFormat != dx_source_format::DWG || !cData->dwgReadOutcome.attempted
        || !cData->importGeneration || dxfW->getVersion() != cData->sourceVersion)
        return rejectObjectOutput(*dxfW);
    try {
        std::unordered_map<std::uint32_t, DRW::ETYPE> entityTypes;
        if (!indexDimAssocEntities(*cData, entityTypes))
            return rejectObjectOutput(*dxfW);
        const auto hasEmittedDictionaryTarget = [this](std::uint32_t handle) {
            if (handle == 0u || handle == DRW::NoHandle)
                return true;
            const auto emitted = dxfW->remapHandle(handle);
            return emitted != 0u && emitted != DRW::NoHandle
                && dxfW->dxfWriteRecordHandleCount(emitted) == 1u
                && dxfW->dxfWriteRecordHasIdentity(emitted, "DICTIONARY", "OBJECTS");
        };
        const auto hasEntityTarget = [&entityTypes](std::uint32_t handle) {
            return handle != 0u && handle != DRW::NoHandle && entityTypes.count(handle) == 1u;
        };
        for (auto item = first; item != cData->dwgDimensionAssociations.end()
             && item->first.first == cData->importGeneration; ++item) {
            const auto sourceHandle = item->first.second;
            const auto& source = item->second;
            const auto& frameKey = item->first;
            const auto dimension = entityTypes.find(source.m_dimensionHandle);
            if (source.handle != sourceHandle || cData->m_opaqueDwgSourceFrameIdentities.count(frameKey) != 1u
                || cData->m_opaqueDwgSourceFrames.find(frameKey) == cData->m_opaqueDwgSourceFrames.end()
                || dimension == entityTypes.end() || !isAssociativeAnnotationEntityType(dimension->second))
                return rejectObjectOutput(*dxfW);
            if (!hasEmittedDictionaryTarget(static_cast<std::uint32_t>(source.parentHandle))
                || source.reactorCount() < 0
                || static_cast<std::size_t>(source.reactorCount()) != source.reactorHandles.size()
                || !hasEmittedDictionaryTarget(source.xDictHandle))
                return rejectObjectOutput(*dxfW);
            std::unordered_set<std::uint32_t> reactorHandles;
            reactorHandles.reserve(source.reactorHandles.size());
            for (const auto reactor : source.reactorHandles) {
                if (!reactorHandles.insert(reactor).second || !reactor || reactor == DRW::NoHandle
                    || !hasEmittedDictionaryTarget(reactor))
                    return rejectObjectOutput(*dxfW);
            }
            for (const auto& ref : source.m_osnapRefs) {
                const bool bound = ref.m_objectHandles.empty()
                    ? hasEntityTarget(ref.m_objectHandle)
                    : std::all_of(ref.m_objectHandles.begin(), ref.m_objectHandles.end(), hasEntityTarget);
                if (!bound || (ref.m_hasIntersectionObjectHandle
                               && !hasEntityTarget(ref.m_intersectionObjectHandle)))
                    return rejectObjectOutput(*dxfW);
            }

            DRW_DimensionAssociation output = source;
            if (!dxfW->writeDimensionAssociation(&output)) {
                std::cerr << "DIMASSOC writer refusal handle="
                          << sourceHandle << " dimension="
                          << source.m_dimensionHandle << " eType="
                          << static_cast<int>(dimension->second)
                          << " refs=" << source.m_osnapRefs.size()
                          << '\n';
                return rejectObjectOutput(*dxfW);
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
                return rejectObjectOutput(*dxfW);
            }
        }
    } catch (...) {
        return rejectObjectOutput(*dxfW);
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
