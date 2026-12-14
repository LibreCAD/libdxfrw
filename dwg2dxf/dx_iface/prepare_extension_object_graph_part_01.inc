
template<typename GraphFrame, typename Reject>
bool dx_iface::validateExtensionGraphRenderingSource(
        dx_data* data, const GraphFrame& frame, const DRW_TableEntry& entry,
        Reject&& reject) {
    if (frame.plotSettings != nullptr) {
        const bool dxfSource =
            data->sourceFormat == dx_source_format::DXF;
        // DWG PLOTSETTINGS has a complete typed field reader
        // and writer, but the graph currently proves only the
        // no-reference shade modes for that source profile.
        // Keep VisualStyle/RenderSettings references on the
        // separately qualified DXF raw-carrier paths.
        const bool typedDwgSource =
            data->sourceFormat == dx_source_format::DWG
            && data->sourceVersion >= DRW::AC1015
            && data->sourceVersion <= DRW::AC1027
            && frame.plotSettings->shadePlotMode >= 0
            && frame.plotSettings->shadePlotMode <= 3
            && frame.plotSettings->shadePlotHandle.ref == 0;
        if ((!dxfSource && !typedDwgSource)
            || frame.plotSettings->parentHandle
                != entry.parentHandle
            || frame.plotSettings->shadePlotMode < 0
            || frame.plotSettings->shadePlotMode > 5
            || (frame.plotSettings->shadePlotMode == 4
                ? frame.plotSettings->shadePlotHandle.ref == 0
                : frame.plotSettings->shadePlotMode == 5
                    ? frame.plotSettings->shadePlotHandle.ref == 0
                    : frame.plotSettings->shadePlotHandle.ref != 0))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "standalone PLOTSETTINGS source profile or "
                "shade mode/reference pair is unsupported");
    } else if (frame.rasterVariables != nullptr) {
        const DRW_RasterVariables& variables =
            *frame.rasterVariables;
        const bool exactDirectNodReactor =
            data->sourceFormat == dx_source_format::DWG
            && (data->sourceVersion == DRW::AC1018
                || data->sourceVersion == DRW::AC1021
                || data->sourceVersion == DRW::AC1024
                || data->sourceVersion == DRW::AC1027
                || data->sourceVersion == DRW::AC1032)
            && data->hasNamedObjectDictionary
            && variables.parentHandle
                == data->namedObjectDictionary.handle
            && variables.reactorCount() == 1
            && variables.reactorHandles.size() == 1u
            && variables.reactorHandles.front()
                == data->namedObjectDictionary.handle;
        const bool exactDxfDirectNodReactor =
            data->sourceFormat == dx_source_format::DXF
            && data->hasNamedObjectDictionary
            && variables.parentHandle
                == data->namedObjectDictionary.handle
            && (variables.reactorHandles.empty()
                || variables.reactorHandles
                    == std::vector<std::uint32_t>{
                        data->namedObjectDictionary.handle});
        const auto dxfSource = data->dxfRasterVariables.find(
            {data->importGeneration, frame.handle});
        const bool validDxfRasterVariables =
            exactDxfDirectNodReactor
            && dxfSource != data->dxfRasterVariables.end()
            && dxfSource->second.handle == frame.handle
            && variables.xDictHandle == 0u;
        if (data->sourceFormat == dx_source_format::DXF) {
            if (!validDxfRasterVariables)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DXF RASTERVARIABLES is not the exact typed NOD-owned source record");
        } else if (data->sourceFormat != dx_source_format::DWG
            || (data->sourceVersion != DRW::AC1018
                && data->sourceVersion != DRW::AC1021
                && data->sourceVersion != DRW::AC1024
                && data->sourceVersion != DRW::AC1027
                && data->sourceVersion != DRW::AC1032)
            || variables.parentHandle != entry.parentHandle
            || ((!variables.reactorHandles.empty()
                    || variables.reactorCount() != 0)
                && !exactDirectNodReactor)
            || ((data->sourceVersion == DRW::AC1018
                 || data->sourceVersion == DRW::AC1024
                 || data->sourceVersion == DRW::AC1032)
                && (!exactDirectNodReactor
                    || variables.extensionDictionaryFlag() != 1u
                    || (variables.m_imageFrame != 0
                        && ((data->sourceVersion != DRW::AC1018 && data->sourceVersion != DRW::AC1024 && data->sourceVersion != DRW::AC1032)
                            || variables.m_imageFrame != 1))
                    || variables.m_imageQuality != 1
                    || variables.m_units != 3))
            || variables.xDictHandle != 0u
            || variables.extensionDictionaryFlag() > 1u
            || variables.hasDataStorageBinaryData()
            || !variables.appData.empty()
            || !variables.extData.empty())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "RASTERVARIABLES is outside the bounded DWG owner profile");
    } else if (frame.wipeoutVariables != nullptr) {
        const DRW_WipeoutVariables& variables =
            *frame.wipeoutVariables;
        const bool directNod = data->hasNamedObjectDictionary
            && variables.parentHandle == data->namedObjectDictionary.handle
            && variables.reactorCount() == 1
            && variables.reactorHandles.size() == 1u
            && variables.reactorHandles.front() == variables.parentHandle
            && variables.extensionDictionaryFlag() == 1u
            && (variables.m_displayFrame == 0u
                || ((data->sourceVersion == DRW::AC1018
                     || data->sourceVersion == DRW::AC1024
                     || data->sourceVersion == DRW::AC1027
                     || data->sourceVersion == DRW::AC1032)
                    && variables.m_displayFrame == 1u));
        const bool nested = variables.reactorCount() == 0
            && variables.reactorHandles.empty()
            && variables.extensionDictionaryFlag() == 0u;
        if (data->sourceFormat != dx_source_format::DWG
            || (data->sourceVersion != DRW::AC1027
                && !((data->sourceVersion == DRW::AC1018
                      || data->sourceVersion == DRW::AC1021
                      || data->sourceVersion == DRW::AC1024
                      || data->sourceVersion == DRW::AC1032) && directNod))
            || variables.parentHandle != entry.parentHandle
            || variables.m_displayFrame > 1u
            || (!directNod && !nested)
            || variables.xDictHandle != 0u
            || variables.hasDataStorageBinaryData()
            || !variables.appData.empty()
            || !variables.extData.empty())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "WIPEOUTVARIABLES is outside the bounded AC1018/AC1021/AC1024/AC1027/AC1032 dictionary-owned profile");
    } else if (frame.sunStudy != nullptr) {
        if (!data->hasBoundDxfSunStudyGraph())
            return reject(ExtensionGraphFailure::InvalidGraph, "SUNSTUDY source graph changed");
    }
    return true;
}

template<typename GraphFrame, typename Reject>
bool dx_iface::validateExtensionGraphMaterialColorSource(
        dx_data* data, const GraphFrame& frame, const DRW_TableEntry& entry,
        Reject&& reject) {
    if (frame.material != nullptr) {
        if (data->sourceFormat == dx_source_format::DWG) {
            if ((data->sourceVersion != DRW::AC1021
                    && data->sourceVersion != DRW::AC1024
                    && data->sourceVersion != DRW::AC1027)
                || frame.material->parentHandle
                    != entry.parentHandle
                || !frame.material->hasDwgRawData()
                || frame.material->dwgRawDataVersion()
                    != data->sourceVersion
                || !frame.material
                       ->hasCompleteDwgSemanticFields()
                || !dxfMaterial::validBody(*frame.material)
                || (data->sourceVersion == DRW::AC1027
                    && ([&]() {
                        const auto source = data->m_opaqueDwgSourceFrames.find(
                            {data->importGeneration, frame.handle});
                        return source == data->m_opaqueDwgSourceFrames.end()
                            || !exactAc1027ClassSourceMatches(*data, source->second, "MATERIAL", "AcDbMaterial", 3)
                            || !exactAc1027ClassFrameCensus(data->m_opaqueDwgSourceFrames,
                                data->importGeneration, source->second, 3u)
                            || !exactAc1027MaterialSourceMatches(source->second, *frame.material);
                    })()))
                return reject(
                    ExtensionGraphFailure::InvalidGraph,
                    "DWG MATERIAL is outside its source-qualified typed profile or has a wrong owner");
        } else if (data->sourceFormat != dx_source_format::DXF
                   || m_dxfMaterialWriteSources.empty()) {
            return reject(ExtensionGraphFailure::InvalidGraph,
                "MATERIAL target lacks a frozen validated replay source");
        }
    } else if (frame.dbColor != nullptr) {
        bool valid = frame.dbColor->parentHandle
                == entry.parentHandle
            && (frame.dbColor->reactorHandles.empty()
                || frame.dbColor->reactorHandles
                    == std::vector<std::uint32_t>{
                        static_cast<std::uint32_t>(
                            entry.parentHandle)})
            && !frame.dbColor->bookName.empty()
            && !frame.dbColor->name.empty();
        if (data->sourceFormat == dx_source_format::DWG) {
            const auto raw = data->m_opaqueDwgSourceFrames.find(
                {data->importGeneration, frame.handle});
            valid = valid
                && data->sourceVersion == DRW::AC1021
                && frame.dbColor->reactorCount() == 1u
                && frame.dbColor->extensionDictionaryFlag() == 1u
                && frame.dbColor->xDictHandle == 0u
                && frame.dbColor->extData.size() == 53u
                && raw != data->m_opaqueDwgSourceFrames.end()
                && raw->second.m_isCustomClass
                && !raw->second.m_isEntity
                && raw->second.m_objectType == 551
                && layoutSymbolKey(raw->second.m_className)
                    == "ACDBCOLOR"
                && layoutSymbolKey(raw->second.m_recordName)
                    == "DBCOLOR"
                && raw->second.m_handle == frame.handle
                && raw->second.m_parentHandle
                    == entry.parentHandle
                && raw->second.m_commonHandleDataValidated
                && drwDwgCommonLinkEvidenceValidated(
                    raw->second.m_commonLinkEvidence);
        } else if (data->sourceFormat
                == dx_source_format::DXF) {
            const auto source = data->dxfDbColorObjects.find(
                {data->importGeneration, frame.handle});
            const auto raw = data->dxfDbColorRawObjects.find(
                {data->importGeneration, frame.handle});
            valid = valid
            && (frame.dbColor->reactorHandles.empty()
                || frame.dbColor->reactorHandles
                    == std::vector<std::uint32_t>{
                        static_cast<std::uint32_t>(
                            entry.parentHandle)})
                && source != data->dxfDbColorObjects.end()
                && source->second.handle == frame.handle
                && raw != data->dxfDbColorRawObjects.end()
                && raw->second.handle == frame.handle
                && raw->second.parentHandle
                    == entry.parentHandle
                && asciiIdentifierEquals(raw->second.name,
                                        "DBCOLOR")
                && raw->second.m_version
                    == data->sourceVersion;
        } else {
            valid = false;
        }
        if (!valid)
            return reject(ExtensionGraphFailure::InvalidGraph,
                data->sourceFormat == dx_source_format::DWG
                    ? "DBCOLOR is outside the independent producer source profile; only the bounded AC1021 color-book source profile is admitted or the owner is wrong"
                    : "DXF DBCOLOR owner, reactor, or source identity is invalid");
    }
    return true;
}

