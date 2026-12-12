template<typename Inventory, typename Visit, typename Reject,
         typename ExamineEdge, typename ExamineSourceRecord>
bool dx_iface::visitExtensionGraphOwnerRoots(
        dx_data* data, std::string& inventoryFamily,
        std::uint32_t& activeGraphHandle, const char*& activeGraphPhase,
        Inventory& sourceInventoryState,
        const std::unordered_set<std::uint32_t>& visiting,
        const Visit& visit, const Reject& reject,
        const ExamineEdge& examineEdge,
        const ExamineSourceRecord& examineSourceRecord) {
    auto& dictionaries = std::get<0>(sourceInventoryState);
    auto& linetypeHandles = std::get<46>(sourceInventoryState);
    auto& rootedGroupDictionary = std::get<52>(sourceInventoryState);
    auto& groupReferenceHandles = std::get<47>(sourceInventoryState);
    auto& blockDelimiterHandles = std::get<54>(sourceInventoryState);
    auto& generatedDictionaryOwners = std::get<49>(sourceInventoryState);
    auto& imageDefinitionOwners = std::get<48>(sourceInventoryState);
    auto& sourceImageReactors = std::get<50>(sourceInventoryState);
    auto& rootedImageDictionary = std::get<51>(sourceInventoryState);
    auto& extensionOwnerKinds = std::get<57>(sourceInventoryState);
    auto& sourceEntityHandles = std::get<44>(sourceInventoryState);
    auto& sourceHandles = std::get<42>(sourceInventoryState);
    auto& extensionDictionaryOwners = std::get<56>(sourceInventoryState);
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

    return true;
}

template<typename Inventory, typename GraphState>
bool dx_iface::extensionGraphHasAdmittedParent(
        dx_data* data, bool includeNamedObjectRoot,
        Inventory& sourceInventoryState, GraphState& graphState,
        std::uint32_t parent) const {
    auto& dictionaries = std::get<0>(sourceInventoryState);
    auto& dictionariesWithDefault = std::get<3>(sourceInventoryState);
    auto& linetypeHandles = std::get<46>(sourceInventoryState);
    auto& backgroundHandles = std::get<53>(sourceInventoryState);
    auto& blockDelimiterHandles = std::get<54>(sourceInventoryState);
    auto& blockRecordHandles = std::get<55>(sourceInventoryState);
    auto& sourceEntityHandles = std::get<44>(sourceInventoryState);
    auto& generatedDictionaryOwners = std::get<49>(sourceInventoryState);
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
    auto& visitedAssociatives = std::get<66>(graphState);
    auto& visitedDimensionAssociations = std::get<67>(graphState);
    auto& selectedLayerStateScaleNodHandle = std::get<68>(graphState);
    auto& selectedLayerStateScaleDictionaryHandle = std::get<69>(graphState);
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
}
