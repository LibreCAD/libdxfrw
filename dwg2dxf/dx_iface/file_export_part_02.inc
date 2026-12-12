
bool dx_iface::prepareDxfExportWriterInputPlan(
        const std::string& file, DRW::Version v, bool binary, bool debug,
        bool requireResolvedOwners, DRW::DxfTextWritePolicy targetTextPolicy,
        const char*& exportStage,
        const DRW_Dictionary*& sourceImageDictionary) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    if (!prepareDxfRenderPresetSources(v, binary)) {
        reportPreflightFailure("RenderSettings body edit is ambiguous, unsupported or over budget");
        return false;
    }
    const char* renderSettingsFailure = nullptr;
    if (!validateRenderSettingsGraph(*cData, v, &renderSettingsFailure)) {
        reportPreflightFailure(renderSettingsFailure != nullptr
                                   ? renderSettingsFailure
                                   : "RenderSettings graph closure");
        return false;
    }
    const char* plotSettingsFailure = nullptr;
    if (!validatePlotSettingsGraph(*cData, v, &plotSettingsFailure)) {
        reportPreflightFailure(plotSettingsFailure != nullptr
                                   ? plotSettingsFailure
                                   : "standalone PLOTSETTINGS graph closure");
        return false;
    }
    if (!prepareDwgIdBufferOutput(v)) {
        reportPreflightFailure("IDBUFFER physical source and member graph");
        return false;
    }
    if (!prepareDxfHeaderMaterial(v)) {
        reportPreflightFailure("HEADER material carrier capture incomplete, unsupported, or over budget");
        return false;
    }
    if (!prepareDxfLayerMaterials(v)) {
        reportPreflightFailure("LAYER material carrier capture incomplete, unsupported, or over budget");
        return false;
    }
    if (!prepareDxfLayerPlot(v, requireResolvedOwners)) {
        reportPreflightFailure("LAYER plot-style carrier capture incomplete, unsupported, or over budget");
        return false;
    }
    if (cData->m_dxfWideProjection
        && (!m_dxfLayerMaterialState.auditedDefaultPlotSource
            || !hasUnchangedDxfWideProjection(false))) {
        reportPreflightFailure("wide DXF graph source/alias binding is incomplete or changed");
        return false;
    }
    if (!prepareDxfFullStyles(v)) {
        reportPreflightFailure("STYLE carrier capture incomplete, unsupported, or over budget");
        return false;
    }
    if (!prepareDxfCommonReferences(v, 347, m_dxfMaterialReferenceState)) {
        reportPreflightFailure("common material reference capture incomplete, unsupported, or over budget");
        return false;
    }
    if (!prepareDxfShadeConsumers(v)) {
        reportPreflightFailure("shade consumer binding capture incomplete or over budget");
        return false;
    }
    if (!cData->dataStorageSections.empty()
        && (!cData->rawProxyObjects.empty()
            || !cData->dxfClasses.empty()
            || cData->dwgProxyEntityPresent)) {
        // The narrow DWG DataStorage projection owns its four CLASS ordinal
        // slots. Do not silently discard unrelated custom classes/proxies.
        reportPreflightFailure("mixed source DXF classes/proxies with ACDS data");
        return false;
    }
    exportStage = "writer setup and source-output planning";
    dxfW = new dxfRW(file.c_str());
    if (needsDxfMLineNoRawSectionsGuard()
        && !dxfW->setDxfNoRawSectionsWriteGuard(true)) {
        reportPreflightFailure("MLINE geometry edit requires the qualified no-raw-section profile");
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    const DRW_Block* modelSpaceBlock = nullptr;
    const DRW_Block* paperSpaceBlock = nullptr;
    const DRW_Block* modelSpaceFooter = nullptr;
    const DRW_Block* paperSpaceFooter = nullptr;
    bool fixedBlockIdentityAmbiguous = false;
    bool fixedFooterIdentityAmbiguous = false;
    for (const dx_ifaceBlock* block : cData->blocks) {
        if (block == nullptr || !isFixedSpaceBlock(block))
            continue;
        std::string name = block->name;
        for (char& ch : name) {
            if (ch >= 'a' && ch <= 'z')
                ch = static_cast<char>(ch - 'a' + 'A');
        }
        const DRW_Block** selectedBlock = name == "*MODEL_SPACE"
            ? &modelSpaceBlock : &paperSpaceBlock;
        if (*selectedBlock != nullptr) {
            fixedBlockIdentityAmbiguous = true;
            break;
        }
        *selectedBlock = block;
        if (!block->hasEndBlockData)
            continue;
        const DRW_Block** selected = name == "*MODEL_SPACE"
            ? &modelSpaceFooter : &paperSpaceFooter;
        if (*selected != nullptr) {
            fixedFooterIdentityAmbiguous = true;
            break;
        }
        *selected = &block->endBlockData;
    }
    if (fixedBlockIdentityAmbiguous || fixedFooterIdentityAmbiguous
        || !dxfW->setFixedSpaceBlockBeginCarriers(modelSpaceBlock,
                                                  paperSpaceBlock)
        || !dxfW->setFixedSpaceBlockEndCarriers(modelSpaceFooter,
                                                paperSpaceFooter)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    dxfW->setDxfTextWritePolicy(targetTextPolicy);
    std::map<dxfRW::ImageDefinitionKey, dxfRW::ImageDefinitionPlanEntry> imageDefinitionsToPlan;
    bool imageDefinitionPlanValid = true;
    const auto collectImageDefinitions = [this, &imageDefinitionsToPlan,
                                           &imageDefinitionPlanValid](
            const std::list<DRW_Entity*>& entities) {
        for (const DRW_Entity* entity : entities) {
            if (entity == nullptr || entity->eType != DRW::IMAGE)
                continue;
            const auto* image = dynamic_cast<const dx_ifaceImg*>(entity);
            if (image == nullptr || image->ref == 0
                || image->ref == DRW::NoHandle)
                continue;
            const dxfRW::ImageDefinitionKey key{
                image->sourceImportGeneration, image->ref};
            if (cData->conflictingImageDefinitions.count(key) != 0
                || cData->invalidImageDefinitionGenerations.count(
                       image->sourceImportGeneration) != 0) {
                imageDefinitionPlanValid = false;
                return;
            }
            const DRW_ImageDef* definition = cData->findImageDefinition(
                image->sourceImportGeneration, image->ref);
            if (definition == nullptr) {
                // Authored records with a caller-supplied path retain the
                // legacy filename route. Imported identities must resolve to
                // their full source object or the output graph is ambiguous.
                if (image->sourceImportGeneration != 0) {
                    imageDefinitionPlanValid = false;
                    return;
                }
                continue;
            }
            try {
                auto inserted = imageDefinitionsToPlan.emplace(key, dxfRW::ImageDefinitionPlanEntry{});
                auto& planned = inserted.first->second;
                if (inserted.second) {
                    planned.importGeneration = key.first;
                    planned.sourceHandle = key.second;
                    planned.definition = *definition;
                }
                if (image->m_imageDefReactorHandle != 0u) {
                    const auto reactor = cData->imageDefinitionReactors.find(
                        {key.first, image->m_imageDefReactorHandle});
                    if (reactor == cData->imageDefinitionReactors.end()) {
                        imageDefinitionPlanValid = false; return;
                    }
                    planned.selectedReactors.push_back(reactor->second);
                }
            } catch (...) {
                imageDefinitionPlanValid = false;
                return;
            }
        }
    };
    if (cData->mBlock != nullptr)
        collectImageDefinitions(cData->mBlock->ent);
    for (const dx_ifaceBlock* block : cData->blocks) {
        if (block != nullptr)
            collectImageDefinitions(block->ent);
    }
    {
        std::map<dx_data::ImageDefinitionKey, const DRW_ImageDef*> rooted;
        const auto accept = []() { return true; };
        try {
            if (!collectRootedImageDefinitions(*cData, sourceImageDictionary, rooted, accept, accept))
                imageDefinitionPlanValid = false;
            std::size_t retained = 0u;
            for (const auto& entry : rooted) {
                std::size_t bytes = 0u;
                if (!addImageDefinitionRetainedBytes(*entry.second, bytes)
                    || bytes > ImageDefinitionCaptureMaxRetainedBytes - retained) {
                    imageDefinitionPlanValid = false; break;
                }
                retained += bytes;
            }
            if (!imageDefinitionPlanValid) {
                reportPreflightFailure("IMAGE dictionary definition inventory is incomplete or over budget");
                delete dxfW; dxfW = nullptr; return false;
            }
            for (const auto& entry : rooted) {
                auto inserted = imageDefinitionsToPlan.emplace(entry.first, dxfRW::ImageDefinitionPlanEntry{});
                if (inserted.second) {
                    inserted.first->second.importGeneration = entry.first.first;
                    inserted.first->second.sourceHandle = entry.first.second;
                    inserted.first->second.definition = *entry.second;
                }
            }
        } catch (...) { imageDefinitionPlanValid = false; }
    }
    if (!imageDefinitionPlanValid) {
        reportPreflightFailure(
            "IMAGE source-definition identity/metadata graph is ambiguous");
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    std::vector<dxfRW::ImageDefinitionPlanEntry> imageDefinitionPlan;
    try {
        imageDefinitionPlan.reserve(imageDefinitionsToPlan.size());
        for (auto& entry : imageDefinitionsToPlan) {
            imageDefinitionPlan.push_back(std::move(entry.second));
            if (!dxfW->reserveHandle(entry.first.second))
                imageDefinitionPlanValid = false;
        }
    } catch (...) {
        imageDefinitionPlanValid = false;
    }
    // The sorted plan now owns the definitions; release the staging nodes and
    // their duplicate keys before the writer processes the rest of the file.
    imageDefinitionsToPlan.clear();
    const bool imageDefinitionPlanInstalled = imageDefinitionPlanValid
        && dxfW->setImageDefinitionPlan(std::move(imageDefinitionPlan));
    // setImageDefinitionPlan consumes each definition but takes the vector by
    // rvalue reference, so its moved-from element buffer is still ours to free.
    std::vector<dxfRW::ImageDefinitionPlanEntry>().swap(imageDefinitionPlan);
    if (!imageDefinitionPlanInstalled) {
        reportPreflightFailure("IMAGE source-definition plan setup failed");
        delete dxfW;
        dxfW = nullptr;
        return false;
    }



    return true;
}

bool dx_iface::reserveDxfExportSourceHandles(
        const std::vector<DRW_AssociativeObject>* associativeSourceObjects) {
    // Associative source IDs participate in the shared DXF identity space,
    // even while strict graph closure still keeps these records from output.
    // Reserve them before collision replacements and generated records mint IDs.
    if (associativeSourceObjects != nullptr) {
        for (const DRW_AssociativeObject& object :
             *associativeSourceObjects) {
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !dxfW->reserveHandle(object.handle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
    }
    for (const DRW_Dictionary& dictionary : cData->dictionaries) {
        if (dictionary.handle != 0 && !dxfW->reserveHandle(dictionary.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_DictionaryWithDefault& dictionary :
         cData->dictionaryWithDefaults) {
        if (dictionary.handle == 0 || dictionary.handle == DRW::NoHandle
            || !dxfW->reserveHandle(dictionary.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const auto& output : m_dwgIdBufferState.outputs) {
        if (!dxfW->reserveHandle(output.object.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_AcDbPlaceholder& placeholder : cData->placeholders) {
        if (placeholder.handle == 0 || placeholder.handle == DRW::NoHandle
            || !dxfW->reserveHandle(placeholder.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_RawDxfObject& placeholder : cData->rawPlaceholders) {
        if (placeholder.handle == 0 || placeholder.handle == DRW::NoHandle
            || !dxfW->reserveHandle(placeholder.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_Layout& layout : cData->layouts) {
        if (layout.handle != 0 && !dxfW->reserveHandle(layout.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_PlotSettings& settings : cData->plotSettings) {
        if (!dxfW->reserveHandle(settings.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionGeoDataHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionRasterVariablesHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionWipeoutVariablesHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionSunStudyHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW; dxfW = nullptr; return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudExDefinitionHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudExReactorHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudClassicDefinitionHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudClassicReactorHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_UCS& ucs : cData->ucsList) {
        if (ucs.handle != 0 && ucs.handle != DRW::NoHandle
            && !dxfW->reserveHandle(ucs.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_XRecord& record : cData->xRecords) {
        if (record.handle != 0 && !dxfW->reserveHandle(record.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    // Reserve named-resource source identities before collision replacements
    // or generated records advance the allocator. A peer's metadata variable
    // can otherwise share the replacement selected for an earlier dictionary.
    for (const auto* handles : {&m_extensionDictionaryVarHandles, &m_extensionScaleHandles}) {
        for (const auto handle : *handles) {
            if (!dxfW->reserveHandle(handle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
    }
    for (const DRW_SortEntsTable& table : cData->sortEntsTables) {
        if (!dxfW->reserveHandle(table.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_VisualStyle& style : cData->visualStyles) {
        if (!dxfW->reserveHandle(style.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    // Reserve selected render-preset identities before generated BLOCK/table
    // handles advance the allocator. Collision remapping alone only covers
    // fixed low handles; an unchanged source ID can otherwise be allocated
    // first to generated output and fail when its raw preset is emitted.
    for (const std::uint32_t handle : m_extensionRenderSettingsHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_backgroundHandlesToWrite) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_sunHandlesToWrite) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_liveSectionHandlesToWrite) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_dxfMaterialHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionMaterialHandles) {
        if (!dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_MLineStyle& style : cData->mLineStyles) {
        if (style.handle == 0 || style.handle == DRW::NoHandle
            || !dxfW->reserveHandle(style.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_MLeaderStyle& style : cData->mLeaderStyles) {
        if (style.handle == 0 || style.handle == DRW::NoHandle
            || !dxfW->reserveHandle(style.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    std::unordered_set<std::uint32_t> proxyHandles;
    for (const DRW_RawDxfObject& object : cData->rawProxyObjects) {
        if (object.handle == 0 || !proxyHandles.insert(object.handle).second
            || !dxfW->reserveHandle(object.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_DynamicBlockObject& object : cData->dynamicBlockObjects) {
        if (object.handle == 0 || object.handle == DRW::NoHandle
            || !proxyHandles.insert(object.handle).second
            || !dxfW->reserveHandle(object.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle :
         m_extensionBlockRepresentationDataHandles) {
        if (handle == 0u || handle == DRW::NoHandle
            || !proxyHandles.insert(handle).second
            || !dxfW->reserveHandle(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const auto& row : m_acdsDxfHistoryObjects) {
        if (!dxfW->reserveHandle(row.handle)) {
            delete dxfW; dxfW = nullptr; return false;
        }
    }
    for (const DRW_EvaluationGraph& graph : cData->evaluationGraphs) {
        if (cData->dataStorageSections.empty()
            && (graph.handle == 0
                || !proxyHandles.insert(graph.handle).second
                || !dxfW->reserveHandle(graph.handle))) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    if (!cData->dataStorageSections.empty()
        || !m_acdsTypedHistoryObjects.empty()) {
        for (const DRW_RawDxfObject& object : m_acdsHistoryObjects) {
            if (!proxyHandles.insert(object.handle).second
                || !dxfW->reserveHandle(object.handle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
        for (const DRW_RawDxfObject& object : m_acdsTypedHistoryObjects) {
            if (object.handle == 0
                || !proxyHandles.insert(object.handle).second
                || !dxfW->reserveHandle(object.handle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
        if (!cData->dataStorageSections.empty()) {
            for (const DRW_EvaluationGraph& graph :
                 m_acdsTypedEvaluationGraphs) {
                if (graph.handle == 0
                    || !proxyHandles.insert(graph.handle).second
                    || !dxfW->reserveHandle(graph.handle)) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
            }
        }
        for (const std::uint32_t handle : m_acdsMaterialHandles) {
            if (!dxfW->reserveHandle(handle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
    }
    std::unordered_set<std::uint32_t>().swap(proxyHandles);
    return true;
}

template<typename Plan,typename Report>
bool dx_iface::prepareDxfExportObjectInspectors(
        const DRW_Dictionary* sourceImageDictionary,bool debug,bool requireResolvedOwners,
        bool needsShadeOutput,bool needsDwgLayoutsOutput,bool needsLegacyLayoutOutput,
        bool needsDwgLayerStateOutput,Plan& underlayPlan,const Report& reportPreflightFailure) {
    const bool needsRasterOutput = !cData->imageDefinitions.empty() || sourceImageDictionary;
    const bool needsDwgOle2FrameOutput =
        cData->sourceFormat == dx_source_format::DWG
        && std::any_of(cData->m_dwgOle2FrameSources.begin(),
            cData->m_dwgOle2FrameSources.end(), [&](const auto& source) {
                return source.first.first == cData->importGeneration;
            });
    const bool needsGeneratedRoots = cData->hasNamedObjectDictionary;
    const bool needsRenderingOutput = !cData->renderSettings.empty();
    const bool needsVisualStyleOutput = !m_dxfVisualStyles.empty();
    const bool needsDwgDictionaryVarOutput =
        !m_dwgDictionaryVarOutputSources.empty();
    const bool needsDwgScaleOutput = !m_dwgScaleOutputSources.empty();
    const bool needsDwgMLeaderStyleOutput =
        !m_dwgMLeaderStyleOutputSources.empty();
    const bool needsDwgMLineStyleOutput =
        !m_dwgMLineStyleOutputSources.empty();
    const bool needsDwgAssociativeVariableOutput =
        !m_dwgAssociativeVariableSources.empty();
    const bool needsDwgAssociativeDimensionDependencyOutput =
        !m_dwgAssociativeDimensionDependencies.empty();
    const bool needsDwgBlockRepresentationDataOutput =
        !m_extensionBlockRepresentationDataHandles.empty();
    const bool needsDwgDynamicBlockOutput =
        m_dwgDynamicBlockOutputPrepared;
    const bool needsDxfDynamicReplay = m_dxfDynamicReplayPrepared;
    const bool needsDxfAssociativeReplay =
        m_dxfAssociativeReplayPrepared;
    const auto underlayDefinitionCount = static_cast<std::size_t>(std::count_if(
        cData->underlayDefinitions.begin(), cData->underlayDefinitions.end(),
        [this](const auto& entry) { return entry.first.first == cData->importGeneration; }));
    // The observer is bounded; larger previously supported documents retain
    // their existing path and are not claimed as inspected by this profile.
    const bool needsUnderlayDefinitions = underlayDefinitionCount > 0
        && underlayDefinitionCount <= UnderlayOutputPlan::maxRecords;
    if (needsUnderlayDefinitions) {
        try {
            underlayPlan.captureDefinitions(*cData, underlayDefinitionCount);
        } catch (...) {
            reportPreflightFailure("underlay definition output snapshot");
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    if ((!m_dwgIdBufferState.outputs.empty() || !cData->m_standardDwgObjectFrames.empty() || needsRasterOutput || needsGeneratedRoots || needsRenderingOutput || needsShadeOutput || !m_extensionDictionaryHandles.empty() || !m_extensionSunStudyHandles.empty() || !m_acdsDxfHistoryObjects.empty()
            || needsUnderlayDefinitions
            || !m_dxfScales.empty() || !m_dxfDictionaryVars.empty()
            || needsDwgDictionaryVarOutput
            || needsDwgScaleOutput
            || !m_dxfMLineStyles.empty() || !m_dxfMLeaderStyles.empty()
            || needsDwgMLeaderStyleOutput
            || needsDwgMLineStyleOutput
            || needsDwgLayoutsOutput || needsLegacyLayoutOutput
            || needsDwgLayerStateOutput
            || needsVisualStyleOutput
            || needsDwgAssociativeVariableOutput
            || needsDwgAssociativeDimensionDependencyOutput
            || !m_extensionMaterialHandles.empty()
            || !m_dxfMaterialWriteSources.empty()
            || !m_dwgDictionaryDefaultOutputSources.empty()
            || !m_dwgTableStyleOutputSources.empty()
            || m_dwgModelDocViewStyleRootCaptured
            || !m_dwgSortEntsOutputSources.empty()
            || !m_dxfAssociativeGeometrySources.empty()
            || !m_dxfAssociativeValueSources.empty()
            || needsDwgBlockRepresentationDataOutput
            || needsDwgDynamicBlockOutput
            || needsDxfDynamicReplay || needsDxfAssociativeReplay
            || m_dxfLayerMaterialState.legacyPlotCrossVersion
            || m_dxfLayerMaterialState.auditedDefaultPlotSource)
        && !dxfW->setDxfObjectsWriteInspector([this, underlayDefinitions = std::move(underlayPlan.definitions), needsRasterOutput, needsGeneratedRoots, needsShadeOutput, needsVisualStyleOutput, needsDwgDictionaryVarOutput, needsDwgScaleOutput, needsDwgMLeaderStyleOutput, needsDwgMLineStyleOutput, needsDwgLayoutsOutput, needsLegacyLayoutOutput, needsDwgLayerStateOutput, needsDwgAssociativeVariableOutput, needsDwgAssociativeDimensionDependencyOutput, needsDwgBlockRepresentationDataOutput, needsDwgDynamicBlockOutput, needsDxfDynamicReplay, needsDxfAssociativeReplay, debug, requireResolvedOwners](const auto& view) {
            const auto reject = [debug, requireResolvedOwners](
                    const char* stage) {
                if (debug || requireResolvedOwners)
                    std::cerr << "DXF OBJECTS output inspection failed: "
                              << stage << '\n';
                return false;
            };
            if (!hasUnchangedExtensionDictionaryOwnerSources())
                return reject("extension DICTIONARY owner source snapshot");
            if (!inspectDwgGeoDataObjects(view))
                return reject("GEODATA graph and fields");
            if (!hasUnchangedXrecordWriteSources())
                return reject("XRECORD source snapshot");
            if (needsShadeOutput
                && !inspectDxfShadeConsumers(view, "OBJECTS"))
                return reject("shade consumer references");
            if (!inspectDxfRenderSettingsOutput(view))
                return reject("render settings");
            if (!inspectDwgIdBufferOutput(view))
                return reject("IDBUFFER emitted owner and members");
            if (!inspectDxfMaterialOutput(view))
                return reject("MATERIAL");
            if (!inspectLegacyPlotObjects(view) || !inspectDxfLayerPlotObjects(view))
                return reject("LAYER plotstyle graph");
            if (!inspectDwgTableStylesOutput(view))
                return reject("TABLESTYLE DWG physical source/output binding");
            if (!inspectDwgModelDocViewStylesOutput(view))
                return reject(
                    "ModelDocViewStyle DWG physical source/output binding");
            if (!inspectDwgDictionaryDefaultOutput(view))
                return reject("DICTIONARYWDFLT/PLACEHOLDER DWG physical source/output binding");
            if (!inspectDwgSortEntsOutput(
                    view, debug || requireResolvedOwners))
                return reject("SORTENTSTABLE DWG physical source/output binding");
            if (needsDwgBlockRepresentationDataOutput
                && !inspectDwgBlockRepresentationDataOutput(
                    view, debug || requireResolvedOwners))
                return reject(
                    "BLOCKREPRESENTATIONDATA source/reference/output binding");
            if (!inspectDxfAssociativeGeometryOutput(view))
                return reject("associative geometry-dependency source/reference mapping");
            if (!inspectDxfAssociativeValueOutput(view))
                return reject("associative value-dependency source/reference mapping");
            if (needsDwgAssociativeVariableOutput
                && !inspectDwgAssociativeVariables(view, debug))
                return reject("ACDBASSOCVARIABLE physical source/output binding");
            if (needsDwgAssociativeDimensionDependencyOutput
                && !inspectDwgAssociativeDimensionDependencies(view, debug))
                return reject("ACDBASSOCDEPENDENCY/body physical source/output binding");
            if (!inspectDxfDictionaryVars(view))
                return reject("DICTIONARYVAR");
            if (!inspectDxfScales(view))
                return reject("SCALE");
            if (!m_extensionSunStudyHandles.empty() && !inspectDxfSunStudyOutput(view))
                return reject("SUNSTUDY source/output graph");
            if (needsDwgDictionaryVarOutput
                && !inspectDwgDictionaryVars(view, debug))
                return reject("DICTIONARYVAR DWG physical source/output binding");
            if (needsDwgScaleOutput
                && !inspectDwgScales(view, debug))
                return reject("SCALE DWG source identity/field binding");
            if (!inspectDxfMLineStyles(view))
                return reject("MLINESTYLE");
            if (!inspectDxfMLeaderStyles(view))
                return reject("MLEADERSTYLE");
            if (needsDwgMLeaderStyleOutput
                && !inspectDwgMLeaderStyles(view))
                return reject("MLEADERSTYLE DWG physical source/output binding");
            if (needsDwgMLineStyleOutput
                && !inspectDwgMLineStyles(
                    view, debug || requireResolvedOwners))
                return reject("MLINESTYLE DWG physical source/output binding");
            if (needsDwgLayoutsOutput
                && !inspectDwgLayouts(
                    view, debug || requireResolvedOwners))
                return reject("LAYOUT DWG physical source/output binding");
            if (needsLegacyLayoutOutput && !inspectLegacyLayoutObjects(view, debug || requireResolvedOwners))
                return reject("legacy LAYOUT OBJECTS output proof");
            if (needsDwgLayerStateOutput
                && !inspectDwgLayerStateOutput(
                    view, debug || requireResolvedOwners))
                return reject("LayerStates DWG physical source/output binding");
            if (needsVisualStyleOutput
                && !inspectDxfVisualStyles(view, debug))
                return reject("VISUALSTYLE physical source identity/field binding");
            if (!inspectAcdsDxfHistory(view))
                return reject("ACDS history");
            if (needsDxfDynamicReplay
                && !inspectDxfDynamicBlockReplay(
                    view, debug || requireResolvedOwners))
                return reject("DXF dynamic typed/raw staged-body replay");
            if (needsDxfAssociativeReplay
                && !inspectDxfAssociativeReplay(
                    view, debug || requireResolvedOwners))
                return reject("DXF associative typed/raw staged-body replay");
            if (cData->sourceFormat == dx_source_format::DWG
                && cData->dwgReadOutcome.attempted
                && !inspectDwgPlotSettingsOutput(view))
                return reject("PLOTSETTINGS DWG source/output field and reference proof");
            if (needsDwgDynamicBlockOutput
                && !inspectDwgDynamicBlockOutput(
                    view, debug || requireResolvedOwners))
                return reject(
                    "dynamic-block graph/object/entity source-to-output binding");
            if (!inspectDwgViewportXrecords(view))
                return reject("VIEWPORT extension XRECORD physical source/output binding");
            if (needsRasterOutput && !inspectRasterOutput(view))
                return reject("raster objects");
            if (!underlayDefinitions.empty()) {
                try {
                    if (!UnderlayOutputPlan::inspectDefinitions(*dxfW, view, underlayDefinitions))
                        return reject("underlay definition output links");
                } catch (...) {
                    return reject("underlay definition output inspection");
                }
            }
            // Inspect the generated root projection before generic standard
            // object comparison. The NOD's exact source-to-output projection
            // is then available to qualify its one intentionally generated
            // root record without weakening other DICTIONARY comparisons.
            if (needsGeneratedRoots
                && !inspectGeneratedRootOutput(view))
                return reject("generated NOD roots");
            if (!cData->m_standardDwgObjectFrames.empty()
                && !inspectStandardDwgOutput(view))
                return reject("standard DWG object frame");
            return true;
        })) {
        delete dxfW; dxfW = nullptr; return false;
    }
    const bool needsShadeEntities = m_dxfShadeConsumerEntities;
    const bool needsFullStyles=!m_dxfFullStyleState.sources.empty();
    const bool needsMaterialReferences=!m_dxfMaterialReferenceState.sources.empty();
    const bool needsMlines=needsDxfMLineConsumerInspection();
    bool needsUnderlayReferences = !cData->underlays.empty()
        && cData->underlays.size() <= UnderlayOutputPlan::maxRecords;
    if (needsUnderlayReferences) try {
        std::set<std::uint32_t> identities;
        for (const auto* underlay : cData->underlays) {
            if (!underlay || !underlay->handle || underlay->handle == DRW::NoHandle ||
                underlay->sourceImportGeneration != cData->importGeneration ||
                !identities.insert(underlay->handle).second) {
                needsUnderlayReferences = false;
                break;
            }
        }
        const auto hasRawUnderlay = [](const dx_ifaceBlock* block) {
            if (!block) return false;
            for (const auto& event : block->rawEntities) {
                const auto name = layoutSymbolKey(event.record.name);
                if (name == "PDFUNDERLAY" || name == "DGNUNDERLAY" || name == "DWFUNDERLAY") return true;
            }
            return false;
        };
        if (needsUnderlayReferences && hasRawUnderlay(cData->mBlock)) needsUnderlayReferences = false;
        for (const auto* block : cData->blocks) {
            if (!needsUnderlayReferences) break;
            if (hasRawUnderlay(block)) needsUnderlayReferences = false;
        }
    } catch (...) { needsUnderlayReferences = false; }
    if (needsUnderlayReferences) {
        bool captured = false;
        try { captured = underlayPlan.captureReferences(*cData); }
        catch (...) {}
        if (!captured) {
            reportPreflightFailure("underlay reference output snapshot");
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    if ((needsUnderlayReferences || needsRasterOutput || needsDwgOle2FrameOutput || needsShadeEntities || needsFullStyles || needsMaterialReferences || needsMlines || m_ac1024BoundLineRequired)
        && !dxfW->setDxfEntitySectionsWriteInspector([this, underlayReferences = std::move(underlayPlan.references), needsUnderlayReferences, needsRasterOutput, needsDwgOle2FrameOutput, needsShadeEntities, needsFullStyles, needsMaterialReferences, needsMlines](const auto& view, auto section) {
            if (needsUnderlayReferences) {
                try {
                    if (section != "BLOCKS" && section != "ENTITIES") return false;
                    const auto& expected = section == "BLOCKS"
                        ? underlayReferences.blocks : underlayReferences.entities;
                    if (!UnderlayOutputPlan::inspectReferences(*dxfW, view, expected)) return false;
                } catch (...) { return false; }
            }
            return inspectAc1024BoundLineEntity(view,section)
                && (!needsMlines || inspectDxfMLineConsumers(view,section))
                && (!needsFullStyles || inspectDxfFullStyles(view,section))
                && (!needsMaterialReferences || inspectDxfCommonReferences(view,section,347,m_dxfMaterialReferenceState))
                && (!needsRasterOutput || inspectRasterImageEdges(view, section))
                && (!needsDwgOle2FrameOutput
                    || inspectDwgOle2FrameOutput(view, section))
                && (!needsShadeEntities || inspectDxfShadeConsumers(view, section));
        })) {
        delete dxfW; dxfW = nullptr; return false;
    }
    return true;
}

bool dx_iface::prepareDxfExportOutputAndWrite(
        DRW::Version v, bool binary, bool debug, bool requireResolvedOwners,
        const char*& exportStage, bool& exportComplete,
        DxfExportPreflightState& preflightState,
        const DRW_Dictionary* sourceImageDictionary,
        std::vector<std::pair<std::string, std::uint32_t>>& backgroundRootEntries,
        std::vector<DRW_Dictionary>& materialDictionaries,
        std::vector<std::pair<std::string, std::string>>& materialRootEntries,
        bool appendedAcdsDataSection) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    const std::vector<DRW_AssociativeObject>* associativeSourceObjects =
        nullptr;
    if (cData->sourceFormat == dx_source_format::DWG)
        associativeSourceObjects = &cData->dwgAssociativeObjects;
    else if (cData->sourceFormat == dx_source_format::DXF)
        associativeSourceObjects = &cData->associativeObjects;
    if (!reserveDxfExportSourceHandles(associativeSourceObjects)) return false;
    if (!prepareDxfExportHandleRemap(
            sourceImageDictionary, associativeSourceObjects))
        return false;
    for (const DRW_Section& section : cData->sectionRecords) {
        const std::uint32_t emittedHandle =
            dxfW->remapHandle(section.handle);
        if (emittedHandle == 0u || emittedHandle == DRW::NoHandle
            || !dxfW->reserveHandle(emittedHandle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    // Keep the adapter's selection list intact: writeTables() must preallocate
    // these source identities before table-record handles are minted, while
    // the DXF writer also needs the same list to validate TABLE code 342.
    dxfW->setResolvedTableStyleHandles(m_tableStylesToEmit);
    dxfW->setResolvedTableStyleBaseIds(
        std::move(m_extensionTableStyleBaseIds));
    const auto hasRawXdataHandle = [](const dx_ifaceBlock* block) {
        if (block == nullptr)
            return false;
        for (const dx_ifaceRawEntityEvent& event : block->rawEntities) {
            for (const DRW_Variant& group : event.record.groups) {
                if (group.code() == 1005)
                    return true;
            }
        }
        return false;
    };
    bool rawXdataHandleInventory = hasRawXdataHandle(cData->mBlock);
    for (const dx_ifaceBlock* block : cData->blocks)
        rawXdataHandleInventory = rawXdataHandleInventory
            || hasRawXdataHandle(block);
    const bool blockRecordInsertInventory = std::any_of(
        cData->blockRecords.cbegin(), cData->blockRecords.cend(),
        [](const DRW_Block_Record& record) {
            return !record.insertHandles.empty();
        });
    const bool needsShadeOutput = m_dxfShadeConsumerEntities
        || std::any_of(m_dxfShadeConsumers.begin(), m_dxfShadeConsumers.end(),
            [](const auto& source) { return source.kind != DxfShadeConsumerSource::Viewport; });
    const auto dimensionAssociationBegin =
        cData->dwgDimensionAssociations.lower_bound(
            {cData->importGeneration, 0u});
    const bool needsDimensionAssociationInventory =
        dimensionAssociationBegin != cData->dwgDimensionAssociations.end()
        && dimensionAssociationBegin->first.first == cData->importGeneration;
    exportStage = "dynamic-block immutable output-source capture";
    if (!prepareDwgDynamicBlockOutputSources(
            debug || requireResolvedOwners)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    exportStage = "DXF output inspector setup";
    dxfW->setDxfWriteRecordInventoryEnabled(
        !m_dwgIdBufferState.outputs.empty() || !m_hatchTargets.empty() || rawXdataHandleInventory
        || blockRecordInsertInventory || !m_acdsDxfHistoryObjects.empty()
        || !cData->m_standardDwgObjectFrames.empty()
        || !m_dwgLayoutOutputSources.empty()
        || m_dwgDynamicBlockOutputPrepared
        || m_dxfDynamicReplayPrepared
        || m_dxfAssociativeReplayPrepared
        || sourceImageDictionary != nullptr || !cData->imageDefinitions.empty()
        || cData->hasNamedObjectDictionary || needsShadeOutput || !m_dxfFullStyleState.sources.empty() || m_dxfLayerMaterialState.active
        || !m_dxfMLineLinetypes.empty()
        || !m_dxfAssociativeGeometrySources.empty()
        || !m_dxfAssociativeValueSources.empty()
        || needsDimensionAssociationInventory
        || cData->m_verifiedStyleResourceSource != nullptr
        || cData->dwgProxyEntityPresent
        || !m_dwgAssociativeDimensionDependencies.empty());
    if ((!m_dxfMLineStyles.empty() || needsDxfMLineConsumerInspection()
         || (cData->sourceFormat == dx_source_format::DWG
             && dx_legacy_dwg_wire::supported(cData->sourceVersion) && !cData->layouts.empty()))
        && !dxfW->setDxfStagedOutputAuthentication(true)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    if (m_dxfHeaderMaterialState.active && !dxfW->setDxfHeaderWriteInspector([this](const auto& view) {
            return inspectDxfHeaderMaterial(view);
        })) {
        delete dxfW; dxfW=nullptr; return false;
    }
    const bool needsPlotSettingsNames = std::any_of(
        cData->m_dwgPlotSettingsSources.begin(),
        cData->m_dwgPlotSettingsSources.end(),
        [generation = cData->importGeneration](const auto& source) {
            return source.first.first == generation
                && (!source.second.typedBaseline.dwgEedAppIdReferences.empty()
                    || !source.second.typedBaseline.dwgEedLayerReferences.empty());
        });
    const bool needsStandardNames = needsPlotSettingsNames
        || std::any_of(cData->m_standardDwgObjectFrames.begin(),
        cData->m_standardDwgObjectFrames.end(), [](const auto& source) {
            return !source.second.appIdDependencies.empty() || !source.second.layerDependencies.empty();
        });
    const auto hasRawEntityRecords = [](const dx_ifaceBlock* block) {
        return block != nullptr && !block->rawEntities.empty();
    };
    const bool needsRawEntityNameReferences =
        hasRawEntityRecords(cData->mBlock)
        || std::any_of(cData->blocks.begin(), cData->blocks.end(),
            hasRawEntityRecords);
    std::uint32_t layerControlSourceHandle = 0u;
    std::uint32_t layerControlSourceDictionary = 0u;
    const bool needsLayerControlOutput =
        cData->sourceFormat == dx_source_format::DWG
        && cData->getLayerTableControlExtensionDictionary(
            layerControlSourceHandle, layerControlSourceDictionary)
        && layerControlSourceHandle != 0u
        && layerControlSourceDictionary != 0u;
    const bool needsDwgLayoutsOutput =
        !m_dwgLayoutOutputSources.empty();
    const bool needsLegacyLayoutOutput = cData->sourceFormat == dx_source_format::DWG
        && dx_legacy_dwg_wire::supported(cData->sourceVersion)
        && !cData->layouts.empty();
    const bool needsDwgLayerStateOutput =
        m_dwgLayerStateOutputPrepared;
    const bool needsAerialTableStyleOutput = m_dwgTableStyleOutputSources.count(0x87u) != 0u
        && requiresAc1024AerialDwgTableStyleProof(*cData);
    const bool needsAerialGlobalMaterialEedOutput =
        requiresAc1024AerialGlobalMaterialEedOutput();
    if ((needsStandardNames || needsRawEntityNameReferences
            || needsLayerControlOutput
            || needsAerialGlobalMaterialEedOutput || needsDwgLayerStateOutput
            || m_dwgAerialMLeaderProofRequired
            || needsAerialTableStyleOutput
            || m_dwgLtypeControlOutputRequired
            || m_dxfLayerMaterialState.active || m_dxfLayerMaterialState.legacyPlotCrossVersion || !m_dxfMLineLinetypes.empty()
            || needsDwgLayoutsOutput || needsLegacyLayoutOutput || !m_dwgGeoDataGraphs.empty() || usesAc1027DefaultLayerProfile() || usesAc1024DefaultLayersProfile()) && !dxfW->setDxfTablesWriteInspector([this, needsStandardNames, needsRawEntityNameReferences, needsLayerControlOutput, needsAerialGlobalMaterialEedOutput, needsDwgLayerStateOutput, needsDwgLayoutsOutput, needsLegacyLayoutOutput, debug, requireResolvedOwners, &reportPreflightFailure](const auto& view) {
            if (needsDwgLayerStateOutput && !inspectDwgLayerStateAppIdTables(view)) {
                reportPreflightFailure("LayerStates APPID table dependency");
                return false;
            }
            if (!inspectAerialDwgMLeaderStyleTables(view)) {
                reportPreflightFailure("DWG MLEADERSTYLE table dependencies");
                return false;
            }
            if (!inspectAerialDwgTableStyleTables(view)) {
                reportPreflightFailure("DWG TABLESTYLE table dependencies");
                return false;
            }
            if (needsAerialGlobalMaterialEedOutput
                && !inspectAc1024AerialGlobalMaterialEedTables(view)) {
                reportPreflightFailure(
                    "Global MATERIAL APPID table dependency");
                return false;
            }
            if (m_dwgLtypeControlOutputRequired
                && !inspectDwgLineTypeControlOutput(view)) {
                reportPreflightFailure(
                    "LTYPE_CONTROL emitted table-row identity and reference closure");
                return false;
            }
            if (!inspectDwgGeoDataTables(view)) {
                reportPreflightFailure("GEODATA table-row identity");
                return false;
            }
            if (!inspectLegacyPlotTables(view) || !inspectDxfLayerMaterials(view) || !inspectAc1027DefaultLayerOutput(view)
                || !inspectAc1024DefaultLayersOutput(view) || !inspectAc1024BoundLineLayer(view)) {
                reportPreflightFailure(
                    "LAYER material or source-bound default-layer output proof");
                return false;
            }
            if (!inspectDxfMLineLinetypes(view)) {
                reportPreflightFailure("MLINE LTYPE table-row identity");
                return false;
            }
            if ((needsStandardNames || needsLayerControlOutput)
                && !inspectStandardDwgTablesOutput(view)) {
                reportPreflightFailure(
                    "standard DWG table-name reference output proof");
                return false;
            }
            if (needsDwgLayoutsOutput
                && !inspectDwgLayoutBlockRecords(
                    view, debug || requireResolvedOwners)) {
                reportPreflightFailure("LAYOUT BLOCK_RECORD output proof");
                return false;
            }
            if (needsLegacyLayoutOutput && !inspectLegacyLayoutBlockRecords(view)) {
                reportPreflightFailure("legacy LAYOUT BLOCK_RECORD output proof");
                return false;
            }
            if (needsRawEntityNameReferences
                && !inspectRawEntityTableNameReferences(*cData, view)) {
                reportPreflightFailure(
                    "raw entity table-name reference output proof");
                return false;
            }
            return true;
        })) {
        delete dxfW; dxfW = nullptr; return false;
    }
    UnderlayOutputPlan underlayPlan;
    if (!prepareDxfExportObjectInspectors(sourceImageDictionary,debug,requireResolvedOwners,
            needsShadeOutput,needsDwgLayoutsOutput,needsLegacyLayoutOutput,
            needsDwgLayerStateOutput,underlayPlan,reportPreflightFailure)) return false;
    exportStage = "named-object dictionary output closure";
    if (!prepareDxfExportRootDictionaryOutput(
            v, debug, requireResolvedOwners, preflightState,
            sourceImageDictionary, backgroundRootEntries,
            materialDictionaries, materialRootEntries))
        return false;
    if (m_dxfLayerMaterialState.defaultPlotSourceActive
        && !dxfW->setDxfDefaultPlotStyleSourceHandles(
            m_dxfLayerMaterialState.defaultPlotDictionarySource,
            m_dxfLayerMaterialState.defaultPlotPlaceholderSource)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    exportStage = "GROUP output preparation";
    if (cData->groups.size() > GroupCaptureMaxRecords) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    // GROUP members use source entity IDs even after an earlier export. The
    // scoped identity guard already used for HATCH references must also apply
    // here, before adopting the GROUP list temporarily empties cData->groups.
    // All adapter models can carry deferred source references (including
    // ACDSDATA and TABLE raw companions), not only HATCH/GROUP graphs. Never
    // let one export replace their source namespace with minted output IDs.
    m_preserveGraphSourceIdentities = true;
    // Both the codec and the adapter's writeObjects callback consume these
    // lists during dxfW->write(), so retain adapter ownership and copy into
    // the codec's independent validation view.
    dxfW->setResolvedBackgroundHandles(
        std::move(m_backgroundHandlesToWrite));
    dxfW->setResolvedSunHandles(std::move(m_sunHandlesToWrite));
    dxfW->setResolvedLiveSectionHandles(m_liveSectionHandlesToWrite);
    exportStage = "DXF serialization and staged-output proof";
    bool success = false;
    if (appendedAcdsDataSection) {
        success = dxfW->write(this, v, binary);
    } else {
        if (!dxfW->adoptGroupsForWrite(cData->groups)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        m_standardDwgBorrowedGroups = &dxfW->groupsForWrite();
        struct GroupsRestore {
            dxfRW& codec;
            std::list<DRW_Group>& source;
            const std::vector<DRW_Group>*& borrowed;
            ~GroupsRestore() {
                borrowed = nullptr;
                codec.returnAdoptedGroupsForWrite(source);
            }
        } groupsRestore{*dxfW, cData->groups, m_standardDwgBorrowedGroups};
        if (!dxfW->adoptRawDxfSectionsForWrite(
                std::move(cData->rawDxfSections))) {
            // Let the GROUP scope guard restore source ownership before the
            // codec is destroyed by the common failure path below.
        } else {
            struct RawDxfSectionsRestore {
                dxfRW& codec;
                std::vector<DRW_RawDxfSection>& source;
                ~RawDxfSectionsRestore() {
                    codec.returnAdoptedRawDxfSections(source);
                }
            } restore{*dxfW, cData->rawDxfSections};
            success = dxfW->write(this, v, binary);
        }
    }
    if (!success && (debug || requireResolvedOwners)) {
        const DRW_OperationDiagnostic diagnostic = dxfW->getLastDiagnostic();
        std::cerr << "DXF export failed: " << diagnostic.code << ": "
                  << diagnostic.message;
        if (diagnostic.hasHandle)
            std::cerr << " handle=" << diagnostic.handle;
        std::cerr << '\n';
        for (const auto& omission : dxfW->leftOut()) {
            std::cerr << "DXF export omission detail: " << omission.first
                      << " count=" << omission.second << '\n';
        }
    }
    if (success) {
        const auto omission = dxfW->leftOut().find("PELLIPSE (not in this DXF version)");
        if (omission != dxfW->leftOut().end())
            std::cerr << "DXF export omitted PELLIPSE (not in this DXF version)\n";
    }
    if (success && cData->sourceFormat == dx_source_format::DWG
        && cData->dwgReadOutcome.attempted) {
        cData->m_opaqueDwgOutputQualifiedFrameIdentities.swap(
            m_pendingOpaqueDwgOutputQualificationFrameIdentities);
        cData->dwgReadOutcome.opaqueFramesOutputQualified =
            cData->m_opaqueDwgOutputQualifiedFrameIdentities.size();
    }
    if (success && m_standardDwgOutputInspected && m_standardDwgOutputFinalized)
        m_standardDwgOutputPublished = true;
    if (success && m_dwgPlotSettingsOutputInspected
        && m_dwgPlotSettingsOutputFinalized)
        m_dwgPlotSettingsOutputPublished = true;
    if (success && m_rasterOutputInspected && m_rasterOutputFinalized)
        m_rasterOutputPublished = true;
    if (success && m_generatedRootOutputInspected && m_generatedRootOutputFinalized)
        m_generatedRootOutputPublished = true;
    if (success && m_dxfAssociativeReplayPrepared
        && m_dxfAssociativeReplayInspected && cData != nullptr) {
        cData->associativeDxfImport.qualifiedRecords =
            m_dxfAssociativeReplayPreparedRecords;
    }
    delete dxfW;
    dxfW = nullptr;
    exportComplete = success;
    return success;
}

void dx_iface::resetDxfExportStyleAndSortState() {
    m_sourceTextAdmission = {};
    m_tableFallbacks.clear();
    m_emittedTableHandles.clear();
    m_tableStylesToEmit.clear();
    m_tableStyleDictionaryHandles.clear();
    m_dwgTableStyleOutputSources.clear();
    m_dwgTableStyleDictionarySources.clear();
    m_dwgTableStyleCellMapDictionarySources.clear();
    m_dwgTableStyleCellMapSources.clear();
    m_dwgTableStyleNamedObjectDictionarySource = DRW_Dictionary{};
    m_dwgTableStyleRootSourceCaptured = false;
    m_dwgTableStyleOutputSourceOwner = nullptr;
    m_dwgTableStyleOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgTableStyleOutputSourceGeneration = 0u;
    m_dwgTableStylesInspected = false;
    m_dwgAerialTableStyleTablesInspected = false;
    m_dwgDictionaryDefaultOutputSources.clear();
    m_dwgDictionaryDefaultOutputSourceOwner = nullptr;
    m_dwgDictionaryDefaultOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgDictionaryDefaultOutputGeneration = 0u;
    m_dwgDictionaryDefaultOutputInspected = false;
    m_ac1027DefaultLayerInspected = false;
    m_ac1024DefaultLayersInspected = false;
    m_sortDictionaryHandles.clear();
    m_sortOwnerHandles.clear();
    m_sortDictionaryOutputs.clear();
    m_sortEmissionTables.clear();
    m_dwgSortEntsOutputSources.clear();
    m_dwgOmittedSortEntsOutputSources.clear();
    m_dwgSortEntsOutputSourceOwner = nullptr;
    m_dwgSortEntsOutputGeneration = 0u;
    m_dwgSortEntsOutputInspected = false;
}

void dx_iface::resetDxfExportGraphPreparationState() {
    m_acdsHistoryObjects.clear();
    m_acdsDxfHistoryObjects.clear();
    m_acdsDxfHistoryClasses.clear();
    m_acdsDxfHistoryReceipt = {};
    m_acdsDxfHistoryInspected = false;
    m_acdsDxfHistoryGeneration = 0u;
    m_acdsTypedHistoryObjects.clear();
    m_acdsTypedEvaluationGraphs.clear();
    m_acdsMaterialHandles.clear();
    m_dxfMaterialHandles.clear();
    m_dxfMaterialWriteSources.clear();
    m_customDxfDictionaryVarHandles.clear();m_dxfDictionaryVars.clear();m_dxfDictionaryVarOwner=nullptr;m_dxfDictionaryVarsInspected=false;
    m_dxfScales.clear(); m_dxfScaleState.dictionaries.clear(); m_dxfScaleState.owner=nullptr; m_dxfScalesInspected=false;
    m_dxfMLineStyles.clear(); m_dxfMLineStyleState={}; m_dxfMLineStylesInspected=false;
    m_dxfMLeaderStyles.clear(); m_dwgMLeaderStyleOutputSources.clear();
    m_dwgMLeaderStyleOutputOwner=nullptr;
    m_dwgMLeaderStyleOutputGeneration=0u;
    m_dwgMLeaderStylesInspected=false;
    m_dwgAerialMLeaderProofRequired=false;
    m_dwgAerialMLeaderTablesInspected=false;
    m_dwgMLineStyleOutputSources.clear();
    m_dwgMLineStyleOutputOwner=nullptr;
    m_dwgMLineStyleOutputGeneration=0u;
    m_dwgMLineStylesInspected=false;
    m_dwgLayoutOutputSources.clear();
    m_dwgNodDictionaryOutputSources.clear();
    m_dwgLayoutOutputDictionary = DRW_Dictionary{};
    m_dwgLayoutOutputNod = DRW_Dictionary{};
    m_dwgLayoutOutputNodComplete = false;
    m_dwgLayoutOutputNodHandle = 0u;
    m_dwgLayoutOutputNodHardOwner = 0;
    m_dwgLayoutOutputNodEntry = {};
    m_dwgLayoutOutputOwner = nullptr;
    m_dwgLayoutOutputGeneration = 0u;
    m_dwgLayoutOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgLayoutsObjectsInspected = false;
    m_dwgLayoutBlocksInspected = false;
    m_legacyLayoutBlocksInspected = false;
    m_dwgLayerStateOutputSource = {};
    m_dwgLayerStateOutputOwner = nullptr;
    m_dwgLayerStateOutputGeneration = 0u;
    m_dwgLayerStateOutputSourceVersion = DRW::UNKNOWNV;
    m_dwgLayerStateOutputPrepared = false;
    m_dwgLayerStateOutputInspected = false;
    m_dwgLayerStateAppIdTableInspected = false;
    m_dwgLayerStateNestedInspected = false;
    m_dxfMLeaderStyleState={}; m_dxfMLeaderStylesInspected=false;
    m_dxfMLineLinetypes.clear();m_dxfMLineAppIds.clear();m_dxfMLineLinetypesInspected=false;m_dxfMLineLinetypeCount=0u;
    m_dxfMaterialWriteDictionaries.clear();
    m_dxfMaterialWriteReceipt = {};
    m_dxfMaterialWriteInspected = false;
    m_dwgAerialByBlockMaterialInspected = false;
    m_dwgAerialGlobalMaterialEedTablesInspected = false;
    m_dwgAerialGlobalMaterialEedObjectsInspected = false;
    m_dxfMaterialWriteRequired = false;
    m_backgroundHandlesToWrite.clear();
    m_sunHandlesToWrite.clear();
    m_liveSectionHandlesToWrite.clear();
    m_spatialFilterHandlesToWrite.clear();
    m_pointCloudExDictionaryHandle = 0u;
    m_pointCloudExDefinitionHandles.clear();
    m_pointCloudExReactorHandles.clear();
    m_pointCloudClassicDictionaryHandle = 0u;
    m_pointCloudClassicRootKey.clear();
    m_pointCloudClassicDefinitionHandles.clear();
    m_pointCloudClassicReactorHandles.clear();
}

bool dx_iface::validateDxfExportGraphAfterSun(
        DRW::Version v, bool binary, bool debug, bool requireResolvedOwners,
        dx_dwgReadCompletenessPolicy readCompletenessPolicy,
        DRW::DxfTextWritePolicy targetTextPolicy,
        dx_dxfProxyGraphicsPolicy proxyGraphicsPolicy,
        DxfExportPreflightState& preflightState,
        std::map<std::uint32_t, std::uint32_t>& selectedBlockRecordXdicts,
        std::vector<std::pair<std::string, std::uint32_t>>& backgroundRootEntries,
        std::vector<std::uint32_t>& sunDictionaryHandles,
        std::string& sunGraphFailure) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    if (!collectSunOwnerGraph(*cData, v, m_sunHandlesToWrite,
                              sunDictionaryHandles,
                              sunGraphFailure)) {
        reportPreflightFailure("SUN owner graph closure: " + sunGraphFailure);
        return false;
    }
    for (const std::uint32_t handle : sunDictionaryHandles) {
        if (std::find(m_extensionDictionaryHandles.begin(),
                      m_extensionDictionaryHandles.end(), handle)
            == m_extensionDictionaryHandles.end())
            m_extensionDictionaryHandles.push_back(handle);
    }
    for (const DRW_Vport& vport : cData->VPorts) {
        if (vport.m_sunHandle != 0
            && std::find(m_sunHandlesToWrite.begin(),
                         m_sunHandlesToWrite.end(), vport.m_sunHandle)
                == m_sunHandlesToWrite.end()) {
            reportPreflightFailure("VPORT 361 SUN target is not in the validated owner graph");
            return false;
        }
        const bool hasShadePlotFields = vport.hasDxfShadePlotMode
            || vport.shadePlotMode != 0 || vport.hasDxfShadePlotHandle
            || vport.shadePlotHandle != 0;
        if (hasShadePlotFields && v < DRW::AC1021) {
            reportPreflightFailure(
                "VPORT shade-plot fields require a conservative AC1021+ target");
            return false;
        }
        if (vport.shadePlotMode < 0 || vport.shadePlotMode > 3) {
            reportPreflightFailure(
                "VPORT modern shade-plot modes lack a qualified target graph");
            return false;
        }
        if (vport.shadePlotHandle != 0) {
            reportPreflightFailure(
                "VPORT code-333 shade target lacks a qualified object closure");
            return false;
        }
    }
    if (!dxfProxyGraphicsPolicyPreserved(
            cData, v, proxyGraphicsPolicy))
        return false;
    if (!dxfDataLinkOutputGraphClosed(
            cData, debug, requireResolvedOwners))
        return false;
    if (!validateDxfOutputCaptureProfiles(
            cData, v, debug, requireResolvedOwners))
        return false;
    const bool hasCellStyleMapCarriers =
        !cData->cellStyleMaps.empty() || !cData->rawCellStyleMaps.empty();
    if (hasCellStyleMapCarriers
        && cData->sourceFormat != dx_source_format::DXF
        && cData->sourceFormat != dx_source_format::DWG) {
        reportPreflightFailure(
            "CELLSTYLEMAP output requires a qualified DXF or DWG source");
        return false;
    }
    if (hasCellStyleMapCarriers
        && cData->sourceFormat == dx_source_format::DXF
        && (cData->sourceVersion == DRW::UNKNOWNV
            || cData->sourceVersion != v
            || !cData->dxfReadOutcome.attempted
            || !cData->dxfReadOutcome.readReturned
            || !cData->dxfReadOutcome.operationSucceeded
            || cData->dxfReadOutcome.sourceVersion != cData->sourceVersion)) {
        reportPreflightFailure(
            "DXF-origin CELLSTYLEMAP replay requires the successful exact source version");
        return false;
    }
    if (cData->rawDictionaryDefaultCaptureFailed
        || cData->dictionaryDefaultImport.captureFailed
        || cData->dictionaryDefaultImport.resourceLimitExceeded) {
        reportPreflightFailure(
            "DICTIONARYWDFLT/PLACEHOLDER raw carrier capture incomplete or over budget");
        return false;
    }
    if (!validateDxfExportCoreGraphPreflight(
            cData, v, debug, requireResolvedOwners, preflightState))
        return false;
    if (!prepareDxfExportOutputRootProfile(
            cData, v, debug, requireResolvedOwners, preflightState))
        return false;
    if (!prepareDxfExportNamedObjectGraph(
            cData, v, binary, debug, requireResolvedOwners,
            readCompletenessPolicy, targetTextPolicy, preflightState,
            selectedBlockRecordXdicts, backgroundRootEntries))
        return false;
    if (preflightState.validateMLineStyles
        && m_extensionMLineStyleHandles.size() != cData->mLineStyles.size()) {
        reportPreflightFailure(
            "MLINESTYLE records are not fully reachable from the validated object graph");
        return false;
    }
    if (preflightState.validateMLeaderStyles
        && m_extensionMLeaderStyleHandles.size() != cData->mLeaderStyles.size()) {
        reportPreflightFailure(
            "MLEADERSTYLE records are not fully reachable from the validated object graph");
        return false;
    }
    return true;
}

bool dx_iface::validateDxfMLeaderReferenceGraph(
        DRW::Version v, bool debug, bool requireResolvedOwners) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    try {
        std::unordered_map<std::uint32_t, std::size_t> lineTypeTargets;
        std::unordered_map<std::uint32_t, std::size_t> textStyleTargets;
        std::unordered_map<std::uint32_t, std::size_t> mleaderStyleTargets;
        std::unordered_map<std::uint32_t, std::string> blockRecordTargets;
        struct AttDefTarget {
            std::size_t count{0};
            std::uint32_t owner{0};
        };
        struct MLeaderOwner {
            const DRW_MLeader* entity{nullptr};
            const dx_ifaceBlock* containingBlock{nullptr};
        };
        std::unordered_map<std::uint32_t, AttDefTarget> attDefTargets;
        std::unordered_map<std::uint32_t, std::size_t> otherTargets;
        std::vector<MLeaderOwner> mleaderEntities;
        const auto countTarget = [](auto& targets, std::uint32_t handle) {
            if (handle != 0 && handle != DRW::NoHandle)
                ++targets[handle];
        };
        for (const DRW_LType& lineType : cData->lineTypes)
            countTarget(lineTypeTargets, lineType.handle);
        for (const DRW_Textstyle& textStyle : cData->textStyles)
            countTarget(textStyleTargets, textStyle.handle);
        for (const DRW_MLeaderStyle& style : cData->mLeaderStyles)
            countTarget(mleaderStyleTargets, style.handle);

        const auto countOtherTableHandles = [&otherTargets](
                const auto& records) {
            for (const auto& record : records)
                if (record.handle != 0 && record.handle != DRW::NoHandle)
                    ++otherTargets[record.handle];
        };
        countOtherTableHandles(cData->layers);
        countOtherTableHandles(cData->dimStyles);
        countOtherTableHandles(cData->VPorts);
        countOtherTableHandles(cData->views);
        countOtherTableHandles(cData->ucsList);
        countOtherTableHandles(cData->appIds);
        countOtherTableHandles(cData->dictionaries);
        countOtherTableHandles(cData->plotSettings);
        countOtherTableHandles(cData->sortEntsTables);
        countOtherTableHandles(cData->tables);
        countOtherTableHandles(cData->fields);
        countOtherTableHandles(cData->fieldLists);
        countOtherTableHandles(cData->dictionaryWithDefaults);
        countOtherTableHandles(cData->placeholders);
        countOtherTableHandles(cData->mLineStyles);
        countOtherTableHandles(cData->tableStyles);
        countOtherTableHandles(cData->detailViewStyles);
        countOtherTableHandles(cData->sectionViewStyles);
        countOtherTableHandles(cData->scales);
        countOtherTableHandles(cData->dictionaryVars);
        countOtherTableHandles(cData->xRecords);
        countOtherTableHandles(cData->materials);
        countOtherTableHandles(cData->backgrounds);
        countOtherTableHandles(cData->suns);
        countOtherTableHandles(cData->visualStyles);
        countOtherTableHandles(cData->proxyObjects);
        if (cData->namedObjectDictionary.handle != 0
            && cData->namedObjectDictionary.handle != DRW::NoHandle)
            ++otherTargets[cData->namedObjectDictionary.handle];

        const auto collectEntityTargets = [&] (
                const std::list<DRW_Entity*>& entities,
                const dx_ifaceBlock* containingBlock) {
            for (const DRW_Entity* entity : entities) {
                if (entity == nullptr)
                    continue;
                if (entity->eType == DRW::ATTDEF) {
                    const auto* attDef =
                        dynamic_cast<const DRW_Attdef*>(entity);
                    if (attDef != nullptr && attDef->handle != 0
                        && attDef->handle != DRW::NoHandle) {
                        AttDefTarget& target =
                            attDefTargets[attDef->handle];
                        if (target.count == 0)
                            target.owner = attDef->parentHandle;
                        ++target.count;
                    }
                } else {
                    countTarget(otherTargets, entity->handle);
                }
                if (entity->eType == DRW::MLEADER) {
                    const auto* mleader =
                        dynamic_cast<const DRW_MLeader*>(entity);
                    if (mleader == nullptr)
                        return false;
                    mleaderEntities.push_back(
                        {mleader, containingBlock});
                }
            }
            return true;
        };
        if ((cData->mBlock != nullptr
                && !collectEntityTargets(
                    cData->mBlock->ent, cData->mBlock))) {
            reportPreflightFailure(
                "MLEADER entity typed identity inventory");
            return false;
        }
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block != nullptr
                && !collectEntityTargets(block->ent, block)) {
                reportPreflightFailure(
                    "MLEADER entity typed identity inventory");
                return false;
            }
        }

        // BLOCK_RECORD callbacks are authoritative. A BLOCK wrapper's
        // parentHandle is only the adapter's identity alias when that
        // table callback is absent; matching aliases do not create a
        // second target, while duplicate wrappers remain ambiguous.
        for (const DRW_Block_Record& record : cData->blockRecords) {
            if (record.handle == 0 || record.handle == DRW::NoHandle
                || record.name.empty()
                || !blockRecordTargets.emplace(
                    record.handle, record.name).second) {
                reportPreflightFailure(
                    "MLEADERSTYLE BLOCK_RECORD target inventory is ambiguous");
                return false;
            }
        }
        std::unordered_set<std::uint32_t> wrapperOnlyBlockHandles;
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block == nullptr || block->parentHandle == 0
                || block->parentHandle == DRW::NoHandle)
                continue;
            if (block->name.empty()) {
                reportPreflightFailure(
                    "MLEADERSTYLE BLOCK wrapper target has no name");
                return false;
            }
            const auto explicitRecord =
                blockRecordTargets.find(block->parentHandle);
            if (explicitRecord != blockRecordTargets.end()) {
                if (layoutSymbolKey(explicitRecord->second)
                    != layoutSymbolKey(block->name)) {
                    reportPreflightFailure(
                        "MLEADERSTYLE BLOCK_RECORD alias has conflicting names");
                    return false;
                }
                continue;
            }
            if (!wrapperOnlyBlockHandles.insert(block->parentHandle).second
                || !blockRecordTargets.emplace(
                    block->parentHandle, block->name).second) {
                reportPreflightFailure(
                    "MLEADERSTYLE BLOCK wrapper target is ambiguous");
                return false;
            }
        }

        const auto hasUniqueTarget = [&lineTypeTargets, &textStyleTargets,
                                      &mleaderStyleTargets,
                                      &blockRecordTargets, &attDefTargets,
                                      &otherTargets](
                std::uint32_t handle, int expectedKind) {
            if (handle == 0)
                return true;
            const std::size_t lineTypes = lineTypeTargets.count(handle) != 0
                ? lineTypeTargets.at(handle) : 0u;
            const std::size_t textStyles = textStyleTargets.count(handle) != 0
                ? textStyleTargets.at(handle) : 0u;
            const std::size_t mleaderStyles =
                mleaderStyleTargets.count(handle) != 0
                    ? mleaderStyleTargets.at(handle) : 0u;
            const std::size_t blockRecords =
                blockRecordTargets.count(handle) != 0 ? 1u : 0u;
            const auto attDef = attDefTargets.find(handle);
            const std::size_t attDefs = attDef != attDefTargets.end()
                ? attDef->second.count : 0u;
            const std::size_t others = otherTargets.count(handle) != 0
                ? otherTargets.at(handle) : 0u;
            const std::size_t total = lineTypes + textStyles
                + mleaderStyles + blockRecords + attDefs + others;
            const std::size_t expected = expectedKind == 0 ? lineTypes
                : expectedKind == 1 ? blockRecords
                : expectedKind == 2 ? textStyles : mleaderStyles;
            return total == 1u && expected == 1u;
        };
        for (const DRW_MLeaderStyle& style : cData->mLeaderStyles) {
            if (!hasUniqueTarget(style.leaderLineTypeHandle.ref, 0)
                || !hasUniqueTarget(style.arrowHeadBlockHandle.ref, 1)
                || !hasUniqueTarget(style.textStyleHandle.ref, 2)
                || !hasUniqueTarget(style.blockHandle.ref, 1)) {
                reportPreflightFailure(
                    "MLEADERSTYLE property reference has a dangling, ambiguous, or wrong-kind target");
                return false;
            }
        }

        const auto hasUniqueAttDefTarget = [&attDefTargets,
                                             &lineTypeTargets,
                                             &textStyleTargets,
                                             &mleaderStyleTargets,
                                             &blockRecordTargets,
                                             &otherTargets](
                std::uint32_t handle, std::uint32_t expectedOwner) {
            if (handle == 0 || expectedOwner == 0)
                return false;
            const auto target = attDefTargets.find(handle);
            if (target == attDefTargets.end() || target->second.count != 1u
                || target->second.owner != expectedOwner)
                return false;
            const std::size_t otherKinds =
                (lineTypeTargets.count(handle) != 0
                    ? lineTypeTargets.at(handle) : 0u)
                + (textStyleTargets.count(handle) != 0
                    ? textStyleTargets.at(handle) : 0u)
                + (mleaderStyleTargets.count(handle) != 0
                    ? mleaderStyleTargets.at(handle) : 0u)
                + (blockRecordTargets.count(handle) != 0 ? 1u : 0u)
                + (otherTargets.count(handle) != 0
                    ? otherTargets.at(handle) : 0u);
            return otherKinds == 0u;
        };
        std::string mleaderReferenceFailure;
        const auto validateMLeaderEntities =
            [this, &blockRecordTargets, &mleaderStyleTargets,
             &hasUniqueTarget,
             &hasUniqueAttDefTarget, &mleaderReferenceFailure, v](
                const std::vector<MLeaderOwner>& entities) {
            const auto reject = [&mleaderReferenceFailure](
                    const char* reason) {
                mleaderReferenceFailure = reason;
                return false;
            };
            const auto isRootedStyle = [this](
                    std::uint32_t handle) {
                return std::find(m_extensionMLeaderStyleHandles.begin(),
                                 m_extensionMLeaderStyleHandles.end(),
                                 handle)
                    != m_extensionMLeaderStyleHandles.end();
            };
            const auto expectedContainingOwner =
                [this, &blockRecordTargets](const MLeaderOwner& owned) {
                if (owned.containingBlock == nullptr)
                    return std::uint32_t{0};
                if (owned.containingBlock != cData->mBlock)
                    return owned.containingBlock->parentHandle;
                const std::string expectedName =
                    owned.entity != nullptr
                        && owned.entity->space == DRW::PaperSpace
                    ? "*PAPER_SPACE" : "*MODEL_SPACE";
                std::uint32_t owner = 0;
                std::size_t matches = 0;
                for (const auto& target : blockRecordTargets) {
                    if (layoutSymbolKey(target.second) == expectedName) {
                        owner = target.first;
                        ++matches;
                    }
                }
                return matches == 1u ? owner : std::uint32_t{0};
            };
            for (const MLeaderOwner& owned : entities) {
                const DRW_MLeader* entity = owned.entity;
                if (entity == nullptr || entity->styleHandle.ref == 0
                    || !hasUniqueTarget(entity->styleHandle.ref, 3)
                    || mleaderStyleTargets.count(entity->styleHandle.ref)
                        != 1u
                    || !isRootedStyle(entity->styleHandle.ref))
                    return reject(
                        "style group-340 target is missing, wrong-kind, ambiguous, or unrooted");
                const std::uint32_t owner = entity->parentHandle;
                const std::uint32_t expectedOwner =
                    expectedContainingOwner(owned);
                if (owner == 0 || owner == DRW::NoHandle
                    || blockRecordTargets.count(owner) != 1u
                    || expectedOwner == 0
                    || expectedOwner == DRW::NoHandle
                    || owner != expectedOwner)
                    return reject(
                        "entity group-330 owner does not match its containing BLOCK_RECORD");
                const auto validateOptional = [&hasUniqueTarget](
                        std::uint32_t handle, int expectedKind) {
                    return handle == 0
                        || hasUniqueTarget(handle, expectedKind);
                };
                if (!validateOptional(
                        entity->leaderLineTypeHandle.ref, 0)
                    || !validateOptional(entity->arrowHeadHandle.ref, 1)
                    || !validateOptional(
                        entity->styleTextStyleHandle.ref, 2)
                    || !validateOptional(entity->styleBlockHandle.ref, 1))
                    return reject(
                        "entity groups 341-344 contain a dangling, ambiguous, or wrong-kind target");
                if ((!entity->context.hasTextContents
                        && entity->context.textStyleHandle.ref != 0)
                    || !validateOptional(
                        entity->context.textStyleHandle.ref, 2)
                    || (!entity->context.hasContentsBlock
                        && entity->context.blockTableRecordHandle.ref != 0)
                    || !validateOptional(
                        entity->context.blockTableRecordHandle.ref, 1))
                    return reject(
                        "context group-340/341 target is absent from its content branch or has the wrong kind");
                for (const DRW_MLeaderRoot& root : entity->context.roots) {
                    for (const DRW_MLeaderLeaderLine& line :
                         root.leaderLines) {
                        if (!validateOptional(
                                line.lineTypeHandle.ref, 0)
                            || !validateOptional(line.arrowHandle.ref, 1))
                            return reject(
                                "leader-line group-340/341 target has the wrong kind or is not unique");
                    }
                }
                if (v > DRW::AC1021
                    && (!entity->arrowHeads.empty()
                        || !entity->blockLabels.empty()))
                    return reject(
                        "AC1021 legacy reference arrays cannot be represented by the selected target version");
                if (v <= DRW::AC1021) {
                    for (const DRW_MLeader::ArrowHeadEntry& entry :
                         entity->arrowHeads) {
                        if (!validateOptional(entry.handle.ref, 1))
                            return reject(
                                "legacy arrowhead group-345 target is not a unique BLOCK_RECORD");
                    }
                    if (!entity->blockLabels.empty()
                        && !entity->context.hasContentsBlock)
                        return reject(
                            "legacy block-label array has no block content context");
                    for (const DRW_MLeader::BlockLabelEntry& entry :
                         entity->blockLabels) {
                        if (!hasUniqueAttDefTarget(
                                entry.attDefHandle.ref,
                                entity->context.blockTableRecordHandle.ref))
                            return reject(
                                "legacy block-label group-330 target is not a unique ATTDEF in the content BLOCK_RECORD");
                    }
                }
            }
            return true;
        };
        if (!validateMLeaderEntities(mleaderEntities)) {
            reportPreflightFailure(std::string(
                "MLEADER entity owner/reference graph closure: ")
                + mleaderReferenceFailure);
            return false;
        }
    } catch (...) {
        reportPreflightFailure(
            "MLEADERSTYLE property-reference inventory allocation");
        return false;
    }
    return true;
}

bool dx_iface::validateDxfMLineReferenceGraph(
        bool debug, bool requireResolvedOwners) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    try {
        std::unordered_map<std::uint32_t, const DRW_MLineStyle*> styles;
        styles.reserve(cData->mLineStyles.size());
        for (const DRW_MLineStyle& style : cData->mLineStyles) {
            if (!styles.emplace(style.handle, &style).second) {
                reportPreflightFailure(
                    "MLINE style handle is ambiguous");
                return false;
            }
        }
        std::unordered_set<std::uint32_t> reachableStyles;
        reachableStyles.reserve(m_extensionMLineStyleHandles.size());
        reachableStyles.insert(m_extensionMLineStyleHandles.begin(),
                               m_extensionMLineStyleHandles.end());
        const auto validateMLineEntities = [this, &styles,
                                            &reachableStyles](
                const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                if (entity == nullptr || entity->eType != DRW::MLINE)
                    continue;
                const auto* mline = dynamic_cast<const DRW_MLine*>(entity);
                if (mline == nullptr || mline->styleHandle == 0
                    || mline->styleHandle == DRW::NoHandle)
                    return false;
                const auto style = styles.find(mline->styleHandle);
                if (style==styles.end()) return false;
                const auto source=m_dxfMLineStyles.find(mline->styleHandle);
                const bool selectedCountProjection=source!=m_dxfMLineStyles.end()
                    && source->second.countChanged && mline->numLines!=style->second->elements.size();
                if (reachableStyles.count(mline->styleHandle) != 1u
                    || (mline->numLines != style->second->elements.size() && !selectedCountProjection)
                    || (style->second->name.empty() && !m_mlineStyleNamesToWrite.count(mline->styleHandle)))
                    return false;
                const bool authority=cData->sourceFormat==dx_source_format::DXF
                    && source!=m_dxfMLineStyles.end() && source->second.dictionaryOrigin;
                if (!authority && !mline->styleName.empty()
                    && layoutSymbolKey(mline->styleName)!=layoutSymbolKey(style->second->name)) return false;
                if (!m_mlineStyleNamesToWrite.count(mline->styleHandle))
                    m_mlineStyleNamesToWrite.emplace(mline->styleHandle,style->second->name);
            }
            return true;
        };
        if ((cData->mBlock != nullptr
             && !validateMLineEntities(cData->mBlock->ent))) {
            reportPreflightFailure(
                "MLINE code-340 style target/name or element count is invalid");
            return false;
        }
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block != nullptr
                && !validateMLineEntities(block->ent)) {
                reportPreflightFailure(
                    "MLINE code-340 style target/name or element count is invalid");
                return false;
            }
        }
    } catch (...) {
        reportPreflightFailure("MLINE style-reference inventory allocation");
        return false;
    }
    return true;
}

bool dx_iface::fileExport(const std::string& file, DRW::Version v, bool binary,
                          dx_data *fData, bool debug, bool requireResolvedOwners,
                          dx_dxfSourceTextPolicy sourceTextPolicy,
                          DRW::DxfTextWritePolicy targetTextPolicy,
                          dx_dxfProxyGraphicsPolicy proxyGraphicsPolicy,
                          dx_dwgReadCompletenessPolicy readCompletenessPolicy){
    const bool previousOutputQualificationDebug =
        m_debugDwgOutputQualification;
    m_debugDwgOutputQualification = debug;
    struct OutputQualificationDebugScope {
        bool& value;
        bool previous;
        ~OutputQualificationDebugScope() { value = previous; }
    } outputQualificationDebugScope{
        m_debugDwgOutputQualification, previousOutputQualificationDebug};
    const bool ac1027GuardStrict = readCompletenessPolicy!=dx_dwgReadCompletenessPolicy::Legacy || requireResolvedOwners;
    const bool requireCompleteDwgRead =
        readCompletenessPolicy == dx_dwgReadCompletenessPolicy::RequireComplete
        || (readCompletenessPolicy == dx_dwgReadCompletenessPolicy::Legacy
            && requireResolvedOwners);
    StrictDxfExportLease strictExportLease(fData,ac1027GuardStrict);
    m_dwgLtypeControlOutputRequired = false;
    m_dwgLtypeControlOutputInspected = false;
    m_dwgOle2FrameOutputInspected = false;
    std::vector<DwgLtypeOutputBinding>().swap(
        m_dwgLtypeControlOutputBindings);
    std::unordered_map<std::uint32_t, std::size_t>().swap(
        m_dwgLtypeControlOutputBindingIndex);
    m_dwgLayerOutputInspected = false;
    std::vector<DwgLayerOutputBinding>().swap(m_dwgLayerOutputBindings);
    std::unordered_map<std::uint32_t, std::size_t>().swap(
        m_dwgLayerOutputBindingIndex);
    m_sunStudyOutputInspected = false;
    m_sunStudyRootSnapshot.reset();
    m_sunStudyOwnerSnapshot.reset();
    const char* exportStage = "output preparation";
    bool exportComplete = false;
    const struct ExportStageDiagnostic {
        const char*& stage;
        bool& complete;
        bool enabled;
        ~ExportStageDiagnostic() {
            if (enabled && !complete)
                std::cerr << "DXF export stopped during: " << stage << '\n';
        }
    } exportStageDiagnostic{exportStage, exportComplete,
                            debug || requireResolvedOwners};
    const bool previousCompleteOutputRequirement =
        m_requireCompleteDwgOutputQualification;
    m_requireCompleteDwgOutputQualification = false;
    struct CompleteOutputRequirementScope {
        bool& value;
        bool previous;
        ~CompleteOutputRequirementScope() { value = previous; }
    } completeOutputRequirementScope{
        m_requireCompleteDwgOutputQualification,
        previousCompleteOutputRequirement};
    m_pendingOpaqueDwgOutputQualificationFrameIdentities.clear();
    m_dwgProxyEntityClassIdToOutput.clear();
    m_dwgProxyEntityTargets.clear();
    m_dwgProxyEntityOutputs.clear();
    m_dwgProxyEntityGraphPlanned = false;
    struct DwgProxyClassOutputScope {
        dx_iface& owner;
        ~DwgProxyClassOutputScope() {
            owner.m_dwgProxyEntityClassIdToOutput.clear();
            owner.m_dwgProxyEntityTargets.clear();
            owner.m_dwgProxyEntityOutputs.clear();
            owner.m_dwgProxyEntityGraphPlanned = false;
        }
    } dwgProxyClassOutputScope{*this};
    struct PendingOutputQualificationScope {
        std::set<OpaqueDwgOutputKey>& identities;
        ~PendingOutputQualificationScope() { identities.clear(); }
    } pendingOutputQualificationScope{
        m_pendingOpaqueDwgOutputQualificationFrameIdentities};
    m_dxfMLineDependencySourceLivePreflightPassed=false;
    m_dwgIdBufferState = {};
    struct DwgIdBufferOutputScope {
        DwgIdBufferState& state;
        ~DwgIdBufferOutputScope() { state = {}; }
    } dwgIdBufferOutputScope{m_dwgIdBufferState};
    m_dxfHeaderMaterialState={};
    m_dxfLayerMaterialState.clear();
    m_dxfFullStyleState.clear();m_dxfMaterialReferenceState.clear();
    struct CommonReferenceScope {dx_iface& owner;~CommonReferenceScope(){
        owner.m_dxfHeaderMaterialState={};
        owner.m_dxfLayerMaterialState.clear();
        owner.m_dxfFullStyleState.clear();owner.m_dxfMaterialReferenceState.clear();
    }} commonReferenceScope{*this};
    m_dxfRenderPresetSources.clear(); m_dxfRenderPresetOwner = nullptr;
    m_dxfRenderPresetCount = 0u; m_dxfRenderPresetBytes = 0u; m_dxfRenderPresetInspected = false;
    struct RenderPresetScope {
        dx_iface& owner;
        ~RenderPresetScope() {
            decltype(owner.m_dxfRenderPresetSources){}.swap(owner.m_dxfRenderPresetSources);
            owner.m_dxfRenderPresetOwner = nullptr; owner.m_dxfRenderPresetGeneration = 0u;
            owner.m_dxfRenderPresetCount = 0u; owner.m_dxfRenderPresetBytes = 0u; owner.m_dxfRenderPresetInspected = false;
        }
    } renderPresetScope{*this};
    m_dxfVisualStyles.clear(); m_dxfVisualStyleOwner = nullptr;
    m_dxfVisualStyleGeneration = 0u;
    m_dxfVisualStyleOutputVersion = DRW::UNKNOWNV;
    m_dxfVisualStyleOutputBinary = false;
    m_dxfVisualStylesInspected = false;
    m_dxfVisualStyleOutputBytes = 0u;
    struct VisualStyleScope {
        dx_iface& owner;
        ~VisualStyleScope() {
            decltype(owner.m_dxfVisualStyles){}.swap(owner.m_dxfVisualStyles);
            owner.m_dxfVisualStyleOwner = nullptr;
            owner.m_dxfVisualStyleGeneration = 0u;
            owner.m_dxfVisualStyleOutputVersion = DRW::UNKNOWNV;
            owner.m_dxfVisualStyleOutputBinary = false;
            owner.m_dxfVisualStylesInspected = false;
            owner.m_dxfVisualStyleOutputBytes = 0u;
        }
    } visualStyleScope{*this};
    m_dwgDictionaryVarOutputSources.clear();
    m_dwgDictionaryVarOutputDictionaries.clear();
    m_dwgDictionaryVarOutputOwner = nullptr;
    m_dwgDictionaryVarOutputGeneration = 0u;
    m_dwgDictionaryVarOutputVersion = DRW::UNKNOWNV;
    m_dwgDictionaryVarTargetVersion = DRW::UNKNOWNV;
    m_dwgDictionaryVarOutputBinary = false;
    m_dwgDictionaryVarsInspected = false;
    m_dwgDictionaryVarOutputBytes = 0u;
    struct DwgDictionaryVarOutputScope {
        dx_iface& owner;
        ~DwgDictionaryVarOutputScope() {
            decltype(owner.m_dwgDictionaryVarOutputSources){}.swap(
                owner.m_dwgDictionaryVarOutputSources);
            decltype(owner.m_dwgDictionaryVarOutputDictionaries){}.swap(
                owner.m_dwgDictionaryVarOutputDictionaries);
            owner.m_dwgDictionaryVarOutputOwner = nullptr;
            owner.m_dwgDictionaryVarOutputGeneration = 0u;
            owner.m_dwgDictionaryVarOutputVersion = DRW::UNKNOWNV;
            owner.m_dwgDictionaryVarTargetVersion = DRW::UNKNOWNV;
            owner.m_dwgDictionaryVarOutputBinary = false;
            owner.m_dwgDictionaryVarsInspected = false;
            owner.m_dwgDictionaryVarOutputBytes = 0u;
        }
    } dwgDictionaryVarOutputScope{*this};
    m_dwgScaleOutputSources.clear();
    m_dwgScaleOutputDictionaries.clear();
    m_dwgScaleOutputOwner = nullptr;
    m_dwgScaleOutputGeneration = 0u;
    m_dwgScaleOutputVersion = DRW::UNKNOWNV;
    m_dwgScaleTargetVersion = DRW::UNKNOWNV;
    m_dwgScaleOutputBinary = false;
    m_dwgScalesInspected = false;
    m_dwgScaleOutputBytes = 0u;
    struct DwgScaleOutputScope {
        dx_iface& owner;
        ~DwgScaleOutputScope() {
            decltype(owner.m_dwgScaleOutputSources){}.swap(
                owner.m_dwgScaleOutputSources);
            decltype(owner.m_dwgScaleOutputDictionaries){}.swap(
                owner.m_dwgScaleOutputDictionaries);
            owner.m_dwgScaleOutputOwner = nullptr;
            owner.m_dwgScaleOutputGeneration = 0u;
            owner.m_dwgScaleOutputVersion = DRW::UNKNOWNV;
            owner.m_dwgScaleTargetVersion = DRW::UNKNOWNV;
            owner.m_dwgScaleOutputBinary = false;
            owner.m_dwgScalesInspected = false;
            owner.m_dwgScaleOutputBytes = 0u;
        }
    } dwgScaleOutputScope{*this};
    m_dxfShadeConsumers.clear(); m_dxfShadeConsumerOwner = nullptr;
    m_dxfShadeConsumerBytes = 0u; m_dxfShadeConsumerSections = 0u; m_dxfShadeConsumerEntities = false;
    struct ShadeConsumerScope {
        dx_iface& owner;
        ~ShadeConsumerScope() {
            std::vector<DxfShadeConsumerSource>().swap(owner.m_dxfShadeConsumers);
            owner.m_dxfShadeConsumerOwner = nullptr; owner.m_dxfShadeConsumerGeneration = 0u;
            owner.m_dxfShadeConsumerBytes = 0u; owner.m_dxfShadeConsumerSections = 0u;
            owner.m_dxfShadeConsumerActive = false;
            owner.m_dxfShadeConsumerEntities = false;
        }
    } shadeConsumerScope{*this};
    m_xrecordWriteSources.clear(); m_xrecordWriteSourceHandles.clear(); m_xrecordWriteSourceOwner = nullptr; m_xrecordWriteSourceBytes = 0u;
    m_xrecordWriteDictionaries.clear(); m_xrecordWriteDictionaryHandles.clear();
    struct XrecordSourceScope {
        dx_iface& owner;
        ~XrecordSourceScope() {
            std::vector<DRW_XRecord>().swap(owner.m_xrecordWriteSources);
            std::vector<std::uint32_t>().swap(owner.m_xrecordWriteSourceHandles);
            std::vector<DRW_Dictionary>().swap(owner.m_xrecordWriteDictionaries);
            std::vector<std::uint32_t>().swap(owner.m_xrecordWriteDictionaryHandles);
            owner.m_xrecordWriteSourceOwner = nullptr;
            owner.m_xrecordWriteSourceBytes = 0u;
        }
    } xrecordSourceScope{*this};
    resetStandardDwgOutputProofs();
    struct OutputProofScope {
        dx_iface& owner;
        ~OutputProofScope() {
            if (!owner.m_standardDwgOutputPublished && !owner.m_rasterOutputPublished && !owner.m_generatedRootOutputPublished) owner.resetStandardDwgOutputProofs();
        }
    } outputProofScope{*this};
    m_standardDwgBorrowedGroups = nullptr;
    m_dwgViewportProjections.clear();
    m_dwgViewportXrecordOutputProofs.clear();
    m_dwgViewportXrecordsInspected = false;
    struct ViewportProjectionScope {
        decltype(m_dwgViewportProjections)& projections;
        decltype(m_dwgViewportXrecordOutputProofs)& xrecordProofs;
        bool& xrecordsInspected;
        ~ViewportProjectionScope() {
            projections.clear();
            xrecordProofs.clear();
            xrecordsInspected = false;
        }
    } viewportProjectionScope{m_dwgViewportProjections,
        m_dwgViewportXrecordOutputProofs, m_dwgViewportXrecordsInspected};
    m_mlineStyleNamesToWrite.clear();
    struct MLineStyleNameScope {
        decltype(m_mlineStyleNamesToWrite)& names;
        ~MLineStyleNameScope() { names.clear(); }
    } mlineStyleNameScope{m_mlineStyleNamesToWrite};
    resetDxfExportStyleAndSortState();
    if (sourceTextPolicy == dx_dxfSourceTextPolicy::RequireValidSource) {
        m_sourceTextAdmission = fData == nullptr
            ? dx_dxfSourceTextAdmission{dx_dxfSourceTextStatus::EvidenceUnavailable, 0}
            : admitDxfSourceText(*fData);
        if (!m_sourceTextAdmission.admitted()) {
            const auto reason = m_sourceTextAdmission.status;
            const char* code = reason == dx_dxfSourceTextStatus::ImportNotSuccessful ? "import-not-successful"
                : reason == dx_dxfSourceTextStatus::ObservedIssues ? "observed-source-issues"
                : reason == dx_dxfSourceTextStatus::UnsupportedProfile ? "unsupported-source-profile"
                : reason == dx_dxfSourceTextStatus::UnknownRevision ? "unknown-source-revision"
                : "source-evidence-unavailable";
            try {
                std::cerr << "DXF source-text admission failed: " << code
                          << " issueMask=" << m_sourceTextAdmission.issueMask << '\n';
            } catch (...) { /* optional reporting cannot authorize publication */ }
            return false;
        }
    }
    m_hatchSourceHandles.clear();
    m_hatchTargets.clear();
    m_hatchOwnerAliases.clear();
    m_hatchOwnerBlocks.clear();
    m_hatchOwnerContext.clear();
    m_hatchPlanningFailed = false;
    m_preserveGraphSourceIdentities = false;
    struct HatchPlanScope {
        std::vector<std::uint32_t>& handles;
        std::unordered_map<std::uint32_t, HatchPublication>& targets;
        std::unordered_map<std::uint32_t, std::string>& aliases;
        std::unordered_map<std::string, bool>& blocks;
        std::string& context;
        bool& failed;
        bool& preserveIdentities;
        ~HatchPlanScope() {
            handles.clear(); targets.clear(); aliases.clear(); blocks.clear();
            context.clear(); failed = false; preserveIdentities = false;
        }
    } hatchPlanScope{m_hatchSourceHandles, m_hatchTargets, m_hatchOwnerAliases,
                     m_hatchOwnerBlocks, m_hatchOwnerContext, m_hatchPlanningFailed,
                     m_preserveGraphSourceIdentities};
    cData = fData;
    m_ac1024BoundLineRequired = fData && v==DRW::AC1024 && ac1027GuardStrict
        && fData->m_ac1024LineLayerReadToken
        && fData->m_ac1024GeneratedBlockCandidate
        && fData->m_ac1024LineLayerReadToken->lineSnapshot();
    m_ac1024BoundLineLayerInspected = false;
    m_ac1024BoundLineEntitiesInspected = false;
    m_ac1024BoundLineEmitted = m_ac1024BoundLayerEmitted = 0u;
    m_dwgDynamicBlockOutputSources.clear();
    m_dwgDynamicAssociativeDependencies.clear();
    m_dwgDynamicAssociativeGroups.clear();
    m_dwgDynamicAssociativeOutputProofs.clear();
    m_dwgDynamicBlockSourceFrameSnapshots.clear();
    m_dwgDynamicBlockEntityOutputSources.clear();
    m_dwgDynamicBlockOutputDictionaries.clear();
    m_dwgDynamicBlockOutputBlocks.clear();
    m_dwgDynamicBlockOutputOwners.clear();
    m_dwgDynamicBlockOutputSourceOwner = nullptr;
    m_dwgDynamicBlockOutputGeneration = 0u;
    m_dwgDynamicBlockOutputDictionary = 0u;
    m_dwgDynamicBlockOutputBlock = 0u;
    m_dwgDynamicBlockOutputPrepared = false;
    m_dwgDynamicBlockOutputInspected = false;
    struct DwgDynamicBlockOutputScope {
        dx_iface& owner;
        ~DwgDynamicBlockOutputScope() {
            owner.m_dwgDynamicBlockOutputSources.clear();
            owner.m_dwgDynamicAssociativeDependencies.clear();
            owner.m_dwgDynamicAssociativeGroups.clear();
            owner.m_dwgDynamicAssociativeOutputProofs.clear();
            owner.m_dwgDynamicBlockSourceFrameSnapshots.clear();
            owner.m_dwgDynamicBlockEntityOutputSources.clear();
            owner.m_dwgDynamicBlockOutputDictionaries.clear();
            owner.m_dwgDynamicBlockOutputBlocks.clear();
            owner.m_dwgDynamicBlockOutputOwners.clear();
            owner.m_dwgDynamicBlockOutputSourceOwner = nullptr;
            owner.m_dwgDynamicBlockOutputGeneration = 0u;
            owner.m_dwgDynamicBlockOutputDictionary = 0u;
            owner.m_dwgDynamicBlockOutputBlock = 0u;
            owner.m_dwgDynamicBlockOutputPrepared = false;
            owner.m_dwgDynamicBlockOutputInspected = false;
        }
    } dwgDynamicBlockOutputScope{*this};
    std::map<std::uint32_t,std::uint32_t> selectedBlockRecordXdicts;
    std::vector<std::pair<std::string, std::uint32_t>> backgroundRootEntries;
    resetDxfExportGraphPreparationState();
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    DxfExportPreflightState preflightState;
    if (!prepareDxfExportPreflight(
            cData, v, binary, debug, requireResolvedOwners,
            readCompletenessPolicy, requireCompleteDwgRead,
            ac1027GuardStrict, preflightState))
        return false;
    std::string backgroundSunPairingFailure;
    if (!validateBackgroundSunCarrierPairs(
            *cData, backgroundSunPairingFailure)) {
        reportPreflightFailure(
            "Background/SUN typed/raw carrier pairing: "
            + backgroundSunPairingFailure);
        return false;
    }
    std::string sunGraphFailure;
    std::vector<std::uint32_t> sunDictionaryHandles;
    if (!validateDxfExportGraphAfterSun(
            v, binary, debug, requireResolvedOwners, readCompletenessPolicy,
            targetTextPolicy, proxyGraphicsPolicy, preflightState,
            selectedBlockRecordXdicts, backgroundRootEntries,
            sunDictionaryHandles, sunGraphFailure))
        return false;
    if (preflightState.validateMLeaderStyles
        && !validateDxfMLeaderReferenceGraph(v, debug, requireResolvedOwners))
        return false;
    if (preflightState.hasMLineEntity
        && !validateDxfMLineReferenceGraph(debug, requireResolvedOwners))
        return false;
    if (!prepareDxfMLineConsumers(v,binary)) {
        reportPreflightFailure("MLINE original redundant-name/reference binding");
        return false;
    }
    for (const std::uint32_t handle : m_tableStyleDictionaryHandles) {
        if (std::find(m_extensionDictionaryHandles.begin(),
                      m_extensionDictionaryHandles.end(), handle)
            == m_extensionDictionaryHandles.end())
            m_extensionDictionaryHandles.push_back(handle);
    }
    for (const std::uint32_t handle : m_tableStylesToEmit) {
        if (std::find(m_extensionTableStyleHandles.begin(),
                      m_extensionTableStyleHandles.end(), handle)
            == m_extensionTableStyleHandles.end())
            m_extensionTableStyleHandles.push_back(handle);
    }
    if (preflightState.includeNamedObjectRoot) {
        const char* visualStyleFailure = nullptr;
        if (!validateVisualStyleReferences(*cData, v,
                                           &visualStyleFailure)) {
            reportPreflightFailure(visualStyleFailure != nullptr
                                       ? visualStyleFailure
                                       : "VISUALSTYLE reference closure");
            return false;
        }
    }
    const DRW_Dictionary* sourceImageDictionary = nullptr;
    if (!prepareDxfExportWriterInputPlan(
            file, v, binary, debug, requireResolvedOwners, targetTextPolicy,
            exportStage, sourceImageDictionary))
        return false;
    bool appendedAcdsDataSection = false;
    std::vector<DRW_Dictionary> materialDictionaries;
    std::vector<std::pair<std::string, std::string>> materialRootEntries;
    if (!prepareDxfExportClassAndMaterialOutput(
            v, debug, requireResolvedOwners, selectedBlockRecordXdicts,
            appendedAcdsDataSection, materialDictionaries,
            materialRootEntries))
        return false;
    return prepareDxfExportOutputAndWrite(
        v, binary, debug, requireResolvedOwners, exportStage, exportComplete,
        preflightState, sourceImageDictionary, backgroundRootEntries,
        materialDictionaries, materialRootEntries, appendedAcdsDataSection);
}