template<typename GraphFrame, typename GraphState, typename Reject, typename ExamineEdge, typename PreflightEdgeCandidateCount, typename ExamineXRecordPayloadSlot>
bool dx_iface::processExtensionGraphEnterPhase(
        dx_data* data,
        GraphFrame& frame,
        const DRW_TableEntry& entry,
        std::vector<GraphFrame>& frames,
        GraphState& graphState,
        Reject&& reject,
        ExamineEdge&& examineEdge,
        PreflightEdgeCandidateCount&& preflightEdgeCandidateCount,
        ExamineXRecordPayloadSlot&& examineXRecordPayloadSlot) {
    using Phase = decltype(frame.phase);
    auto& rawDictionariesWithDefault = std::get<4>(graphState);
    auto& rawDictionaryVars = std::get<14>(graphState);
    auto& rawScales = std::get<16>(graphState);
    auto& rawMLineStyles = std::get<18>(graphState);
    auto& rawMLeaderStyles = std::get<20>(graphState);
    auto& rawVisualStyles = std::get<22>(graphState);
    auto& rawTableStyles = std::get<24>(graphState);
    auto& rawDetailViewStyles = std::get<27>(graphState);
    auto& rawSectionViewStyles = std::get<29>(graphState);
    auto& rawRenderSettings = std::get<35>(graphState);
    auto& visiting = std::get<43>(graphState);
    auto& visitedDictionaries = std::get<44>(graphState);
    auto& visitedDictionariesWithDefault = std::get<45>(graphState);
    auto& visitedXRecords = std::get<46>(graphState);
    auto& visitedDictionaryVars = std::get<47>(graphState);
    auto& visitedScales = std::get<49>(graphState);
    auto& visitedMLineStyles = std::get<50>(graphState);
    auto& visitedMLeaderStyles = std::get<51>(graphState);
    auto& visitedVisualStyles = std::get<52>(graphState);
    auto& visitedTableStyles = std::get<53>(graphState);
    auto& visitedDetailViewStyles = std::get<56>(graphState);
    auto& visitedSectionViewStyles = std::get<57>(graphState);
    auto& visitedPlotSettings = std::get<58>(graphState);
    auto& visitedRasterVariables = std::get<59>(graphState);
    auto& visitedWipeoutVariables = std::get<60>(graphState);
    auto& visitedSunStudies = std::get<61>(graphState);
    auto& visitedRenderSettings = std::get<62>(graphState);
    auto& visitedMaterials = std::get<63>(graphState);
    auto& visitedDbColors = std::get<64>(graphState);
    auto& visitedUnderlayDefinitions = std::get<65>(graphState);
    auto& visitedAssociatives = std::get<66>(graphState);
    auto& visitedDimensionAssociations = std::get<67>(graphState);
    if (visiting.count(frame.handle) != 0)
        return reject(); // Containment/extension edge, not a reactor.
    const bool visited = frame.dictionaryWithDefault != nullptr
        ? visitedDictionariesWithDefault.count(frame.handle) != 0
        : frame.dictionary != nullptr
        ? visitedDictionaries.count(frame.handle) != 0
        : frame.record != nullptr
            ? visitedXRecords.count(frame.handle) != 0
            : frame.dictionaryVar != nullptr
                ? visitedDictionaryVars.count(frame.handle) != 0
                : frame.scale != nullptr
                    ? visitedScales.count(frame.handle) != 0
                : frame.mlineStyle != nullptr
                    ? visitedMLineStyles.count(frame.handle) != 0
                : frame.mleaderStyle != nullptr
                    ? visitedMLeaderStyles.count(frame.handle) != 0
                    : frame.visualStyle != nullptr
                    ? visitedVisualStyles.count(frame.handle) != 0
                    : frame.tableStyle != nullptr
                        ? visitedTableStyles.count(frame.handle) != 0
                        : frame.detailViewStyle != nullptr
                            ? visitedDetailViewStyles.count(frame.handle) != 0
                        : frame.sectionViewStyle != nullptr
                            ? visitedSectionViewStyles.count(frame.handle) != 0
                        : frame.plotSettings != nullptr
                            ? visitedPlotSettings.count(frame.handle) != 0
                        : frame.rasterVariables != nullptr
                            ? visitedRasterVariables.count(frame.handle) != 0
                        : frame.wipeoutVariables != nullptr
                            ? visitedWipeoutVariables.count(frame.handle) != 0
                        : frame.sunStudy != nullptr
                            ? visitedSunStudies.count(frame.handle) != 0
                        : frame.material != nullptr
                            ? visitedMaterials.count(frame.handle) != 0
                        : frame.dbColor != nullptr
                            ? visitedDbColors.count(frame.handle) != 0
                        : frame.underlayDefinition != nullptr
                            ? visitedUnderlayDefinitions.count(frame.handle) != 0
                        : frame.dimensionAssociation != nullptr
                            ? visitedDimensionAssociations.count(frame.handle) != 0
                            : frame.renderSettings != nullptr
                                ? visitedRenderSettings.count(frame.handle) != 0
                                : visitedAssociatives.count(frame.handle) != 0;
    if (visited) {
        frames.pop_back();
return true;
    }
    if (m_extensionGraphStats.visitedNodes >= m_extensionGraphLimits.maxNodes)
        return reject(ExtensionGraphFailure::NodeLimit);
    ++m_extensionGraphStats.visitedNodes;
    if (frame.associative != nullptr
        && !validateAssociativeExtensionGraphTarget(
            data, *frame.associative, graphState, reject,
            examineEdge))
        return false;
    if (frame.dictionary || frame.record || frame.material
        || frame.underlayDefinition) {
        if (!preflightEdgeCandidateCount(entry.appData.size(), "typed common-group inventory work limit")) return false;
        unsigned reactorGroups = 0u, dictionaryGroups = 0u;
        for (const auto& group : entry.appData) {
            if (!examineEdge()) return false;
            const auto name = dx_standard_output::appName(group);
            const bool reactors = name == "ACAD_REACTORS", extension = name == "ACAD_XDICTIONARY";
            if (!reactors && !extension) continue;
            if (!preflightEdgeCandidateCount(group.size(), "typed reserved common-group field work limit")) return false;
            // Charge the bounded field scan before comparing; the
            // later graph-edge traversal is separate actual work.
            m_extensionGraphStats.examinedEdges += group.size();
            if ((reactors ? ++reactorGroups : ++dictionaryGroups) != 1u
                || !dx_standard_output::reservedGroupExact(group, entry, reactors))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "typed DICTIONARY/XRECORD reserved common group disagrees with its links");
        }
    }
    if (frame.dictionaryWithDefault != nullptr) {
        const DRW_DictionaryWithDefault& dictionary =
            *frame.dictionaryWithDefault;
        const bool typedDwg =
            data->sourceFormat == dx_source_format::DWG;
        const auto raw = rawDictionariesWithDefault.find(
            frame.handle);
        const bool complete = typedDwg
            ? dictionary.hasCompleteDwgEntries()
            : dictionary.hasCompleteDxfPayload();
        if (!complete || dictionary.m_defaultEntryHandle == 0
            || dictionary.m_defaultEntryHandle == DRW::NoHandle
            || (typedDwg
                ? raw != rawDictionariesWithDefault.end()
                : raw == rawDictionariesWithDefault.end()
                    || raw->second->parentHandle
                        != dictionary.parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DICTIONARYWDFLT has incomplete or wrong-origin payload");
        if (dictionary.m_entries.size()
            > m_extensionGraphLimits.maxEdges
                - m_extensionGraphStats.examinedEdges)
            return reject(ExtensionGraphFailure::EdgeLimit);
    } else if (frame.dictionary != nullptr) {
        // Completeness checks inspect every entry before the
        // DFS consumes its edge. Bound that preliminary scan.
        if (frame.dictionary->m_entries.size()
            > m_extensionGraphLimits.maxEdges - m_extensionGraphStats.examinedEdges)
            return reject(ExtensionGraphFailure::EdgeLimit);
        if (!frame.dictionary->hasCompleteDwgEntries()
            && !frame.dictionary->hasCompleteDxfEntries())
            return reject();
    } else if (frame.record != nullptr) {
        if (frame.record->m_rawDataValid
            || frame.record->hasDwgRawDataSourceRecord())
            return reject();
        for (const auto& value : frame.record->m_handleValues) {
            if (!examineXRecordPayloadSlot()
                || !examineEdge())
                return false;
            if (value.first == 0)
                return reject();
        }
    } else if (frame.dictionaryVar != nullptr) {
        const auto raw = rawDictionaryVars.find(frame.handle);
        const bool typedDwgDictionaryVar =
            data->sourceFormat == dx_source_format::DWG;
        if (typedDwgDictionaryVar
            ? raw != rawDictionaryVars.end()
                || frame.dictionaryVar->parentHandle
                    != entry.parentHandle
            : raw == rawDictionaryVars.end()
                || raw->second->parentHandle
                    != entry.parentHandle)
            return reject();
    } else if (frame.scale != nullptr) {
        const auto raw = rawScales.find(frame.handle);
        const bool typedDwgScale =
            data->sourceFormat == dx_source_format::DWG;
        if (typedDwgScale
            ? raw != rawScales.end()
                || frame.scale->parentHandle != entry.parentHandle
            : raw == rawScales.end()
                || raw->second->parentHandle != entry.parentHandle)
            return reject();
    } else if (frame.mlineStyle != nullptr) {
        const auto raw = rawMLineStyles.find(frame.handle);
        const bool typedDwgMLineStyle =
            data->sourceFormat == dx_source_format::DWG;
        if (typedDwgMLineStyle
            ? raw != rawMLineStyles.end()
                || frame.mlineStyle->parentHandle
                    != entry.parentHandle
            : raw == rawMLineStyles.end()
                || raw->second->parentHandle
                    != entry.parentHandle)
            return reject();
    } else if (frame.mleaderStyle != nullptr) {
        const auto raw = rawMLeaderStyles.find(frame.handle);
        const bool typedDwgMLeaderStyle =
            data->sourceFormat == dx_source_format::DWG;
        if (typedDwgMLeaderStyle
            ? raw != rawMLeaderStyles.end()
                || frame.mleaderStyle->parentHandle
                    != entry.parentHandle
            : raw == rawMLeaderStyles.end()
                || raw->second->parentHandle
                    != entry.parentHandle)
            return reject();
    } else if (frame.visualStyle != nullptr) {
        const auto raw = rawVisualStyles.find(frame.handle);
        const bool typedDwgVisualStyleRoute =
            data->sourceFormat == dx_source_format::DWG
            && data->hasCompleteDwgVisualStyleSourceProfile();
        if (typedDwgVisualStyleRoute
            ? raw != rawVisualStyles.end()
                || frame.visualStyle->parentHandle
                    != entry.parentHandle
            : raw == rawVisualStyles.end()
                || raw->second->parentHandle
                    != entry.parentHandle)
            return reject();
    } else if (frame.detailViewStyle != nullptr) {
        const auto raw = rawDetailViewStyles.find(frame.handle);
        const bool typedDwgStyle =
            data->sourceFormat == dx_source_format::DWG;
        if (typedDwgStyle
            ? raw != rawDetailViewStyles.end()
                || frame.detailViewStyle->parentHandle
                    != entry.parentHandle
            : raw == rawDetailViewStyles.end()
                || raw->second->parentHandle
                    != entry.parentHandle
                || raw->second->m_version
                    != data->sourceVersion)
            return reject();
    } else if (frame.sectionViewStyle != nullptr) {
        const auto raw = rawSectionViewStyles.find(frame.handle);
        const bool typedDwgStyle =
            data->sourceFormat == dx_source_format::DWG;
        if (typedDwgStyle
            ? raw != rawSectionViewStyles.end()
                || frame.sectionViewStyle->parentHandle
                    != entry.parentHandle
            : raw == rawSectionViewStyles.end()
                || raw->second->parentHandle
                    != entry.parentHandle
                || raw->second->m_version
                    != data->sourceVersion)
            return reject();
    } else if (frame.plotSettings != nullptr || frame.rasterVariables != nullptr
               || frame.wipeoutVariables != nullptr || frame.sunStudy != nullptr) {
        if (!validateExtensionGraphRenderingSource(data, frame, entry, reject))
            return false;
    } else if (frame.material != nullptr || frame.dbColor != nullptr) {
        if (!validateExtensionGraphMaterialColorSource(data, frame, entry, reject))
            return false;
    } else if (frame.underlayDefinition != nullptr) {
        const DRW_UnderlayDefinition& definition =
            *frame.underlayDefinition;
        if (definition.handle != frame.handle
            || definition.parentHandle != entry.parentHandle
            || definition.kind < DRW_UnderlayDefinition::PDF
            || definition.kind > DRW_UnderlayDefinition::DWF
            || definition.filename.empty())
            return reject(
                ExtensionGraphFailure::InvalidGraph,
                "UNDERLAY definition has an invalid identity, kind, filename, or dictionary owner");
    } else if (frame.renderSettings != nullptr) {
        if (data->sourceFormat == dx_source_format::DWG) {
            const bool validated = frame.handle == 0x237u
                ? hasQualifiedAc1024DwgRenderGlobal(*data)
                : (frame.handle == 0x1CCu || frame.handle == 0x256u)
                    && hasQualifiedAc1024DwgMentalRay(*data);
            if (!validated)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "RenderSettings lacks a witnessed AC1024 render source graph");
        } else {
            const auto raw = rawRenderSettings.find(frame.handle);
            if (data->sourceFormat != dx_source_format::DXF)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "RenderSettings replay requires a DXF source");
            if (raw == rawRenderSettings.end())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "RenderSettings typed record has no raw carrier");
            if (raw->second->parentHandle != entry.parentHandle)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "RenderSettings raw owner differs from typed owner");
            if (raw->second->m_version != data->sourceVersion)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "RenderSettings raw version differs from source version");
        }
    } else if (frame.associative != nullptr) {
        // The source-bound associative profile was validated
        // above. It has no separate raw TABLESTYLE companion.
    } else if (frame.dimensionAssociation != nullptr) {
        const DRW_DimensionAssociation& association =
            *frame.dimensionAssociation;
        const dx_data::StandardDwgFrameKey sourceKey{
            data->importGeneration, frame.handle};
        const auto sourceFrame =
            data->m_opaqueDwgSourceFrames.find(sourceKey);
        const bool sourceFrameIdentityValidated =
            data->m_opaqueDwgSourceFrameIdentities.count(
                sourceKey) == 1u
            && sourceFrame
                != data->m_opaqueDwgSourceFrames.end()
            && sourceFrame->second.m_handle == frame.handle
            && sourceFrame->second.m_parentHandle
                == entry.parentHandle
            && sourceFrame->second.m_commonHandleDataValidated
            && drwDwgCommonLinkEvidenceValidated(
                sourceFrame->second.m_commonLinkEvidence);
        if (data->sourceFormat != dx_source_format::DWG
            || !data->dwgReadOutcome.attempted
            || data->importGeneration == 0u
            || association.handle != frame.handle
            || association.parentHandle != entry.parentHandle
            || association.m_hasUnrepresentableDetail
            || !sourceFrameIdentityValidated)
            return reject(
                ExtensionGraphFailure::InvalidGraph,
                "DIMASSOC lacks a complete typed body and exact validated DWG frame/owner identity");
    } else if (frame.tableStyle != nullptr) {
        const auto raw = rawTableStyles.find(frame.handle);
        const bool typedDwgTableStyle =
            data->sourceFormat == dx_source_format::DWG;
        if (typedDwgTableStyle
            ? raw != rawTableStyles.end()
                || frame.tableStyle->parentHandle
                    != entry.parentHandle
            : raw == rawTableStyles.end()
                || raw->second->parentHandle
                    != entry.parentHandle)
            return reject();
    } else {
        return reject(ExtensionGraphFailure::InvalidGraph,
            "extension graph frame has no validated record profile");
    }
    if (m_extensionGraphStats.stagedHandles >= m_extensionGraphLimits.maxStagedHandles)
        return reject(ExtensionGraphFailure::StagedHandleLimit);
    ++m_extensionGraphStats.stagedHandles;
    visiting.insert(frame.handle);
    if (frame.dictionary != nullptr)
        m_extensionDictionaryHandles.push_back(frame.handle);
    else if (frame.dictionaryWithDefault != nullptr)
        m_extensionDictionaryWithDefaultHandles.push_back(
            frame.handle);
    else if (frame.record != nullptr)
        m_extensionXRecordHandles.push_back(frame.handle);
    else if (frame.dictionaryVar != nullptr)
        m_extensionDictionaryVarHandles.push_back(frame.handle);
    else if (frame.scale != nullptr)
        m_extensionScaleHandles.push_back(frame.handle);
    else if (frame.mlineStyle != nullptr)
        m_extensionMLineStyleHandles.push_back(frame.handle);
    else if (frame.mleaderStyle != nullptr)
        m_extensionMLeaderStyleHandles.push_back(frame.handle);
    else if (frame.visualStyle != nullptr)
        m_extensionVisualStyleHandles.push_back(frame.handle);
    else if (frame.detailViewStyle != nullptr)
        m_extensionDetailViewStyleHandles.push_back(
            frame.handle);
    else if (frame.sectionViewStyle != nullptr)
        m_extensionSectionViewStyleHandles.push_back(
            frame.handle);
    else if (frame.plotSettings != nullptr)
        m_extensionPlotSettingsHandles.push_back(frame.handle);
    else if (frame.rasterVariables != nullptr)
        m_extensionRasterVariablesHandles.push_back(
            frame.handle);
    else if (frame.wipeoutVariables != nullptr)
        m_extensionWipeoutVariablesHandles.push_back(
            frame.handle);
    else if (frame.sunStudy != nullptr)
        m_extensionSunStudyHandles.push_back(frame.handle);
    else if (frame.renderSettings != nullptr)
        m_extensionRenderSettingsHandles.push_back(frame.handle);
    else if (frame.associative != nullptr)
        m_extensionAssociativeHandles.push_back(frame.handle);
    else if (frame.material != nullptr
             && data->sourceFormat == dx_source_format::DWG)
        m_extensionMaterialHandles.push_back(frame.handle);
    else if (frame.dbColor != nullptr)
        m_extensionDbColorHandles.push_back(frame.handle);
    else if (frame.dimensionAssociation != nullptr) {
        // DWG DIMASSOC records are emitted by the dedicated
        // OBJECTS writer after entity-reference validation.
    }
    else if (frame.underlayDefinition != nullptr) {
        // UNDERLAY definitions are emitted by the dedicated
        // rooted dictionary writer after generic graph proof.
    }
    else if (!frame.material)
        m_extensionTableStyleHandles.push_back(frame.handle);
    frame.phase = Phase::ExtensionDictionary;
    return true;
}

