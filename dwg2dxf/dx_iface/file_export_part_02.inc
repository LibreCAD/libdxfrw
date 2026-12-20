
namespace {
struct DxfPreflightFailure {
    bool enabled;
    bool operator()(const std::string& stage) const {
        if (enabled)
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        return false;
    }
};

bool rejectDxfWriterSetup(dxfRW*& writer) {
    delete writer;
    writer = nullptr;
    return false;
}

bool installImageDefinitionPlan(dx_data* cData, dxfRW*& dxfW, const DRW_Dictionary*& sourceImageDictionary,
                                DxfPreflightFailure reportPreflightFailure) {
    using Entry = dxfRW::ImageDefinitionPlanEntry;
    std::map<dxfRW::ImageDefinitionKey, Entry> imageDefinitionsToPlan;
    const auto select = [&](const dxfRW::ImageDefinitionKey& key, const DRW_ImageDef& definition) -> Entry& {
        auto inserted = imageDefinitionsToPlan.emplace(key, Entry{});
        auto& entry = inserted.first->second;
        if (inserted.second) {
            entry.importGeneration = key.first;
            entry.sourceHandle = key.second;
            entry.definition = definition;
        }
        return entry;
    };
    bool imageDefinitionPlanValid = true;
    const auto collectImageDefinitions = [&](const std::list<DRW_Entity*>& entities) {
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
                auto& planned = select(key, *definition);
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
                    || bytes > dx_iface::ImageDefinitionCaptureMaxRetainedBytes - retained) {
                    imageDefinitionPlanValid = false; break;
                }
                retained += bytes;
            }
            if (!imageDefinitionPlanValid) {
                reportPreflightFailure("IMAGE dictionary definition inventory is incomplete or over budget");
                return rejectDxfWriterSetup(dxfW);
            }
            for (const auto& entry : rooted)
                select(entry.first, *entry.second);
        } catch (...) { imageDefinitionPlanValid = false; }
    }
    if (!imageDefinitionPlanValid) {
        reportPreflightFailure(
            "IMAGE source-definition identity/metadata graph is ambiguous");
        return rejectDxfWriterSetup(dxfW);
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
        return rejectDxfWriterSetup(dxfW);
    }
    return true;
}
} // namespace

bool dx_iface::prepareDxfExportWriterInputPlan(
        const std::string& file, DRW::Version v, bool binary, bool debug,
        bool requireResolvedOwners, DRW::DxfTextWritePolicy targetTextPolicy,
        const char*& exportStage,
        const DRW_Dictionary*& sourceImageDictionary) {
    const DxfPreflightFailure reportPreflightFailure{debug || requireResolvedOwners};
    if (!prepareDxfRenderPresetSources(v, binary)) {
        return reportPreflightFailure("RenderSettings body edit is ambiguous, unsupported or over budget");
    }
    const char* renderSettingsFailure = nullptr;
    if (!validateRenderSettingsGraph(*cData, v, &renderSettingsFailure)) {
        return reportPreflightFailure(renderSettingsFailure != nullptr
                                   ? renderSettingsFailure
                                   : "RenderSettings graph closure");
    }
    const char* plotSettingsFailure = nullptr;
    if (!validatePlotSettingsGraph(*cData, v, &plotSettingsFailure)) {
        return reportPreflightFailure(plotSettingsFailure != nullptr
                                   ? plotSettingsFailure
                                   : "standalone PLOTSETTINGS graph closure");
    }
    if (!prepareDwgIdBufferOutput(v)) {
        return reportPreflightFailure("IDBUFFER physical source and member graph");
    }
    if (!prepareDxfHeaderMaterial(v)) {
        return reportPreflightFailure("HEADER material carrier capture incomplete, unsupported, or over budget");
    }
    if (!prepareDxfLayerMaterials(v)) {
        return reportPreflightFailure("LAYER material carrier capture incomplete, unsupported, or over budget");
    }
    if (!prepareDxfLayerPlot(v, requireResolvedOwners)) {
        return reportPreflightFailure("LAYER plot-style carrier capture incomplete, unsupported, or over budget");
    }
    if (cData->m_dxfWideProjection
        && (!m_dxfLayerMaterialState.auditedDefaultPlotSource
            || !hasUnchangedDxfWideProjection(false))) {
        return reportPreflightFailure("wide DXF graph source/alias binding is incomplete or changed");
    }
    if (!prepareDxfFullStyles(v)) {
        return reportPreflightFailure("STYLE carrier capture incomplete, unsupported, or over budget");
    }
    if (!prepareDxfCommonReferences(v, 347, m_dxfMaterialReferenceState)) {
        return reportPreflightFailure("common material reference capture incomplete, unsupported, or over budget");
    }
    if (!prepareDxfShadeConsumers(v)) {
        return reportPreflightFailure("shade consumer binding capture incomplete or over budget");
    }
    if (!cData->dataStorageSections.empty()
        && (!cData->rawProxyObjects.empty()
            || !cData->dxfClasses.empty()
            || cData->dwgProxyEntityPresent)) {
        // The narrow DWG DataStorage projection owns its four CLASS ordinal
        // slots. Do not silently discard unrelated custom classes/proxies.
        return reportPreflightFailure("mixed source DXF classes/proxies with ACDS data");
    }
    exportStage = "writer setup and source-output planning";
    dxfW = new dxfRW(file.c_str());
    if (needsDxfMLineNoRawSectionsGuard()
        && !dxfW->setDxfNoRawSectionsWriteGuard(true)) {
        reportPreflightFailure("MLINE geometry edit requires the qualified no-raw-section profile");
        return rejectDxfWriterSetup(dxfW);
    }
    const DRW_Block* modelSpaceBlock = nullptr;
    const DRW_Block* paperSpaceBlock = nullptr;
    const DRW_Block* modelSpaceFooter = nullptr;
    const DRW_Block* paperSpaceFooter = nullptr;
    for (const auto* block : cData->blocks) {
        if (!isFixedSpaceBlock(block))
            continue;
        const bool model = asciiIdentifierEquals(block->name, "*MODEL_SPACE");
        auto& selected = model ? modelSpaceBlock : paperSpaceBlock;
        auto& footer = model ? modelSpaceFooter : paperSpaceFooter;
        if (selected)
            return rejectDxfWriterSetup(dxfW);
        selected = block;
        if (block->hasEndBlockData)
            footer = &block->endBlockData;
    }
    if (!dxfW->setFixedSpaceBlockBeginCarriers(modelSpaceBlock, paperSpaceBlock)
        || !dxfW->setFixedSpaceBlockEndCarriers(modelSpaceFooter, paperSpaceFooter))
        return rejectDxfWriterSetup(dxfW);
    dxfW->setDxfTextWritePolicy(targetTextPolicy);
    return installImageDefinitionPlan(cData, dxfW, sourceImageDictionary, reportPreflightFailure);
}

