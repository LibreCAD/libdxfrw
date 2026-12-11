
template<typename GraphContext>
bool dx_iface::validateExtensionGraphXRecordOutputReferences(GraphContext& graphContext) {
    auto& data = std::get<0>(graphContext);
    auto& reject = std::get<5>(graphContext);
    auto& examineEdge = std::get<6>(graphContext);
    auto& examineXRecordPayloadSlot = std::get<9>(graphContext);
    auto& visit = std::get<10>(graphContext);
    auto& hasParent = std::get<11>(graphContext);
    auto& sourceContainsEntityHandle = std::get<12>(graphContext);
    auto& preservedAseHierarchyIndexDanglingTargets = std::get<13>(graphContext);
    auto& preservedAseHierarchyIndexEntityTargets = std::get<14>(graphContext);
    auto& graphState = std::get<3>(graphContext);
    auto& selectedLayerStateScaleFramesChecked = std::get<15>(graphContext);
    auto& selectedLayerStateScaleFramesMatched = std::get<16>(graphContext);
    auto& sourceInventoryState = std::get<4>(graphContext);
    auto& blockDelimiterHandles = std::get<42>(graphState);
    auto& dictionaries = std::get<0>(graphState);
    auto& generatedDictionaryOwners = std::get<41>(graphState);
    auto& groupReferenceHandles = std::get<39>(graphState);
    auto& imageDefinitionOwners = std::get<40>(graphState);
    auto& layerHandles = std::get<45>(sourceInventoryState);
    auto& linetypeHandles = std::get<38>(graphState);
    auto& scales = std::get<15>(graphState);
    auto& selectedLayerStateScaleDictionaryHandle = std::get<69>(graphState);
    auto& selectedLayerStateScaleNodHandle = std::get<68>(graphState);
    auto& visitedDbColors = std::get<64>(graphState);
    auto& visitedDetailViewStyles = std::get<56>(graphState);
    auto& visitedDictionaries = std::get<44>(graphState);
    auto& visitedDictionaryVars = std::get<47>(graphState);
    auto& visitedMLeaderStyles = std::get<51>(graphState);
    auto& visitedMLineStyles = std::get<50>(graphState);
    auto& visitedMaterials = std::get<63>(graphState);
    auto& visitedRenderSettings = std::get<62>(graphState);
    auto& visitedScales = std::get<49>(graphState);
    auto& visitedSectionViewStyles = std::get<57>(graphState);
    auto& visitedTableStyles = std::get<53>(graphState);
    auto& visitedVisualStyles = std::get<52>(graphState);
    auto& visitedXRecords = std::get<46>(graphState);
    auto& xrecords = std::get<6>(graphState);
    for (std::uint32_t handle : m_extensionXRecordHandles) {
        const auto recordSource = xrecords.find(handle);
        if (recordSource == xrecords.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "extension XRECORD output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_XRecord* record = recordSource->second;
        if (!examineEdge())
            return false;
        if (!hasParent(record->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "XRECORD has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(record->parentHandle));
        const auto isHandleCode = [](int code) {
            return isDxfTranslatedHandleCode(code);
        };
        std::string unresolvedHandleTargetDetail;
        const auto validateHandleTarget =
            [this, &isHandleCode, &layerHandles, &linetypeHandles,
             &groupReferenceHandles,
             &imageDefinitionOwners,
             &generatedDictionaryOwners,
             &blockDelimiterHandles, &visitedDictionaries,
             &visitedXRecords, &visitedDictionaryVars,
             &visitedVisualStyles,
             &visitedTableStyles, &visitedDetailViewStyles,
             &visitedSectionViewStyles, &visitedScales,
             &visitedMLineStyles, &visitedMLeaderStyles,
             &visitedRenderSettings, &visitedMaterials,
             &dictionaries, &xrecords, &scales,
             &visitedDbColors, &visit,
             &selectedLayerStateScaleNodHandle,
             &selectedLayerStateScaleDictionaryHandle,
             &selectedLayerStateScaleFramesChecked,
             &selectedLayerStateScaleFramesMatched,
             &preservedAseHierarchyIndexEntityTargets,
             &sourceContainsEntityHandle,
             &unresolvedHandleTargetDetail,
             &preservedAseHierarchyIndexDanglingTargets, data, record](
                int code, std::uint64_t target) {
                if (!isHandleCode(code))
                    return true;
                if (target > std::numeric_limits<std::uint32_t>::max()) {
                    unresolvedHandleTargetDetail =
                        "target exceeds the 32-bit source handle range";
                    return false;
                }
                const std::uint32_t targetHandle =
                    static_cast<std::uint32_t>(target);
                const auto hasMatchedDictionaryFrame =
                    [data](const DRW_Dictionary& dictionary) {
                        const dx_data::StandardDwgFrameKey key{
                            data->importGeneration, dictionary.handle};
                        const auto frame =
                            data->m_standardDwgObjectFrames.find(key);
                        if (data->m_opaqueDwgSourceFrameIdentities.count(key)
                                != 1u
                            || frame
                                == data->m_standardDwgObjectFrames.end()
                            || frame->second.raw.m_objectType
                                != dwgObjType::DICTIONARY
                            || frame->second.raw.m_handle
                                != dictionary.handle
                            || frame->second.raw.m_version
                                != data->sourceVersion
                            || frame->second.raw.m_isEntity
                            || frame->second.raw.m_hasDataStorage
                            || !frame->second.payloadMatched
                            || !frame->second.typedBaseline
                            || frame->second.opaquePayload)
                            return false;
                        return standardDwgModelsEqual(
                            dictionary, *frame->second.typedBaseline,
                            data->sourceVersion,
                            dwgObjType::DICTIONARY);
                    };
                const auto hasMatchedXRecordFrame =
                    [data](const DRW_XRecord& xrecord) {
                        const dx_data::StandardDwgFrameKey key{
                            data->importGeneration, xrecord.handle};
                        const auto frame =
                            data->m_standardDwgObjectFrames.find(key);
                        if (data->m_opaqueDwgSourceFrameIdentities.count(key)
                                != 1u
                            || frame
                                == data->m_standardDwgObjectFrames.end()
                            || frame->second.raw.m_objectType
                                != dwgObjType::XRECORD
                            || frame->second.raw.m_handle != xrecord.handle
                            || frame->second.raw.m_version
                                != data->sourceVersion
                            || frame->second.raw.m_isEntity
                            || frame->second.raw.m_hasDataStorage
                            || !frame->second.payloadMatched
                            || !frame->second.typedBaseline
                            || frame->second.opaquePayload)
                            return false;
                        return standardDwgModelsEqual(
                            xrecord, *frame->second.typedBaseline,
                            data->sourceVersion, dwgObjType::XRECORD);
                    };
                const auto isSelectedLayerStateXRecord = [&]() {
                    if (data->sourceFormat != dx_source_format::DWG
                        || (data->sourceVersion != DRW::AC1024
                            && data->sourceVersion != DRW::AC1021)
                        || cData != data
                        || !m_dwgLayerStateOutputPrepared
                        || !m_dwgLayerStateOutputSource
                                .hasLayerStateRecord
                        || visitedXRecords.count(record->handle) == 0u)
                        return false;
                    const std::uint32_t rootHandle =
                        m_dwgLayerStateOutputSource
                            .layerStateRecord.handle;
                    std::uint32_t currentHandle = record->handle;
                    for (std::size_t depth = 0u;
                         depth <= dictionaries.size(); ++depth) {
                        if (currentHandle == rootHandle)
                            return hasMatchedXRecordFrame(
                                m_dwgLayerStateOutputSource
                                    .layerStateRecord);
                        const auto current = xrecords.find(currentHandle);
                        if (current == xrecords.end()
                            || !hasMatchedXRecordFrame(*current->second))
                            return false;
                        const auto owner = dictionaries.find(
                            current->second->parentHandle);
                        if (owner == dictionaries.end()
                            || !hasMatchedDictionaryFrame(*owner->second)
                            || std::count_if(
                                owner->second->m_entries.begin(),
                                owner->second->m_entries.end(),
                                [currentHandle](
                                        const DRW_Dictionary::Entry& entry) {
                                    return entry.m_handle == currentHandle;
                                }) != 1u)
                            return false;
                        const auto parentRecord = xrecords.find(
                            owner->second->parentHandle);
                        if (parentRecord == xrecords.end()
                            || parentRecord->second->xDictHandle
                                != owner->second->handle)
                            return false;
                        currentHandle = parentRecord->first;
                    }
                    return false;
                };
                const auto hasMatchedScaleFrame =
                    [data](const DRW_Scale& scale) {
                        const dx_data::StandardDwgFrameKey key{
                            data->importGeneration, scale.handle};
                        const auto frame =
                            data->m_opaqueDwgSourceFrames.find(key);
                        return data->m_opaqueDwgSourceFrameIdentities.count(
                                   key) == 1u
                            && frame
                                != data->m_opaqueDwgSourceFrames.end()
                            && frame->second.m_handle == scale.handle
                            && frame->second.m_version
                                == data->sourceVersion
                            && frame->second.m_recordName == "SCALE"
                            && frame->second.m_className == "AcDbScale"
                            && !frame->second.m_isEntity
                            && frame->second.m_rawBytes.size()
                                == frame->second.m_objectSize
                            && frame->second.m_bodyBitSize
                                <= static_cast<std::uint64_t>(
                                    frame->second.m_objectSize) * 8u;
                    };
                const auto admitSelectedLayerStateScaleReference = [&]() {
                    if (code != 330
                        || data->sourceFormat != dx_source_format::DWG
                        || data->sourceVersion != DRW::AC1024
                        || !m_dwgLayerStateOutputPrepared
                        || !isSelectedLayerStateXRecord())
                        return false;
                    const auto scale = scales.find(targetHandle);
                    if (scale == scales.end()
                        || !hasMatchedScaleFrame(*scale->second)
                        || !validateNamedObjectRootForExport(
                            *data, "ACAD_SCALELIST", true))
                        return false;
                    const std::uint32_t nodHandle =
                        data->namedObjectDictionary.handle;
                    const DRW_Dictionary::Entry* rootEntry = nullptr;
                    for (const DRW_Dictionary::Entry& entry :
                         data->namedObjectDictionary.m_entries) {
                        if (!asciiIdentifierEquals(
                                entry.m_name, "ACAD_SCALELIST"))
                            continue;
                        if (rootEntry != nullptr)
                            return false;
                        rootEntry = &entry;
                    }
                    const auto root = rootEntry == nullptr
                        ? dictionaries.end()
                        : dictionaries.find(rootEntry->m_handle);
                    if (rootEntry == nullptr
                        || rootEntry->m_handle
                            != scale->second->parentHandle
                        || root == dictionaries.end()
                        || root->second->parentHandle != nodHandle
                        || !root->second->hasCompleteDwgEntries())
                        return false;
                    if (!selectedLayerStateScaleFramesChecked) {
                        selectedLayerStateScaleFramesChecked = true;
                        selectedLayerStateScaleFramesMatched =
                            std::all_of(data->scales.begin(),
                                data->scales.end(),
                                [&hasMatchedScaleFrame](
                                        const DRW_Scale& candidate) {
                                    return hasMatchedScaleFrame(candidate);
                                });
                    }
                    if (!selectedLayerStateScaleFramesMatched)
                        return false;
                    selectedLayerStateScaleNodHandle = nodHandle;
                    selectedLayerStateScaleDictionaryHandle =
                        root->second->handle;
                    if (!visit(root->second->handle, true))
                        return false;
                    return visitedScales.count(targetHandle) != 0u;
                };
                const bool sourceBoundLayerStateLayerReference =
                    code == 330
                    && layerHandles.count(targetHandle) != 0u
                    && data->sourceFormat == dx_source_format::DWG
                    && (data->sourceVersion == DRW::AC1024
                        || data->sourceVersion == DRW::AC1021)
                    && cData == data
                    && m_dwgLayerStateOutputPrepared
                    && m_dwgLayerStateOutputSource.hasLayerStateRecord
                    && record->handle
                        == m_dwgLayerStateOutputSource.layerStateRecord.handle
                    && std::count(record->m_handleValues.begin(),
                        record->m_handleValues.end(),
                        std::make_pair(code, targetHandle)) == 1
                    && std::count(
                        m_dwgLayerStateOutputSource.layerStateRecord
                            .m_handleValues.begin(),
                        m_dwgLayerStateOutputSource.layerStateRecord
                            .m_handleValues.end(),
                        std::make_pair(code, targetHandle)) == 1;
                const bool sourceBoundLayerStateScaleReference =
                    code == 330 && scales.count(targetHandle) != 0u
                    && std::count(record->m_handleValues.begin(),
                        record->m_handleValues.end(),
                        std::make_pair(code, targetHandle)) == 1
                    && admitSelectedLayerStateScaleReference();
                const bool resolved = targetHandle == 0
                    || sourceBoundLayerStateLayerReference
                    || sourceBoundLayerStateScaleReference
                    // DXF XRECORD payloads preserve the original group
                    // code for object references. A group-330 soft pointer
                    // to an emitted LAYER and a group-331 soft pointer to
                    // an emitted LTYPE are valid after re-import without
                    // the DWG-only LayerStates receipt.
                    || (code == 330
                        && layerHandles.count(targetHandle) != 0u)
                    || (code == 331
                        && linetypeHandles.count(targetHandle) != 0u)
                    || linetypeHandles.count(targetHandle) != 0
                    || groupReferenceHandles.count(targetHandle) != 0
                    || imageDefinitionOwners.count(targetHandle) != 0
                    || generatedDictionaryOwners.count(targetHandle) != 0
                    || blockDelimiterHandles.count(targetHandle) != 0
                    || visitedDictionaries.count(targetHandle) != 0
                    || visitedXRecords.count(targetHandle) != 0
                    || visitedDictionaryVars.count(targetHandle) != 0
                    || visitedScales.count(targetHandle) != 0
                    || visitedMLineStyles.count(targetHandle) != 0
                    || visitedMLeaderStyles.count(targetHandle) != 0
                    || visitedVisualStyles.count(targetHandle) != 0
                    || visitedTableStyles.count(targetHandle) != 0
                    || visitedDetailViewStyles.count(targetHandle) != 0
                    || visitedSectionViewStyles.count(targetHandle) != 0
                    || visitedRenderSettings.count(targetHandle) != 0
                    || visitedMaterials.count(targetHandle) != 0
                    || visitedDbColors.count(targetHandle) != 0
                    || (data->sourceFormat == dx_source_format::DXF
                        && sourceContainsEntityHandle(targetHandle));
                if (resolved
                    || preservedAseHierarchyIndexEntityTargets.count(
                        targetHandle) != 0u
                    || preservedAseHierarchyIndexDanglingTargets.count(
                        targetHandle) != 0u)
                    return true;
                unresolvedHandleTargetDetail = "target="
                    + std::to_string(targetHandle);
                const auto opaque = data->m_opaqueDwgSourceFrames.find(
                    {data->importGeneration, targetHandle});
                if (opaque != data->m_opaqueDwgSourceFrames.end())
                    unresolvedHandleTargetDetail += " opaque-record="
                        + opaque->second.m_recordName + " class="
                        + opaque->second.m_className + " entity="
                        + (opaque->second.m_isEntity ? "true" : "false");
                return false;
            };
        const auto validateHandleValue =
            [&isHandleCode, &validateHandleTarget, &examineEdge,
             &examineXRecordPayloadSlot](
                const DRW_Variant& value) {
                if (!examineXRecordPayloadSlot())
                    return false;
                const int code = value.code();
                if (!isHandleCode(code))
                    return true;
                if (!examineEdge())
                    return false;
                std::uint64_t target = 0;
                if (value.type() == DRW_Variant::INTEGER) {
                    if (value.i_val() < 0)
                        return false;
                    target = static_cast<std::uint32_t>(value.i_val());
                } else if (value.type() == DRW_Variant::INTEGER64) {
                    if (value.i64_val() < 0)
                        return false;
                    target = static_cast<std::uint64_t>(value.i64_val());
                } else if (value.type() == DRW_Variant::STRING) {
                    const char* text = value.c_str();
                    if (text == nullptr || *text == '\0')
                        return false;
                    const char* end = text
                        + std::char_traits<char>::length(text);
                    const auto parsed = std::from_chars(text, end, target, 16);
                    if (parsed.ec != std::errc{} || parsed.ptr != end)
                        return false;
                } else {
                    return false;
                }
                return validateHandleTarget(code, target);
            };
        const auto describeHandleValue = [](const DRW_Variant& value) {
            if (value.type() == DRW_Variant::INTEGER)
                return std::to_string(value.i_val());
            if (value.type() == DRW_Variant::INTEGER64)
                return std::to_string(value.i64_val());
            if (value.type() == DRW_Variant::STRING) {
                const char* text = value.c_str();
                return text == nullptr ? std::string("<null>")
                                       : std::string(text);
            }
            return std::string("<non-handle-value>");
        };
        if (!record->m_dataEntries.empty()) {
            for (const DRW_Variant& value : record->m_dataEntries) {
                if (!validateHandleValue(value))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "XRECORD has an unresolved handle payload: handle="
                            + std::to_string(handle) + " code="
                            + std::to_string(value.code()) + " target="
                            + describeHandleValue(value) + " source="
                            + unresolvedHandleTargetDetail);
            }
        } else {
            for (const DRW_Variant& value : record->m_values) {
                if (!validateHandleValue(value))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "XRECORD has an unresolved handle payload: handle="
                            + std::to_string(handle) + " code="
                            + std::to_string(value.code()) + " target="
                            + describeHandleValue(value) + " source="
                            + unresolvedHandleTargetDetail);
            }
            for (const auto& value : record->m_handleValues) {
                // The compatibility handle view is a separate payload
                // representation and is independently inspected here.
                if (!examineXRecordPayloadSlot())
                    return false;
                if (!validateHandleTarget(value.first, value.second))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "XRECORD has an unresolved handle payload: handle="
                            + std::to_string(handle) + " code="
                            + std::to_string(value.first) + " target="
                            + std::to_string(value.second));
            }
        }
    }
    return true;
}