template<typename GraphFrame, typename GraphState, typename CellStyleMapIterator,
         typename Reject>
bool dx_iface::processExtensionGraphCellStyleMapEntry(
        dx_data* data, GraphFrame& frame, GraphState& graphState,
        std::uint32_t child, bool isCellStyleMapKey,
        const CellStyleMapIterator& cellStyleMap, Reject&& reject) {
    auto& cellStyleMaps = std::get<25>(graphState);
    auto& linetypeHandles = std::get<38>(graphState);
    auto& visitedCellStyleMaps = std::get<54>(graphState);
    auto& cellStyleMapsPerTableStyle = std::get<55>(graphState);
    auto& tableStyleExtensionOwners = std::get<75>(graphState);
    if (!isCellStyleMapKey
        || cellStyleMap == cellStyleMaps.end()
        || frame.dictionary == nullptr
        || frame.dictionaryWithDefault != nullptr)
        return reject(
            ExtensionGraphFailure::InvalidGraph,
            "CELLSTYLEMAP must be the canonical TABLESTYLE extension-dictionary entry");
    const DRW_CellStyleMap& map =
        *cellStyleMap->second;
    const bool reactorsCloseToOwner =
        map.reactorHandles.empty()
        || (map.reactorHandles.size() == 1u
            && map.reactorHandles.front()
                == frame.handle);
    const auto owners =
        tableStyleExtensionOwners.find(frame.handle);
    if (map.parentHandle != frame.handle
        || (map.xDictHandle != 0
            && map.xDictHandle != DRW::NoHandle)
        || !reactorsCloseToOwner
        || owners == tableStyleExtensionOwners.end()
        || owners->second.size() != 1u
        || frame.dictionary->parentHandle
            != owners->second.front()->handle
        || ++cellStyleMapsPerTableStyle[
            owners->second.front()->handle] != 1u
        || !visitedCellStyleMaps.insert(child).second)
        return reject(
            ExtensionGraphFailure::InvalidGraph,
            "CELLSTYLEMAP owner, identity, or canonical edge is ambiguous");
    for (const DRW_TableStyleCellStyle& style :
         map.m_cellStyles) {
        if (!style.m_hasData)
            continue;
        const std::uint32_t textStyleHandle =
            style.m_contentFormat.m_textStyleHandle;
        if (textStyleHandle != 0
            && textStyleHandle != DRW::NoHandle) {
            const std::size_t textStyleMatches =
                static_cast<std::size_t>(std::count_if(
                    data->textStyles.begin(),
                    data->textStyles.end(),
                    [textStyleHandle](
                        const DRW_Textstyle& textStyle) {
                        return textStyle.handle
                            == textStyleHandle;
                    }));
            if (textStyleMatches != 1u)
                return reject(
                    ExtensionGraphFailure::InvalidGraph,
                    "CELLSTYLEMAP text-style target is missing or ambiguous");
        }
        for (const DRW_TableStyleBorder& border :
             style.m_borders) {
            if (border.m_lineTypeHandle != 0
                && border.m_lineTypeHandle
                    != DRW::NoHandle
                && linetypeHandles.count(
                    border.m_lineTypeHandle) != 1u)
                return reject(
                    ExtensionGraphFailure::InvalidGraph,
                    "CELLSTYLEMAP border linetype target is missing or ambiguous");
        }
    }
    if (m_extensionGraphStats.visitedNodes
            >= m_extensionGraphLimits.maxNodes
        || m_extensionGraphStats.stagedHandles
            >= m_extensionGraphLimits.maxStagedHandles)
        return reject(
            ExtensionGraphFailure::StagedHandleLimit);
    ++m_extensionGraphStats.visitedNodes;
    ++m_extensionGraphStats.stagedHandles;
    m_extensionCellStyleMapHandles.push_back(child);
    return true;
}

template<typename GraphFrame, typename GraphState, typename BlockRepIterator,
         typename Reject, typename ExamineEdge>