bool dx_iface::reserveDxfExportSourceHandles(
        const std::vector<DRW_AssociativeObject>* associativeSourceObjects) {
    const auto reserveRequired = [this](const auto& records) {
        for (const auto& record : records) {
            if (!record.handle || record.handle == DRW::NoHandle || !dxfW->reserveHandle(record.handle))
                return false;
        }
        return true;
    };
    const auto reserveNonzero = [this](const auto& records) {
        for (const auto& record : records) {
            if (record.handle && !dxfW->reserveHandle(record.handle))
                return false;
        }
        return true;
    };
    const auto reserveRecords = [this](const auto& records) {
        for (const auto& record : records) {
            if (!dxfW->reserveHandle(record.handle))
                return false;
        }
        return true;
    };
    const auto reserveHandles = [this](const auto& handles) {
        for (const auto handle : handles) {
            if (!dxfW->reserveHandle(handle))
                return false;
        }
        return true;
    };
    // Associative source IDs participate in the shared DXF identity space,
    // even while strict graph closure still keeps these records from output.
    // Reserve them before collision replacements and generated records mint IDs.
    if ((associativeSourceObjects && !reserveRequired(*associativeSourceObjects))
        || !reserveNonzero(cData->dictionaries)
        || !reserveRequired(cData->dictionaryWithDefaults))
        return rejectDxfWriterSetup(dxfW);
    for (const auto& output : m_dwgIdBufferState.outputs) {
        if (!dxfW->reserveHandle(output.object.handle))
            return rejectDxfWriterSetup(dxfW);
    }
    if (!reserveRequired(cData->placeholders) || !reserveRequired(cData->rawPlaceholders)
        || !reserveNonzero(cData->layouts) || !reserveRecords(cData->plotSettings)
        || !reserveHandles(m_extensionGeoDataHandles)
        || !reserveHandles(m_extensionRasterVariablesHandles)
        || !reserveHandles(m_extensionWipeoutVariablesHandles)
        || !reserveHandles(m_extensionSunStudyHandles)
        || !reserveHandles(m_pointCloudExDefinitionHandles)
        || !reserveHandles(m_pointCloudExReactorHandles)
        || !reserveHandles(m_pointCloudClassicDefinitionHandles)
        || !reserveHandles(m_pointCloudClassicReactorHandles))
        return rejectDxfWriterSetup(dxfW);
    for (const auto& ucs : cData->ucsList) {
        if (ucs.handle && ucs.handle != DRW::NoHandle && !dxfW->reserveHandle(ucs.handle))
            return rejectDxfWriterSetup(dxfW);
    }
    // Reserve named-resource source identities before collision replacements
    // or generated records advance the allocator. A peer's metadata variable
    // can otherwise share the replacement selected for an earlier dictionary.
    if (!reserveNonzero(cData->xRecords) || !reserveHandles(m_extensionDictionaryVarHandles)
        || !reserveHandles(m_extensionScaleHandles) || !reserveRecords(cData->sortEntsTables)
        || !reserveRecords(cData->visualStyles))
        return rejectDxfWriterSetup(dxfW);
    // Reserve selected render-preset identities before generated BLOCK/table
    // handles advance the allocator. Collision remapping alone only covers
    // fixed low handles; an unchanged source ID can otherwise be allocated
    // first to generated output and fail when its raw preset is emitted.
    if (!reserveHandles(m_extensionRenderSettingsHandles) || !reserveHandles(m_backgroundHandlesToWrite)
        || !reserveHandles(m_sunHandlesToWrite) || !reserveHandles(m_liveSectionHandlesToWrite)
        || !reserveHandles(m_dxfMaterialHandles) || !reserveHandles(m_extensionMaterialHandles)
        || !reserveRequired(cData->mLineStyles) || !reserveRequired(cData->mLeaderStyles))
        return rejectDxfWriterSetup(dxfW);

    std::unordered_set<std::uint32_t> proxyHandles;
    const auto reserveUnique = [&](std::uint32_t handle) {
        return proxyHandles.insert(handle).second && dxfW->reserveHandle(handle);
    };
    const auto reserveProxyRecords = [&](const auto& records) {
        for (const auto& record : records) {
            if (!record.handle || !reserveUnique(record.handle))
                return false;
        }
        return true;
    };
    if (!reserveProxyRecords(cData->rawProxyObjects))
        return rejectDxfWriterSetup(dxfW);
    for (const auto& object : cData->dynamicBlockObjects) {
        if (!object.handle || object.handle == DRW::NoHandle || !reserveUnique(object.handle))
            return rejectDxfWriterSetup(dxfW);
    }
    for (const auto handle : m_extensionBlockRepresentationDataHandles) {
        if (!handle || handle == DRW::NoHandle || !reserveUnique(handle))
            return rejectDxfWriterSetup(dxfW);
    }
    if (!reserveRecords(m_acdsDxfHistoryObjects)
        || (cData->dataStorageSections.empty() && !reserveProxyRecords(cData->evaluationGraphs)))
        return rejectDxfWriterSetup(dxfW);
    if (!cData->dataStorageSections.empty() || !m_acdsTypedHistoryObjects.empty()) {
        for (const auto& object : m_acdsHistoryObjects) {
            if (!reserveUnique(object.handle))
                return rejectDxfWriterSetup(dxfW);
        }
        if (!reserveProxyRecords(m_acdsTypedHistoryObjects)
            || (!cData->dataStorageSections.empty() && !reserveProxyRecords(m_acdsTypedEvaluationGraphs))
            || !reserveHandles(m_acdsMaterialHandles))
            return rejectDxfWriterSetup(dxfW);
    }
    return true;
}