template<typename GraphContext>
bool dx_iface::validateExtensionGraphNamedRecordOwners(GraphContext& graphContext) {
    auto& reject = std::get<5>(graphContext);
    auto& examineEdge = std::get<6>(graphContext);
    auto& hasParent = std::get<11>(graphContext);
    auto& graphState = std::get<3>(graphContext);
    auto& detailViewStyles = std::get<26>(graphState);
    auto& dictionaryVars = std::get<13>(graphState);
    auto& mleaderStyles = std::get<19>(graphState);
    auto& mlineStyles = std::get<17>(graphState);
    auto& plotSettings = std::get<30>(graphState);
    auto& renderSettings = std::get<34>(graphState);
    auto& scales = std::get<15>(graphState);
    auto& sectionViewStyles = std::get<28>(graphState);
    auto& tableStyles = std::get<23>(graphState);
    auto& visualStyles = std::get<21>(graphState);
    for (std::uint32_t handle : m_extensionDictionaryVarHandles) {
        const auto source = dictionaryVars.find(handle);
        if (source == dictionaryVars.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DICTIONARYVAR output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_DictionaryVar* value = source->second;
        if (!examineEdge())
            return false;
        if (!hasParent(value->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DICTIONARYVAR has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(value->parentHandle));
    }
    for (std::uint32_t handle : m_extensionScaleHandles) {
        const auto source = scales.find(handle);
        if (source == scales.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "SCALE output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_Scale* value = source->second;
        if (!examineEdge())
            return false;
        if (!hasParent(value->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "SCALE has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(value->parentHandle));
    }
    for (std::uint32_t handle : m_extensionMLineStyleHandles) {
        const auto source = mlineStyles.find(handle);
        if (source == mlineStyles.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "MLINESTYLE output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_MLineStyle* style = source->second;
        if (!examineEdge())
            return false;
        if (!hasParent(style->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "MLINESTYLE has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(style->parentHandle));
    }
    for (std::uint32_t handle : m_extensionMLeaderStyleHandles) {
        const auto source = mleaderStyles.find(handle);
        if (source == mleaderStyles.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "MLEADERSTYLE output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_MLeaderStyle* style = source->second;
        if (!examineEdge())
            return false;
        if (!hasParent(style->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "MLEADERSTYLE has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(style->parentHandle));
    }
    for (std::uint32_t handle : m_extensionVisualStyleHandles) {
        const auto source = visualStyles.find(handle);
        if (source == visualStyles.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "VISUALSTYLE output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_VisualStyle* style = source->second;
        if (!examineEdge())
            return false;
        if (!hasParent(style->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "VISUALSTYLE has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(style->parentHandle));
    }
    for (std::uint32_t handle : m_extensionTableStyleHandles) {
        const auto source = tableStyles.find(handle);
        if (source == tableStyles.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "TABLESTYLE output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_TableStyle* style = source->second;
        if (!examineEdge())
            return false;
        if (!hasParent(style->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "TABLESTYLE has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(style->parentHandle));
    }
    for (std::uint32_t handle : m_extensionDetailViewStyleHandles) {
        const auto source = detailViewStyles.find(handle);
        if (source == detailViewStyles.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DETAILVIEWSTYLE output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_DetailViewStyle* style = source->second;
        if (!examineEdge())
            return false;
        if (!hasParent(style->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DETAILVIEWSTYLE has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(style->parentHandle));
    }
    for (std::uint32_t handle : m_extensionSectionViewStyleHandles) {
        const auto source = sectionViewStyles.find(handle);
        if (source == sectionViewStyles.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "SECTIONVIEWSTYLE output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_SectionViewStyle* style = source->second;
        if (!examineEdge())
            return false;
        if (!hasParent(style->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "SECTIONVIEWSTYLE has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(style->parentHandle));
    }
    for (std::uint32_t handle : m_extensionPlotSettingsHandles) {
        const auto source = plotSettings.find(handle);
        if (source == plotSettings.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "PLOTSETTINGS output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_PlotSettings* settings = source->second;
        if (!examineEdge())
            return false;
        if (!hasParent(settings->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "PLOTSETTINGS has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(settings->parentHandle));
    }
    for (std::uint32_t handle : m_extensionRenderSettingsHandles) {
        const auto source = renderSettings.find(handle);
        if (source == renderSettings.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "RENDERSETTINGS output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_RenderSettings* settings = source->second;
        if (!examineEdge())
            return false;
        if (!hasParent(settings->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "RENDERSETTINGS has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(settings->parentHandle));
    }
    return true;
}

template<typename GraphContext>
bool dx_iface::validateExtensionGraphRemainingOutputClosure(GraphContext& graphContext) {
    auto& data = std::get<0>(graphContext);
    auto& includeNamedObjectRoot = std::get<1>(graphContext);
    auto& inventoryFamily = std::get<2>(graphContext);
    auto& reject = std::get<5>(graphContext);
    auto& examineEdge = std::get<6>(graphContext);
    auto& examineSourceRecord = std::get<7>(graphContext);
    auto& hasParent = std::get<11>(graphContext);
    auto& graphState = std::get<3>(graphContext);
    auto& sourceInventoryState = std::get<4>(graphContext);
    auto& cellStyleMaps = std::get<25>(graphState);
    auto& dbColors = std::get<37>(graphState);
    auto& dictionaries = std::get<0>(graphState);
    auto& materials = std::get<7>(graphState);
    auto& selectedAcdsHistoryOwners = std::get<43>(sourceInventoryState);
    auto& sourceHandles = std::get<42>(sourceInventoryState);
    auto& tableStyleExtensionOwners = std::get<75>(graphState);
    auto& tableStyles = std::get<23>(graphState);
    auto& visitedCellStyleMaps = std::get<54>(graphState);
    auto& visitedDbColors = std::get<64>(graphState);
    auto& visitedMaterials = std::get<63>(graphState);
    auto& visitedTableStyles = std::get<53>(graphState);
    if (!validateExtensionGraphNamedRecordOwners(graphContext))
        return false;
    if (data->dataStorageSections.empty()) {
        inventoryFamily = "EvaluationGraph owner references";
        const auto hasEvaluationGraphOwner = [&hasParent, data](
                std::uint32_t parent) {
            return hasParent(parent)
                || isSelectedDynamicBlockEvaluationGraphOwner(
                    data, parent)
                || isSelectedAc1021InlineSabHistoryOwner(data, parent)
                || (data->hasNamedObjectDictionary
                    && data->namedObjectDictionary.handle != 0
                    && data->namedObjectDictionary.handle != DRW::NoHandle
                    && parent == data->namedObjectDictionary.handle);
        };
        for (const DRW_EvaluationGraph& graph : data->evaluationGraphs) {
            const bool selectedHistory = selectedAcdsHistoryOwners.count(graph.parentHandle) != 0u;
            const bool edgeBudgetAccepted = examineEdge();
            const bool graphOwnerAccepted = hasEvaluationGraphOwner(
                graph.parentHandle);
            if (!edgeBudgetAccepted
                || (!selectedHistory && !graphOwnerAccepted)) {
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "EvaluationGraph owner is unresolved or not representable");
            }
            for (const DRW_EvaluationGraphNode& node : graph.m_nodes) {
                const bool selectedInlineSabExpression =
                    isSelectedAc1021InlineSabHistoryOwner(
                        data, graph.parentHandle)
                    && !graph.m_nodes.empty()
                    && node.m_expressionHandle
                        == graph.m_nodes.front().m_expressionHandle;
                if (!examineEdge() || node.m_expressionHandle == 0
                    || node.m_expressionHandle == DRW::NoHandle
                    || (sourceHandles.count(node.m_expressionHandle) == 0
                        && !selectedInlineSabExpression))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "EvaluationGraph expression target is unresolved or not representable");
            }
        }
    }
    if (visitedCellStyleMaps.size() != cellStyleMaps.size())
        return reject(ExtensionGraphFailure::InvalidGraph,
            "one or more CELLSTYLEMAP records are outside the rooted TABLESTYLE extension-dictionary graph");

    if (includeNamedObjectRoot && visitedMaterials.size() != materials.size())
        return reject(ExtensionGraphFailure::InvalidGraph,
            "MATERIAL records are outside the rooted dictionary graph");
    if (data->sourceFormat == dx_source_format::DWG
        && includeNamedObjectRoot && !materials.empty()) {
        inventoryFamily = "ACAD_MATERIAL dictionary closure";
        const DRW_Dictionary::Entry* rootEntry = nullptr;
        std::size_t rootMatches = 0u;
        for (const DRW_Dictionary::Entry& entry :
             data->namedObjectDictionary.m_entries) {
            if (layoutSymbolKey(entry.m_name) != "ACAD_MATERIAL")
                continue;
            rootEntry = &entry;
            ++rootMatches;
        }
        if (rootMatches != 1u || rootEntry == nullptr
            || !validateNamedObjectRootForExport(
                *data, "ACAD_MATERIAL", true))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DWG MATERIAL requires one unique NOD-owned ACAD_MATERIAL dictionary");
        const auto dictionary = dictionaries.find(rootEntry->m_handle);
        if (dictionary == dictionaries.end()
            || dictionary->second->parentHandle
                != data->namedObjectDictionary.handle
            || !dictionary->second->hasCompleteDwgEntries()
            || dictionary->second->m_entries.size() != materials.size()
            || std::find(m_extensionDictionaryHandles.begin(),
                         m_extensionDictionaryHandles.end(),
                         rootEntry->m_handle)
                == m_extensionDictionaryHandles.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "ACAD_MATERIAL dictionary is incomplete, unowned, or does not cover every typed MATERIAL");
        if (data->sourceVersion == DRW::AC1027) {
            const auto source = data->m_standardDwgObjectFrames.find(
                {data->importGeneration, dictionary->second->handle});
            const char* dictionaryFailure = nullptr;
            if (source == data->m_standardDwgObjectFrames.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "AC1027 default MATERIAL dictionary source frame is missing");
            if (!source->second.payloadMatched
                || !source->second.sourceProfileBound)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "AC1027 default MATERIAL dictionary source frame is not bound");
            if (!dx_ac1027_material_wire::dictionary(source->second.raw,
                    *dictionary->second, data->namedObjectDictionary.handle,
                    &dictionaryFailure))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    std::string("AC1027 default MATERIAL dictionary profile mismatch: ")
                        + (dictionaryFailure == nullptr
                            ? "unknown reason" : dictionaryFailure));
        }
        std::unordered_set<std::uint32_t> materialTargets;
        std::unordered_set<std::string> materialNames;
        materialTargets.reserve(materials.size());
        materialNames.reserve(materials.size());
        for (const DRW_Dictionary::Entry& entry :
             dictionary->second->m_entries) {
            const auto material = materials.find(entry.m_handle);
            const std::string key = normalizedObjectName(entry.m_name);
            if (!examineEdge() || key.empty()
                || material == materials.end()
                || material->second->parentHandle
                    != dictionary->second->handle
                || normalizedObjectName(material->second->m_name) != key
                || !materialTargets.insert(entry.m_handle).second
                || !materialNames.insert(key).second
                || std::find(m_extensionMaterialHandles.begin(),
                             m_extensionMaterialHandles.end(),
                             entry.m_handle)
                    == m_extensionMaterialHandles.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "ACAD_MATERIAL entry does not uniquely bind a closed typed MATERIAL name and owner");
        }
        if ((data->sourceVersion == DRW::AC1027
                && (materials.size() != 3u
                    || materialNames != std::unordered_set<std::string>{"BYBLOCK", "BYLAYER", "GLOBAL"}))
            || materialTargets.size() != materials.size()
            || m_extensionMaterialHandles.size() != materials.size())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "ACAD_MATERIAL dictionary does not cover each typed MATERIAL exactly once");
    }
    if ((data->sourceFormat == dx_source_format::DWG
            && !dbColors.empty())
        || (data->sourceFormat == dx_source_format::DXF
            && !dbColors.empty())) {
        inventoryFamily = "ACAD_COLOR dictionary closure";
        if ((data->sourceFormat == dx_source_format::DWG
                && data->sourceVersion != DRW::AC1021)
            || dbColors.size() != 1u
            || !includeNamedObjectRoot
            || visitedDbColors.size() != dbColors.size()
            || (data->sourceFormat == dx_source_format::DWG
                && m_extensionDbColorHandles.size() != dbColors.size())
            || (data->sourceFormat == dx_source_format::DXF
                && m_extensionDbColorHandles.size() != dbColors.size()))
            return reject(ExtensionGraphFailure::InvalidGraph,
                data->sourceFormat == dx_source_format::DWG
                    ? "DBCOLOR remains outside the independent producer source profile; only the bounded one-record AC1021 profile is admitted"
                    : "DXF ACAD_COLOR graph is not a complete one-record rooted profile");
        const DRW_Dictionary::Entry* rootEntry = nullptr;
        std::size_t rootMatches = 0u;
        for (const DRW_Dictionary::Entry& entry :
             data->namedObjectDictionary.m_entries) {
            if (layoutSymbolKey(entry.m_name) != "ACAD_COLOR")
                continue;
            rootEntry = &entry;
            ++rootMatches;
        }
        if (rootMatches != 1u || rootEntry == nullptr
            || !validateNamedObjectRootForExport(
                *data, "ACAD_COLOR", true))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DBCOLOR requires one unique NOD-owned ACAD_COLOR dictionary");
        const auto dictionary = dictionaries.find(rootEntry->m_handle);
        if (dictionary == dictionaries.end()
            || dictionary->second->parentHandle
                != data->namedObjectDictionary.handle
            || !dictionary->second->hasCompleteDwgEntries()
            || dictionary->second->m_entries.size() != dbColors.size()
            || std::find(m_extensionDictionaryHandles.begin(),
                m_extensionDictionaryHandles.end(), rootEntry->m_handle)
                == m_extensionDictionaryHandles.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "ACAD_COLOR dictionary is incomplete or does not cover the selected DBCOLOR");
        std::unordered_set<std::uint32_t> colorTargets;
        for (const DRW_Dictionary::Entry& entry :
             dictionary->second->m_entries) {
            const auto color = dbColors.find(entry.m_handle);
            if (!examineEdge() || color == dbColors.end()
                || entry.m_name != color->second->bookName + "$"
                    + color->second->name
                || color->second->parentHandle != dictionary->second->handle
                || (data->sourceFormat == dx_source_format::DWG
                    ? color->second->reactorCount() != 1u
                    : !color->second->reactorHandles.empty()
                        && color->second->reactorHandles
                            != std::vector<std::uint32_t>{
                                dictionary->second->handle})
                || (data->sourceFormat == dx_source_format::DWG
                    && color->second->reactorHandles
                        != std::vector<std::uint32_t>{
                            dictionary->second->handle})
                || !colorTargets.insert(entry.m_handle).second
                || visitedDbColors.count(entry.m_handle) != 1u
                || (data->sourceFormat == dx_source_format::DWG
                    && std::find(m_extensionDbColorHandles.begin(),
                        m_extensionDbColorHandles.end(), entry.m_handle)
                        == m_extensionDbColorHandles.end())
                || (data->sourceFormat == dx_source_format::DXF
                    && std::find(m_extensionDbColorHandles.begin(),
                        m_extensionDbColorHandles.end(), entry.m_handle)
                        == m_extensionDbColorHandles.end()))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "ACAD_COLOR entry does not uniquely bind the book/name key to its owned DBCOLOR");
        }
        if (colorTargets.size() != dbColors.size())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "ACAD_COLOR dictionary does not cover every selected DBCOLOR");
    }
    inventoryFamily = "TABLECONTENT base-style ID references";
    std::unordered_map<std::uint32_t,
                       std::unordered_map<std::int32_t, std::size_t>>
        cellStyleIdCountsByTableStyle;
    for (const auto& item : cellStyleMaps) {
        if (!examineEdge())
            return false;
        const DRW_CellStyleMap& map = *item.second;
        if (visitedCellStyleMaps.count(map.handle) != 1u)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "TABLECONTENT style census encountered an unrooted CELLSTYLEMAP");
        const auto owners = tableStyleExtensionOwners.find(
            map.parentHandle);
        if (owners == tableStyleExtensionOwners.end()
            || owners->second.size() != 1u)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "CELLSTYLEMAP does not identify one TABLESTYLE owner for TABLECONTENT resolution");
        const std::uint32_t tableStyleHandle =
            owners->second.front()->handle;
        auto& styleIdCounts =
            cellStyleIdCountsByTableStyle[tableStyleHandle];
        for (const DRW_TableStyleCellStyle& style : map.m_cellStyles) {
            if (!examineEdge())
                return false;
            if (!tableContentStyleIdValid(data->sourceVersion,
                                          style.m_id))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "CELLSTYLEMAP contains a base-style ID outside the source version domain");
            ++styleIdCounts[style.m_id];
        }
    }

    const auto resolveTableContentStyleId = [data,
            &visitedTableStyles, &tableStyles,
            &cellStyleIdCountsByTableStyle, &examineEdge, &reject](
            std::uint32_t tableStyleHandle, std::int32_t styleId,
            bool standaloneTableContent) {
        if (!examineEdge())
            return false;
        if (!tableContentStyleIdValid(data->sourceVersion, styleId))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "TABLECONTENT base-style ID is outside the source version domain");
        if (styleId == 0)
            return true;
        const auto tableStyle = tableStyles.find(tableStyleHandle);
        if (tableStyleHandle == 0u || tableStyleHandle == DRW::NoHandle
            || tableStyle == tableStyles.end()
            || visitedTableStyles.count(tableStyleHandle) != 1u)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "TABLECONTENT base-style reference has no uniquely rooted TABLESTYLE");
        if (styleId < 101
            && !(standaloneTableContent && styleId == 4))
            return true;
        const auto tableStyleIds =
            cellStyleIdCountsByTableStyle.find(tableStyleHandle);
        if (tableStyleIds == cellStyleIdCountsByTableStyle.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "custom TABLECONTENT base-style ID has no CELLSTYLEMAP under its TABLESTYLE");
        const auto matches = tableStyleIds->second.find(styleId);
        if (matches == tableStyleIds->second.end()
            || matches->second != 1u)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "custom TABLECONTENT base-style ID is missing or ambiguous in its TABLESTYLE CELLSTYLEMAP");
        return true;
    };
    for (const DRW_Table& table : data->tables) {
        if (!table.m_hasSemanticContent
            || !table.m_semanticContentComplete)
            continue;
        if (!examineSourceRecord())
            return false;
        const bool hasStyleReference =
            table.m_tableStyleHandle != 0u
            || table.m_content.m_tableStyleHandle != 0u;
        if (table.m_tableStyleHandle != table.m_content.m_tableStyleHandle
            || (hasStyleReference
                && (table.m_tableStyleHandle == 0u
                    || table.m_tableStyleHandle == DRW::NoHandle)))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "TABLECONTENT and ACAD_TABLE disagree on the TABLESTYLE handle");
        for (const DRW_TableColumn& column : table.m_content.m_columns) {
            if (!resolveTableContentStyleId(
                    table.m_tableStyleHandle, column.m_styleId, false))
                return false;
        }
        for (const DRW_TableRow& row : table.m_content.m_rows) {
            if (!resolveTableContentStyleId(
                    table.m_tableStyleHandle, row.m_styleId, false))
                return false;
            for (const DRW_TableCell& cell : row.m_cells) {
                if (!resolveTableContentStyleId(
                        table.m_tableStyleHandle, cell.m_styleId, false))
                    return false;
            }
        }
    }
    for (const DRW_TableContentObject& content : data->tableContents) {
        const std::uint32_t tableStyleHandle =
            content.m_content.m_tableStyleHandle;
        for (const DRW_TableColumn& column :
             content.m_content.m_columns) {
            if (!resolveTableContentStyleId(
                    tableStyleHandle, column.m_styleId, true))
                return false;
        }
        for (const DRW_TableRow& row : content.m_content.m_rows) {
            if (!resolveTableContentStyleId(
                    tableStyleHandle, row.m_styleId, true))
                return false;
            for (const DRW_TableCell& cell : row.m_cells) {
                if (!resolveTableContentStyleId(
                        tableStyleHandle, cell.m_styleId, true))
                    return false;
            }
        }
    }
    m_extensionTableStyleBaseIds.clear();
    for (const auto& tableStyleItem : cellStyleIdCountsByTableStyle) {
        for (const auto& styleIdItem : tableStyleItem.second) {
            if (styleIdItem.second == 1u)
                m_extensionTableStyleBaseIds.emplace_back(
                    tableStyleItem.first, styleIdItem.first);
        }
    }
    return true;
}

template<typename GraphContext>
bool dx_iface::captureExtensionGraphOutputSources(GraphContext& graphContext) {
    auto& data = std::get<0>(graphContext);
    auto& reject = std::get<5>(graphContext);
    auto& graphState = std::get<3>(graphContext);
    auto& cellStyleMaps = std::get<25>(graphState);
    auto& detailViewStyles = std::get<26>(graphState);
    auto& dictionaries = std::get<0>(graphState);
    auto& dictionariesWithDefault = std::get<2>(graphState);
    auto& linetypeHandles = std::get<38>(graphState);
    auto& materials = std::get<7>(graphState);
    auto& placeholders = std::get<3>(graphState);
    auto& sectionViewStyles = std::get<28>(graphState);
    auto& tableStyles = std::get<23>(graphState);
    auto& xrecords = std::get<6>(graphState);
    if (!m_extensionMaterialHandles.empty()) {
        if (data->sourceFormat != dx_source_format::DWG
            || m_extensionMaterialHandles.size() > data->materials.size())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "selected DWG MATERIAL set is outside the source inventory");
        m_extensionMaterialSources.reserve(
            m_extensionMaterialHandles.size());
        for (const std::uint32_t handle : m_extensionMaterialHandles) {
            const auto material = materials.find(handle);
            std::size_t retainedBytes = 0u;
            if (material == materials.end()
                || !estimateMaterialTypedBytes(*material->second,
                                               retainedBytes)
                || m_extensionMaterialSourceBytes
                    > DRW::kMaxDxfBinaryPayloadBytes
                || retainedBytes > DRW::kMaxDxfBinaryPayloadBytes
                    - m_extensionMaterialSourceBytes)
                return reject(ExtensionGraphFailure::SourceRecordLimit,
                    "DWG MATERIAL source snapshot exceeds its bounded retention budget");
            m_extensionMaterialSourceBytes += retainedBytes;
            m_extensionMaterialSources.push_back(*material->second);
        }
        if (m_extensionMaterialSources.size()
            != m_extensionMaterialHandles.size())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DWG MATERIAL source snapshot is incomplete");
        std::unordered_set<std::uint32_t> materialDictionaryHandles;
        materialDictionaryHandles.reserve(
            2u * m_extensionMaterialSources.size());
        for (const DRW_Material& material :
             m_extensionMaterialSources) {
            if (material.parentHandle
                > (std::numeric_limits<std::uint32_t>::max)())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DWG MATERIAL dictionary owner exceeds the handle domain");
            for (const std::uint32_t dictionaryHandle : {
                     static_cast<std::uint32_t>(material.parentHandle),
                     material.xDictHandle}) {
                if (dictionaryHandle == 0u
                    || dictionaryHandle == DRW::NoHandle
                    || !materialDictionaryHandles.insert(
                        dictionaryHandle).second)
                    continue;
                const auto dictionary = dictionaries.find(
                    dictionaryHandle);
                std::size_t retainedBytes = 0u;
                std::size_t itemCount = 0u;
                if (dictionary == dictionaries.end()
                    || !dictionary->second->hasCompleteDwgEntries()
                    || !estimateDictionaryTypedBytes(
                        *dictionary->second, retainedBytes, itemCount)
                    || m_extensionMaterialSourceBytes
                        > DRW::kMaxDxfBinaryPayloadBytes
                    || retainedBytes
                        > DRW::kMaxDxfBinaryPayloadBytes
                            - m_extensionMaterialSourceBytes)
                    return reject(ExtensionGraphFailure::SourceRecordLimit,
                        "DWG MATERIAL owner dictionary snapshot is missing or exceeds its bounded retention budget");
                m_extensionMaterialSourceBytes += retainedBytes;
                m_extensionMaterialDictionaryHandles.push_back(
                    dictionaryHandle);
                m_extensionMaterialDictionaries.push_back(
                    *dictionary->second);
            }
        }
        m_extensionMaterialSourceOwner = data;
        m_extensionMaterialSourceVersion = data->sourceVersion;
        m_extensionMaterialSourceGeneration = data->importGeneration;
    }
    // Keep immutable source/output bindings only for independently
    // witnessed physical TABLESTYLE profiles. AC1018 and AC1021 are
    // limited to exact legacy Standard row profiles; AC1024 retains its
    // separately witnessed R24 gate.
    if (data->sourceFormat == dx_source_format::DWG
        && (data->sourceVersion == DRW::AC1018
            || data->sourceVersion == DRW::AC1021
            || data->sourceVersion == DRW::AC1024)
        && data->dwgReadOutcome.attempted
        && !m_extensionTableStyleHandles.empty()) {
        if (requiresAc1024AerialDwgTableStyleProof(*data)
            && !hasQualifiedAc1024AerialDwgTableStyle(*data))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "AC1024 TABLESTYLE requires the original source frames, class and STYLE target");
        try {
            const DRW_Dictionary::Entry* rootEntry = nullptr;
            std::size_t rootMatches = 0u;
            for (const DRW_Dictionary::Entry& entry :
                 data->namedObjectDictionary.m_entries) {
                if (layoutSymbolKey(entry.m_name)
                    != "ACAD_TABLESTYLE")
                    continue;
                rootEntry = &entry;
                ++rootMatches;
            }
            const auto dictionary = rootEntry != nullptr
                ? dictionaries.find(rootEntry->m_handle)
                : dictionaries.end();
            if (rootMatches == 1u && rootEntry != nullptr
                && dictionary != dictionaries.end()
                && dictionary->second->parentHandle
                    == data->namedObjectDictionary.handle
                && dictionary->second->hasCompleteDwgEntries()) {
                for (const std::uint32_t handle :
                     m_extensionTableStyleHandles) {
                    const auto frame =
                        data->m_opaqueDwgSourceFrames.find(
                            {data->importGeneration, handle});
                    const auto style = tableStyles.find(handle);
                    bool exactLegacyRows =
                        data->sourceVersion != DRW::AC1018;
                    if (data->sourceVersion == DRW::AC1018
                        && style != tableStyles.end()) {
                        const DRW_TableStyle& candidate =
                            *style->second;
                        const std::uint32_t legacyTextStyleHandle =
                            candidate.m_rowStyles.empty() ? 0u
                                : candidate.m_rowStyles.front()
                                    .m_textStyleHandle;
                        exactLegacyRows = candidate.m_name == "Standard"
                            && candidate.m_flowDirection == 0
                            && candidate.m_flags == 0
                            && candidate.m_horizontalCellMargin == 0.06
                            && candidate.m_verticalCellMargin == 0.06
                            && !candidate.m_titleSuppressed
                            && !candidate.m_headerSuppressed
                            && !candidate.m_r24PrefixPresent
                            && candidate.m_rowStyles.size() == 3u
                            && candidate.m_cellStyles.empty()
                            && !candidate.m_tableCellStyle.m_hasData
                            && candidate.m_tableCellStyle.m_id == 0
                            && candidate.m_tableCellStyle.m_styleClass == 0
                            && candidate.m_tableCellStyle.m_name.empty()
                            && candidate.m_tableCellStyle.m_borders.empty()
                            && legacyTextStyleHandle != 0u
                            && legacyTextStyleHandle != DRW::NoHandle
                            && std::count_if(
                                data->textStyles.begin(),
                                data->textStyles.end(),
                                [legacyTextStyleHandle](
                                        const DRW_Textstyle& textStyle) {
                                    return textStyle.handle
                                        == legacyTextStyleHandle;
                                }) == 1;
                        constexpr double rowHeights[]{
                            0.18, 0.25, 0.18};
                        constexpr int rowAlignments[]{2, 5, 5};
                        for (std::size_t rowIndex = 0u;
                             exactLegacyRows && rowIndex < 3u;
                             ++rowIndex) {
                            const DRW_TableStyleRowStyle& row =
                                candidate.m_rowStyles[rowIndex];
                            exactLegacyRows =
                                row.m_textStyleHandle
                                    == legacyTextStyleHandle
                                && row.m_textHeight
                                    == rowHeights[rowIndex]
                                && row.m_textAlignment
                                    == rowAlignments[rowIndex]
                                && row.m_textColor == 0
                                && row.m_textColorCmc.m_method == 0xC1u
                                && row.m_fillColor == 7
                                && row.m_fillColorCmc.m_method == 0xC3u
                                && !row.m_hasBackgroundColor
                                && row.m_valueDataType == 0
                                && row.m_valueUnitType == 0
                                && row.m_valueFormatString.empty()
                                && row.m_borders.size() == 6u;
                            for (std::size_t borderIndex = 0u;
                                 exactLegacyRows
                                    && borderIndex < row.m_borders.size();
                                 ++borderIndex) {
                                const DRW_TableStyleBorder& border =
                                    row.m_borders[borderIndex];
                                exactLegacyRows =
                                    border.m_edgeFlags
                                        == static_cast<int>(
                                            1u << borderIndex)
                                    && border.m_lineWeight == -2
                                    && border.m_visible == 1
                                    && border.m_color == 0
                                    && border.m_colorCmc.m_method == 0xC1u
                                    && border.m_propertyOverrideFlags == 0
                                    && border.m_borderType == 0
                                    && border.m_lineTypeHandle == 0u
                                    && border.m_doubleLineSpacing == 0.0;
                            }
                        }
                    }
                    if (data->sourceVersion == DRW::AC1021
                        && style != tableStyles.end()) {
                        const DRW_TableStyle& candidate =
                            *style->second;
                        const auto extension =
                            dictionaries.find(candidate.xDictHandle);
                        const DRW_CellStyleMap* witnessedMap = nullptr;
                        const auto mapIt = cellStyleMaps.find(0x3C3F7u);
                        const auto mapFrame =
                            data->m_opaqueDwgSourceFrames.find(
                                {data->importGeneration, 0x3C3F7u});
                        const dx_data::StandardDwgFrameKey mapFrameKey{
                            data->importGeneration, 0x3C3F7u};
                        const bool exactChildrenRoomGraph =
                            handle == 0x7Fu
                            && dictionary->second->handle == 0x7Eu
                            && candidate.xDictHandle == 0x162u
                            && extension != dictionaries.end()
                            && extension->second->parentHandle == handle
                            && extension->second->hasCompleteDwgEntries()
                            && extension->second->m_entries.size() == 1u
                            && mapIt != cellStyleMaps.end()
                            && mapIt->second->handle == 0x3C3F7u
                            && mapIt->second->parentHandle
                                == extension->second->handle
                            && mapIt->second->reactorHandles.size() == 1u
                            && mapIt->second->reactorHandles.front()
                                == extension->second->handle
                            && mapFrame
                                != data->m_opaqueDwgSourceFrames.end()
                            && mapFrame->second.m_handle == 0x3C3F7u
                            && mapFrame->second.m_version == DRW::AC1021
                            && mapFrame->second.m_isCustomClass
                            && mapFrame->second.m_typedPayloadValidated
                            && mapFrame->second.m_className
                                == "AcDbCellStyleMap"
                            && asciiIdentifierEquals(
                                mapFrame->second.m_recordName,
                                "CELLSTYLEMAP")
                            && data->m_opaqueDwgSourceFrameIdentities
                                .count(mapFrameKey) == 1u
                            && std::count_if(
                                data->textStyles.begin(),
                                data->textStyles.end(),
                                [](const DRW_Textstyle& textStyle) {
                                    return textStyle.handle == 0x11u;
                                }) == 1
                            && linetypeHandles.count(0x14u) == 1u
                            && std::count_if(
                                extension->second->m_entries.begin(),
                                extension->second->m_entries.end(),
                                [&mapIt](const DRW_Dictionary::Entry& entry) {
                                    return entry.m_name
                                            == "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP"
                                        && entry.m_handle
                                            == mapIt->second->handle;
                                }) == 1u
                            && mapIt->second->m_cellStyles.size() == 3u;
                        if (exactChildrenRoomGraph)
                            witnessedMap = mapIt->second;
                        bool exactChildrenRoomCells =
                            exactChildrenRoomGraph;
                        constexpr char cellNames[][8]{
                            "_TITLE", "_HEADER", "_DATA"};
                        constexpr int cellClasses[]{1, 1, 2};
                        constexpr int cellAlignments[]{5, 5, 2};
                        constexpr double cellHeights[]{6.0, 4.5, 4.5};
                        for (std::size_t cellIndex = 0u;
                             exactChildrenRoomCells
                                 && cellIndex < 3u; ++cellIndex) {
                            const DRW_TableStyleCellStyle& cell =
                                witnessedMap->m_cellStyles[cellIndex];
                            const DRW_TableStyleContentFormat& format =
                                cell.m_contentFormat;
                            exactChildrenRoomCells =
                                cell.m_id
                                    == static_cast<int>(cellIndex + 1u)
                                && cell.m_styleClass
                                    == cellClasses[cellIndex]
                                && cell.m_name == cellNames[cellIndex]
                                && cell.m_type == 5
                                && cell.m_hasData
                                && cell.m_propertyOverrideFlags == 0u
                                && cell.m_mergeFlags
                                    == (cellIndex == 0u ? 0x8000u : 0u)
                                && cell.m_backgroundColor == 256
                                && cell.m_backgroundColorCmc.m_method
                                    == 0xC8u
                                && cell.m_contentLayout == 1
                                && cell.m_marginOverrideFlags == 1u
                                && cell.m_verticalMargin == 1.5
                                && cell.m_horizontalMargin == 1.5
                                && cell.m_bottomMargin == 1.5
                                && cell.m_rightMargin == 1.5
                                && format.m_textStyleHandle == 0x11u
                                && format.m_textHeight
                                    == cellHeights[cellIndex]
                                && format.m_cellAlignment
                                    == cellAlignments[cellIndex]
                                && cell.m_borders.size() == 6u;
                            for (std::size_t borderIndex = 0u;
                                 exactChildrenRoomCells
                                     && borderIndex < 6u; ++borderIndex) {
                                const DRW_TableStyleBorder& border =
                                    cell.m_borders[borderIndex];
                                exactChildrenRoomCells =
                                    border.m_edgeFlags
                                        == static_cast<int>(
                                            1u << borderIndex)
                                    && border.m_propertyOverrideFlags == 0u
                                    && border.m_borderType == 1
                                    && border.m_lineWeight == -2
                                    && border.m_visible == 0
                                    && border.m_lineTypeHandle == 0x14u
                                    && border.m_doubleLineSpacing == 1.125;
                            }
                        }
                        const std::uint32_t legacyTextStyleHandle =
                            candidate.m_rowStyles.empty() ? 0u
                                : candidate.m_rowStyles.front()
                                    .m_textStyleHandle;
                        const auto defaultCmc = [](
                                const DRW_TableStyleCmcColor& cmc,
                                std::uint8_t method) {
                            return cmc.m_rgb == -1 && cmc.m_name.empty()
                                && cmc.m_bookName.empty()
                                && cmc.m_method == method
                                && cmc.m_flags == 0u
                                && cmc.m_reservedIndex == 0u;
                        };
                        const bool childRoomTableMargins =
                            exactChildrenRoomGraph
                            && candidate.m_horizontalCellMargin == 1.5
                            && candidate.m_verticalCellMargin == 1.5;
                        exactLegacyRows = candidate.m_name == "Standard"
                            && candidate.m_flowDirection == 0
                            && candidate.m_flags == 0
                            && (childRoomTableMargins
                                || (candidate.m_horizontalCellMargin == 0.06
                                    && candidate.m_verticalCellMargin == 0.06))
                            && !candidate.m_titleSuppressed
                            && !candidate.m_headerSuppressed
                            && !candidate.m_r24PrefixPresent
                            && candidate.m_rowStyles.size() == 3u
                            && candidate.m_cellStyles.empty()
                            && !candidate.m_tableCellStyle.m_hasData
                            && candidate.m_tableCellStyle.m_id == 0
                            && candidate.m_tableCellStyle.m_styleClass == 0
                            && candidate.m_tableCellStyle.m_name.empty()
                            && candidate.m_tableCellStyle.m_borders.empty()
                            && legacyTextStyleHandle != 0u
                            && legacyTextStyleHandle != DRW::NoHandle
                            && std::count_if(
                                data->textStyles.begin(),
                                data->textStyles.end(),
                                [legacyTextStyleHandle](
                                        const DRW_Textstyle& textStyle) {
                                    return textStyle.handle
                                        == legacyTextStyleHandle;
                                }) == 1;
                        constexpr double defaultRowHeights[]{
                            0.18, 0.25, 0.18};
                        constexpr double childRoomRowHeights[]{
                            4.5, 6.0, 4.5};
                        constexpr int rowAlignments[]{2, 5, 5};
                        for (std::size_t rowIndex = 0u;
                             exactLegacyRows && rowIndex < 3u;
                             ++rowIndex) {
                            const DRW_TableStyleRowStyle& row =
                                candidate.m_rowStyles[rowIndex];
                            const double expectedHeight =
                                exactChildrenRoomGraph
                                    ? childRoomRowHeights[rowIndex]
                                    : defaultRowHeights[rowIndex];
                            exactLegacyRows =
                                row.m_textStyleHandle
                                    == legacyTextStyleHandle
                                && row.m_textHeight
                                    == expectedHeight
                                && row.m_textAlignment
                                    == rowAlignments[rowIndex]
                                && row.m_textColor == 0
                                && defaultCmc(row.m_textColorCmc, 0xC1u)
                                && row.m_fillColor == 7
                                && defaultCmc(row.m_fillColorCmc, 0xC3u)
                                && !row.m_hasBackgroundColor
                                && row.m_valueDataType == 512
                                && row.m_valueUnitType == 0
                                && row.m_valueFormatString.empty()
                                && row.m_borders.size() == 6u;
                            for (std::size_t borderIndex = 0u;
                                 exactLegacyRows
                                    && borderIndex < row.m_borders.size();
                                 ++borderIndex) {
                                const DRW_TableStyleBorder& border =
                                    row.m_borders[borderIndex];
                                exactLegacyRows =
                                    border.m_edgeFlags
                                        == static_cast<int>(
                                            1u << borderIndex)
                                    && border.m_lineWeight == -2
                                    && border.m_visible == 1
                                    && border.m_color == 0
                                    && defaultCmc(
                                        border.m_colorCmc, 0xC1u)
                                    && border.m_propertyOverrideFlags == 0
                                    && border.m_borderType == 0
                                    && border.m_lineTypeHandle == 0u
                                    && border.m_doubleLineSpacing == 0.0;
                            }
                        }
                        exactLegacyRows = exactLegacyRows
                            && (!exactChildrenRoomGraph
                                || exactChildrenRoomCells);
                    }
                    if (frame == data->m_opaqueDwgSourceFrames.end()
                        || frame->second.m_handle != handle
                        || frame->second.m_version
                            != data->sourceVersion
                        || !frame->second.m_isCustomClass
                        || !frame->second.m_typedPayloadValidated
                        || frame->second.m_className != "AcDbTableStyle"
                        || !asciiIdentifierEquals(
                            frame->second.m_recordName, "TABLESTYLE")
                        || style == tableStyles.end()
                        || style->second->m_name != "Standard"
                        || style->second->parentHandle
                            != dictionary->second->handle
                        || (data->sourceVersion == DRW::AC1024
                            && !style->second->m_r24PrefixPresent)
                        || !exactLegacyRows)
                        continue;
                    const std::size_t keyMatches =
                        static_cast<std::size_t>(std::count_if(
                            dictionary->second->m_entries.begin(),
                            dictionary->second->m_entries.end(),
                            [handle](
                                const DRW_Dictionary::Entry& entry) {
                                return entry.m_handle == handle
                                    && entry.m_name == "Standard";
                            }));
                    if (keyMatches != 1u
                        || !m_dwgTableStyleOutputSources.emplace(
                            handle, *style->second).second) {
                        m_dwgTableStyleOutputSources.clear();
                        m_dwgTableStyleCellMapDictionarySources.clear();
                        m_dwgTableStyleCellMapSources.clear();
                        break;
                    }
                    if (data->sourceVersion == DRW::AC1021
                        && handle == 0x7Fu
                        && style->second->xDictHandle == 0x162u
                        && cellStyleMaps.count(0x3C3F7u) == 1u) {
                        const auto extension = dictionaries.find(
                            style->second->xDictHandle);
                        const auto map = cellStyleMaps.find(0x3C3F7u);
                        if (extension == dictionaries.end()
                            || map == cellStyleMaps.end()
                            || !m_dwgTableStyleCellMapDictionarySources
                                .emplace(extension->first,
                                    *extension->second).second
                            || !m_dwgTableStyleCellMapSources.emplace(
                                map->first, *map->second).second) {
                            m_dwgTableStyleOutputSources.clear();
                            m_dwgTableStyleCellMapDictionarySources.clear();
                            m_dwgTableStyleCellMapSources.clear();
                            break;
                        }
                    }
                }
                if (!m_dwgTableStyleOutputSources.empty()) {
                    m_dwgTableStyleDictionarySources.emplace(
                        dictionary->first, *dictionary->second);
                    m_dwgTableStyleNamedObjectDictionarySource =
                        data->namedObjectDictionary;
                    m_dwgTableStyleRootSourceCaptured = true;
                    m_dwgTableStyleOutputSourceOwner = data;
                    m_dwgTableStyleOutputSourceVersion =
                        data->sourceVersion;
                    m_dwgTableStyleOutputSourceGeneration =
                        data->importGeneration;
                }
            }
        } catch (...) {
            m_dwgTableStyleOutputSources.clear();
            m_dwgTableStyleDictionarySources.clear();
            m_dwgTableStyleCellMapDictionarySources.clear();
            m_dwgTableStyleCellMapSources.clear();
            m_dwgTableStyleNamedObjectDictionarySource =
                DRW_Dictionary{};
            m_dwgTableStyleRootSourceCaptured = false;
            m_dwgTableStyleOutputSourceOwner = nullptr;
            m_dwgTableStyleOutputSourceVersion = DRW::UNKNOWNV;
            m_dwgTableStyleOutputSourceGeneration = 0u;
        }
        if (requiresAc1024AerialDwgTableStyleProof(*data)
            && m_dwgTableStyleOutputSources.count(0x87u) != 1u)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "AC1024 TABLESTYLE source snapshot is incomplete");
    }
    captureDwgModelDocViewStyleGraphOutput(data, dictionaries, xrecords,
        detailViewStyles, sectionViewStyles);
    if (!captureDwgDictionaryDefaultGraphOutput(data,
            dictionariesWithDefault, placeholders, reject))
        return false;
    m_extensionDictionaryOwnerSourceOwner = data;
    m_extensionDictionaryOwnerSourceGeneration = data->importGeneration;
    if (!hasUnchangedExtensionDictionaryOwnerSources())
        return reject(ExtensionGraphFailure::InvalidGraph,
            "extension-dictionary owner inventory changed during graph preparation");
    return true;
}

template<typename SourceContainsEntityHandle, typename Reject>
bool dx_iface::validatePreservedAseHierarchyIndexProfiles(
        dx_data* data,
        const std::unordered_map<std::uint32_t, const DRW_XRecord*>& xrecords,
        const std::unordered_map<std::uint32_t, const DRW_Dictionary*>& dictionaries,
        const std::unordered_set<std::uint32_t>& sourceHandles,
        const std::unordered_set<std::uint32_t>& sourceEntityHandles,
        const std::unordered_set<std::uint32_t>& groupReferenceHandles,
        std::unordered_set<std::uint32_t>& preservedAseHierarchyIndexDanglingTargets,
        std::unordered_set<std::uint32_t>& preservedAseHierarchyIndexEntityTargets,
        SourceContainsEntityHandle&& sourceContainsEntityHandle,
        Reject&& reject) {
    std::size_t aseHierarchyIndexRecordCount = 0u;
    if ((data->sourceFormat == dx_source_format::DWG
            || data->sourceFormat == dx_source_format::DXF)
        && data->sourceVersion == DRW::AC1024
        && data->hasNamedObjectDictionary) {
        for (const std::uint32_t handle : m_extensionXRecordHandles) {
            const auto record = xrecords.find(handle);
            if (record == xrecords.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "selected XRECORD disappeared during ASE cache profile inspection");
            const auto owner = dictionaries.find(
                record->second->parentHandle);
            if (owner == dictionaries.end())
                continue;
            const std::size_t matchingEntries =
                static_cast<std::size_t>(std::count_if(
                    owner->second->m_entries.begin(),
                    owner->second->m_entries.end(),
                    [handle](const DRW_Dictionary::Entry& entry) {
                        return asciiIdentifierEquals(entry.m_name,
                                    "ASEBLOCKHIERARCHYINDEXRECORD")
                            && entry.m_handle == handle;
                    }));
            if (matchingEntries == 0u)
                continue;
            ++aseHierarchyIndexRecordCount;
            const DRW_XRecord& cache = *record->second;
            if (aseHierarchyIndexRecordCount != 1u
                || owner->second->parentHandle
                    != data->namedObjectDictionary.handle
                || owner->second->m_entries.size() != 1u
                || matchingEntries != 1u
                || cache.m_cloning != 1
                || !cache.m_values.empty()
                || cache.m_dataEntries.size() != 36u
                || cache.m_handleValues.size() != 36u)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "ASEBlockHierarchyIndexRecord is outside its single AC1024 NOD cache profile");
            std::unordered_set<std::uint32_t> targets;
            targets.reserve(cache.m_handleValues.size());
            for (std::size_t index = 0u;
                 index < cache.m_handleValues.size(); ++index) {
                const auto& reference = cache.m_handleValues[index];
                const std::uint32_t target = reference.second;
                const DRW_Variant& payload = cache.m_dataEntries[index];
                const bool payloadMatches = payload.code() == 330
                    && ((payload.type() == DRW_Variant::INTEGER
                            && payload.i_val() >= 0
                            && static_cast<std::uint32_t>(
                                payload.i_val()) == target)
                        || (payload.type() == DRW_Variant::INTEGER64
                            && payload.i64_val() >= 0
                            && static_cast<std::uint64_t>(
                                payload.i64_val()) == target));
                const std::pair<std::uint64_t, std::uint32_t> sourceKey{
                    data->importGeneration, target};
                const bool duplicateTarget =
                    !targets.insert(target).second;
                const bool targetHasSourceHandle =
                    sourceHandles.count(target) != 0u;
                const bool targetHasEntityHandle =
                    sourceEntityHandles.count(target) != 0u
                    || groupReferenceHandles.count(target) != 0u
                    || sourceContainsEntityHandle(target);
                const bool targetHasSourceFrame =
                    data->m_standardDwgObjectFrames.count(sourceKey) != 0u
                    || data->m_opaqueDwgSourceFrames.count(sourceKey) != 0u;
                if (reference.first != 330 || !payloadMatches
                    || target == 0u || target == DRW::NoHandle
                    || duplicateTarget || targetHasSourceHandle
                    || targetHasEntityHandle || targetHasSourceFrame) {
                    std::string detail =
                        "ASEBlockHierarchyIndexRecord target "
                        + std::to_string(target) + " at slot "
                        + std::to_string(index)
                        + " failed unresolved-reference checks (code="
                        + std::to_string(reference.first)
                        + ", payload="
                        + (payloadMatches ? "match" : "mismatch")
                        + ", duplicate="
                        + (duplicateTarget ? "yes" : "no")
                        + ", source-handle="
                        + (targetHasSourceHandle ? "yes" : "no")
                        + ", entity-handle="
                        + (targetHasEntityHandle ? "yes" : "no")
                        + ", source-frame="
                        + (targetHasSourceFrame ? "yes" : "no") + ")";
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        std::move(detail));
                }
            }
            preservedAseHierarchyIndexDanglingTargets.insert(
                targets.begin(), targets.end());
        }
    }
    std::size_t aseHierarchyIndexEntityRecordCount = 0u;
    if (data->sourceFormat == dx_source_format::DWG
        && data->sourceVersion == DRW::AC1021
        && data->hasNamedObjectDictionary) {
        for (const std::uint32_t handle : m_extensionXRecordHandles) {
            const auto record = xrecords.find(handle);
            if (record == xrecords.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "selected XRECORD disappeared during AC1021 ASE cache profile inspection");
            const auto owner = dictionaries.find(
                record->second->parentHandle);
            if (owner == dictionaries.end())
                continue;
            const std::size_t matchingEntries =
                static_cast<std::size_t>(std::count_if(
                    owner->second->m_entries.begin(),
                    owner->second->m_entries.end(),
                    [handle](const DRW_Dictionary::Entry& entry) {
                        return asciiIdentifierEquals(entry.m_name,
                                    "ASEBLOCKHIERARCHYINDEXRECORD")
                            && entry.m_handle == handle;
                    }));
            if (matchingEntries == 0u)
                continue;
            ++aseHierarchyIndexEntityRecordCount;
            ++aseHierarchyIndexRecordCount;
            const DRW_XRecord& cache = *record->second;
            const std::size_t matchingNodRoots =
                static_cast<std::size_t>(std::count_if(
                    data->namedObjectDictionary.m_entries.begin(),
                    data->namedObjectDictionary.m_entries.end(),
                    [&owner](const DRW_Dictionary::Entry& entry) {
                        return asciiIdentifierEquals(entry.m_name,
                                    "ASE_INDEX_DICTIONARY")
                            && entry.m_handle == owner->second->handle;
                    }));
            const std::size_t namedNodRoots =
                static_cast<std::size_t>(std::count_if(
                    data->namedObjectDictionary.m_entries.begin(),
                    data->namedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) {
                        return asciiIdentifierEquals(entry.m_name,
                                    "ASE_INDEX_DICTIONARY");
                    }));
            if (aseHierarchyIndexEntityRecordCount != 1u
                || owner->second->parentHandle
                    != data->namedObjectDictionary.handle
                || owner->second->m_entries.size() != 1u
                || matchingEntries != 1u
                || matchingNodRoots != 1u
                || namedNodRoots != 1u
                || cache.m_cloning != 1
                || !cache.m_values.empty()
                || cache.m_handleValues.size()
                    > dwgSafety::MaxOwnedObjectCount
                || cache.m_dataEntries.size()
                    != cache.m_handleValues.size()
                || data->mBlock == nullptr)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "ASEBlockHierarchyIndexRecord is outside the selected AC1021 model-space INSERT profile");
            std::unordered_map<std::uint32_t, bool> targetMatches;
            targetMatches.reserve(cache.m_handleValues.size());
            for (std::size_t index = 0u;
                 index < cache.m_handleValues.size(); ++index) {
                const auto& reference = cache.m_handleValues[index];
                const std::uint32_t target = reference.second;
                const DRW_Variant& payload = cache.m_dataEntries[index];
                const bool payloadMatches = payload.code() == 330
                    && ((payload.type() == DRW_Variant::INTEGER
                            && payload.i_val() >= 0
                            && static_cast<std::uint32_t>(
                                payload.i_val()) == target)
                        || (payload.type() == DRW_Variant::INTEGER64
                            && payload.i64_val() >= 0
                            && static_cast<std::uint64_t>(
                                payload.i64_val()) == target));
                const bool validTarget = target != 0u
                    && target != DRW::NoHandle;
                const bool duplicateTarget = validTarget
                    && targetMatches.find(target) != targetMatches.end();
                const bool uniqueTarget = validTarget
                    && !duplicateTarget
                    && targetMatches.emplace(target, false).second;
                if (reference.first != 330 || !payloadMatches
                    || !uniqueTarget) {
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "AC1021 ASEBlockHierarchyIndexRecord target "
                            + std::to_string(target) + " at slot "
                            + std::to_string(index)
                            + " is not one unique non-null reference (code="
                            + std::to_string(reference.first)
                            + ", payload="
                            + (payloadMatches ? "match" : "mismatch")
                            + ", target="
                            + (validTarget ? "valid" : "null-or-sentinel")
                            + ", duplicate="
                            + (duplicateTarget ? "yes" : "no") + ")");
                }
            }
            for (const DRW_Entity* entity : data->mBlock->ent) {
                if (entity == nullptr)
                    continue;
                const auto target = targetMatches.find(entity->handle);
                if (target == targetMatches.end())
                    continue;
                if (entity->eType != DRW::INSERT
                    || dynamic_cast<const DRW_Insert*>(entity) == nullptr
                    || target->second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "AC1021 ASEBlockHierarchyIndexRecord target "
                            + std::to_string(entity->handle)
                            + " is duplicated or is not a model-space INSERT");
                target->second = true;
            }
            for (const auto& target : targetMatches) {
                if (!target.second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "AC1021 ASEBlockHierarchyIndexRecord target "
                            + std::to_string(target.first)
                            + " is not present as a model-space INSERT");
            }
            for (const auto& target : targetMatches)
                preservedAseHierarchyIndexEntityTargets.insert(
                    target.first);
        }
    }
    if (aseHierarchyIndexRecordCount > 1u)
        return reject(ExtensionGraphFailure::InvalidGraph,
            "multiple ASEBlockHierarchyIndexRecord NOD cache profiles are selected");
    return true;
}

bool dx_iface::prepareExtensionObjectGraph(dx_data* data,
                                           bool includeNamedObjectRoot) {
    if (m_selectedDwgAssociativeSource != nullptr
        && (data != m_selectedDwgAssociativeSource
            || !hasUnchangedSelectedDwgAssociativeNetworks())) {
        m_extensionGraphFailure = ExtensionGraphFailure::InvalidGraph;
        m_extensionGraphFailureDetail =
            "selected associative root source/projection changed before graph planning";
        return false;
    }
    clearExtensionGraphOutputs();
    m_ac1027DefaultLayerInspected = false;
    m_ac1024DefaultLayersInspected = false;
    m_dwgRenderSettingsInspected = false;
    m_extensionGraphStats = {};
    m_extensionGraphFailure = ExtensionGraphFailure::None;
    m_extensionGraphFailureDetail.clear();
    std::string inventoryFamily = "extension graph";
    std::uint32_t activeGraphHandle = 0u;
    std::uint32_t activeGraphSourceHandle = 0u;
    const char* activeGraphPhase = "inventory";
    const auto reject = [this, &inventoryFamily, &activeGraphHandle,
                         &activeGraphSourceHandle, &activeGraphPhase](
            ExtensionGraphFailure reason = ExtensionGraphFailure::InvalidGraph,
            const std::string& detail = std::string()) {
        // No partial traversal result may leak into a later export attempt.
        clearExtensionGraphOutputs();
        if (m_extensionGraphFailure == ExtensionGraphFailure::None) {
            m_extensionGraphFailure = reason;
            if (!detail.empty()) {
                m_extensionGraphFailureDetail = detail;
            } else {
                m_extensionGraphFailureDetail = inventoryFamily;
                if (activeGraphHandle != 0u
                    && activeGraphHandle != DRW::NoHandle) {
                    m_extensionGraphFailureDetail += " at handle ";
                    m_extensionGraphFailureDetail +=
                        std::to_string(activeGraphHandle);
                    m_extensionGraphFailureDetail += " during ";
                    m_extensionGraphFailureDetail += activeGraphPhase;
                    if (activeGraphSourceHandle != 0u
                        && activeGraphSourceHandle != DRW::NoHandle) {
                        m_extensionGraphFailureDetail += " from handle ";
                        m_extensionGraphFailureDetail +=
                            std::to_string(activeGraphSourceHandle);
                    }
                }
            }
        }
        return false;
    };
    const auto examineEdge = [this, &reject]() {
        if (m_extensionGraphStats.examinedEdges >= m_extensionGraphLimits.maxEdges)
            return reject(ExtensionGraphFailure::EdgeLimit);
        ++m_extensionGraphStats.examinedEdges;
        return true;
    };
    const auto examineSourceRecord = [this, &reject]() {
        if (m_extensionGraphStats.sourceRecords >= m_extensionGraphLimits.maxSourceRecords)
            return reject(ExtensionGraphFailure::SourceRecordLimit);
        ++m_extensionGraphStats.sourceRecords;
        return true;
    };
    const auto preflightEdgeCandidateCount = [this, &reject](
            std::size_t candidateCount, const char* detail) {
        if (m_extensionGraphStats.examinedEdges
                > m_extensionGraphLimits.maxEdges
            || candidateCount > m_extensionGraphLimits.maxEdges
                - m_extensionGraphStats.examinedEdges)
            return reject(ExtensionGraphFailure::EdgeLimit, detail);
        return true;
    };
    const auto examineXRecordPayloadSlot = [this, &reject]() {
        if (m_extensionGraphStats.inspectedXRecordPayloadSlots
            >= m_extensionGraphLimits.maxXRecordPayloadSlots)
            return reject(ExtensionGraphFailure::XRecordPayloadLimit,
                "XRECORD payload-slot inspection limit");
        ++m_extensionGraphStats.inspectedXRecordPayloadSlots;
        return true;
    };
    if (data == nullptr)
        return reject();

    if (data->sourceFormat == dx_source_format::DWG
        && data->sourceVersion == DRW::AC1024) {
        std::uint32_t controlHandle = 0u;
        std::uint32_t dictionaryHandle = 0u;
        if (!data->getLayerTableControlExtensionDictionary(
                controlHandle, dictionaryHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "Layer TABLE control identity or LAYER membership is incomplete");
        if (dictionaryHandle != 0u
            && !hasCurrentDwgLayerControlSourceProof(*data))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "AC1024 LAYER_CONTROL XDictionary requires the current adapter-session source-frame proof");
    }

    if (data->sourceFormat == dx_source_format::DWG
        && data->importGeneration != 0u) {
        const auto color = data->dwgDbColorObjects.lower_bound(
            {data->importGeneration, 0u});
        if (color != data->dwgDbColorObjects.end()
            && color->first.first == data->importGeneration) {
            inventoryFamily = "DBCOLOR source/output qualification";
            if (!hasUnchangedDwgDbColorEedDependencies(*data))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DWG DBCOLOR source EED, APPID, or LAYER dependency is missing, ambiguous, or modified");
        }
    }
    if (data->sourceFormat == dx_source_format::DXF
        && data->dxfDbColorCaptureFailed)
        return reject(ExtensionGraphFailure::InvalidGraph,
            "DXF DBCOLOR typed source identity capture is incomplete");
    if (data->sourceFormat == dx_source_format::DXF
        && data->dxfDbColorRawCaptureFailed)
        return reject(ExtensionGraphFailure::InvalidGraph,
            "DXF DBCOLOR raw source identity capture is incomplete");
    if (data->sourceFormat == dx_source_format::DXF) {
        std::size_t typedRecords = 0u;
        std::size_t rawRecords = 0u;
        const auto typedBegin = data->dxfDbColorObjects.lower_bound(
            {data->importGeneration, 0u});
        for (auto typed = typedBegin;
             typed != data->dxfDbColorObjects.end()
                 && typed->first.first == data->importGeneration;
             ++typed) {
            ++typedRecords;
            const auto raw = data->dxfDbColorRawObjects.find(typed->first);
            if (typed->second.handle != typed->first.second
                || raw == data->dxfDbColorRawObjects.end()
                || raw->second.handle != typed->first.second
                || raw->second.parentHandle != typed->second.parentHandle
                || !asciiIdentifierEquals(raw->second.name, "DBCOLOR")
                || raw->second.m_version != data->sourceVersion)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DXF DBCOLOR typed identity lacks one matching raw source carrier");
        }
        const auto rawBegin = data->dxfDbColorRawObjects.lower_bound(
            {data->importGeneration, 0u});
        for (auto raw = rawBegin;
             raw != data->dxfDbColorRawObjects.end()
                 && raw->first.first == data->importGeneration;
             ++raw)
            ++rawRecords;
        if (typedRecords != rawRecords)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DXF DBCOLOR typed/raw source carrier census differs");
    }
    if (data->sourceFormat == dx_source_format::DXF
        && data->dxfRasterVariablesCaptureFailed)
        return reject(ExtensionGraphFailure::InvalidGraph,
            "DXF RASTERVARIABLES source identity capture is incomplete");

    std::uint64_t headerPlotStyleHandle = 0;
    bool hasHeaderPlotStyleHandle = false;
    if (!data->headerC.getDxfPlotStyleIdHandle(
            headerPlotStyleHandle, hasHeaderPlotStyleHandle))
        return reject(ExtensionGraphFailure::InvalidGraph,
            "HEADER $CEPSNID is malformed or ambiguous");
    const bool hasNonNullHeaderPlotStyle = hasHeaderPlotStyleHandle
        && headerPlotStyleHandle != 0;
    if (hasNonNullHeaderPlotStyle) {
        const auto dollarType = data->headerC.vars.find("$CEPSNTYPE");
        const auto bareType = data->headerC.vars.find("CEPSNTYPE");
        const auto type = dollarType != data->headerC.vars.end()
            ? dollarType : bareType;
        if (headerPlotStyleHandle
                > (std::numeric_limits<std::uint32_t>::max)()
            || (dollarType != data->headerC.vars.end()
                && bareType != data->headerC.vars.end())
            || type == data->headerC.vars.end() || type->second == nullptr
            || type->second->type() != DRW_Variant::INTEGER
            || type->second->content.i != 3)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "HEADER $CEPSNID requires a representable group-390 target and $CEPSNTYPE 3");
    }

    try {
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> dictionaries;
        std::unordered_map<std::uint32_t, const DRW_SortEntsTable*>
            sortEntsOutput;
        std::unordered_map<std::uint32_t, const DRW_Group*> groups;
        std::unordered_map<std::uint32_t,
                           const DRW_DictionaryWithDefault*>
            dictionariesWithDefault;
        std::unordered_map<std::uint32_t, const DRW_AcDbPlaceholder*>
            placeholders;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawDictionariesWithDefault;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawPlaceholders;
        std::unordered_map<std::uint32_t, const DRW_XRecord*> xrecords;
        std::unordered_map<std::uint32_t, const DRW_Material*> materials;
        std::unordered_map<std::uint32_t,
                           const DRW_UnderlayDefinition*>
            underlayDefinitions;
        std::unordered_map<std::uint32_t,
                           const DRW_AssociativeObject*> associativeRecords;
        std::unordered_map<std::uint32_t,
                           const DRW_DimensionAssociation*>
            dimensionAssociations;
        std::unordered_map<std::uint32_t,
                           const DRW_DynamicBlockObject*>
            dynamicBlockObjectsByHandle;
        std::unordered_map<std::uint32_t, const DRW_Entity*>
            associativeEntityTargets;
        std::unordered_map<std::uint32_t, const DRW_DictionaryVar*> dictionaryVars;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawDictionaryVars;
        std::unordered_map<std::uint32_t, const DRW_Scale*> scales;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawScales;
        std::unordered_map<std::uint32_t, const DRW_MLineStyle*> mlineStyles;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawMLineStyles;
        std::unordered_map<std::uint32_t, const DRW_MLeaderStyle*> mleaderStyles;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawMLeaderStyles;
        std::unordered_map<std::uint32_t, const DRW_VisualStyle*> visualStyles;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawVisualStyles;
        std::unordered_map<std::uint32_t, const DRW_TableStyle*> tableStyles;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawTableStyles;
        std::unordered_map<std::uint32_t, const DRW_CellStyleMap*>
            cellStyleMaps;
        std::unordered_map<std::uint32_t, const DRW_CellStyleMap*>
            cellStyleMapDxfBaselines;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawCellStyleMaps;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawCellStyleMapDxfBaselines;
        std::unordered_map<std::uint32_t, const DRW_DetailViewStyle*>
            detailViewStyles;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawDetailViewStyles;
        std::unordered_map<std::uint32_t, const DRW_SectionViewStyle*>
            sectionViewStyles;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*>
            rawSectionViewStyles;
        std::unordered_map<std::uint32_t, const DRW_PlotSettings*> plotSettings;
        std::unordered_map<std::uint32_t, const DRW_RasterVariables*>
            rasterVariables;
        std::unordered_map<std::uint32_t, const DRW_WipeoutVariables*>
            wipeoutVariables;
        std::unordered_map<std::uint32_t, const DRW_SunStudy*> sunStudies;
        std::unordered_map<std::uint32_t, const DRW_RenderSettings*> renderSettings;
        std::unordered_map<std::uint32_t, const DRW_RawDxfObject*> rawRenderSettings;
        std::unordered_map<std::uint32_t,
                           const DRW_BlockRepresentationData*>
            blockRepresentationData;
        std::unordered_map<std::uint32_t, const DRW_DbColor*> dbColors;
        std::unordered_set<std::uint32_t> sourceHandles;
        std::unordered_set<std::uint32_t> selectedAcdsHistoryOwners;
        std::unordered_set<std::uint32_t> sourceEntityHandles;
        std::unordered_set<std::uint32_t> layerHandles;
        std::unordered_set<std::uint32_t> linetypeHandles;
        std::unordered_set<std::uint32_t> groupReferenceHandles;
        std::unordered_map<std::uint32_t, const DRW_TableEntry*> imageDefinitionOwners;
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> generatedDictionaryOwners;
        std::map<dx_data::ImageDefinitionKey, dx_data::ImageDefinitionKey> sourceImageReactors;
        const DRW_Dictionary* rootedImageDictionary = nullptr;
        const DRW_Dictionary* rootedGroupDictionary = nullptr;
        std::unordered_set<std::uint32_t> backgroundHandles;
        std::unordered_set<std::uint32_t> blockDelimiterHandles;
        std::unordered_set<std::uint32_t> blockRecordHandles;
        std::unordered_map<std::uint32_t, std::uint32_t>
            extensionDictionaryOwners;
        std::unordered_map<std::uint32_t,
            ExtensionDictionaryOwnerSource::Kind> extensionOwnerKinds;
        std::unordered_map<std::uint32_t,
                           std::vector<const DRW_TableStyle*>>
            tableStyleExtensionOwners;
        bool allowDxfAssociativeTraversal = false;
        auto sourceInventoryState = std::tie(
            dictionaries, sortEntsOutput, groups, dictionariesWithDefault,
            placeholders, rawDictionariesWithDefault, rawPlaceholders,
            xrecords, materials, underlayDefinitions, associativeRecords,
            dimensionAssociations, dynamicBlockObjectsByHandle,
            associativeEntityTargets, dictionaryVars, rawDictionaryVars,
            scales, rawScales, mlineStyles, rawMLineStyles, mleaderStyles,
            rawMLeaderStyles, visualStyles, rawVisualStyles, tableStyles,
            rawTableStyles, cellStyleMaps, cellStyleMapDxfBaselines,
            rawCellStyleMaps, rawCellStyleMapDxfBaselines, detailViewStyles,
            rawDetailViewStyles, sectionViewStyles, rawSectionViewStyles,
            plotSettings, rasterVariables, wipeoutVariables, sunStudies,
            renderSettings, rawRenderSettings, blockRepresentationData,
            dbColors, sourceHandles, selectedAcdsHistoryOwners,
            sourceEntityHandles, layerHandles, linetypeHandles,
            groupReferenceHandles, imageDefinitionOwners,
            generatedDictionaryOwners, sourceImageReactors,
            rootedImageDictionary, rootedGroupDictionary, backgroundHandles,
            blockDelimiterHandles, blockRecordHandles,
            extensionDictionaryOwners, extensionOwnerKinds,
            tableStyleExtensionOwners, allowDxfAssociativeTraversal);
        auto sourceInventoryContext = std::tie(data, includeNamedObjectRoot,
            inventoryFamily, sourceInventoryState, reject,
            examineSourceRecord, examineEdge, preflightEdgeCandidateCount,
            headerPlotStyleHandle, hasNonNullHeaderPlotStyle);
        if (!indexExtensionGraphRootAndOwnedRecords(sourceInventoryContext)
            || !indexExtensionGraphNamedResourceRecords(sourceInventoryContext)
            || !indexExtensionGraphVersionedRecordsAndOwners(sourceInventoryContext))
            return false;

        std::unordered_set<std::uint32_t> visiting;
        std::unordered_set<std::uint32_t> visitedDictionaries;
        std::unordered_set<std::uint32_t> visitedDictionariesWithDefault;
        std::unordered_set<std::uint32_t> visitedXRecords;
        std::unordered_set<std::uint32_t> visitedDictionaryVars;
        // Count actual dictionary-entry roles separately from reactor visits.
        // A custom DXF variable needs one containing entry, not just a reachable
        // owner or an unrelated reference to the variable object.
        std::unordered_map<std::uint32_t, unsigned> dictionaryVarMemberships;
        std::unordered_set<std::uint32_t> visitedScales;
        std::unordered_set<std::uint32_t> visitedMLineStyles;
        std::unordered_set<std::uint32_t> visitedMLeaderStyles;
        std::unordered_set<std::uint32_t> visitedVisualStyles;
        std::unordered_set<std::uint32_t> visitedTableStyles;
        std::unordered_set<std::uint32_t> visitedCellStyleMaps;
        std::unordered_map<std::uint32_t, std::size_t>
            cellStyleMapsPerTableStyle;
        std::unordered_set<std::uint32_t> visitedDetailViewStyles;
        std::unordered_set<std::uint32_t> visitedSectionViewStyles;
        std::unordered_set<std::uint32_t> visitedPlotSettings;
        std::unordered_set<std::uint32_t> visitedRasterVariables;
        std::unordered_set<std::uint32_t> visitedWipeoutVariables;
        std::unordered_set<std::uint32_t> visitedSunStudies;
        std::unordered_set<std::uint32_t> visitedRenderSettings;
        std::unordered_set<std::uint32_t> visitedMaterials;
        std::unordered_set<std::uint32_t> visitedDbColors;
        std::unordered_set<std::uint32_t> visitedUnderlayDefinitions;
        std::unordered_set<std::uint32_t> visitedAssociatives;
        std::unordered_set<std::uint32_t> visitedDimensionAssociations;
        std::uint32_t selectedLayerStateScaleNodHandle = 0u;
        std::uint32_t selectedLayerStateScaleDictionaryHandle = 0u;
        bool selectedLayerStateScaleFramesChecked = false;
        bool selectedLayerStateScaleFramesMatched = false;
        std::unordered_set<std::uint32_t>
            selectedBlockRepresentationData;
        auto graphState = std::tie(
            dictionaries, sortEntsOutput,
            dictionariesWithDefault, placeholders, rawDictionariesWithDefault,
            rawPlaceholders, xrecords, materials,
            underlayDefinitions, associativeRecords, dimensionAssociations,
            dynamicBlockObjectsByHandle, associativeEntityTargets, dictionaryVars,
            rawDictionaryVars, scales, rawScales,
            mlineStyles, rawMLineStyles, mleaderStyles,
            rawMLeaderStyles, visualStyles, rawVisualStyles,
            tableStyles, rawTableStyles, cellStyleMaps,
            detailViewStyles, rawDetailViewStyles, sectionViewStyles,
            rawSectionViewStyles, plotSettings, rasterVariables,
            wipeoutVariables, sunStudies, renderSettings,
            rawRenderSettings, blockRepresentationData, dbColors,
            linetypeHandles, groupReferenceHandles, imageDefinitionOwners,
            generatedDictionaryOwners, blockDelimiterHandles, visiting,
            visitedDictionaries, visitedDictionariesWithDefault, visitedXRecords,
            visitedDictionaryVars, dictionaryVarMemberships, visitedScales,
            visitedMLineStyles, visitedMLeaderStyles, visitedVisualStyles,
            visitedTableStyles, visitedCellStyleMaps, cellStyleMapsPerTableStyle,
            visitedDetailViewStyles, visitedSectionViewStyles, visitedPlotSettings,
            visitedRasterVariables, visitedWipeoutVariables, visitedSunStudies,
            visitedRenderSettings, visitedMaterials, visitedDbColors,
            visitedUnderlayDefinitions, visitedAssociatives, visitedDimensionAssociations,
            selectedLayerStateScaleNodHandle, selectedLayerStateScaleDictionaryHandle, selectedBlockRepresentationData,
            activeGraphHandle, activeGraphSourceHandle, activeGraphPhase,
            allowDxfAssociativeTraversal, tableStyleExtensionOwners
        );
        const auto visit = [&](std::uint32_t handle,
                               bool requireDictionary) {
            return visitExtensionGraphTarget(data, handle,
                requireDictionary, graphState, reject, examineEdge,
                preflightEdgeCandidateCount,
                examineXRecordPayloadSlot);
        };

        for (const DRW_Background& background : data->backgrounds) {
            if (background.xDictHandle != 0
                && (!examineEdge()
                    || !visit(background.xDictHandle, true)))
                return false;
        }

        for (const DRW_LType& lineType : data->lineTypes) {
            if (lineType.xDictHandle != 0
                && (!examineEdge() || !visit(lineType.xDictHandle, true)))
                return false;
            for (const std::uint32_t reactor : lineType.reactorHandles) {
                if (!examineEdge())
                    return false;
                if (reactor == 0)
                    return reject();
                if (linetypeHandles.count(reactor) != 0
                    || visiting.count(reactor) != 0)
                    continue;
                if (!visit(reactor, false))
                    return false;
            }
        }

        // GROUP records are emitted separately from this DFS. Their common
        // metadata is nevertheless a root into the same bounded closure, not
        // an ignorable reference merely because ACAD_GROUP itself is generated.
        inventoryFamily = "GROUP extension/reactor roots";
        for (const DRW_Group& group : data->groups) {
            if (group.xDictHandle != 0u) {
                if (!examineEdge()) return false;
                const auto extension = dictionaries.find(group.xDictHandle);
                if (extension == dictionaries.end()
                    || extension->second->parentHandle != group.handle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "GROUP extension dictionary is missing, wrong-kind, or nonreciprocal");
                if (!visit(group.xDictHandle, true)) return false;
            }
            for (const auto reactor : group.reactorHandles) {
                if (!examineEdge()) return false;
                if (reactor == 0u || reactor == DRW::NoHandle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "GROUP has a null reactor target");
                // In the bounded DWG GROUP profile, the same rooted
                // ACAD_GROUP dictionary is both the GROUP parent and its
                // persistent reactor. The dictionary/root/key closure above
                // already proves this target and its output route; do not
                // traverse the protected NOD child as an ordinary extension
                // object (queueTarget intentionally rejects root dictionaries).
                if (data->sourceFormat == dx_source_format::DWG
                    && rootedGroupDictionary != nullptr
                    && group.parentHandle == rootedGroupDictionary->handle
                    && reactor == rootedGroupDictionary->handle
                    && groupReferenceHandles.count(group.handle) != 0u)
                    continue;
                if (groupReferenceHandles.count(reactor) != 0u
                    || linetypeHandles.count(reactor) != 0u
                    || blockDelimiterHandles.count(reactor) != 0u)
                    continue;
                if (!visit(reactor, false)) return false;
            }
        }

        inventoryFamily = "generated NOD/GROUP extension/reactor roots";
        for (const auto& owner : generatedDictionaryOwners) {
            const auto& root = *owner.second;
            if (root.xDictHandle) {
                if (!examineEdge()) return false;
                const auto extension = dictionaries.find(root.xDictHandle);
                if (extension == dictionaries.end() || extension->second->parentHandle != root.handle)
                    return reject(ExtensionGraphFailure::InvalidGraph, "generated dictionary extension is missing, wrong-kind, or nonreciprocal");
                if (!visit(root.xDictHandle, true)) return false;
            }
            for (const auto reactor : root.reactorHandles) {
                if (!examineEdge()) return false;
                if (!reactor || reactor == DRW::NoHandle) return reject();
                if (generatedDictionaryOwners.count(reactor) || imageDefinitionOwners.count(reactor)
                    || groupReferenceHandles.count(reactor) || linetypeHandles.count(reactor)
                    || blockDelimiterHandles.count(reactor)) continue;
                if (!visit(reactor, false)) return false;
            }
        }

        inventoryFamily = "IMAGEDEF extension/reactor roots";
        for (const auto& entry : imageDefinitionOwners) {
            const auto& definition = *entry.second;
            if (definition.xDictHandle != 0u) {
                if (!examineEdge()) return false;
                const auto extension = dictionaries.find(definition.xDictHandle);
                if (extension == dictionaries.end()
                    || extension->second->parentHandle != definition.handle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "IMAGEDEF extension dictionary is missing, wrong-kind, or nonreciprocal");
                if (!visit(definition.xDictHandle, true)) return false;
            }
            for (const auto reactor : definition.reactorHandles) {
                if (!examineEdge()) return false;
                const auto replacement = sourceImageReactors.find({data->importGeneration, reactor});
                if (replacement != sourceImageReactors.end()
                    && replacement->second.second == definition.handle) continue;
                if (reactor == 0u) return reject();
                if (imageDefinitionOwners.count(reactor) != 0u
                    || groupReferenceHandles.count(reactor) != 0u
                    || linetypeHandles.count(reactor) != 0u
                    || blockDelimiterHandles.count(reactor) != 0u) continue;
                const bool rootedImageDictionaryNodReactor =
                    rootedImageDictionary != nullptr
                    && (data->sourceFormat == dx_source_format::DWG
                        || data->sourceFormat == dx_source_format::DXF)
                    && data->sourceVersion == DRW::AC1021
                    && definition.handle == rootedImageDictionary->handle
                    && reactor == data->namedObjectDictionary.handle
                    && data->hasNamedObjectDictionary
                    && data->namedObjectDictionary.handle != 0u
                    && data->namedObjectDictionary.handle != DRW::NoHandle
                    && definition.parentHandle == data->namedObjectDictionary.handle
                    && rootedImageDictionary->hasCompleteDwgEntries();
                if (rootedImageDictionaryNodReactor) continue;
                if (!visit(reactor, false)) return false;
            }
        }

        const auto visitDelimiterReferences = [&](const DRW_Block& delimiter,
                                                  const char* kind) {
            if (delimiter.xDictHandle != 0) {
                if (!examineEdge())
                    return false;
                if (!visit(delimiter.xDictHandle, true))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        std::string(kind)
                        + " extension dictionary is unresolved or wrongly typed");
            }
            for (const std::uint32_t reactor : delimiter.reactorHandles) {
                if (!examineEdge())
                    return false;
                if (reactor == 0 || reactor == DRW::NoHandle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        std::string(kind) + " has a null reactor handle");
                if (linetypeHandles.count(reactor) != 0
                    || blockDelimiterHandles.count(reactor) != 0
                    || visiting.count(reactor) != 0)
                    continue;
                if (!visit(reactor, false))
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        std::string(kind)
                        + " reactor target is unresolved or wrongly typed");
            }
            return true;
        };
        for (const dx_ifaceBlock* block : data->blocks) {
            if (block == nullptr)
                continue;
            if (!visitDelimiterReferences(*block, "BLOCK"))
                return false;
            if (block->hasEndBlockData
                && !visitDelimiterReferences(block->endBlockData, "ENDBLK"))
                return false;
        }

        inventoryFamily = "LAYER, LAYOUT, and entity extension roots";
        const auto visitOwnerExtension = [&](
                ExtensionDictionaryOwnerSource::Kind kind,
                const auto& owner) {
            activeGraphHandle = owner.handle;
            activeGraphPhase = "owner extension lookup";
            if (owner.xDictHandle == 0u)
                return true;
            if (!examineSourceRecord() || !examineEdge())
                return false;
            if (owner.handle == 0u || owner.handle == DRW::NoHandle
                || owner.xDictHandle == DRW::NoHandle
                || !extensionOwnerKinds.emplace(owner.handle, kind).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "extension-dictionary owner identity is invalid or duplicated: handle="
                        + std::to_string(owner.handle));
            const bool preindexedEntity = kind
                    == ExtensionDictionaryOwnerSource::Kind::Entity
                && sourceEntityHandles.count(owner.handle) != 0u;
            if (sourceHandles.count(owner.handle) != 0u
                && !preindexedEntity)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "extension-dictionary owner handle collides with another source record: handle="
                        + std::to_string(owner.handle));
            if (kind == ExtensionDictionaryOwnerSource::Kind::Entity) {
                sourceEntityHandles.insert(owner.handle);
                sourceHandles.insert(owner.handle);
            } else if (!sourceHandles.insert(owner.handle).second) {
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "extension-dictionary table owner collides with another source record: handle="
                        + std::to_string(owner.handle));
            }
            const auto dictionary = dictionaries.find(owner.xDictHandle);
            if (dictionary == dictionaries.end()
                || dictionary->second->parentHandle != owner.handle
                || !extensionDictionaryOwners.emplace(
                    owner.xDictHandle, owner.handle).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "extension DICTIONARY is missing, ambiguous, or not reciprocally owned by its source record: handle="
                        + std::to_string(owner.xDictHandle));
            m_extensionDictionaryOwnerSources.push_back({kind, owner.handle,
                owner.parentHandle, owner.xDictHandle});
            return visit(owner.xDictHandle, true);
        };
        std::uint32_t layerControlHandle = 0u;
        std::uint32_t layerControlDictionary = 0u;
        if (!data->getLayerTableControlExtensionDictionary(
                layerControlHandle, layerControlDictionary))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "Layer TABLE control identity or LAYER membership is incomplete");
        if (layerControlDictionary != 0u) {
            struct LayerControlOwner {
                std::uint32_t handle;
                std::uint32_t parentHandle;
                std::uint32_t xDictHandle;
            } owner{layerControlHandle, 0u, layerControlDictionary};
            if (!visitOwnerExtension(
                    ExtensionDictionaryOwnerSource::Kind::LayerTableControl,
                    owner))
                return false;
        }
        for (const DRW_Layer& layer : data->layers) {
            if (!visitOwnerExtension(
                    ExtensionDictionaryOwnerSource::Kind::Layer, layer))
                return false;
        }
        for (const DRW_Layout& layout : data->layouts) {
            if (!visitOwnerExtension(
                    ExtensionDictionaryOwnerSource::Kind::Layout, layout))
                return false;
        }
        const auto visitEntityExtensions = [&](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr)
                    continue;
                if (!visitOwnerExtension(
                        ExtensionDictionaryOwnerSource::Kind::Entity,
                        *entity))
                    return false;
            }
            return true;
        };
        if (!visitEntityExtensions(data->mBlock))
            return false;
        for (const dx_ifaceBlock* block : data->blocks) {
            if (block != data->mBlock && !visitEntityExtensions(block))
                return false;
        }

        const auto hasParent = [this, &dictionaries, &visitedDictionaries,
                                &dictionariesWithDefault,
                                &visitedDictionariesWithDefault,
                                &visitedXRecords, &visitedDictionaryVars,
                                &visitedScales,
                                &visitedMLineStyles,
                                &visitedMLeaderStyles,
                                &visitedVisualStyles,
                                &visitedTableStyles,
                                &visitedDetailViewStyles,
                                &visitedSectionViewStyles,
                                &visitedPlotSettings,
                                &visitedRasterVariables,
                                &visitedWipeoutVariables,
                                &visitedSunStudies,
                                &visitedRenderSettings, &visitedMaterials,
                                &visitedDbColors,
                                &visitedAssociatives,
                                &visitedDimensionAssociations,
                                &linetypeHandles, &backgroundHandles,
                                &blockDelimiterHandles, &blockRecordHandles,
                                &sourceEntityHandles, &generatedDictionaryOwners, data,
                                includeNamedObjectRoot,
                                &selectedLayerStateScaleNodHandle,
                                &selectedLayerStateScaleDictionaryHandle](
                                   std::uint32_t parent) {
            return parent == 0 || parent == 0xCu || parent == 0xDu
                || (includeNamedObjectRoot
                    && data->hasNamedObjectDictionary
                    && data->namedObjectDictionary.handle != 0
                    && data->namedObjectDictionary.handle != DRW::NoHandle
                    && parent == data->namedObjectDictionary.handle)
                // The admitted SCALELIST dictionary is the only selected
                // NOD-owned child traversed without walking unrelated roots.
                || (selectedLayerStateScaleDictionaryHandle != 0u
                    && parent == selectedLayerStateScaleNodHandle)
                || linetypeHandles.count(parent) != 0
                || backgroundHandles.count(parent) != 0
                || blockDelimiterHandles.count(parent) != 0
                || blockRecordHandles.count(parent) != 0
                || (m_selectedDwgAssociativeSource == data
                    && std::any_of(
                        m_selectedDwgAssociativeChildDictionaries.begin(),
                        m_selectedDwgAssociativeChildDictionaries.end(),
                        [parent, &dictionaries](const auto& child) {
                            const auto nested = dictionaries.find(
                                child.second);
                            if (nested == dictionaries.end())
                                return false;
                            const auto owner = dictionaries.find(
                                static_cast<std::uint32_t>(
                                    nested->second->parentHandle));
                            return owner != dictionaries.end()
                                && owner->second->parentHandle == parent;
                        }))
                || sourceEntityHandles.count(parent) != 0
                || std::find(m_sortOwnerHandles.begin(),
                            m_sortOwnerHandles.end(), parent)
                    != m_sortOwnerHandles.end()
                || std::find(m_sortDictionaryHandles.begin(),
                            m_sortDictionaryHandles.end(), parent)
                    != m_sortDictionaryHandles.end()
                || generatedDictionaryOwners.count(parent) != 0
                || (dictionaries.count(parent) != 0
                    && visitedDictionaries.count(parent) != 0)
                || (dictionariesWithDefault.count(parent) != 0
                    && visitedDictionariesWithDefault.count(parent) != 0)
                || visitedXRecords.count(parent) != 0
                || visitedDictionaryVars.count(parent) != 0
                || visitedScales.count(parent) != 0
                || visitedMLineStyles.count(parent) != 0
                || visitedMLeaderStyles.count(parent) != 0
                || visitedVisualStyles.count(parent) != 0
                || visitedTableStyles.count(parent) != 0
                || visitedDetailViewStyles.count(parent) != 0
                || visitedSectionViewStyles.count(parent) != 0
                || visitedPlotSettings.count(parent) != 0
                || visitedRasterVariables.count(parent) != 0
                || visitedWipeoutVariables.count(parent) != 0
                || visitedSunStudies.count(parent) != 0
                || visitedRenderSettings.count(parent) != 0
                || visitedMaterials.count(parent) != 0
                || visitedDbColors.count(parent) != 0
                || visitedAssociatives.count(parent) != 0
                || visitedDimensionAssociations.count(parent) != 0;
        };

        auto postTraversalContext = std::tie(data, includeNamedObjectRoot,
            inventoryFamily, graphState, sourceInventoryState, reject,
            examineEdge, examineSourceRecord, preflightEdgeCandidateCount,
            examineXRecordPayloadSlot, visit, hasParent);
        if (!validateExtensionGraphSelectedObjectOwnership(
                postTraversalContext))
            return false;

        std::unordered_set<std::uint32_t>
            preservedAseHierarchyIndexDanglingTargets;
        const auto sourceContainsEntityHandle = [data](
                std::uint32_t target) {
            const auto contains = [target](const dx_ifaceBlock* block) {
                if (block == nullptr)
                    return false;
                if (block->handle == target
                    || (block->hasEndBlockData
                        && block->endBlockData.handle == target))
                    return true;
                for (const DRW_Entity* entity : block->ent)
                    if (entity != nullptr && entity->handle == target)
                        return true;
                for (const dx_ifaceRawEntityEvent& raw : block->rawEntities)
                    if (raw.record.handle == target)
                        return true;
                return false;
            };
            if (contains(data->mBlock))
                return true;
            return std::any_of(data->blocks.begin(), data->blocks.end(),
                contains);
        };
        std::unordered_set<std::uint32_t>
            preservedAseHierarchyIndexEntityTargets;
        if (!validatePreservedAseHierarchyIndexProfiles(data, xrecords,
                dictionaries, sourceHandles, sourceEntityHandles,
                groupReferenceHandles,
                preservedAseHierarchyIndexDanglingTargets,
                preservedAseHierarchyIndexEntityTargets,
                sourceContainsEntityHandle, reject))
            return false;

        auto outputValidationContext = std::tie(data,
            includeNamedObjectRoot, inventoryFamily, graphState,
            sourceInventoryState, reject, examineEdge, examineSourceRecord,
            preflightEdgeCandidateCount, examineXRecordPayloadSlot, visit,
            hasParent, sourceContainsEntityHandle,
            preservedAseHierarchyIndexDanglingTargets,
            preservedAseHierarchyIndexEntityTargets,
            selectedLayerStateScaleFramesChecked,
            selectedLayerStateScaleFramesMatched);
        if (!validateExtensionGraphXRecordOutputReferences(
                outputValidationContext)
            || !validateExtensionGraphRemainingOutputClosure(
                outputValidationContext)
            || !captureExtensionGraphOutputSources(
                outputValidationContext))
            return false;
        return true;
    } catch (const std::exception& error) {
        return reject(ExtensionGraphFailure::InvalidGraph,
            "exception during " + inventoryFamily + ": " + error.what());
    } catch (...) {
        return reject(ExtensionGraphFailure::InvalidGraph,
            "unknown exception during " + inventoryFamily);
    }
}