bool dx_iface::processExtensionGraphBlockRepresentationEntry(
        dx_data* data, GraphFrame& frame, GraphState& graphState,
        std::uint32_t child, const std::string& dictionaryKey,
        const BlockRepIterator& blockRepresentation, Reject&& reject,
        ExamineEdge&& examineEdge) {
    auto& selectedBlockRepresentationData = std::get<70>(graphState);
    const DRW_BlockRepresentationData& object =
        *blockRepresentation->second;
    const dx_data::StandardDwgFrameKey sourceKey{
        data->importGeneration, child};
    const auto rawSource =
        data->m_opaqueDwgSourceFrames.find(sourceKey);
    std::size_t blockRecordMatches = 0u;
    const DRW_Block_Record* blockRecord = nullptr;
    for (const DRW_Block_Record& candidate :
         data->blockRecords) {
        if (candidate.handle == object.m_blockHandle) {
            blockRecord = &candidate;
            ++blockRecordMatches;
        }
    }
    std::size_t blockDefinitionMatches = 0u;
    if (blockRecordMatches == 1u
        && blockRecord != nullptr) {
        for (const dx_ifaceBlock* candidate :
             data->blocks) {
            if (candidate != nullptr
                && candidate->parentHandle
                    == blockRecord->handle
                && candidate->name
                    == blockRecord->name)
                ++blockDefinitionMatches;
        }
    }
    std::size_t sourceClassMatches = 0u;
    bool sourceClassPublished = false;
    if (rawSource
        != data->m_opaqueDwgSourceFrames.end()) {
        for (const DRW_DwgClassCoverageEntry& entry :
             data->dwgClassCoverage.m_entries) {
            if (entry.m_recordName
                    != "ACDB_BLOCKREPRESENTATION_DATA"
                || entry.m_className
                    != "AcDbBlockRepresentationData")
                continue;
            ++sourceClassMatches;
            sourceClassPublished =
                entry.m_state
                    == DRW_DwgClassCoverageState::Published
                && entry.m_classNumber
                    == rawSource->second.m_objectType
                && entry.m_classNumber >= 500u
                && entry.m_entityFlagRaw == 0x1F3u;
        }
    }
    const bool dxfBlockRepresentationSource =
        data->sourceFormat == dx_source_format::DXF
        && data->sourceVersion == DRW::AC1024
        && hasCompleteDxfDynamicBlockCarrierPairs(
            *data)
        && hasConsistentDxfCommonAppData(object);
    const bool dwgBlockRepresentationSource =
        data->sourceFormat == dx_source_format::DWG
        && rawSource
            != data->m_opaqueDwgSourceFrames.end()
        && data->dwgClassCoverage.m_complete
        && data->dwgClassCoverage.m_status
            == DRW_DwgClassCoverageStatus::FinalizedComplete
        && sourceClassMatches == 1u
        && sourceClassPublished
        && rawSource->second.m_version
            == DRW::AC1024
        && rawSource->second.m_isCustomClass
        && rawSource->second.m_recordName
            == "ACDB_BLOCKREPRESENTATION_DATA"
        && rawSource->second.m_className
            == "AcDbBlockRepresentationData";
    if ((!dxfBlockRepresentationSource
            && !dwgBlockRepresentationSource)
        || data->sourceVersion != DRW::AC1024
        || dictionaryKey != "ACDBREPDATA"
        || !object.bodyFullyDecoded()
        || object.parentHandle != frame.handle
        || object.xDictHandle != 0u
        || (data->sourceFormat
                != dx_source_format::DXF
            && !object.appData.empty())
        || (data->sourceFormat
                == dx_source_format::DXF
            && !hasConsistentDxfCommonAppData(object))
        || !object.extData.empty()
        || object.hasDataStorageBinaryData()
        || object.reactorHandles
            != std::vector<std::uint32_t>{frame.handle}
        || object.m_blockHandle == 0u
        || object.m_blockHandle == DRW::NoHandle
        || blockRecordMatches != 1u
        || blockRecord == nullptr
        || blockDefinitionMatches != 1u
        || (!dxfBlockRepresentationSource
            && !dwgBlockRepresentationSource))
        return reject(
            ExtensionGraphFailure::InvalidGraph,
            "BLOCKREPRESENTATIONDATA is outside the complete AC1024 AcDbRepData source profile (body="
                + std::to_string(
                    object.bodyFullyDecoded())
                + ", owner="
                + std::to_string(
                    object.parentHandle)
                + ", dictionary="
                + std::to_string(frame.handle)
                + ", block="
                + std::to_string(
                    object.m_blockHandle)
                + ", block-record-matches="
                + std::to_string(
                    blockRecordMatches)
                + ", block-definition-matches="
                + std::to_string(
                    blockDefinitionMatches)
                + ", xdict="
                + std::to_string(
                    object.xDictHandle)
                + ", appdata-groups="
                + std::to_string(
                    object.appData.size())
                + ", extdata="
                + std::to_string(
                    object.extData.size())
                + ", data-storage="
                + std::to_string(
                    object.hasDataStorageBinaryData())
                + ", reactors="
                + std::to_string(
                    object.reactorHandles.size())
                + ", dictionary-key="
                + dictionaryKey
                + ", source-format="
                + std::to_string(
                    static_cast<int>(
                        data->sourceFormat))
                + ", source-version="
                + std::to_string(
                    static_cast<int>(
                        data->sourceVersion))
                + ", raw-version="
                + std::to_string(
                    rawSource
                        != data->m_opaqueDwgSourceFrames.end()
                            ? static_cast<int>(rawSource->second.m_version)
                            : -1)
                + ", raw-custom="
                + std::to_string(
                    rawSource
                        != data->m_opaqueDwgSourceFrames.end()
                            && rawSource->second.m_isCustomClass)
                + ", raw-name="
                + (rawSource
                        != data->m_opaqueDwgSourceFrames.end()
                        ? rawSource->second.m_recordName
                        : std::string())
                + ", raw-class="
                + (rawSource
                        != data->m_opaqueDwgSourceFrames.end()
                        ? rawSource->second.m_className
                        : std::string())
                + ", raw-frame="
                + std::to_string(
                    rawSource
                        != data->m_opaqueDwgSourceFrames.end())
                + ", raw-type="
                + std::to_string(
                    rawSource
                        != data->m_opaqueDwgSourceFrames.end()
                            ? rawSource->second.m_objectType
                            : -1)
                + ")");
    if (!selectedBlockRepresentationData.insert(child)
            .second)
        return reject(
            ExtensionGraphFailure::InvalidGraph,
            "BLOCKREPRESENTATIONDATA target is aliased by multiple dictionary entries");
    if (!examineEdge()
        || m_extensionGraphStats.visitedNodes
            >= m_extensionGraphLimits.maxNodes
        || m_extensionGraphStats.stagedHandles
            >= m_extensionGraphLimits.maxStagedHandles)
        return reject(
            ExtensionGraphFailure::StagedHandleLimit);
    ++m_extensionGraphStats.visitedNodes;
    ++m_extensionGraphStats.stagedHandles;
    m_extensionBlockRepresentationDataHandles.push_back(
        child);
    m_extensionBlockRepresentationDataSources.push_back(
        object);
    return true;
}

template<typename GraphFrame, typename GraphState, typename Reject,
         typename ExamineEdge, typename QueueTarget,
         typename FindDictionaryEntryTargetOwner>
bool dx_iface::processExtensionGraphEntriesPhase(
        dx_data* data,
        GraphFrame& frame,
        GraphState& graphState,
        Reject&& reject,
        ExamineEdge&& examineEdge,
        QueueTarget&& queueTarget,
        FindDictionaryEntryTargetOwner&& findDictionaryEntryTargetOwner) {
    using Phase = decltype(frame.phase);
    auto& dictionaries = std::get<0>(graphState);
    auto& sortEntsOutput = std::get<1>(graphState);
    auto& associativeRecords = std::get<9>(graphState);
    auto& dictionaryVars = std::get<13>(graphState);
    auto& cellStyleMaps = std::get<25>(graphState);
    auto& blockRepresentationData = std::get<36>(graphState);
    auto& visiting = std::get<43>(graphState);
    auto& dictionaryVarMemberships = std::get<48>(graphState);
    if (frame.dictionary != nullptr
        || frame.dictionaryWithDefault != nullptr) {
        const std::vector<DRW_Dictionary::Entry>* entries =
            frame.dictionaryWithDefault != nullptr
                ? &frame.dictionaryWithDefault->m_entries
                : &frame.dictionary->m_entries;
        if (frame.dictionary != nullptr
            && m_selectedDwgAssociativeSource != data) {
            const auto sortProjection =
                m_sortDictionaryOutputs.find(
                    frame.dictionary->handle);
            if (sortProjection
                != m_sortDictionaryOutputs.end()) {
                std::size_t noOpNamedSortTables = 0u;
                bool sourceProjectionIsNoOp = true;
                for (const DRW_Dictionary::Entry& entry :
                     frame.dictionary->m_entries) {
                    if (layoutSymbolKey(entry.m_name)
                        != "ACAD_SORTENTS")
                        continue;
                    const DRW_SortEntsTable* table = nullptr;
                    for (const DRW_SortEntsTable& candidate :
                         data->sortEntsTables) {
                        if (candidate.handle
                            != entry.m_handle)
                            continue;
                        if (table != nullptr) {
                            sourceProjectionIsNoOp = false;
                            break;
                        }
                        table = &candidate;
                    }
                    if (!sourceProjectionIsNoOp
                        || table == nullptr
                        || table->parentHandle
                            != frame.dictionary->handle
                        || !table->m_entityHandles.empty()
                        || !table->m_sortHandles.empty()
                        || (!table->reactorHandles.empty()
                            && table->reactorHandles
                                != std::vector<std::uint32_t>{
                                    frame.dictionary->handle})) {
                        sourceProjectionIsNoOp = false;
                        break;
                    }
                    const auto owner = std::find_if(
                        data->blockRecords.begin(),
                        data->blockRecords.end(),
                        [&table](
                            const DRW_Block_Record& record) {
                            return record.handle
                                == table->m_blockOwnerHandle;
                        });
                    if (owner == data->blockRecords.end()
                        || owner->xDictHandle
                            != frame.dictionary->handle) {
                        sourceProjectionIsNoOp = false;
                        break;
                    }
                    const std::string ownerName =
                        layoutSymbolKey(owner->name);
                    if (ownerName == "*MODEL_SPACE"
                        || ownerName == "*PAPER_SPACE") {
                        sourceProjectionIsNoOp = false;
                        break;
                    }
                    ++noOpNamedSortTables;
                }
                if (sourceProjectionIsNoOp
                    && noOpNamedSortTables == 1u)
                    entries =
                        &sortProjection->second.m_entries;
            }
        }
        if (frame.dictionary != nullptr
            && m_selectedDwgAssociativeSource == data) {
            const auto projection =
                m_selectedDwgAssociativeDictionaryOutputs.find(
                    frame.dictionary->handle);
            if (projection
                != m_selectedDwgAssociativeDictionaryOutputs.end())
                entries = &projection->second.m_entries;
        }
        if (frame.index >= entries->size()) {
            frame.phase = Phase::Leave;
            return true;
        }
        if (!examineEdge())
            return false;
        const DRW_Dictionary::Entry& dictionaryEntry =
            (*entries)[frame.index];
        if (frame.dictionaryWithDefault != nullptr
            && dictionaryEntry.m_handle
                == frame.dictionaryWithDefault->m_defaultEntryHandle) {
            ++frame.index;
            return true;
        }
        const std::uint32_t child = dictionaryEntry.m_handle;
        std::string dictionaryKey = dictionaryEntry.m_name;
        for (char& character : dictionaryKey) {
            if (character >= 'a' && character <= 'z')
                character = static_cast<char>(
                    character - 'a' + 'A');
        }
        ++frame.index;
        if (dictionaryKey == "ACAD_SORTENTS") {
            const auto sortEnts =
                sortEntsOutput.find(child);
            if (frame.dictionary == nullptr
                || frame.dictionaryWithDefault != nullptr
                || sortEnts == sortEntsOutput.end()
                || sortEnts->second->parentHandle
                    != frame.handle)
                return reject(
                    ExtensionGraphFailure::InvalidGraph,
                    "ACAD_SORTENTS entry is not the validated SORTENTSTABLE owned by this dictionary: dictionary="
                        + std::to_string(frame.handle)
                        + " target="
                        + std::to_string(child)
                        + " projected="
                        + std::to_string(
                            m_sortDictionaryOutputs.count(
                                frame.handle))
                        + " typed="
                        + std::to_string(
                            std::count_if(
                                data->sortEntsTables.begin(),
                                data->sortEntsTables.end(),
                                [child](
                                    const DRW_SortEntsTable& table) {
                                    return table.handle == child;
                                })));
            // SORTENTSTABLE has its own source-membership and
            // output projection planner. Its validated entry
            // is a typed edge, not a generic OBJECT target.
            return true;
        }
        static constexpr char cellStyleMapKey[] =
            "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP";
        const bool isCellStyleMapKey =
            dictionaryKey == cellStyleMapKey;
        const auto cellStyleMap = cellStyleMaps.find(child);
        if (isCellStyleMapKey
            || cellStyleMap != cellStyleMaps.end())
            return processExtensionGraphCellStyleMapEntry(data, frame, graphState,
                child, isCellStyleMapKey, cellStyleMap, reject);
        if ((dictionaryKey == "ACAD_ENHANCEDBLOCK"
             || dictionaryKey
                 == "ACDBDYNAMICBLOCKROUNDTRIPPURGEPREVENTER")
            && frame.dictionary != nullptr
            && hasAc1024DynamicBlockOwnerDictionary(
                *data, frame.handle)) {
            // Owner/target relationships are validated here;
            // complete dynamic-block output eligibility is a
            // separate preflight gate.
            return true;
        }
        if (layoutSymbolKey(dictionaryKey) == "SPATIAL"
            && frame.dictionary != nullptr
            && data->spatialFilterImport.ownerGraphComplete
            && std::count_if(
                data->spatialFilters.begin(), data->spatialFilters.end(),
                [&frame, child](const DRW_SpatialFilter& filter) {
                    return filter.handle == child
                        && filter.parentHandle == frame.handle;
                }) == 1u) {
            // SPATIAL_FILTER has a bounded owner-graph validator and an
            // independent output planner. Its typed target is not a generic
            // extension-object frame, so do not send it through the generic
            // dictionary target inventory a second time.
            return true;
        }
        if (layoutSymbolKey(dictionaryKey) == "ACAD_FIELDLIST"
            && frame.dictionary != nullptr
            && data->hasCompleteAutoCadFieldGraph()
            && std::count_if(data->fieldLists.begin(),
                data->fieldLists.end(), [&frame, child](
                        const DRW_FieldList& list) {
                    return list.handle == child
                        && list.parentHandle == frame.handle;
                }) == 1u
            && std::count_if(data->rawFieldLists.begin(),
                data->rawFieldLists.end(), [&frame, child](
                        const DRW_RawDxfObject& raw) {
                    return raw.handle == child
                        && raw.parentHandle == frame.handle;
                }) == 1u) {
            // FIELDLIST has a dedicated typed/raw field-graph validator and
            // serializer. Its rooted source record is outside the generic
            // OBJECTS inventory, so hand off only the exact closed NOD edge.
            return true;
        }
        if (dictionaryKey == "360"
            && frame.dictionary != nullptr
            && frame.dictionaryWithDefault == nullptr
            && data->sourceFormat
                == dx_source_format::DWG
            && data->sourceVersion == DRW::AC1024
            && frame.dictionary->hardOwner == 0
            && frame.dictionary->hasCompleteDwgEntries()
            && frame.dictionary->parentHandle
                == data->namedObjectDictionary.handle
            && data->hasNamedObjectDictionary
            && data->namedObjectDictionary.handle != 0u
            && data->namedObjectDictionary.hardOwner == 0
            && std::count_if(
                data->namedObjectDictionary.m_entries.begin(),
                data->namedObjectDictionary.m_entries.end(),
                [&frame](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_SUN"
                        && entry.m_handle == frame.handle;
                }) == 1u
            && std::count_if(
                frame.dictionary->m_entries.begin(),
                frame.dictionary->m_entries.end(),
                [&child](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "360"
                        && entry.m_handle == child;
                }) == 1u
            && std::count_if(
                data->suns.begin(), data->suns.end(),
                [&frame, child](const DRW_Sun& sun) {
                    return sun.handle == child
                        && sun.parentHandle == frame.handle;
                }) == 1u) {
            // The dedicated SUN graph validator performs the
            // full NOD alias, item-role, target-uniqueness,
            // and reciprocal-parent checks before output.
            return true;
        }
        std::size_t targetMatches = 0;
        const std::uint32_t targetOwner =
            findDictionaryEntryTargetOwner(child,
                                           targetMatches);
        if (targetMatches != 1u)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "dictionary entry target is missing or ambiguous: owner="
                    + std::to_string(frame.handle) + " target=" + std::to_string(child));
        if (targetOwner != frame.handle)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "dictionary entry target does not name its containing dictionary as owner");
        const auto blockRepresentation =
            blockRepresentationData.find(child);
        if (blockRepresentation != blockRepresentationData.end())
            return processExtensionGraphBlockRepresentationEntry(
                data, frame, graphState, child, dictionaryKey,
                blockRepresentation, reject, examineEdge);
        if (visiting.count(child) != 0u) {
            const auto associative =
                associativeRecords.find(child);
            const auto childDictionary =
                dictionaries.find(child);
            const bool reciprocalNetworkOwner =
                dictionaryKey == "ACAD_ASSOCNETWORK"
                && associative != associativeRecords.end()
                && layoutSymbolKey(
                    associative->second->m_recordName)
                    == "ACDBASSOCNETWORK"
                && associative->second->parentHandle
                    == frame.handle;
            const bool reciprocalSortDictionaryOwner =
                dictionaryKey == "ACAD_ASSOCNETWORK"
                && childDictionary != dictionaries.end()
                && childDictionary->second->parentHandle
                    == frame.handle
                && std::find(m_sortDictionaryHandles.begin(),
                             m_sortDictionaryHandles.end(),
                             child)
                    != m_sortDictionaryHandles.end()
                && std::find(m_sortDictionaryHandles.begin(),
                             m_sortDictionaryHandles.end(),
                             frame.handle)
                    != m_sortDictionaryHandles.end();
            bool reciprocalBlockNetworkDictionaryOwner = false;
            if (dictionaryKey == "ACAD_ASSOCNETWORK"
                && childDictionary != dictionaries.end()
                && childDictionary->second->parentHandle
                    == frame.handle
                && childDictionary->second->reactorHandles
                    == std::vector<std::uint32_t>{frame.handle}
                && !childDictionary->second->countCap
                && childDictionary->second->m_entries.size()
                    == 1u
                && (data->sourceFormat == dx_source_format::DWG
                    ? childDictionary->second
                        ->hasCompleteDwgEntries()
                    : childDictionary->second
                        ->hasCompleteDxfEntries())) {
                const bool blockRecordXdict =
                    frame.dictionary != nullptr
                    && std::any_of(
                        data->blockRecords.begin(),
                        data->blockRecords.end(),
                        [&frame](
                            const DRW_Block_Record& record) {
                            return record.handle
                                    == frame.dictionary
                                        ->parentHandle
                                && record.xDictHandle
                                    == frame.handle;
                        });
                const DRW_Dictionary::Entry& networkEntry =
                    childDictionary->second->m_entries.front();
                const auto nestedNetwork =
                    associativeRecords.find(
                        networkEntry.m_handle);
                if (blockRecordXdict
                    && layoutSymbolKey(networkEntry.m_name)
                        == "ACAD_ASSOCNETWORK"
                    && nestedNetwork
                        != associativeRecords.end()
                    && layoutSymbolKey(
                           nestedNetwork->second->m_recordName)
                        == "ACDBASSOCNETWORK"
                    && nestedNetwork->second->parentHandle
                        == childDictionary->first
                    && nestedNetwork->second->reactorHandles
                        == std::vector<std::uint32_t>{
                            childDictionary->first}
                    && nestedNetwork->second
                        ->m_owningNetworkHandle != 0u) {
                    const auto ownerNetwork =
                        associativeRecords.find(
                            nestedNetwork->second
                                ->m_owningNetworkHandle);
                    reciprocalBlockNetworkDictionaryOwner =
                        ownerNetwork
                            != associativeRecords.end()
                        && layoutSymbolKey(
                               ownerNetwork->second
                                   ->m_recordName)
                            == "ACDBASSOCNETWORK"
                        && std::count_if(
                            ownerNetwork->second->m_actions.begin(),
                            ownerNetwork->second->m_actions.end(),
                            [&nestedNetwork](
                                const DRW_AssociativeHandleRef& ref) {
                                return ref.m_handle
                                        == nestedNetwork->first
                                    && !ref.m_isOwned;
                            }) == 1;
                }
            }
            const bool selectedReciprocalParentDictionary =
                dictionaryKey == "ACAD_ASSOCNETWORK"
                && m_selectedDwgAssociativeSource == data
                && std::any_of(
                    m_selectedDwgAssociativeChildDictionaries.begin(),
                    m_selectedDwgAssociativeChildDictionaries.end(),
                    [&dictionaries, &frame, child](
                            const auto& selected) {
                        if (selected.second != child)
                            return false;
                        const auto parent = dictionaries.find(child);
                        return parent != dictionaries.end()
                            && parent->second->parentHandle
                                == frame.handle;
                    });
            if (!reciprocalNetworkOwner
                && !reciprocalSortDictionaryOwner
                && !reciprocalBlockNetworkDictionaryOwner
                && !selectedReciprocalParentDictionary)
                return reject(
                    ExtensionGraphFailure::InvalidGraph,
                    "dictionary ownership cycle is outside the reciprocal associative or SORTENTSTABLE owner profile: key="
                        + dictionaryKey + " parent="
                        + std::to_string(frame.handle)
                        + " child=" + std::to_string(child));
            // A nested network's reactor points back to its
            // containing dictionary. When its action path
            // reached the network first, the dictionary entry
            // is the reciprocal owner edge, not a second DFS
            // descent into the active network.
            return true;
        }
        if ((data->sourceFormat == dx_source_format::DXF
                || (data->sourceFormat == dx_source_format::DWG
                    && data->sourceVersion == DRW::AC1024))
            && dictionaryVars.count(child) != 0u) {
            auto& count = dictionaryVarMemberships[child];
            if (count < 2u)
                ++count;
        }
        if (!queueTarget(child, false))
            return false;
    } else {
        frame.phase = Phase::Leave;
    }
    return true;
}