// Only capture the inspection choices made before serialization. Source
// snapshots and emitted records remain live and are checked by the callbacks.
struct dx_iface::DxfExportInspection {
    bool debug = false;
    bool verbose = false;
    bool raster = false;
    bool generatedRoots = false;
    bool shade = false;
    bool visualStyles = false;
    bool dwgDictionaryVars = false;
    bool dwgScales = false;
    bool dwgMLeaderStyles = false;
    bool dwgMLineStyles = false;
    bool dwgLayouts = false;
    bool legacyLayouts = false;
    bool layerStates = false;
    bool dwgVariables = false;
    bool dwgDependencies = false;
    bool blockRepresentations = false;
    bool dynamicBlocks = false;
    bool dynamicReplay = false;
    bool associativeReplay = false;
};

bool dx_iface::inspectDxfExportObjects(const dxfRW::DxfObjectsWriteView& view,
        const DxfExportInspection& checks,
        const std::vector<DRW_UnderlayDefinition>& underlayDefinitions) {
    const auto reject = [&checks](const char* stage) {
        if (checks.verbose)
            std::cerr << "DXF OBJECTS output inspection failed: " << stage << '\n';
        return false;
    };
    if (!hasUnchangedExtensionDictionaryOwnerSources())
        return reject("extension DICTIONARY owner source snapshot");
    if (!inspectDwgGeoDataObjects(view))
        return reject("GEODATA graph and fields");
    if (!hasUnchangedXrecordWriteSources())
        return reject("XRECORD source snapshot");
    if (checks.shade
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
            view, checks.verbose))
        return reject("SORTENTSTABLE DWG physical source/output binding");
    if (checks.blockRepresentations
        && !inspectDwgBlockRepresentationDataOutput(
            view, checks.verbose))
        return reject(
            "BLOCKREPRESENTATIONDATA source/reference/output binding");
    if (!inspectDxfAssociativeGeometryOutput(view))
        return reject("associative geometry-dependency source/reference mapping");
    if (!inspectDxfAssociativeValueOutput(view))
        return reject("associative value-dependency source/reference mapping");
    if (checks.dwgVariables
        && !inspectDwgAssociativeVariables(view, checks.debug))
        return reject("ACDBASSOCVARIABLE physical source/output binding");
    if (checks.dwgDependencies
        && !inspectDwgAssociativeDimensionDependencies(view, checks.debug))
        return reject("ACDBASSOCDEPENDENCY/body physical source/output binding");
    if (!inspectDxfDictionaryVars(view))
        return reject("DICTIONARYVAR");
    if (!inspectDxfScales(view))
        return reject("SCALE");
    if (!m_extensionSunStudyHandles.empty() && !inspectDxfSunStudyOutput(view))
        return reject("SUNSTUDY source/output graph");
    if (checks.dwgDictionaryVars
        && !inspectDwgDictionaryVars(view, checks.debug))
        return reject("DICTIONARYVAR DWG physical source/output binding");
    if (checks.dwgScales
        && !inspectDwgScales(view, checks.debug))
        return reject("SCALE DWG source identity/field binding");
    if (!inspectDxfMLineStyles(view))
        return reject("MLINESTYLE");
    if (!inspectDxfMLeaderStyles(view))
        return reject("MLEADERSTYLE");
    if (checks.dwgMLeaderStyles
        && !inspectDwgMLeaderStyles(view))
        return reject("MLEADERSTYLE DWG physical source/output binding");
    if (checks.dwgMLineStyles
        && !inspectDwgMLineStyles(
            view, checks.verbose))
        return reject("MLINESTYLE DWG physical source/output binding");
    if (checks.dwgLayouts
        && !inspectDwgLayouts(
            view, checks.verbose))
        return reject("LAYOUT DWG physical source/output binding");
    if (checks.legacyLayouts && !inspectLegacyLayoutObjects(view, checks.verbose))
        return reject("legacy LAYOUT OBJECTS output proof");
    if (checks.layerStates
        && !inspectDwgLayerStateOutput(
            view, checks.verbose))
        return reject("LayerStates DWG physical source/output binding");
    if (checks.visualStyles
        && !inspectDxfVisualStyles(view, checks.debug))
        return reject("VISUALSTYLE physical source identity/field binding");
    if (!inspectAcdsDxfHistory(view))
        return reject("ACDS history");
    if (checks.dynamicReplay
        && !inspectDxfDynamicBlockReplay(
            view, checks.verbose))
        return reject("DXF dynamic typed/raw staged-body replay");
    if (checks.associativeReplay
        && !inspectDxfAssociativeReplay(
            view, checks.verbose))
        return reject("DXF associative typed/raw staged-body replay");
    if (cData->sourceFormat == dx_source_format::DWG
        && cData->dwgReadOutcome.attempted
        && !inspectDwgPlotSettingsOutput(view))
        return reject("PLOTSETTINGS DWG source/output field and reference proof");
    if (checks.dynamicBlocks
        && !inspectDwgDynamicBlockOutput(
            view, checks.verbose))
        return reject(
            "dynamic-block graph/object/entity source-to-output binding");
    if (!inspectDwgViewportXrecords(view))
        return reject("VIEWPORT extension XRECORD physical source/output binding");
    if (checks.raster && !inspectRasterOutput(view))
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
    if (checks.generatedRoots
        && !inspectGeneratedRootOutput(view))
        return reject("generated NOD roots");
    if (!cData->m_standardDwgObjectFrames.empty()
        && !inspectStandardDwgOutput(view))
        return reject("standard DWG object frame");
    return true;
}