template<typename GraphFrame, typename GraphState, typename Reject>
bool dx_iface::queueExtensionGraphTarget(
        dx_data* data, std::uint32_t handle, bool requireDictionary,
        std::vector<GraphFrame>& frames, GraphState& graphState, Reject&& reject) {
    using Phase = decltype(std::declval<GraphFrame>().phase);
    auto& dictionaries = std::get<0>(graphState);
    auto& dictionariesWithDefault = std::get<2>(graphState);
    const auto fieldListTarget = !requireDictionary
        && data->sourceFormat == dx_source_format::DXF
        && data->hasCompleteAutoCadFieldGraph()
        && data->fieldLists.size() == 1u
        && data->rawFieldLists.size() == 1u
        && data->fieldLists.front().handle == handle
        && data->rawFieldLists.front().handle == handle
        && data->fieldLists.front().parentHandle
            == data->namedObjectDictionary.handle
        && data->rawFieldLists.front().parentHandle
            == data->namedObjectDictionary.handle;
    if (fieldListTarget)
        return true;
    auto& xrecords = std::get<6>(graphState);
    auto& materials = std::get<7>(graphState);
    auto& underlayDefinitions = std::get<8>(graphState);
    auto& associativeRecords = std::get<9>(graphState);
    auto& dimensionAssociations = std::get<10>(graphState);
    auto& dictionaryVars = std::get<13>(graphState);
    auto& scales = std::get<15>(graphState);
    auto& mlineStyles = std::get<17>(graphState);
    auto& mleaderStyles = std::get<19>(graphState);
    auto& visualStyles = std::get<21>(graphState);
    auto& tableStyles = std::get<23>(graphState);
    auto& detailViewStyles = std::get<26>(graphState);
    auto& sectionViewStyles = std::get<28>(graphState);
    auto& plotSettings = std::get<30>(graphState);
    auto& rasterVariables = std::get<31>(graphState);
    auto& wipeoutVariables = std::get<32>(graphState);
    auto& sunStudies = std::get<33>(graphState);
    auto& renderSettings = std::get<34>(graphState);
    auto& dbColors = std::get<37>(graphState);
    auto& activeGraphHandle = std::get<71>(graphState);
    auto& activeGraphSourceHandle = std::get<72>(graphState);
    auto& activeGraphPhase = std::get<73>(graphState);
    auto& allowDxfAssociativeTraversal = std::get<74>(graphState);
    if (activeGraphHandle != 0u
        && activeGraphHandle != DRW::NoHandle
        && activeGraphHandle != handle)
        activeGraphSourceHandle = activeGraphHandle;
    activeGraphHandle = handle;
    activeGraphPhase = requireDictionary
        ? "required dictionary lookup" : "reactor target lookup";
    const auto underlayDefinition = underlayDefinitions.find(handle);
    if (!requireDictionary
        && underlayDefinition != underlayDefinitions.end()) {
        GraphFrame frame{handle};
        frame.underlayDefinition = underlayDefinition->second;
        frames.push_back(frame);
        return true;
    }
    const auto material = materials.find(handle);
    if (!requireDictionary && material != materials.end()) {
        GraphFrame frame{handle}; frame.material = material->second;
        frames.push_back(frame);
        return true;
    }
    const auto dbColor = dbColors.find(handle);
    if (!requireDictionary && dbColor != dbColors.end()) {
        GraphFrame frame{handle}; frame.dbColor = dbColor->second;
        frames.push_back(frame);
        return true;
    }
    const auto associative = associativeRecords.find(handle);
    if (!requireDictionary
        && (data->sourceFormat == dx_source_format::DWG
            || allowDxfAssociativeTraversal)
        && associative != associativeRecords.end()) {
        GraphFrame frame{handle};
        frame.associative = associative->second;
        frames.push_back(frame);
        return true;
    }
    const auto dimensionAssociation =
        dimensionAssociations.find(handle);
    if (!requireDictionary
        && dimensionAssociation != dimensionAssociations.end()) {
        GraphFrame frame{handle};
        frame.dimensionAssociation =
            dimensionAssociation->second;
        frames.push_back(frame);
        return true;
    }
    const auto dictionaryWithDefault =
        dictionariesWithDefault.find(handle);
    if (dictionaryWithDefault != dictionariesWithDefault.end()) {
        if (requireDictionary)
            return reject();
        GraphFrame frame{handle, nullptr, nullptr, nullptr, nullptr,
                    nullptr, nullptr, Phase::Enter, 0};
        frame.dictionaryWithDefault =
            dictionaryWithDefault->second;
        frames.push_back(frame);
        return true;
    }
    const auto dictionary = dictionaries.find(handle);
    if (dictionary != dictionaries.end()) {
        if (handle == 0xCu || handle == 0xDu)
            return reject();
        frames.push_back({handle, dictionary->second, nullptr, nullptr,
                          nullptr, nullptr, nullptr, Phase::Enter, 0});
        return true;
    }
    const auto record = xrecords.find(handle);
    if (record != xrecords.end()) {
        if (requireDictionary)
            return reject();
        frames.push_back({handle, nullptr, record->second, nullptr,
                          nullptr, nullptr, nullptr, Phase::Enter, 0});
        return true;
    }
    const auto dictionaryVar = dictionaryVars.find(handle);
    if (!requireDictionary && dictionaryVar != dictionaryVars.end()) {
        frames.push_back({handle, nullptr, nullptr,
                          dictionaryVar->second, nullptr, nullptr, nullptr,
                          Phase::Enter, 0});
        return true;
    }
    const auto scale = scales.find(handle);
    if (!requireDictionary && scale != scales.end()) {
        frames.push_back({handle, nullptr, nullptr, nullptr,
                          scale->second, nullptr, nullptr,
                          Phase::Enter, 0});
        return true;
    }
    const auto mlineStyle = mlineStyles.find(handle);
    if (!requireDictionary && mlineStyle != mlineStyles.end()) {
        GraphFrame frame{handle, nullptr, nullptr, nullptr, nullptr,
                    nullptr, nullptr, Phase::Enter, 0};
        frame.mlineStyle = mlineStyle->second;
        frames.push_back(frame);
        return true;
    }
    const auto mleaderStyle = mleaderStyles.find(handle);
    if (!requireDictionary && mleaderStyle != mleaderStyles.end()) {
        GraphFrame frame{handle, nullptr, nullptr, nullptr, nullptr,
                    nullptr, nullptr, Phase::Enter, 0};
        frame.mleaderStyle = mleaderStyle->second;
        frames.push_back(frame);
        return true;
    }
    const auto visualStyle = visualStyles.find(handle);
    if (!requireDictionary && visualStyle != visualStyles.end()) {
        frames.push_back({handle, nullptr, nullptr, nullptr,
                          nullptr, visualStyle->second, nullptr,
                          Phase::Enter, 0});
        return true;
    }
    const auto tableStyle = tableStyles.find(handle);
    if (!requireDictionary) {
        const auto detailViewStyle = detailViewStyles.find(handle);
        if (detailViewStyle != detailViewStyles.end()) {
            GraphFrame frame{handle, nullptr, nullptr, nullptr, nullptr,
                        nullptr, nullptr, Phase::Enter, 0};
            frame.detailViewStyle = detailViewStyle->second;
            frames.push_back(frame);
            return true;
        }
        const auto sectionViewStyle = sectionViewStyles.find(handle);
        if (sectionViewStyle != sectionViewStyles.end()) {
            GraphFrame frame{handle, nullptr, nullptr, nullptr, nullptr,
                        nullptr, nullptr, Phase::Enter, 0};
            frame.sectionViewStyle = sectionViewStyle->second;
            frames.push_back(frame);
            return true;
        }
        const auto plotSettingsTarget = plotSettings.find(handle);
        if (plotSettingsTarget != plotSettings.end()) {
            GraphFrame frame{handle, nullptr, nullptr, nullptr, nullptr,
                        nullptr, nullptr, Phase::Enter, 0};
            frame.plotSettings = plotSettingsTarget->second;
            frames.push_back(frame);
            return true;
        }
        const auto rasterVariablesTarget = rasterVariables.find(handle);
        if (rasterVariablesTarget != rasterVariables.end()) {
            GraphFrame frame{handle, nullptr, nullptr, nullptr, nullptr,
                        nullptr, nullptr, Phase::Enter, 0};
            frame.rasterVariables = rasterVariablesTarget->second;
            frames.push_back(frame);
            return true;
        }
        const auto wipeoutVariablesTarget =
            wipeoutVariables.find(handle);
        if (wipeoutVariablesTarget != wipeoutVariables.end()) {
            GraphFrame frame{handle, nullptr, nullptr, nullptr, nullptr,
                        nullptr, nullptr, Phase::Enter, 0};
            frame.wipeoutVariables = wipeoutVariablesTarget->second;
            frames.push_back(frame);
            return true;
        }
        const auto sunStudyTarget = sunStudies.find(handle);
        if (sunStudyTarget != sunStudies.end()) {
            GraphFrame frame{handle}; frame.sunStudy = sunStudyTarget->second;
            frames.push_back(frame);
            return true;
        }
        const auto renderSettingsTarget = renderSettings.find(handle);
        if (renderSettingsTarget != renderSettings.end()) {
            GraphFrame frame{handle, nullptr, nullptr, nullptr, nullptr,
                        nullptr, nullptr, Phase::Enter, 0};
            frame.renderSettings = renderSettingsTarget->second;
            frames.push_back(frame);
            return true;
        }
    }
    if (requireDictionary || tableStyle == tableStyles.end())
        return reject();
    frames.push_back({handle, nullptr, nullptr, nullptr, nullptr,
                      nullptr, tableStyle->second, Phase::Enter, 0});
    return true;
}

template<typename GraphState>
std::uint32_t dx_iface::extensionGraphDictionaryEntryOwner(
        std::uint32_t handle, std::size_t& matches, GraphState& graphState) {
    auto& dictionaries = std::get<0>(graphState);
    auto& dictionariesWithDefault = std::get<2>(graphState);
    auto& xrecords = std::get<6>(graphState);
    auto& materials = std::get<7>(graphState);
    auto& underlayDefinitions = std::get<8>(graphState);
    auto& associativeRecords = std::get<9>(graphState);
    auto& dimensionAssociations = std::get<10>(graphState);
    auto& dictionaryVars = std::get<13>(graphState);
    auto& scales = std::get<15>(graphState);
    auto& mlineStyles = std::get<17>(graphState);
    auto& mleaderStyles = std::get<19>(graphState);
    auto& visualStyles = std::get<21>(graphState);
    auto& tableStyles = std::get<23>(graphState);
    auto& detailViewStyles = std::get<26>(graphState);
    auto& sectionViewStyles = std::get<28>(graphState);
    auto& plotSettings = std::get<30>(graphState);
    auto& rasterVariables = std::get<31>(graphState);
    auto& wipeoutVariables = std::get<32>(graphState);
    auto& sunStudies = std::get<33>(graphState);
    auto& renderSettings = std::get<34>(graphState);
    auto& blockRepresentationData = std::get<36>(graphState);
    auto& dbColors = std::get<37>(graphState);
    const auto findDictionaryEntryTargetOwner =
        [&](std::uint32_t handle, std::size_t& matches) {
            std::uint32_t owner = DRW::NoHandle;
            matches = 0;
            const auto addOwner = [&](const auto& records) {
                const auto found = records.find(handle);
                if (found != records.end()) {
                    ++matches;
                    owner = found->second->parentHandle;
                }
            };
            addOwner(dictionaries);
            addOwner(dictionariesWithDefault);
            addOwner(xrecords);
            addOwner(dictionaryVars);
            addOwner(scales);
            addOwner(mlineStyles);
            addOwner(mleaderStyles);
            addOwner(visualStyles);
            addOwner(tableStyles);
            addOwner(detailViewStyles);
            addOwner(sectionViewStyles);
            addOwner(plotSettings);
            addOwner(rasterVariables);
            addOwner(wipeoutVariables);
            addOwner(sunStudies);
            addOwner(renderSettings);
            addOwner(materials);
            addOwner(dbColors);
            addOwner(associativeRecords);
            addOwner(dimensionAssociations);
            addOwner(blockRepresentationData);
            addOwner(underlayDefinitions);
            return owner;
        };

    return findDictionaryEntryTargetOwner(handle, matches);
}

template<typename GraphFrame, typename GraphState, typename Reject,
         typename ExamineEdge, typename QueueTarget>
bool dx_iface::processExtensionGraphAssociativeActions(
        dx_data* data, GraphFrame& frame, GraphState& graphState,
        Reject&& reject, ExamineEdge&& examineEdge, QueueTarget&& queueTarget) {
    using Phase = decltype(frame.phase);
    auto& dynamicBlockObjectsByHandle = std::get<11>(graphState);
    auto& visiting = std::get<43>(graphState);
    auto& visitedAssociatives = std::get<66>(graphState);
    if (frame.associative == nullptr) {
        frame.index = 0;
        frame.phase = Phase::DefaultEntry;
        return true;
    }
    if (layoutSymbolKey(frame.associative->m_recordName)
            == "ACDBASSOCNETWORK"
        && frame.index
            < frame.associative->m_actions.size()) {
        const std::uint32_t actionHandle =
            frame.associative->m_actions[frame.index++]
                .m_handle;
        if (m_selectedDwgAssociativeSource == data
            && frame.associative->handle
                == m_selectedDwgAssociativeRootHandle
            && m_selectedDwgAssociativeChildDictionaries
                .count(actionHandle) == 0u)
            return true;
        if (!examineEdge())
            return false;
        if (visiting.count(actionHandle) == 0u
            && visitedAssociatives.count(actionHandle) == 0u
            && !queueTarget(actionHandle, false))
            return false;
        return true;
    }
    if (layoutSymbolKey(frame.associative->m_recordName)
            == "ACDBASSOC2DCONSTRAINTGROUP"
        && frame.index
            < frame.associative
                   ->m_constraintActions.size()) {
        const std::uint32_t actionHandle =
            frame.associative->m_constraintActions[
                frame.index++];
        if (!examineEdge())
            return false;
        if (visiting.count(actionHandle) == 0u
            && visitedAssociatives.count(actionHandle) == 0u
            && !queueTarget(actionHandle, false))
            return false;
        return true;
    }
    if (layoutSymbolKey(frame.associative->m_recordName)
            == "ACDBASSOCVARIABLE"
        && frame.index
            < frame.associative
                   ->m_variableOwnedDependencies.size()) {
        const std::uint32_t dependencyHandle =
            frame.associative->m_variableOwnedDependencies[
                frame.index++].m_handle;
        if (!examineEdge())
            return false;
        if (visiting.count(dependencyHandle) == 0u
            && visitedAssociatives.count(dependencyHandle) == 0u
            && !queueTarget(dependencyHandle, false))
            return false;
        return true;
    }
    if (layoutSymbolKey(frame.associative->m_recordName)
            == "ACDBASSOCDEPENDENCY"
        && frame.index == 0u) {
        const std::uint32_t bodyHandle =
            frame.associative->m_dependencyBodyHandle;
        ++frame.index;
        if (bodyHandle == 0u
            || bodyHandle == DRW::NoHandle
            || !examineEdge())
            return reject(
                ExtensionGraphFailure::InvalidGraph,
                "ACDBASSOCDEPENDENCY dimension body is not reachable in the selected graph");
        const auto dynamicBody =
            dynamicBlockObjectsByHandle.find(bodyHandle);
        if (dynamicBody
            != dynamicBlockObjectsByHandle.end()) {
            if (dynamicBody->second->m_kind
                    != DRW_DynamicBlockObject::Kind::ParameterDependencyBody
                || dynamicBody->second->parentHandle
                    != frame.associative->handle
                || !dynamicBody->second->m_bodyFullyDecoded)
                return reject(
                    ExtensionGraphFailure::InvalidGraph,
                    "ACDBASSOCDEPENDENCY dynamic body has the wrong type, owner, or decode state");
            // Dynamic-block dependency bodies are captured and
            // emitted by the dynamic-block graph-set route.
            // They are not associative records and must not be
            // queued through this associative-only DFS.
            return true;
        }
        if (visiting.count(bodyHandle) == 0u
            && visitedAssociatives.count(bodyHandle) == 0u
            && !queueTarget(bodyHandle, false))
            return reject(
                ExtensionGraphFailure::InvalidGraph,
                "ACDBASSOCDEPENDENCY dimension body is not reachable in the selected graph");
        return true;
    }
    if (layoutSymbolKey(frame.associative->m_recordName)
            == "ACDBASSOCVALUEDEPENDENCY"
        && frame.index < 3u) {
        const DRW_AssociativeObject& dependency =
            *frame.associative;
        const std::uint32_t targetHandle =
            frame.index == 0u
                ? dependency.m_dependencyHandle
                : frame.index == 1u
                    ? dependency.m_readDependencyHandle
                    : dependency.m_dependencyNodeHandle;
        ++frame.index;
        if (targetHandle == 0u)
            return true;
        if (!examineEdge())
            return false;
        if (visiting.count(targetHandle) == 0u
            && visitedAssociatives.count(targetHandle) == 0u
            && !queueTarget(targetHandle, false))
            return false;
        return true;
    }
    frame.index = 0;
    frame.phase = Phase::DefaultEntry;
    return true;
}