namespace {
bool canInspectUnderlayReferences(const dx_data& data) noexcept {
    if (data.underlays.empty() || data.underlays.size() > UnderlayOutputPlan::maxRecords)
        return false;
    try {
        std::set<std::uint32_t> identities;
        for (const auto* underlay : data.underlays) {
            if (!underlay || !underlay->handle || underlay->handle == DRW::NoHandle
                || underlay->sourceImportGeneration != data.importGeneration
                || !identities.insert(underlay->handle).second)
                return false;
        }
        const auto hasRawUnderlay = [](const dx_ifaceBlock* block) {
            if (!block) return false;
            for (const auto& event : block->rawEntities) {
                const auto name = layoutSymbolKey(event.record.name);
                if (name == "PDFUNDERLAY" || name == "DGNUNDERLAY" || name == "DWFUNDERLAY") return true;
            }
            return false;
        };
        return !hasRawUnderlay(data.mBlock)
            && std::none_of(data.blocks.begin(), data.blocks.end(), hasRawUnderlay);
    } catch (...) {
        return false;
    }
}
} // namespace

bool dx_iface::prepareDxfExportObjectInspectors(const DRW_Dictionary* sourceImageDictionary,
        DxfExportInspection checks) {
    const DxfPreflightFailure reportPreflightFailure{checks.verbose};
    UnderlayOutputPlan underlayPlan;
    checks.raster = !cData->imageDefinitions.empty() || sourceImageDictionary;
    const bool needsDwgOle2FrameOutput =
        cData->sourceFormat == dx_source_format::DWG
        && std::any_of(cData->m_dwgOle2FrameSources.begin(),
            cData->m_dwgOle2FrameSources.end(), [&](const auto& source) {
                return source.first.first == cData->importGeneration;
            });
    checks.generatedRoots = cData->hasNamedObjectDictionary;
    const bool needsRenderingOutput = !cData->renderSettings.empty();
    checks.visualStyles = !m_dxfVisualStyles.empty();
    checks.dwgDictionaryVars =
        !m_dwgDictionaryVarOutputSources.empty();
    checks.dwgScales = !m_dwgScaleOutputSources.empty();
    checks.dwgMLeaderStyles =
        !m_dwgMLeaderStyleOutputSources.empty();
    checks.dwgMLineStyles =
        !m_dwgMLineStyleOutputSources.empty();
    checks.dwgVariables =
        !m_dwgAssociativeVariableSources.empty();
    checks.dwgDependencies =
        !m_dwgAssociativeDimensionDependencies.empty();
    checks.blockRepresentations =
        !m_extensionBlockRepresentationDataHandles.empty();
    checks.dynamicBlocks =
        m_dwgDynamicBlockOutputPrepared;
    checks.dynamicReplay = m_dxfDynamicReplayPrepared;
    checks.associativeReplay =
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
            return rejectDxfWriterSetup(dxfW);
        }
    }
    const bool needsObjects = !m_dwgIdBufferState.outputs.empty() || !cData->m_standardDwgObjectFrames.empty()
        || checks.raster || checks.generatedRoots || needsRenderingOutput || checks.shade
        || !m_extensionDictionaryHandles.empty() || !m_extensionSunStudyHandles.empty()
        || !m_acdsDxfHistoryObjects.empty()
        || needsUnderlayDefinitions
        || !m_dxfScales.empty() || !m_dxfDictionaryVars.empty()
        || checks.dwgDictionaryVars
        || checks.dwgScales
        || !m_dxfMLineStyles.empty() || !m_dxfMLeaderStyles.empty()
        || checks.dwgMLeaderStyles
        || checks.dwgMLineStyles
        || checks.dwgLayouts || checks.legacyLayouts
        || checks.layerStates
        || checks.visualStyles
        || checks.dwgVariables
        || checks.dwgDependencies
        || !m_extensionMaterialHandles.empty()
        || !m_dxfMaterialWriteSources.empty()
        || !m_dwgDictionaryDefaultOutputSources.empty()
        || !m_dwgTableStyleOutputSources.empty()
        || m_dwgModelDocViewStyleRootCaptured
        || !m_dwgSortEntsOutputSources.empty()
        || !m_dxfAssociativeGeometrySources.empty()
        || !m_dxfAssociativeValueSources.empty()
        || checks.blockRepresentations
        || checks.dynamicBlocks
        || checks.dynamicReplay || checks.associativeReplay
        || m_dxfLayerMaterialState.legacyPlotCrossVersion
        || m_dxfLayerMaterialState.auditedDefaultPlotSource;
    if (needsObjects && !dxfW->setDxfObjectsWriteInspector(
            [this, checks, definitions = std::move(underlayPlan.definitions)](const auto& view) {
                return inspectDxfExportObjects(view, checks, definitions);
            }))
        return rejectDxfWriterSetup(dxfW);
    const bool needsShadeEntities = m_dxfShadeConsumerEntities;
    const bool needsFullStyles=!m_dxfFullStyleState.sources.empty();
    const bool needsMaterialReferences=!m_dxfMaterialReferenceState.sources.empty();
    const bool needsMlines=needsDxfMLineConsumerInspection();
    const bool needsUnderlayReferences = canInspectUnderlayReferences(*cData);
    if (needsUnderlayReferences) {
        bool captured = false;
        try { captured = underlayPlan.captureReferences(*cData); }
        catch (...) {}
        if (!captured) {
            reportPreflightFailure("underlay reference output snapshot");
            return rejectDxfWriterSetup(dxfW);
        }
    }
    if ((needsUnderlayReferences || checks.raster || needsDwgOle2FrameOutput || needsShadeEntities
         || needsFullStyles || needsMaterialReferences || needsMlines || m_ac1024BoundLineRequired)
        && !dxfW->setDxfEntitySectionsWriteInspector(
            [this, underlayReferences = std::move(underlayPlan.references), needsUnderlayReferences,
             needsRasterOutput = checks.raster, needsDwgOle2FrameOutput, needsShadeEntities,
             needsFullStyles, needsMaterialReferences, needsMlines](const auto& view, auto section) {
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
        return rejectDxfWriterSetup(dxfW);
    }
    return true;
}

bool dx_iface::prepareDxfExportTableInspectors(const DxfExportInspection& checks) {
    const DxfPreflightFailure reportPreflightFailure{checks.verbose};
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
    const bool needsAerialTableStyleOutput = m_dwgTableStyleOutputSources.count(0x87u) != 0u
        && requiresAc1024AerialDwgTableStyleProof(*cData);
    const bool needsAerialGlobalMaterialEedOutput =
        requiresAc1024AerialGlobalMaterialEedOutput();
    if ((needsStandardNames || needsRawEntityNameReferences
            || needsLayerControlOutput
            || needsAerialGlobalMaterialEedOutput || checks.layerStates
            || m_dwgAerialMLeaderProofRequired
            || needsAerialTableStyleOutput
            || m_dwgLtypeControlOutputRequired
            || m_dxfLayerMaterialState.active || m_dxfLayerMaterialState.legacyPlotCrossVersion || !m_dxfMLineLinetypes.empty()
            || checks.dwgLayouts || checks.legacyLayouts || !m_dwgGeoDataGraphs.empty()
            || usesAc1027DefaultLayerProfile() || usesAc1024DefaultLayersProfile())
        && !dxfW->setDxfTablesWriteInspector(
            [this, needsStandardNames, needsRawEntityNameReferences, needsLayerControlOutput,
             needsAerialGlobalMaterialEedOutput, checks, reportPreflightFailure](const auto& view) {
                if (checks.layerStates && !inspectDwgLayerStateAppIdTables(view)) {
                    return reportPreflightFailure("LayerStates APPID table dependency");
                }
                if (!inspectAerialDwgMLeaderStyleTables(view)) {
                    return reportPreflightFailure("DWG MLEADERSTYLE table dependencies");
                }
                if (!inspectAerialDwgTableStyleTables(view)) {
                    return reportPreflightFailure("DWG TABLESTYLE table dependencies");
                }
                if (needsAerialGlobalMaterialEedOutput
                    && !inspectAc1024AerialGlobalMaterialEedTables(view)) {
                    return reportPreflightFailure("Global MATERIAL APPID table dependency");
                }
                if (m_dwgLtypeControlOutputRequired
                    && !inspectDwgLineTypeControlOutput(view)) {
                    return reportPreflightFailure("LTYPE_CONTROL emitted table-row identity and reference closure");
                }
                if (!inspectDwgGeoDataTables(view)) {
                    return reportPreflightFailure("GEODATA table-row identity");
                }
                if (!inspectLegacyPlotTables(view) || !inspectDxfLayerMaterials(view) || !inspectAc1027DefaultLayerOutput(view)
                    || !inspectAc1024DefaultLayersOutput(view) || !inspectAc1024BoundLineLayer(view)) {
                    return reportPreflightFailure("LAYER material or source-bound default-layer output proof");
                }
                if (!inspectDxfMLineLinetypes(view)) {
                    return reportPreflightFailure("MLINE LTYPE table-row identity");
                }
                if ((needsStandardNames || needsLayerControlOutput)
                    && !inspectStandardDwgTablesOutput(view)) {
                    return reportPreflightFailure("standard DWG table-name reference output proof");
                }
                if (checks.dwgLayouts
                    && !inspectDwgLayoutBlockRecords(
                        view, checks.verbose)) {
                    return reportPreflightFailure("LAYOUT BLOCK_RECORD output proof");
                }
                if (checks.legacyLayouts && !inspectLegacyLayoutBlockRecords(view)) {
                    return reportPreflightFailure("legacy LAYOUT BLOCK_RECORD output proof");
                }
                if (needsRawEntityNameReferences
                    && !inspectRawEntityTableNameReferences(*cData, view)) {
                    return reportPreflightFailure("raw entity table-name reference output proof");
                }
                return true;
            })) {
        return rejectDxfWriterSetup(dxfW);
    }
    return true;
}

bool dx_iface::prepareDxfExportInspectors(const DRW_Dictionary* sourceImageDictionary, bool debug,
        bool requireResolvedOwners, const char*& exportStage) {
    DxfExportInspection checks;
    checks.debug = debug;
    checks.verbose = debug || requireResolvedOwners;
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
    checks.shade = m_dxfShadeConsumerEntities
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
            checks.verbose)) {
        return rejectDxfWriterSetup(dxfW);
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
        || cData->hasNamedObjectDictionary || checks.shade || !m_dxfFullStyleState.sources.empty() || m_dxfLayerMaterialState.active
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
        return rejectDxfWriterSetup(dxfW);
    }
    if (m_dxfHeaderMaterialState.active && !dxfW->setDxfHeaderWriteInspector([this](const auto& view) {
            return inspectDxfHeaderMaterial(view);
        })) {
        return rejectDxfWriterSetup(dxfW);
    }
    checks.dwgLayouts =
        !m_dwgLayoutOutputSources.empty();
    checks.legacyLayouts = cData->sourceFormat == dx_source_format::DWG
        && dx_legacy_dwg_wire::supported(cData->sourceVersion)
        && !cData->layouts.empty();
    checks.layerStates =
        m_dwgLayerStateOutputPrepared;
    return prepareDxfExportTableInspectors(checks)
        && prepareDxfExportObjectInspectors(sourceImageDictionary, checks);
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
            return rejectDxfWriterSetup(dxfW);
        }
    }
    if (!prepareDxfExportInspectors(sourceImageDictionary, debug, requireResolvedOwners, exportStage))
        return false;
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
        return rejectDxfWriterSetup(dxfW);
    }
    exportStage = "GROUP output preparation";
    if (cData->groups.size() > GroupCaptureMaxRecords) {
        return rejectDxfWriterSetup(dxfW);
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
            return rejectDxfWriterSetup(dxfW);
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
    clearSortEntsOutput();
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
    clearDwgLayoutOutput();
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

namespace {
struct DxfFlagOverride {
    bool& flag;
    bool saved;
    DxfFlagOverride(bool& target, bool value) : flag(target), saved(target) { flag = value; }
    ~DxfFlagOverride() { flag = saved; }
};

// Reset each snapshot on entry and again on every exit, unwinding in reverse
// order. Large output projections can reuse storage on entry but release it on
// exit. Snapshot guards themselves never allocate.
template<typename Reset>
class DxfSnapshotScope {
    Reset reset;
public:
    explicit DxfSnapshotScope(Reset action) : reset(action) { reset(false); }
    DxfSnapshotScope(const DxfSnapshotScope&) = delete;
    DxfSnapshotScope& operator=(const DxfSnapshotScope&) = delete;
    ~DxfSnapshotScope() { reset(true); }
};

template<typename Container>
void resetDxfSnapshot(Container& records, bool release) {
    if (release)
        Container{}.swap(records);
    else
        records.clear();
}
} // namespace

bool dx_iface::fileExport(const std::string& file, DRW::Version v, bool binary,
                          dx_data *fData, bool debug, bool requireResolvedOwners,
                          dx_dxfSourceTextPolicy sourceTextPolicy,
                          DRW::DxfTextWritePolicy targetTextPolicy,
                          dx_dxfProxyGraphicsPolicy proxyGraphicsPolicy,
                          dx_dwgReadCompletenessPolicy readCompletenessPolicy){
    DxfFlagOverride outputQualificationDebugScope(m_debugDwgOutputQualification, debug);
    const bool ac1027GuardStrict = readCompletenessPolicy!=dx_dwgReadCompletenessPolicy::Legacy || requireResolvedOwners;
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
    DxfFlagOverride completeOutputRequirementScope(m_requireCompleteDwgOutputQualification, false);
    m_pendingOpaqueDwgOutputQualificationFrameIdentities.clear();
    DxfSnapshotScope proxyClasses([this](bool) {
        m_dwgProxyEntityClassIdToOutput.clear();
        m_dwgProxyEntityTargets.clear();
        m_dwgProxyEntityOutputs.clear();
        m_dwgProxyEntityGraphPlanned = false;
    });
    struct PendingOutputQualificationScope {
        std::set<OpaqueDwgOutputKey>& identities;
        ~PendingOutputQualificationScope() { identities.clear(); }
    } pendingOutputQualificationScope{
        m_pendingOpaqueDwgOutputQualificationFrameIdentities};
    m_dxfMLineDependencySourceLivePreflightPassed=false;
    DxfSnapshotScope idBuffers([this](bool) { m_dwgIdBufferState = {}; });
    DxfSnapshotScope commonReferences([this](bool) {
        m_dxfHeaderMaterialState = {};
        m_dxfLayerMaterialState.clear();
        m_dxfFullStyleState.clear();
        m_dxfMaterialReferenceState.clear();
    });
    DxfSnapshotScope renderPresets([this](bool release) {
        resetDxfSnapshot(m_dxfRenderPresetSources, release);
        m_dxfRenderPresetOwner = nullptr;
        if (release) m_dxfRenderPresetGeneration = 0u;
        m_dxfRenderPresetCount = 0u;
        m_dxfRenderPresetBytes = 0u;
        m_dxfRenderPresetInspected = false;
    });
    DxfSnapshotScope visualStyles([this](bool release) {
        resetDxfSnapshot(m_dxfVisualStyles, release);
        m_dxfVisualStyleOwner = nullptr;
        m_dxfVisualStyleGeneration = 0u;
        m_dxfVisualStyleOutputVersion = DRW::UNKNOWNV;
        m_dxfVisualStyleOutputBinary = false;
        m_dxfVisualStylesInspected = false;
        m_dxfVisualStyleOutputBytes = 0u;
    });
    DxfSnapshotScope dictionaryVars([this](bool release) {
        resetDxfSnapshot(m_dwgDictionaryVarOutputSources, release);
        resetDxfSnapshot(m_dwgDictionaryVarOutputDictionaries, release);
        m_dwgDictionaryVarOutputOwner = nullptr;
        m_dwgDictionaryVarOutputGeneration = 0u;
        m_dwgDictionaryVarOutputVersion = DRW::UNKNOWNV;
        m_dwgDictionaryVarTargetVersion = DRW::UNKNOWNV;
        m_dwgDictionaryVarOutputBinary = false;
        m_dwgDictionaryVarsInspected = false;
        m_dwgDictionaryVarOutputBytes = 0u;
    });
    DxfSnapshotScope scales([this](bool release) {
        resetDxfSnapshot(m_dwgScaleOutputSources, release);
        resetDxfSnapshot(m_dwgScaleOutputDictionaries, release);
        m_dwgScaleOutputOwner = nullptr;
        m_dwgScaleOutputGeneration = 0u;
        m_dwgScaleOutputVersion = DRW::UNKNOWNV;
        m_dwgScaleTargetVersion = DRW::UNKNOWNV;
        m_dwgScaleOutputBinary = false;
        m_dwgScalesInspected = false;
        m_dwgScaleOutputBytes = 0u;
    });
    DxfSnapshotScope shadeConsumers([this](bool release) {
        resetDxfSnapshot(m_dxfShadeConsumers, release);
        m_dxfShadeConsumerOwner = nullptr;
        if (release) {
            m_dxfShadeConsumerGeneration = 0u;
            m_dxfShadeConsumerActive = false;
        }
        m_dxfShadeConsumerBytes = 0u;
        m_dxfShadeConsumerSections = 0u;
        m_dxfShadeConsumerEntities = false;
    });
    DxfSnapshotScope xrecords([this](bool release) {
        resetDxfSnapshot(m_xrecordWriteSources, release);
        resetDxfSnapshot(m_xrecordWriteSourceHandles, release);
        resetDxfSnapshot(m_xrecordWriteDictionaries, release);
        resetDxfSnapshot(m_xrecordWriteDictionaryHandles, release);
        m_xrecordWriteSourceOwner = nullptr;
        m_xrecordWriteSourceBytes = 0u;
    });
    resetStandardDwgOutputProofs();
    struct OutputProofScope {
        dx_iface& owner;
        ~OutputProofScope() {
            if (!owner.m_standardDwgOutputPublished && !owner.m_rasterOutputPublished && !owner.m_generatedRootOutputPublished) owner.resetStandardDwgOutputProofs();
        }
    } outputProofScope{*this};
    m_standardDwgBorrowedGroups = nullptr;
    DxfSnapshotScope viewportProjections([this](bool) {
        m_dwgViewportProjections.clear();
        m_dwgViewportXrecordOutputProofs.clear();
        m_dwgViewportXrecordsInspected = false;
    });
    DxfSnapshotScope mlineNames([this](bool) { m_mlineStyleNamesToWrite.clear(); });
    resetDxfExportStyleAndSortState();
    return runDxfExport(file, v, binary, fData, debug, requireResolvedOwners, sourceTextPolicy,
        targetTextPolicy, proxyGraphicsPolicy, readCompletenessPolicy, ac1027GuardStrict,
        exportStage, exportComplete);
}

bool dx_iface::runDxfExport(const std::string& file, DRW::Version v, bool binary, dx_data* fData,
        bool debug, bool requireResolvedOwners, dx_dxfSourceTextPolicy sourceTextPolicy,
        DRW::DxfTextWritePolicy targetTextPolicy, dx_dxfProxyGraphicsPolicy proxyGraphicsPolicy,
        dx_dwgReadCompletenessPolicy readCompletenessPolicy, bool ac1027GuardStrict,
        const char*& exportStage, bool& exportComplete) {
    const bool requireCompleteDwgRead =
        readCompletenessPolicy == dx_dwgReadCompletenessPolicy::RequireComplete
        || (readCompletenessPolicy == dx_dwgReadCompletenessPolicy::Legacy
            && requireResolvedOwners);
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
    DxfSnapshotScope hatchPlan([this](bool) {
        m_hatchSourceHandles.clear();
        m_hatchTargets.clear();
        m_hatchOwnerAliases.clear();
        m_hatchOwnerBlocks.clear();
        m_hatchOwnerContext.clear();
        m_hatchPlanningFailed = false;
        m_preserveGraphSourceIdentities = false;
    });
    cData = fData;
    m_ac1024BoundLineRequired = fData && v==DRW::AC1024 && ac1027GuardStrict
        && fData->m_ac1024LineLayerReadToken
        && fData->m_ac1024GeneratedBlockCandidate
        && fData->m_ac1024LineLayerReadToken->lineSnapshot();
    m_ac1024BoundLineLayerInspected = false;
    m_ac1024BoundLineEntitiesInspected = false;
    m_ac1024BoundLineEmitted = m_ac1024BoundLayerEmitted = 0u;
    DxfSnapshotScope dynamicBlocks([this](bool) {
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
    });
    std::map<std::uint32_t,std::uint32_t> selectedBlockRecordXdicts;
    std::vector<std::pair<std::string, std::uint32_t>> backgroundRootEntries;
    resetDxfExportGraphPreparationState();
    const DxfPreflightFailure reportPreflightFailure{debug || requireResolvedOwners};
    DxfExportPreflightState preflightState;
    if (!prepareDxfExportPreflight(
            cData, v, binary, debug, requireResolvedOwners,
            readCompletenessPolicy, requireCompleteDwgRead,
            ac1027GuardStrict, preflightState))
        return false;
    std::string backgroundSunPairingFailure;
    if (!validateBackgroundSunCarrierPairs(
            *cData, backgroundSunPairingFailure)) {
        return reportPreflightFailure("Background/SUN typed/raw carrier pairing: "
            + backgroundSunPairingFailure);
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
        return reportPreflightFailure("MLINE original redundant-name/reference binding");
    }
    const auto includeMissing = [](auto& selected, const auto& required) {
        for (const auto handle : required) {
            if (std::find(selected.begin(), selected.end(), handle) == selected.end())
                selected.push_back(handle);
        }
    };
    includeMissing(m_extensionDictionaryHandles, m_tableStyleDictionaryHandles);
    includeMissing(m_extensionTableStyleHandles, m_tableStylesToEmit);
    if (preflightState.includeNamedObjectRoot) {
        const char* visualStyleFailure = nullptr;
        if (!validateVisualStyleReferences(*cData, v,
                                           &visualStyleFailure)) {
            return reportPreflightFailure(visualStyleFailure != nullptr
                                       ? visualStyleFailure
                                       : "VISUALSTYLE reference closure");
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