template<typename GraphState, typename Reject, typename ExamineEdge,
         typename PreflightEdgeCandidateCount,
         typename ExamineXRecordPayloadSlot>
bool dx_iface::visitExtensionGraphTarget(
        dx_data* data, std::uint32_t handle, bool requireDictionary,
        GraphState& graphState, Reject&& reject,
        ExamineEdge&& examineEdge,
        PreflightEdgeCandidateCount&& preflightEdgeCandidateCount,
        ExamineXRecordPayloadSlot&& examineXRecordPayloadSlot) {
    auto& dictionaries = std::get<0>(graphState);
    auto& placeholders = std::get<3>(graphState);
    auto& rawPlaceholders = std::get<5>(graphState);
    auto& linetypeHandles = std::get<38>(graphState);
    auto& groupReferenceHandles = std::get<39>(graphState);
    auto& imageDefinitionOwners = std::get<40>(graphState);
    auto& generatedDictionaryOwners = std::get<41>(graphState);
    auto& blockDelimiterHandles = std::get<42>(graphState);
    auto& visiting = std::get<43>(graphState);
    auto& visitedDictionaries = std::get<44>(graphState);
    auto& visitedDictionariesWithDefault = std::get<45>(graphState);
    auto& visitedXRecords = std::get<46>(graphState);
    auto& visitedDictionaryVars = std::get<47>(graphState);
    auto& visitedScales = std::get<49>(graphState);
    auto& visitedMLineStyles = std::get<50>(graphState);
    auto& visitedMLeaderStyles = std::get<51>(graphState);
    auto& visitedVisualStyles = std::get<52>(graphState);
    auto& visitedTableStyles = std::get<53>(graphState);
    auto& visitedDetailViewStyles = std::get<56>(graphState);
    auto& visitedSectionViewStyles = std::get<57>(graphState);
    auto& visitedPlotSettings = std::get<58>(graphState);
    auto& visitedRasterVariables = std::get<59>(graphState);
    auto& visitedWipeoutVariables = std::get<60>(graphState);
    auto& visitedSunStudies = std::get<61>(graphState);
    auto& visitedRenderSettings = std::get<62>(graphState);
    auto& visitedMaterials = std::get<63>(graphState);
    auto& visitedDbColors = std::get<64>(graphState);
    auto& visitedUnderlayDefinitions = std::get<65>(graphState);
    auto& visitedAssociatives = std::get<66>(graphState);
    auto& visitedDimensionAssociations = std::get<67>(graphState);
    auto& selectedLayerStateScaleNodHandle = std::get<68>(graphState);
    auto& selectedLayerStateScaleDictionaryHandle = std::get<69>(graphState);
    auto& activeGraphHandle = std::get<71>(graphState);
    auto& activeGraphPhase = std::get<73>(graphState);
    enum class Phase {
        Enter, ExtensionDictionary, Reactors, AssociativeActions,
        DefaultEntry, Entries, Leave
    };
    struct Frame {
        std::uint32_t handle;
        const DRW_Dictionary* dictionary{nullptr};
        const DRW_XRecord* record{nullptr};
        const DRW_DictionaryVar* dictionaryVar{nullptr};
        const DRW_Scale* scale{nullptr};
        const DRW_VisualStyle* visualStyle{nullptr};
        const DRW_TableStyle* tableStyle{nullptr};
        Phase phase{Phase::Enter};
        std::size_t index{0};
        const DRW_MLineStyle* mlineStyle{nullptr};
        const DRW_MLeaderStyle* mleaderStyle{nullptr};
        const DRW_PlotSettings* plotSettings{nullptr};
        const DRW_RasterVariables* rasterVariables{nullptr};
        const DRW_WipeoutVariables* wipeoutVariables{nullptr};
        const DRW_SunStudy* sunStudy{nullptr};
        const DRW_RenderSettings* renderSettings{nullptr};
        const DRW_DictionaryWithDefault* dictionaryWithDefault{nullptr};
        const DRW_DetailViewStyle* detailViewStyle{nullptr};
        const DRW_SectionViewStyle* sectionViewStyle{nullptr};
        const DRW_Material* material{nullptr};
        const DRW_DbColor* dbColor{nullptr};
        const DRW_AssociativeObject* associative{nullptr};
        const DRW_DimensionAssociation* dimensionAssociation{nullptr};
        const DRW_UnderlayDefinition* underlayDefinition{nullptr};
    };
    std::vector<Frame> frames;
    const auto queueTarget = [&](std::uint32_t target, bool required) {
        return queueExtensionGraphTarget(data, target, required, frames,
                                         graphState, reject);
    };
    const auto findDictionaryEntryTargetOwner =
        [&](std::uint32_t target, std::size_t& matches) {
            return extensionGraphDictionaryEntryOwner(target, matches, graphState);
        };

    activeGraphPhase = "target queueing";
    if (!queueTarget(handle, requireDictionary))
        return false;
    while (!frames.empty()) {
        Frame& frame = frames.back();
        activeGraphHandle = frame.handle;
        switch (frame.phase) {
        case Phase::Enter:
            activeGraphPhase = "record entry";
            break;
        case Phase::ExtensionDictionary:
            activeGraphPhase = "extension dictionary edge";
            break;
        case Phase::Reactors:
            activeGraphPhase = "reactor edge";
            break;
        case Phase::AssociativeActions:
            activeGraphPhase = "associative action edge";
            break;
        case Phase::DefaultEntry:
            activeGraphPhase = "default dictionary entry";
            break;
        case Phase::Entries:
            activeGraphPhase = "dictionary entry";
            break;
        case Phase::Leave:
            activeGraphPhase = "record completion";
            break;
        }
        const DRW_TableEntry* entryPointer = nullptr;
        if (frame.dictionaryWithDefault != nullptr)
            entryPointer = frame.dictionaryWithDefault;
        else if (frame.dictionary != nullptr)
            entryPointer = frame.dictionary;
        else if (frame.record != nullptr)
            entryPointer = frame.record;
        else if (frame.dictionaryVar != nullptr)
            entryPointer = frame.dictionaryVar;
        else if (frame.scale != nullptr)
            entryPointer = frame.scale;
        else if (frame.visualStyle != nullptr)
            entryPointer = frame.visualStyle;
        else if (frame.tableStyle != nullptr)
            entryPointer = frame.tableStyle;
        else if (frame.detailViewStyle != nullptr)
            entryPointer = frame.detailViewStyle;
        else if (frame.sectionViewStyle != nullptr)
            entryPointer = frame.sectionViewStyle;
        else if (frame.plotSettings != nullptr)
            entryPointer = frame.plotSettings;
        else if (frame.rasterVariables != nullptr)
            entryPointer = frame.rasterVariables;
        else if (frame.wipeoutVariables != nullptr)
            entryPointer = frame.wipeoutVariables;
        else if (frame.sunStudy != nullptr)
            entryPointer = frame.sunStudy;
        else if (frame.mlineStyle != nullptr)
            entryPointer = frame.mlineStyle;
        else if (frame.mleaderStyle != nullptr)
            entryPointer = frame.mleaderStyle;
        else if (frame.renderSettings != nullptr)
            entryPointer = frame.renderSettings;
        else if (frame.material != nullptr)
            entryPointer = frame.material;
        else if (frame.dbColor != nullptr)
            entryPointer = frame.dbColor;
        else if (frame.associative != nullptr)
            entryPointer = frame.associative;
        else if (frame.dimensionAssociation != nullptr)
            entryPointer = frame.dimensionAssociation;
        else if (frame.underlayDefinition != nullptr)
            entryPointer = frame.underlayDefinition;
        if (entryPointer == nullptr)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "extension graph frame has no typed record");
        const DRW_TableEntry& entry = *entryPointer;
        switch (frame.phase) {
        case Phase::Enter:
            if (!processExtensionGraphEnterPhase(data, frame, entry, frames, graphState, reject, examineEdge, preflightEdgeCandidateCount, examineXRecordPayloadSlot))
                return false;
            break;
        case Phase::ExtensionDictionary:
            frame.phase = Phase::Reactors;
            if (entry.xDictHandle != 0) {
                if (!examineEdge()) return false;
                const auto extension = dictionaries.find(entry.xDictHandle);
                if (extension == dictionaries.end() || extension->second->parentHandle != entry.handle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "extension dictionary is missing, wrong-kind, or not owned by its referencing object");
                if (!queueTarget(entry.xDictHandle, true)) return false;
            }
            break;
        case Phase::Reactors:
            if (frame.index < entry.reactorHandles.size()) {
                const std::uint32_t reactor = entry.reactorHandles[frame.index++];
                if (!examineEdge())
                    return false;
                if (reactor == 0)
                    return reject();
                const bool directRasterVariablesNodReactor =
                    frame.rasterVariables != nullptr
                    && data->sourceFormat == dx_source_format::DWG
                    && (data->sourceVersion == DRW::AC1018
                        || data->sourceVersion == DRW::AC1021
                        || data->sourceVersion == DRW::AC1024
                        || data->sourceVersion == DRW::AC1027
                        || data->sourceVersion == DRW::AC1032)
                    && data->hasNamedObjectDictionary
                    && entry.parentHandle
                        == data->namedObjectDictionary.handle
                    && reactor == entry.parentHandle
                    && frame.rasterVariables->reactorCount() == 1
                    && entry.reactorHandles.size() == 1u;
                const bool directWipeoutVariablesNodReactor =
                    frame.wipeoutVariables != nullptr
                    && data->sourceFormat == dx_source_format::DWG
                    && (data->sourceVersion == DRW::AC1018
                        || data->sourceVersion == DRW::AC1024
                        || data->sourceVersion == DRW::AC1027
                        || data->sourceVersion == DRW::AC1032)
                    && data->hasNamedObjectDictionary
                    && entry.parentHandle == data->namedObjectDictionary.handle
                    && reactor == entry.parentHandle
                    && frame.wipeoutVariables->reactorCount() == 1
                    && entry.reactorHandles.size() == 1u;
                // Non-owning back-edges may refer to gray containment
                // nodes. Both soft/hard dictionary entries remain owning.
                const bool renderNodReactor =
                    frame.renderSettings != nullptr
                    && (frame.handle == 0x237u || frame.handle == 0x1CCu)
                    && data->sourceFormat == dx_source_format::DWG && reactor == 0xCu;
                if (!directRasterVariablesNodReactor
                    && !directWipeoutVariablesNodReactor
                    && !renderNodReactor
                    && linetypeHandles.count(reactor) == 0
                    && groupReferenceHandles.count(reactor) == 0
                    && imageDefinitionOwners.count(reactor) == 0
                    && generatedDictionaryOwners.count(reactor) == 0
                    && blockDelimiterHandles.count(reactor) == 0
                    && visiting.count(reactor) == 0
                    // The scale dictionary's NOD reactor resolves to
                    // the generated NOD after its exact root is proven.
                    && !(selectedLayerStateScaleDictionaryHandle != 0u
                        && reactor
                            == selectedLayerStateScaleNodHandle)
                    && !queueTarget(reactor, false))
                    return false;
            } else {
                frame.index = 0;
                frame.phase = Phase::AssociativeActions;
            }
            break;
        case Phase::AssociativeActions:
            if (!processExtensionGraphAssociativeActions(
                    data, frame, graphState, reject, examineEdge, queueTarget))
                return false;
            break;
        case Phase::DefaultEntry:
            if (frame.dictionaryWithDefault != nullptr) {
                const std::uint32_t defaultHandle =
                    frame.dictionaryWithDefault->m_defaultEntryHandle;
                const std::vector<std::uint32_t>* reactorTargets = nullptr;
                RawAcDbPlaceholderReferences rawReferences;
                if (data->sourceFormat == dx_source_format::DWG) {
                    const auto placeholder =
                        placeholders.find(defaultHandle);
                    if (placeholder == placeholders.end())
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "default PLACEHOLDER disappeared during graph traversal");
                    reactorTargets =
                        &placeholder->second->reactorHandles;
                } else {
                    const auto placeholder =
                        rawPlaceholders.find(defaultHandle);
                    if (placeholder == rawPlaceholders.end()
                        || !parseRawAcDbPlaceholderReferences(
                            *placeholder->second, rawReferences)
                        || rawReferences.owner != frame.handle)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "raw default PLACEHOLDER references changed during graph traversal");
                    reactorTargets = &rawReferences.reactors;
                }
                for (const std::uint32_t reactor : *reactorTargets) {
                    if (!examineEdge())
                        return false;
                    // PLACEHOLDER's documented pointer is to its
                    // owner dictionary, the WDFLT frame already gray
                    // in this rooted traversal. Do not admit unrelated
                    // reactor targets through this narrow route.
                    if (reactor != frame.handle)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "default PLACEHOLDER reactor is outside the admitted owner-dictionary closure");
                }
                if (m_extensionGraphStats.stagedHandles
                        >= m_extensionGraphLimits.maxStagedHandles
                    || m_extensionGraphStats.visitedNodes
                        >= m_extensionGraphLimits.maxNodes)
                    return reject(ExtensionGraphFailure::StagedHandleLimit);
                ++m_extensionGraphStats.stagedHandles;
                ++m_extensionGraphStats.visitedNodes;
                m_extensionPlaceholderHandles.push_back(defaultHandle);
            }
            frame.phase = Phase::Entries;
            break;
        case Phase::Entries:
            if (!processExtensionGraphEntriesPhase(data, frame, graphState, reject, examineEdge, queueTarget, findDictionaryEntryTargetOwner))
                return false;
            break;
        case Phase::Leave:
            visiting.erase(frame.handle);
            if (frame.dictionaryWithDefault != nullptr)
                visitedDictionariesWithDefault.insert(frame.handle);
            else if (frame.dictionary != nullptr)
                visitedDictionaries.insert(frame.handle);
            else if (frame.record != nullptr)
                visitedXRecords.insert(frame.handle);
            else if (frame.dictionaryVar != nullptr)
                visitedDictionaryVars.insert(frame.handle);
            else if (frame.scale != nullptr)
                visitedScales.insert(frame.handle);
            else if (frame.mlineStyle != nullptr)
                visitedMLineStyles.insert(frame.handle);
            else if (frame.mleaderStyle != nullptr)
                visitedMLeaderStyles.insert(frame.handle);
            else if (frame.visualStyle != nullptr)
                visitedVisualStyles.insert(frame.handle);
            else if (frame.detailViewStyle != nullptr)
                visitedDetailViewStyles.insert(frame.handle);
            else if (frame.sectionViewStyle != nullptr)
                visitedSectionViewStyles.insert(frame.handle);
            else if (frame.plotSettings != nullptr)
                visitedPlotSettings.insert(frame.handle);
            else if (frame.rasterVariables != nullptr)
                visitedRasterVariables.insert(frame.handle);
            else if (frame.wipeoutVariables != nullptr)
                visitedWipeoutVariables.insert(frame.handle);
            else if (frame.sunStudy != nullptr)
                visitedSunStudies.insert(frame.handle);
            else if (frame.renderSettings != nullptr)
                visitedRenderSettings.insert(frame.handle);
            else if (frame.associative != nullptr)
                visitedAssociatives.insert(frame.handle);
            else if (frame.dimensionAssociation != nullptr)
                visitedDimensionAssociations.insert(frame.handle);
            else if (frame.material != nullptr)
                visitedMaterials.insert(frame.handle);
            else if (frame.dbColor != nullptr)
                visitedDbColors.insert(frame.handle);
            else if (frame.underlayDefinition != nullptr)
                visitedUnderlayDefinitions.insert(frame.handle);
            else
                visitedTableStyles.insert(frame.handle);
            frames.pop_back();
            break;
        }
    }
    return true;
}

void dx_iface::captureDwgModelDocViewStyleGraphOutput(
        dx_data* data,
        const std::unordered_map<std::uint32_t, const DRW_Dictionary*>& dictionaries,
        const std::unordered_map<std::uint32_t, const DRW_XRecord*>& xrecords,
        const std::unordered_map<std::uint32_t, const DRW_DetailViewStyle*>& detailViewStyles,
        const std::unordered_map<std::uint32_t, const DRW_SectionViewStyle*>& sectionViewStyles) {
    // Freeze the exact AC1021 ModelDocViewStyle source profile whose
    // NOD, nested dictionaries, extension dictionaries, and XRECORD
    // children are proven by the physical selected-output receipt.
    if (data->sourceFormat == dx_source_format::DWG
        && data->sourceVersion == DRW::AC1021
        && data->hasNamedObjectDictionary
        && data->namedObjectDictionary.handle == 0xCu
        && data->detailViewStyles.size() == 2u
        && data->sectionViewStyles.size() == 2u
        && data->hasSingleSuccessfulModelDocViewStyleImport()
        && data->hasClosedModelDocViewStyleResourceReferences()) {
        const auto findDictionary = [&dictionaries](std::uint32_t handle)
                -> const DRW_Dictionary* {
            const auto found = dictionaries.find(handle);
            return found == dictionaries.end() ? nullptr : found->second;
        };
        const auto findXrecord = [&xrecords](std::uint32_t handle)
                -> const DRW_XRecord* {
            const auto found = xrecords.find(handle);
            return found == xrecords.end() ? nullptr : found->second;
        };
        const auto rootEdge = [data](const char* name,
                                      std::uint32_t target) {
            return std::count_if(
                data->namedObjectDictionary.m_entries.begin(),
                data->namedObjectDictionary.m_entries.end(),
                [name, target](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == name
                        && entry.m_handle == target;
                }) == 1;
        };
        const auto dictionaryProfile = [data](
                const DRW_Dictionary* dictionary, std::uint32_t handle,
                std::uint32_t first, std::uint32_t second) {
            return dictionary != nullptr
                && dictionary->handle == handle
                && dictionary->parentHandle
                    == data->namedObjectDictionary.handle
                && dictionary->reactorHandles
                    == std::vector<std::uint32_t>{
                        data->namedObjectDictionary.handle}
                && dictionary->m_entries.size() == 2u
                && dictionary->m_entries[0].m_name == "Imperial24"
                && dictionary->m_entries[0].m_handle == first
                && dictionary->m_entries[1].m_name == "Metric50"
                && dictionary->m_entries[1].m_handle == second
                && dictionary->hasCompleteDwgEntries();
        };
        const auto styleFrame = [data](std::uint32_t handle, int type,
                const char* className, std::uint32_t owner) {
            const auto frame = data->m_opaqueDwgSourceFrames.find(
                {data->importGeneration, handle});
            return frame != data->m_opaqueDwgSourceFrames.end()
                && frame->second.m_handle == handle
                && frame->second.m_version == DRW::AC1021
                && frame->second.m_objectType == type
                && frame->second.m_className == className
                && frame->second.m_recordName
                    == (type == 516 ? "ACDBDETAILVIEWSTYLE"
                                    : "ACDBSECTIONVIEWSTYLE")
                && frame->second.m_parentHandle == owner
                && frame->second.m_isCustomClass
                && frame->second.m_commonHandleDataValidated
                && drwDwgCommonLinkEvidenceValidated(
                    frame->second.m_commonLinkEvidence);
        };
        const auto addStyleExtension = [&](std::uint32_t styleHandle,
                std::uint32_t extensionHandle,
                std::map<std::uint32_t, DRW_Dictionary>& dictionariesOut,
                std::map<std::uint32_t, DRW_XRecord>& xrecordsOut) {
            const DRW_Dictionary* dictionary =
                findDictionary(extensionHandle);
            if (dictionary == nullptr
                || dictionary->handle != extensionHandle
                || dictionary->parentHandle != styleHandle
                || dictionary->m_entries.size() != 1u
                || dictionary->m_entries.front().m_name
                    != "ACAD_XREC_ROUNDTRIP"
                || !dictionary->hasCompleteDwgEntries())
                return false;
            const std::uint32_t xrecordHandle =
                dictionary->m_entries.front().m_handle;
            const DRW_XRecord* xrecord = findXrecord(xrecordHandle);
            if (xrecord == nullptr || xrecord->handle != xrecordHandle
                || xrecord->parentHandle != extensionHandle
                || xrecord->reactorHandles
                    != std::vector<std::uint32_t>{extensionHandle})
                return false;
            return dictionariesOut.emplace(
                        extensionHandle, *dictionary).second
                && xrecordsOut.emplace(xrecordHandle, *xrecord).second;
        };
        bool profile = rootEdge("ACAD_DETAILVIEWSTYLE", 0x21Bu)
            && rootEdge("ACAD_SECTIONVIEWSTYLE", 0x219u)
            && dictionaryProfile(findDictionary(0x21Bu), 0x21Bu,
                                 0x18082u, 0x21Cu)
            && dictionaryProfile(findDictionary(0x219u), 0x219u,
                                 0x18081u, 0x21Au);
        std::map<std::uint32_t, DRW_Dictionary> extDictionaries;
        std::map<std::uint32_t, DRW_XRecord> extXrecords;
        for (const std::uint32_t handle : {0x18082u, 0x21Cu}) {
            const auto style = detailViewStyles.find(handle);
            const std::uint32_t expectedExtension =
                handle == 0x18082u ? 246841u : 246835u;
            const bool foundStyle = style != detailViewStyles.end();
            const bool validFrame = foundStyle
                && styleFrame(handle, 516, "AcDbDetailViewStyle", 0x21Bu);
            const bool validExtension = foundStyle
                && addStyleExtension(handle, style->second->xDictHandle,
                                     extDictionaries, extXrecords);
            profile = profile && style != detailViewStyles.end()
                && style->second->parentHandle == 0x21Bu
                && style->second->xDictHandle == expectedExtension
                && style->second->m_arrowSymbolHandle == 0u
                && validFrame && validExtension;
            if (profile)
                m_dwgDetailViewStyleOutputSources.emplace(
                    handle, *style->second);
        }
        for (const std::uint32_t handle : {0x18081u, 0x21Au}) {
            const auto style = sectionViewStyles.find(handle);
            const std::uint32_t expectedExtension =
                handle == 0x18081u ? 246839u : 246833u;
            const bool foundStyle = style != sectionViewStyles.end();
            const bool validFrame = foundStyle
                && styleFrame(handle, 515, "AcDbSectionViewStyle", 0x219u);
            const bool validExtension = foundStyle
                && addStyleExtension(handle, style->second->xDictHandle,
                                     extDictionaries, extXrecords);
            profile = profile && style != sectionViewStyles.end()
                && style->second->parentHandle == 0x219u
                && style->second->xDictHandle == expectedExtension
                && style->second->m_arrowStartSymbolHandle == 0u
                && style->second->m_arrowEndSymbolHandle == 0u
                && validFrame && validExtension;
            if (profile)
                m_dwgSectionViewStyleOutputSources.emplace(
                    handle, *style->second);
        }
        if (profile && m_dwgDetailViewStyleOutputSources.size() == 2u
            && m_dwgSectionViewStyleOutputSources.size() == 2u
            && extDictionaries.size() == 4u && extXrecords.size() == 4u) {
            m_dwgModelDocViewStyleDictionarySources.emplace(
                0x21Bu, *findDictionary(0x21Bu));
            m_dwgModelDocViewStyleDictionarySources.emplace(
                0x219u, *findDictionary(0x219u));
            m_dwgModelDocViewStyleDictionarySources.insert(
                extDictionaries.begin(), extDictionaries.end());
            m_dwgModelDocViewStyleXRecordSources = std::move(extXrecords);
            m_dwgModelDocViewStyleNamedObjectDictionarySource =
                data->namedObjectDictionary;
            m_dwgModelDocViewStyleOutputOwner = data;
            m_dwgModelDocViewStyleOutputGeneration =
                data->importGeneration;
            m_dwgModelDocViewStyleRootCaptured = true;
        } else {
            m_dwgDetailViewStyleOutputSources.clear();
            m_dwgSectionViewStyleOutputSources.clear();
        }
    }
}
