
template<typename Reject>
bool dx_iface::captureDwgDictionaryDefaultGraphOutput(
        dx_data* data,
        const std::unordered_map<std::uint32_t, const DRW_DictionaryWithDefault*>& dictionariesWithDefault,
        const std::unordered_map<std::uint32_t, const DRW_AcDbPlaceholder*>& placeholders,
        Reject&& reject) {
    // Bind the physical AC1015/AC1018/AC1021/AC1024 ACDBDICTIONARYWDFLT callback
    // to its typed dictionary/default pair and NOD root. This remains
    // limited to the independently read-back Normal/PLACEHOLDER profile.
    if (data->sourceFormat == dx_source_format::DWG
        && (data->sourceVersion == DRW::AC1015
            || data->sourceVersion == DRW::AC1018
            || data->sourceVersion == DRW::AC1021
            || data->sourceVersion == DRW::AC1024
            || data->sourceVersion == DRW::AC1027)
        && data->dwgReadOutcome.attempted
        && data->hasSingleSuccessfulDictionaryDefaultImport()
        && data->hasNamedObjectDictionary
        && m_extensionDictionaryWithDefaultHandles.size() == 1u
        && m_extensionPlaceholderHandles.size() == 1u) {
        const std::uint32_t dictionaryHandle =
            m_extensionDictionaryWithDefaultHandles.front();
        const std::uint32_t placeholderHandle =
            m_extensionPlaceholderHandles.front();
        const auto dictionary = dictionariesWithDefault.find(
            dictionaryHandle);
        const auto placeholder = placeholders.find(placeholderHandle);
        const auto frame = data->m_opaqueDwgSourceFrames.find(
            {data->importGeneration, dictionaryHandle});
        const auto placeholderFrame =
            data->m_opaqueDwgSourceFrames.find(
                {data->importGeneration, placeholderHandle});
        const bool ac1024NoReactors = data->sourceVersion == DRW::AC1024
            && dictionary != dictionariesWithDefault.end()
            && placeholder != placeholders.end()
            && dictionary->second->reactorHandles.empty()
            && placeholder->second->reactorHandles.empty();
        // AC1024 one-reactor pairs require a checked relative or
        // absolute source layout before they can be staged.
        const bool ac1024OneReactor = !ac1024NoReactors
            && frame != data->m_opaqueDwgSourceFrames.end()
            && placeholderFrame != data->m_opaqueDwgSourceFrames.end()
            && ((usesAc1024ReactorPlotStyleProfile(*data, dictionaryHandle,
                                                  placeholderHandle)
                 && dx_ac1024_plotstyle_wire::hasOneReactorSizedPair(
                     frame->second, placeholderFrame->second))
                || (dx_ac1024_plotstyle_wire::matchesAbsoluteOneReactor(
                        frame->second, true, data->namedObjectDictionary.handle,
                        placeholderHandle)
                    && dx_ac1024_plotstyle_wire::matchesAbsoluteOneReactor(
                        placeholderFrame->second, false, dictionaryHandle,
                        placeholderHandle)));
        const DRW_Dictionary::Entry* rootEntry = nullptr;
        std::size_t rootMatches = 0u;
        for (const DRW_Dictionary::Entry& entry :
             data->namedObjectDictionary.m_entries) {
            if (layoutSymbolKey(entry.m_name)
                != "ACAD_PLOTSTYLENAME")
                continue;
            rootEntry = &entry;
            ++rootMatches;
        }
        if (dictionary != dictionariesWithDefault.end()
            && placeholder != placeholders.end()
            && frame != data->m_opaqueDwgSourceFrames.end()
            && (data->sourceVersion != DRW::AC1024
                || ac1024NoReactors || ac1024OneReactor)
            && (frame->second.m_objectType == 500
                || (data->sourceVersion == DRW::AC1027
                    && frame->second.m_objectType >= 500)
                || (ac1024NoReactors && frame->second.m_objectType >= 500)
                || (ac1024OneReactor && frame->second.m_objectType >= 500)
                || exactAc1021GeneratedDictionaryDefaultClass(
                    *data, frame->second.m_objectType,
                    "ACDBDICTIONARYWDFLT",
                    "AcDbDictionaryWithDefault"))
            && frame->second.m_handle == dictionaryHandle
            && frame->second.m_version == data->sourceVersion
            && frame->second.m_isCustomClass
            && !frame->second.m_isEntity
            && frame->second.m_className
                == "AcDbDictionaryWithDefault"
            && asciiIdentifierEquals(frame->second.m_recordName,
                                     "ACDBDICTIONARYWDFLT")
            && placeholderFrame
                != data->m_opaqueDwgSourceFrames.end()
            && placeholderFrame->second.m_objectType == 80
            && placeholderFrame->second.m_handle == placeholderHandle
            && placeholderFrame->second.m_version == data->sourceVersion
            && !placeholderFrame->second.m_isCustomClass
            && !placeholderFrame->second.m_isEntity
            && placeholderFrame->second.m_recordName.empty()
            && placeholderFrame->second.m_className.empty()
            && rootMatches == 1u && rootEntry != nullptr
            && rootEntry->m_handle == dictionaryHandle
            && data->namedObjectDictionary.parentHandle == 0u
            && data->namedObjectDictionary.hasCompleteDwgEntries()
            && dictionary->second->parentHandle
                == data->namedObjectDictionary.handle
            && dictionary->second->hasCompleteDwgEntries()
            && dictionary->second->m_entries.size() == 1u
            && dictionary->second->m_entries.front().m_name == "Normal"
            && dictionary->second->m_entries.front().m_handle
                == placeholderHandle
            && dictionary->second->m_defaultEntryHandle
                == placeholderHandle
            && ((data->sourceVersion == DRW::AC1027 || ac1024NoReactors)
                ? dictionary->second->reactorHandles.empty()
                : dictionary->second->reactorHandles == std::vector<std::uint32_t>{data->namedObjectDictionary.handle})
            && dictionary->second->xDictHandle == 0u
            && dictionary->second->appData.empty()
            && dictionary->second->extData.empty()
            && placeholder->second->parentHandle == dictionaryHandle
            && ((data->sourceVersion == DRW::AC1027 || ac1024NoReactors)
                ? placeholder->second->reactorHandles.empty()
                : placeholder->second->reactorHandles == std::vector<std::uint32_t>{dictionaryHandle})
            && placeholder->second->xDictHandle == 0u
            && placeholder->second->appData.empty()
            && placeholder->second->extData.empty()
            && (!ac1024NoReactors
                || (dictionary->second->reactorCount() == 0
                    && placeholder->second->reactorCount() == 0
                    && dictionary->second->extensionDictionaryFlag() == 1u
                    && placeholder->second->extensionDictionaryFlag() == 1u
                    && !dictionary->second->hasDataStorageBinaryData()
                    && !placeholder->second->hasDataStorageBinaryData()
                    && dictionary->second->pendingAppIdResolutions.empty()
                    && dictionary->second->pendingLayerRefResolutions.empty()
                    && placeholder->second->pendingAppIdResolutions.empty()
                    && placeholder->second->pendingLayerRefResolutions.empty()
                    && dictionary->second->cloning == 1
                    && dictionary->second->hardOwner == 0
                    && exactModernClassSourceMatches(*data, frame->second,
                        "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault", 1, DRW::AC1024)
                    && exactAc1027ClassFrameCensus(data->m_opaqueDwgSourceFrames,
                        data->importGeneration, frame->second, 1u)
                    && dx_ac1024_plotstyle_wire::matches(frame->second, true,
                        data->namedObjectDictionary.handle, placeholderHandle)
                    && dx_ac1024_plotstyle_wire::matches(placeholderFrame->second,
                        false, dictionaryHandle, placeholderHandle)))
            && (!ac1024OneReactor
                || hasAc1024ReactorPlotStyleSource(*data, *dictionary->second,
                                                  *placeholder->second))
            && (data->sourceVersion != DRW::AC1027
                || (dictionary->second->cloning == 1
                    && dictionary->second->hardOwner == 0
                    && exactAc1027ClassSourceMatches(*data, frame->second,
                        "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault", 1)
                    && exactAc1027ClassFrameCensus(data->m_opaqueDwgSourceFrames,
                        data->importGeneration, frame->second, 1u)
                    && dx_ac1027_plotstyle_wire::matches(frame->second, true,
                        data->namedObjectDictionary.handle, placeholderHandle)
                    && dx_ac1027_plotstyle_wire::matches(placeholderFrame->second,
                        false, dictionaryHandle, placeholderHandle)))) {
            DwgDictionaryDefaultOutputSource source;
            source.dictionary = *dictionary->second;
            source.placeholder = *placeholder->second;
            source.namedObjectDictionary =
                data->namedObjectDictionary;
            source.objectType = frame->second.m_objectType;
            source.recordName = frame->second.m_recordName;
            source.className = frame->second.m_className;
            source.placeholderObjectType =
                placeholderFrame->second.m_objectType;
            source.placeholderRecordName =
                placeholderFrame->second.m_recordName;
            source.placeholderClassName =
                placeholderFrame->second.m_className;
            source.ac1024OneReactorWireProof = ac1024OneReactor;
            if (m_dwgDictionaryDefaultOutputSources.emplace(
                    dictionaryHandle, std::move(source)).second) {
                m_dwgDictionaryDefaultOutputSourceOwner = data;
                m_dwgDictionaryDefaultOutputSourceVersion =
                    data->sourceVersion;
                m_dwgDictionaryDefaultOutputGeneration =
                    data->importGeneration;
            }
        }
        if ((ac1024NoReactors || ac1024OneReactor)
            && m_dwgDictionaryDefaultOutputSources.count(dictionaryHandle) != 1u)
            return reject(ExtensionGraphFailure::InvalidGraph,
                ac1024OneReactor
                    ? "AC1024 one-reactor plot-style source proof is incomplete"
                    : "AC1024 no-reactor plot-style source proof is incomplete");
    }
    return true;
}

template<typename SourceInventoryContext>
bool dx_iface::indexExtensionGraphRootAndOwnedRecords(SourceInventoryContext& graphContext) {
    auto& sourceInventoryState = std::get<3>(graphContext);
    auto& allowDxfAssociativeTraversal = std::get<59>(sourceInventoryState);
    auto& data = std::get<0>(graphContext);
    auto& includeNamedObjectRoot = std::get<1>(graphContext);
    auto& inventoryFamily = std::get<2>(graphContext);
    auto& reject = std::get<4>(graphContext);
    auto& examineSourceRecord = std::get<5>(graphContext);
    auto& associativeRecords = std::get<10>(sourceInventoryState);
    auto& dimensionAssociations = std::get<11>(sourceInventoryState);
    auto& associativeEntityTargets = std::get<13>(sourceInventoryState);
    auto& sourceHandles = std::get<42>(sourceInventoryState);
    auto& layerHandles = std::get<45>(sourceInventoryState);
    auto& linetypeHandles = std::get<46>(sourceInventoryState);
    if (includeNamedObjectRoot && data->hasNamedObjectDictionary) {
        inventoryFamily = "named-object dictionary root";
        const std::uint32_t rootHandle =
            data->namedObjectDictionary.handle;
        if (rootHandle == 0 || rootHandle == DRW::NoHandle
            || !sourceHandles.insert(rootHandle).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate NOD handle "
                + std::to_string(rootHandle));
    }
    inventoryFamily = "LAYER records";
    for (const DRW_Layer& layer : data->layers) {
        if (!examineSourceRecord())
            return false;
        if (layer.handle != 0u && layer.handle != DRW::NoHandle
            && !layerHandles.insert(layer.handle).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "duplicate LAYER source handle "
                + std::to_string(layer.handle));
    }
    inventoryFamily = "LTYPE records";
    for (const DRW_LType& lineType : data->lineTypes) {
        if (!examineSourceRecord())
            return false;
        if (lineType.handle == 0)
            continue;
        if (!sourceHandles.insert(lineType.handle).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "duplicate source handle " + std::to_string(lineType.handle)
                + " while indexing LTYPE records");
        linetypeHandles.insert(lineType.handle);
    }
    inventoryFamily = "associative object identities";
    const std::vector<DRW_AssociativeObject>* associativeObjects = nullptr;
    if (data->sourceFormat == dx_source_format::DWG)
        associativeObjects = &data->dwgAssociativeObjects;
    else if (data->sourceFormat == dx_source_format::DXF)
        associativeObjects = &data->associativeObjects;
    if (associativeObjects != nullptr) {
        for (const DRW_AssociativeObject& object : *associativeObjects) {
            if (!examineSourceRecord())
                return false;
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !sourceHandles.insert(object.handle).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid, duplicate, or colliding associative source handle "
                    + std::to_string(object.handle));
            if (!associativeRecords.emplace(object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "duplicate associative source handle "
                    + std::to_string(object.handle));
        }
    }
    if (data->sourceFormat == dx_source_format::DWG) {
        inventoryFamily = "DWG DIMASSOC identities";
        if (data->dimensionAssociationCaptureFailed)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DWG DIMASSOC callback capture is incomplete");
        const auto first = data->dwgDimensionAssociations.lower_bound(
            {data->importGeneration, 0u});
        for (auto current = first;
             current != data->dwgDimensionAssociations.end()
                 && current->first.first == data->importGeneration;
             ++current) {
            if (!examineSourceRecord())
                return false;
            const DRW_DimensionAssociation& association =
                current->second;
            if (data->importGeneration == 0u
                || current->first.second == 0u
                || current->first.second == DRW::NoHandle
                || association.handle != current->first.second
                || !sourceHandles.insert(association.handle).second
                || !dimensionAssociations.emplace(
                    association.handle, &association).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid, duplicate, or colliding DWG DIMASSOC identity "
                    + std::to_string(current->first.second));
        }
    }
    allowDxfAssociativeTraversal =
        data->sourceFormat == dx_source_format::DXF
        && data->sourceVersion == DRW::AC1024
        && hasCompleteDxfAssociativeCarrierPairs(*data);
    const bool hasGeometryDependencies = associativeObjects != nullptr
        && std::any_of(associativeObjects->begin(),
                       associativeObjects->end(),
            [](const DRW_AssociativeObject& object) {
                return layoutSymbolKey(object.m_recordName)
                    == "ACDBASSOCGEOMDEPENDENCY";
            });
    if (hasGeometryDependencies
        && (data->sourceFormat == dx_source_format::DWG
            || allowDxfAssociativeTraversal)) {
        inventoryFamily = "associative geometry-dependent entity targets";
        const auto indexEntityTargets = [&](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (!examineSourceRecord())
                    return false;
                if (entity == nullptr)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "null entity in associative dependency target inventory");
                if (entity->handle == 0u
                    || entity->handle == DRW::NoHandle)
                    continue;
                if (!associativeEntityTargets.emplace(
                        entity->handle, entity).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "duplicate entity identity in associative dependency target inventory: "
                        + std::to_string(entity->handle));
            }
            return true;
        };
        if (!indexEntityTargets(data->mBlock))
            return false;
        for (const dx_ifaceBlock* block : data->blocks) {
            if (block != data->mBlock && !indexEntityTargets(block))
                return false;
        }
    }
    return indexExtensionGraphDictionaryAndOwnedRecords(graphContext);
}

template<typename SourceInventoryContext>
bool dx_iface::indexExtensionGraphDictionaryAndOwnedRecords(SourceInventoryContext& graphContext) {
    auto& sourceInventoryState = std::get<3>(graphContext);
    auto& headerPlotStyleHandle = std::get<8>(graphContext);
    auto& hasNonNullHeaderPlotStyle = std::get<9>(graphContext);
    auto& data = std::get<0>(graphContext);
    auto& includeNamedObjectRoot = std::get<1>(graphContext);
    auto& inventoryFamily = std::get<2>(graphContext);
    auto& reject = std::get<4>(graphContext);
    auto& examineSourceRecord = std::get<5>(graphContext);
    auto& examineEdge = std::get<6>(graphContext);
    auto& preflightEdgeCandidateCount = std::get<7>(graphContext);
    auto& dictionaries = std::get<0>(sourceInventoryState);
    auto& sortEntsOutput = std::get<1>(sourceInventoryState);
    auto& groups = std::get<2>(sourceInventoryState);
    auto& dictionariesWithDefault = std::get<3>(sourceInventoryState);
    auto& placeholders = std::get<4>(sourceInventoryState);
    auto& rawDictionariesWithDefault = std::get<5>(sourceInventoryState);
    auto& rawPlaceholders = std::get<6>(sourceInventoryState);
    auto& materials = std::get<8>(sourceInventoryState);
    auto& underlayDefinitions = std::get<9>(sourceInventoryState);
    auto& dbColors = std::get<41>(sourceInventoryState);
    auto& sourceHandles = std::get<42>(sourceInventoryState);
    auto& groupReferenceHandles = std::get<47>(sourceInventoryState);
    auto& rootedGroupDictionary = std::get<52>(sourceInventoryState);
    inventoryFamily = "DICTIONARY records";
    for (const DRW_Dictionary& dictionary : data->dictionaries) {
        if (!examineSourceRecord())
            return false;
        if (dictionary.handle == 0)
            continue;
        if (!sourceHandles.insert(dictionary.handle).second
            || !dictionaries.emplace(dictionary.handle, &dictionary).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "duplicate or ambiguous DICTIONARY handle "
                + std::to_string(dictionary.handle));
    }
    inventoryFamily = "point-cloud definition/reactor identities";
    for (const DRW_PointCloudDef& object :
         data->pointCloudDefinitions) {
        if (!examineSourceRecord())
            return false;
        if (object.handle == 0u || object.handle == DRW::NoHandle
            || !sourceHandles.insert(object.handle).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or colliding point-cloud object source handle "
                + std::to_string(object.handle));
    }
    inventoryFamily = "UNDERLAY definition identities";
    for (const auto& definition : data->underlayDefinitions) {
        if (definition.first.first != data->importGeneration)
            continue;
        if (!examineSourceRecord())
            return false;
        if (definition.first.second == 0u
            || definition.first.second == DRW::NoHandle
            || definition.second.handle != definition.first.second
            || definition.second.kind < DRW_UnderlayDefinition::PDF
            || definition.second.kind > DRW_UnderlayDefinition::DWF
            || definition.second.filename.empty()
            || !sourceHandles.insert(definition.first.second).second
            || !underlayDefinitions.emplace(
                definition.first.second, &definition.second).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate UNDERLAY definition identity");
    }
    inventoryFamily = "SORTENTSTABLE output identities";
    sortEntsOutput.reserve(m_sortEmissionTables.size());
    for (const DRW_SortEntsTable& table : m_sortEmissionTables) {
        if (!examineSourceRecord()
            || table.handle == 0u || table.handle == DRW::NoHandle
            || !sortEntsOutput.emplace(table.handle, &table).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate SORTENTSTABLE output identity");
    }
    if (data->sourceFormat == dx_source_format::DXF
        || data->sourceFormat == dx_source_format::DWG) {
        inventoryFamily = "MATERIAL identity and common-metadata owners";
        for (const auto& material : data->materials) {
            if (!examineSourceRecord()) return false;
            if (material.handle == 0u || material.handle == DRW::NoHandle
                || !sourceHandles.insert(material.handle).second
                || !materials.emplace(material.handle, &material).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or colliding MATERIAL source identity");
        }
    }
    if (data->sourceFormat == dx_source_format::DWG) {
        inventoryFamily = "DBCOLOR identity and common-metadata owners";
        for (const auto& color : data->dwgDbColorObjects) {
            if (color.first.first != data->importGeneration)
                continue;
            if (!examineSourceRecord())
                return false;
            if (color.first.second == 0u
                || color.first.second == DRW::NoHandle
                || color.second.handle != color.first.second
                || !sourceHandles.insert(color.first.second).second
                || !dbColors.emplace(color.first.second,
                    &color.second).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or colliding DBCOLOR source identity");
        }
    } else if (data->sourceFormat == dx_source_format::DXF) {
        inventoryFamily = "DXF DBCOLOR typed graph identities";
        for (const auto& color : data->dxfDbColorObjects) {
            if (color.first.first != data->importGeneration)
                continue;
            if (!examineSourceRecord())
                return false;
            if (color.first.second == 0u
                || color.first.second == DRW::NoHandle
                || color.second.handle != color.first.second
                || !sourceHandles.insert(color.first.second).second
                || !dbColors.emplace(color.first.second,
                    &color.second).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or colliding DXF DBCOLOR source identity");
        }
    }
    inventoryFamily = "GROUP common-metadata owners";
    for (const DRW_Group& group : data->groups) {
        if (!examineSourceRecord()) return false;
        if (group.handle == 0u || group.handle == DRW::NoHandle) {
            if (group.xDictHandle != 0u || !group.reactorHandles.empty())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "GROUP common metadata requires an addressable source owner");
            continue;
        }
        if (!sourceHandles.insert(group.handle).second
            || !groups.emplace(group.handle, &group).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "duplicate GROUP source handle in extension inventory");
    }
    if (!groups.empty()) {
        // GROUP bodies are emitted by the codec, outside this extension
        // DFS. XRECORD references may name them only through a unique,
        // reciprocal NOD -> ACAD_GROUP dictionary -> GROUP identity.
        // Build the join once: do not scan all keys per payload reference.
        const DRW_Dictionary* groupDictionary = nullptr;
        std::size_t nameBytes = 0u;
        if (data->hasNamedObjectDictionary) {
            if (!preflightEdgeCandidateCount(data->namedObjectDictionary.m_entries.size(),
                    "GROUP reference NOD lookup limit")) return false;
            for (const auto& entry : data->namedObjectDictionary.m_entries) {
                if (!examineEdge()) return false;
                if (!addStringPayloadBytes(entry.m_name, nameBytes))
                    return reject(ExtensionGraphFailure::SourceRecordLimit, "GROUP reference name byte budget");
            }
            // Bound names before the root validator normalizes them.
            if (validateNamedObjectRootForExport(*data, "ACAD_GROUP", true)) {
                for (const auto& entry : data->namedObjectDictionary.m_entries) {
                    if (asciiIdentifierEquals(entry.m_name, "ACAD_GROUP")) {
                        const auto found = dictionaries.find(entry.m_handle);
                        if (found != dictionaries.end()) groupDictionary = found->second;
                    }
                }
            }
        }
        rootedGroupDictionary = groupDictionary;
        std::unordered_map<std::uint32_t, const DRW_Dictionary::Entry*> entries;
        std::unordered_set<std::string> names;
        bool complete = groupDictionary != nullptr && !groupDictionary->countCap
            && (groupDictionary->hasCompleteDwgEntries() || groupDictionary->hasCompleteDxfEntries());
        if (complete) {
            if (!preflightEdgeCandidateCount(groupDictionary->m_entries.size(),
                    "GROUP reference dictionary lookup limit")) return false;
            for (const auto& entry : groupDictionary->m_entries) {
                if (!examineEdge()) return false;
                if (!addStringPayloadBytes(entry.m_name, nameBytes))
                    return reject(ExtensionGraphFailure::SourceRecordLimit, "GROUP reference name byte budget");
                if (entry.m_handle == 0u || entry.m_name.empty()
                    || !entries.emplace(entry.m_handle, &entry).second
                    || !names.insert(layoutSymbolKey(entry.m_name)).second) complete = false;
            }
        }
        inventoryFamily = "GROUP reference targets";
        for (const auto& group : data->groups) {
            if (group.handle == 0u || group.handle == DRW::NoHandle) continue;
            if (!complete || data->groupCaptureFailed || data->groupNameResolutionFailed) continue;
            if (!addStringPayloadBytes(group.name, nameBytes))
                return reject(ExtensionGraphFailure::SourceRecordLimit, "GROUP reference name byte budget");
            const auto entry = entries.find(group.handle);
            if (entry != entries.end() && group.parentHandle == groupDictionary->handle
                && group.name == entry->second->m_name)
                groupReferenceHandles.insert(group.handle);
        }
    }
    inventoryFamily = "DICTIONARYWDFLT records";
    for (const DRW_DictionaryWithDefault& dictionary :
         data->dictionaryWithDefaults) {
        if (!examineSourceRecord())
            return false;
        if (dictionary.handle == 0 || dictionary.handle == DRW::NoHandle
            || !sourceHandles.insert(dictionary.handle).second
            || !dictionariesWithDefault.emplace(dictionary.handle,
                                                  &dictionary).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate DICTIONARYWDFLT handle "
                + std::to_string(dictionary.handle));
    }
    inventoryFamily = "raw DICTIONARYWDFLT carrier records";
    for (const DRW_RawDxfObject& object :
         data->rawDictionaryWithDefaults) {
        if (!examineSourceRecord())
            return false;
        const auto typed = dictionariesWithDefault.find(object.handle);
        const std::string name = normalizedObjectName(object.name);
        if ((name != "DICTIONARYWDFLT"
             && name != "ACDBDICTIONARYWDFLT")
            || !visualStyleRawIdentityMatches(object)
            || typed == dictionariesWithDefault.end()
            || typed->second->parentHandle != object.parentHandle
            || !rawDictionariesWithDefault.emplace(object.handle,
                                                    &object).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "raw DICTIONARYWDFLT carrier identity/owner mismatch at handle "
                + std::to_string(object.handle));
    }
    inventoryFamily = "ACDBPLACEHOLDER records";
    for (const DRW_AcDbPlaceholder& placeholder : data->placeholders) {
        if (!examineSourceRecord())
            return false;
        if (placeholder.handle == 0
            || placeholder.handle == DRW::NoHandle
            || !sourceHandles.insert(placeholder.handle).second
            || !placeholders.emplace(placeholder.handle,
                                     &placeholder).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate ACDBPLACEHOLDER handle "
                + std::to_string(placeholder.handle));
    }
    inventoryFamily = "raw ACDBPLACEHOLDER carrier records";
    for (const DRW_RawDxfObject& object : data->rawPlaceholders) {
        if (!examineSourceRecord())
            return false;
        const std::string name = normalizedObjectName(object.name);
        if (name != "ACDBPLACEHOLDER"
            || object.handle == 0 || object.handle == DRW::NoHandle
            || !sourceHandles.insert(object.handle).second
            || !rawPlaceholders.emplace(object.handle, &object).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate raw ACDBPLACEHOLDER handle "
                + std::to_string(object.handle));
    }
    const bool typedDwgDictionaryDefaultRoute =
        data->sourceFormat == dx_source_format::DWG;
    const bool hasDictionaryDefaultRecords =
        !dictionariesWithDefault.empty() || !placeholders.empty()
        || !rawDictionariesWithDefault.empty() || !rawPlaceholders.empty();
    if (hasNonNullHeaderPlotStyle
        && dictionariesWithDefault.size() != 1u)
        return reject(ExtensionGraphFailure::InvalidGraph,
            "HEADER $CEPSNID requires one closed ACAD_PLOTSTYLENAME default object");
    if (hasDictionaryDefaultRecords
        && data->sourceFormat != dx_source_format::DWG
        && data->sourceFormat != dx_source_format::DXF)
        return reject(ExtensionGraphFailure::InvalidGraph,
            "DICTIONARYWDFLT requires an identified DXF or DWG source");
    if ((typedDwgDictionaryDefaultRoute
         && (!rawDictionariesWithDefault.empty()
             || !rawPlaceholders.empty()))
        || (!typedDwgDictionaryDefaultRoute
            && (rawDictionariesWithDefault.size()
                    != dictionariesWithDefault.size()
                || !placeholders.empty()))) {
        inventoryFamily = "DICTIONARYWDFLT/PLACEHOLDER origin carriers";
        return reject();
    }
    if ((!dictionariesWithDefault.empty() || !placeholders.empty()
         || !rawDictionariesWithDefault.empty()
         || !rawPlaceholders.empty())
        && !data->hasSingleSuccessfulDictionaryDefaultImport()) {
        inventoryFamily = "DICTIONARYWDFLT/PLACEHOLDER import evidence";
        return reject(ExtensionGraphFailure::InvalidGraph,
            "dictionary-default output requires one successful import receipt");
    }
    if ((dictionariesWithDefault.empty()
         && (!placeholders.empty() || !rawDictionariesWithDefault.empty()
             || !rawPlaceholders.empty()))
        || (!dictionariesWithDefault.empty()
            && rawDictionariesWithDefault.size()
                != (typedDwgDictionaryDefaultRoute
                    ? 0u : dictionariesWithDefault.size())))
        return reject(ExtensionGraphFailure::InvalidGraph,
            "orphan dictionary-default carrier records are not exportable");
    if (!dictionariesWithDefault.empty()) {
        if (dictionariesWithDefault.size() != 1u
            || (typedDwgDictionaryDefaultRoute
                ? placeholders.size() != 1u
                : rawPlaceholders.size() != 1u))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "only one complete rooted DICTIONARYWDFLT/default PLACEHOLDER pair is supported");
        if (!includeNamedObjectRoot || !data->hasNamedObjectDictionary)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DICTIONARYWDFLT requires the validated NOD root");
        const DRW_DictionaryWithDefault& dictionary =
            *dictionariesWithDefault.begin()->second;
        std::size_t canonicalRootEntries = 0;
        std::size_t aliases = 0;
        if (!preflightEdgeCandidateCount(
                data->namedObjectDictionary.m_entries.size(),
                "DICTIONARYWDFLT NOD entry inspection limit"))
            return false;
        for (const DRW_Dictionary::Entry& entry :
             data->namedObjectDictionary.m_entries) {
            if (entry.m_handle != dictionary.handle)
                continue;
            ++aliases;
            if (normalizedObjectName(entry.m_name)
                == "ACAD_PLOTSTYLENAME")
                ++canonicalRootEntries;
        }
        if (canonicalRootEntries != 1u || aliases != 1u)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DICTIONARYWDFLT must be rooted exactly once by ACAD_PLOTSTYLENAME");
        const std::uint32_t defaultHandle =
            dictionary.m_defaultEntryHandle;
        if (hasNonNullHeaderPlotStyle
            && headerPlotStyleHandle != defaultHandle)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "HEADER $CEPSNID does not target the admitted default PLACEHOLDER");
        if (typedDwgDictionaryDefaultRoute) {
            const auto placeholder = placeholders.find(defaultHandle);
            if (placeholder == placeholders.end()
                || placeholder->second->parentHandle != dictionary.handle
                || placeholder->second->xDictHandle != 0
                || placeholder->second->reactorHandles.size() > 1u
                || (!placeholder->second->reactorHandles.empty()
                    && placeholder->second->reactorHandles.front()
                        != dictionary.handle)
                || !placeholder->second->appData.empty()
                || !placeholder->second->extData.empty())
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DWG default PLACEHOLDER reactors must resolve only to its admitted owner dictionary");
        } else {
            const auto placeholder = rawPlaceholders.find(defaultHandle);
            if (placeholder == rawPlaceholders.end()
                || placeholder->second->parentHandle != dictionary.handle)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "DXF default PLACEHOLDER must be raw-retained under its DICTIONARYWDFLT owner");
            RawAcDbPlaceholderReferences references;
            if (!parseRawAcDbPlaceholderReferences(
                    *placeholder->second, references)
                || references.owner != dictionary.handle
                || references.reactors.size() > 1u
                || (!references.reactors.empty()
                    && references.reactors.front() != dictionary.handle))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw default PLACEHOLDER references must resolve only to its admitted owner dictionary");
        }
    }
    return true;
}

template<typename SourceInventoryContext>
bool dx_iface::indexExtensionGraphNamedResourceRecords(SourceInventoryContext& graphContext) {
    auto& sourceInventoryState = std::get<3>(graphContext);
    auto& data = std::get<0>(graphContext);
    auto& inventoryFamily = std::get<2>(graphContext);
    auto& reject = std::get<4>(graphContext);
    auto& examineSourceRecord = std::get<5>(graphContext);
    auto& xrecords = std::get<7>(sourceInventoryState);
    auto& dictionaryVars = std::get<14>(sourceInventoryState);
    auto& rawDictionaryVars = std::get<15>(sourceInventoryState);
    auto& scales = std::get<16>(sourceInventoryState);
    auto& rawScales = std::get<17>(sourceInventoryState);
    auto& mlineStyles = std::get<18>(sourceInventoryState);
    auto& rawMLineStyles = std::get<19>(sourceInventoryState);
    auto& mleaderStyles = std::get<20>(sourceInventoryState);
    auto& rawMLeaderStyles = std::get<21>(sourceInventoryState);
    auto& sourceHandles = std::get<42>(sourceInventoryState);
    inventoryFamily = "XRECORD records";
    for (const DRW_XRecord& record : data->xRecords) {
        if (!examineSourceRecord())
            return false;
        if (record.handle == 0)
            continue;
        if (!sourceHandles.insert(record.handle).second
            || !xrecords.emplace(record.handle, &record).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "duplicate or ambiguous XRECORD handle "
                + std::to_string(record.handle));
    }
    inventoryFamily = "DICTIONARYVAR records";
    for (const DRW_DictionaryVar& value : data->dictionaryVars) {
        if (!examineSourceRecord())
            return false;
        if (value.handle == 0)
            continue;
        if (value.handle == DRW::NoHandle
            || !sourceHandles.insert(value.handle).second
            || !dictionaryVars.emplace(value.handle, &value).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate DICTIONARYVAR handle "
                + std::to_string(value.handle));
    }
    inventoryFamily = "SCALE records";
    for (const DRW_Scale& value : data->scales) {
        if (!examineSourceRecord())
            return false;
        if (value.handle == 0)
            continue;
        if (value.handle == DRW::NoHandle
            || !sourceHandles.insert(value.handle).second
            || !scales.emplace(value.handle, &value).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate SCALE handle "
                + std::to_string(value.handle));
    }
    inventoryFamily = "MLINESTYLE records";
    for (const DRW_MLineStyle& style : data->mLineStyles) {
        if (!examineSourceRecord())
            return false;
        if (style.handle == 0 || style.handle == DRW::NoHandle
            || !sourceHandles.insert(style.handle).second
            || !mlineStyles.emplace(style.handle, &style).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate MLINESTYLE handle "
                + std::to_string(style.handle));
    }
    inventoryFamily = "MLEADERSTYLE records";
    for (const DRW_MLeaderStyle& style : data->mLeaderStyles) {
        if (!examineSourceRecord())
            return false;
        if (style.handle == 0 || style.handle == DRW::NoHandle
            || !sourceHandles.insert(style.handle).second
            || !mleaderStyles.emplace(style.handle, &style).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate MLEADERSTYLE handle "
                + std::to_string(style.handle));
    }
    inventoryFamily = "raw named-resource carrier records";
    for (const DRW_RawDxfObject& object : data->rawNamedResourceObjects) {
        if (!examineSourceRecord())
            return false;
        const std::string_view name(object.name);
        if (asciiIdentifierEquals(name, "DICTIONARYVAR")) {
            const auto typed = dictionaryVars.find(object.handle);
            if (!visualStyleRawIdentityMatches(object)
                || typed == dictionaryVars.end()
                || typed->second->parentHandle != object.parentHandle
                || !rawDictionaryVars.emplace(object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw DICTIONARYVAR carrier identity/owner mismatch at handle "
                    + std::to_string(object.handle));
        } else if (asciiIdentifierEquals(name, "SCALE")) {
            const auto typed = scales.find(object.handle);
            if (!visualStyleRawIdentityMatches(object)
                || typed == scales.end()
                || typed->second->parentHandle != object.parentHandle
                || !rawScales.emplace(object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw SCALE carrier identity/owner mismatch at handle "
                    + std::to_string(object.handle));
        } else if (asciiIdentifierEquals(name, "MLINESTYLE")) {
            const auto typed = mlineStyles.find(object.handle);
            if (!visualStyleRawIdentityMatches(object)
                || typed == mlineStyles.end()
                || typed->second->parentHandle != object.parentHandle
                || !rawMLineStyles.emplace(object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw MLINESTYLE carrier identity/owner mismatch at handle "
                    + std::to_string(object.handle));
        } else if (asciiIdentifierEquals(name, "MLEADERSTYLE")) {
            const auto typed = mleaderStyles.find(object.handle);
            if (!visualStyleRawIdentityMatches(object)
                || typed == mleaderStyles.end()
                || typed->second->parentHandle != object.parentHandle
                || !rawMLeaderStyles.emplace(object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw MLEADERSTYLE carrier identity/owner mismatch at handle "
                    + std::to_string(object.handle));
        } else {
            return reject(ExtensionGraphFailure::InvalidGraph,
                "raw named-resource carrier has an unsupported family at handle "
                + std::to_string(object.handle));
        }
    }
    const bool typedDwgDictionaryVarRoute =
        data->sourceFormat == dx_source_format::DWG;
    if ((typedDwgDictionaryVarRoute && !rawDictionaryVars.empty())
        || (!typedDwgDictionaryVarRoute
            && rawDictionaryVars.size() != dictionaryVars.size())) {
        inventoryFamily = "DICTIONARYVAR carrier coverage";
        return reject();
    }
    const bool typedDwgScaleRoute =
        data->sourceFormat == dx_source_format::DWG;
    if ((typedDwgScaleRoute && !rawScales.empty())
        || (!typedDwgScaleRoute && rawScales.size() != scales.size())) {
        inventoryFamily = "SCALE carrier coverage";
        return reject();
    }
    const bool typedDwgMLineStyleRoute =
        data->sourceFormat == dx_source_format::DWG;
    if ((typedDwgMLineStyleRoute && !rawMLineStyles.empty())
        || (!typedDwgMLineStyleRoute
            && rawMLineStyles.size() != mlineStyles.size())) {
        inventoryFamily = "MLINESTYLE carrier coverage";
        return reject();
    }
    const bool typedDwgMLeaderStyleRoute =
        data->sourceFormat == dx_source_format::DWG;
    if ((typedDwgMLeaderStyleRoute && !rawMLeaderStyles.empty())
        || (!typedDwgMLeaderStyleRoute
            && rawMLeaderStyles.size() != mleaderStyles.size())) {
        inventoryFamily = "MLEADERSTYLE carrier coverage";
        return reject();
    }
    return indexExtensionGraphStyleResourceRecords(graphContext);
}

template<typename SourceInventoryContext>
bool dx_iface::indexExtensionGraphStyleResourceRecords(SourceInventoryContext& graphContext) {
    auto& sourceInventoryState = std::get<3>(graphContext);
    auto& tableStyleExtensionOwners = std::get<58>(sourceInventoryState);
    auto& data = std::get<0>(graphContext);
    auto& inventoryFamily = std::get<2>(graphContext);
    auto& reject = std::get<4>(graphContext);
    auto& examineSourceRecord = std::get<5>(graphContext);
    auto& visualStyles = std::get<22>(sourceInventoryState);
    auto& rawVisualStyles = std::get<23>(sourceInventoryState);
    auto& tableStyles = std::get<24>(sourceInventoryState);
    auto& rawTableStyles = std::get<25>(sourceInventoryState);
    auto& cellStyleMaps = std::get<26>(sourceInventoryState);
    auto& cellStyleMapDxfBaselines = std::get<27>(sourceInventoryState);
    auto& rawCellStyleMaps = std::get<28>(sourceInventoryState);
    auto& rawCellStyleMapDxfBaselines = std::get<29>(sourceInventoryState);
    auto& detailViewStyles = std::get<30>(sourceInventoryState);
    auto& rawDetailViewStyles = std::get<31>(sourceInventoryState);
    auto& sectionViewStyles = std::get<32>(sourceInventoryState);
    auto& rawSectionViewStyles = std::get<33>(sourceInventoryState);
    auto& sourceHandles = std::get<42>(sourceInventoryState);
    inventoryFamily = "VISUALSTYLE records";
    for (const DRW_VisualStyle& style : data->visualStyles) {
        if (!examineSourceRecord())
            return false;
        if (style.handle == 0 || style.handle == DRW::NoHandle
            || !sourceHandles.insert(style.handle).second
            || !visualStyles.emplace(style.handle, &style).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate VISUALSTYLE handle "
                + std::to_string(style.handle));
    }
    inventoryFamily = "raw VISUALSTYLE carrier records";
    for (const DRW_RawDxfObject& object : data->rawVisualStyleObjects) {
        if (!examineSourceRecord())
            return false;
        const auto typed = visualStyles.find(object.handle);
        if (object.name != "VISUALSTYLE" || object.handle == 0
            || object.handle == DRW::NoHandle
            || !visualStyleRawIdentityMatches(object)
            || typed == visualStyles.end()
            || typed->second->parentHandle != object.parentHandle
            || !rawVisualStyles.emplace(object.handle, &object).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "raw VISUALSTYLE carrier identity/owner mismatch at handle "
                + std::to_string(object.handle));
    }
    const bool typedDwgVisualStyleRoute =
        data->sourceFormat == dx_source_format::DWG
        && data->hasCompleteDwgVisualStyleSourceProfile();
    if ((typedDwgVisualStyleRoute && !rawVisualStyles.empty())
        || (!typedDwgVisualStyleRoute
            && rawVisualStyles.size() != visualStyles.size())) {
        inventoryFamily = "VISUALSTYLE carrier coverage";
        return reject();
    }
    inventoryFamily = "TABLESTYLE records";
    for (const DRW_TableStyle& style : data->tableStyles) {
        if (!examineSourceRecord())
            return false;
        if (style.handle == 0 || style.handle == DRW::NoHandle
            || !sourceHandles.insert(style.handle).second
            || !tableStyles.emplace(style.handle, &style).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate TABLESTYLE handle "
                + std::to_string(style.handle));
    }
    inventoryFamily = "raw TABLESTYLE carrier records";
    for (const DRW_RawDxfObject& object : data->rawTableStyles) {
        if (!examineSourceRecord())
            return false;
        const auto typed = tableStyles.find(object.handle);
        if (object.name != "TABLESTYLE"
            || !visualStyleRawIdentityMatches(object)
            || typed == tableStyles.end()
            || typed->second->parentHandle != object.parentHandle
            || !rawTableStyles.emplace(object.handle, &object).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "raw TABLESTYLE carrier identity/owner mismatch at handle "
                + std::to_string(object.handle));
    }
    const bool typedDwgTableStyleRoute =
        data->sourceFormat == dx_source_format::DWG;
    if ((typedDwgTableStyleRoute && !rawTableStyles.empty())
        || (!typedDwgTableStyleRoute
            && rawTableStyles.size() != tableStyles.size())) {
        inventoryFamily = "TABLESTYLE carrier coverage";
        return reject();
    }
    inventoryFamily = "CELLSTYLEMAP records";
    for (const DRW_CellStyleMap& map : data->cellStyleMaps) {
        if (!examineSourceRecord())
            return false;
        if (map.tType != DRW::CELLSTYLEMAP || map.handle == 0
            || map.handle == DRW::NoHandle
            || !sourceHandles.insert(map.handle).second
            || !cellStyleMaps.emplace(map.handle, &map).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate CELLSTYLEMAP handle "
                + std::to_string(map.handle));
    }
    if (data->sourceFormat == dx_source_format::DXF) {
        inventoryFamily = "CELLSTYLEMAP typed DXF baseline";
        if (data->m_cellStyleMapDxfBaselineCaptureFailed
            || data->m_cellStyleMapDxfBaselineRetainedRecords
                != data->m_cellStyleMapDxfBaselines.size()
            || data->m_cellStyleMapDxfBaselineRetainedRecords
                != data->cellStyleMaps.size())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "CELLSTYLEMAP typed DXF baseline coverage is incomplete");
        std::size_t measuredBaselineItems = 0u;
        std::size_t measuredBaselineBytes = 0u;
        for (const DRW_CellStyleMap& baseline :
             data->m_cellStyleMapDxfBaselines) {
            if (!examineSourceRecord())
                return false;
            const auto current = cellStyleMaps.find(baseline.handle);
            std::size_t baselineBytes = 0u;
            std::size_t baselineItems = 0u;
            if (baseline.tType != DRW::CELLSTYLEMAP
                || current == cellStyleMaps.end()
                || !retainedCellStyleMapsEqual(
                    *current->second, baseline,
                    /*compareCellStyleNames=*/false,
                    /*compareCellStyleClasses=*/false)
                || !estimateCellStyleMapTypedBytes(
                    baseline, baselineBytes, baselineItems)
                || baselineItems > kMaxAdapterCellStyleMapItems
                || baselineBytes
                    > kMaxAdapterCellStyleMapRetainedBytes
                || measuredBaselineItems
                    > kMaxAdapterCellStyleMapItems - baselineItems
                || measuredBaselineBytes
                    > kMaxAdapterCellStyleMapRetainedBytes - baselineBytes
                || !cellStyleMapDxfBaselines.emplace(
                    baseline.handle, &baseline).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "CELLSTYLEMAP typed projection changed or baseline identity is ambiguous at handle "
                    + std::to_string(baseline.handle));
            measuredBaselineItems += baselineItems;
            measuredBaselineBytes += baselineBytes;
        }
        if (data->cellStyleMapsRetainedRecords
                != data->cellStyleMaps.size()
            || data->cellStyleMapsRetainedItems
                > kMaxAdapterCellStyleMapItems
            || data->cellStyleMapsRetainedBytes
                > kMaxAdapterCellStyleMapRetainedBytes
            || measuredBaselineItems
                != data->m_cellStyleMapDxfBaselineRetainedItems
            || measuredBaselineBytes
                != data->m_cellStyleMapDxfBaselineRetainedBytes
            || measuredBaselineItems
                > kMaxAdapterCellStyleMapItems
                    - data->cellStyleMapsRetainedItems
            || measuredBaselineBytes
                > kMaxAdapterCellStyleMapRetainedBytes
                    - data->cellStyleMapsRetainedBytes)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "CELLSTYLEMAP typed DXF baseline accounting mismatch");
        inventoryFamily = "raw CELLSTYLEMAP DXF carriers";
        if (data->m_rawCellStyleMapDxfBaselines.size()
                != data->rawCellStyleMaps.size())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "CELLSTYLEMAP raw DXF baseline coverage is incomplete");
        for (const DRW_RawDxfObject& object :
             data->rawCellStyleMaps) {
            if (!examineSourceRecord())
                return false;
            const auto typed = cellStyleMaps.find(object.handle);
            if (object.name != "CELLSTYLEMAP"
                || object.m_version == DRW::UNKNOWNV
                || object.m_version != data->sourceVersion
                || !visualStyleRawIdentityMatches(object)
                || typed == cellStyleMaps.end()
                || typed->second->parentHandle != object.parentHandle
                || !rawCellStyleMaps.emplace(
                    object.handle, &object).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw CELLSTYLEMAP carrier identity/owner mismatch at handle "
                    + std::to_string(object.handle));
        }
        for (const DRW_RawDxfObject& baseline :
             data->m_rawCellStyleMapDxfBaselines) {
            if (!examineSourceRecord())
                return false;
            const auto current = rawCellStyleMaps.find(baseline.handle);
            if (current == rawCellStyleMaps.end()
                || !retainedRawDxfObjectsEqual(*current->second,
                                               baseline)
                || !rawCellStyleMapDxfBaselines.emplace(
                    baseline.handle, &baseline).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "raw CELLSTYLEMAP carrier changed or baseline identity is ambiguous at handle "
                    + std::to_string(baseline.handle));
        }
        if (cellStyleMapDxfBaselines.size() != cellStyleMaps.size()
            || rawCellStyleMaps.size() != cellStyleMaps.size()
            || rawCellStyleMapDxfBaselines.size()
                != rawCellStyleMaps.size()) {
            inventoryFamily = "CELLSTYLEMAP DXF carrier coverage";
            return reject();
        }
    } else if (data->sourceFormat == dx_source_format::DWG) {
        if (!data->rawCellStyleMaps.empty()
            || !data->m_cellStyleMapDxfBaselines.empty()
            || !data->m_rawCellStyleMapDxfBaselines.empty()
            || data->m_cellStyleMapDxfBaselineCaptureFailed)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DWG-origin CELLSTYLEMAP has unexpected DXF replay state");
    } else if (!data->cellStyleMaps.empty()
               || !data->rawCellStyleMaps.empty()
               || !data->m_cellStyleMapDxfBaselines.empty()
               || !data->m_rawCellStyleMapDxfBaselines.empty()) {
        return reject(ExtensionGraphFailure::InvalidGraph,
            "CELLSTYLEMAP requires a qualified DXF or DWG source format");
    }
    for (const auto& item : tableStyles) {
        if (item.second->xDictHandle != 0
            && item.second->xDictHandle != DRW::NoHandle)
            tableStyleExtensionOwners[item.second->xDictHandle]
                .push_back(item.second);
    }
    inventoryFamily = "DETAILVIEWSTYLE records";
    for (const DRW_DetailViewStyle& style : data->detailViewStyles) {
        if (!examineSourceRecord())
            return false;
        if (style.handle == 0 || style.handle == DRW::NoHandle
            || !sourceHandles.insert(style.handle).second
            || !detailViewStyles.emplace(style.handle, &style).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate DETAILVIEWSTYLE handle "
                + std::to_string(style.handle));
    }
    inventoryFamily = "raw DETAILVIEWSTYLE carrier records";
    for (const DRW_RawDxfObject& object : data->rawDetailViewStyles) {
        if (!examineSourceRecord())
            return false;
        const auto typed = detailViewStyles.find(object.handle);
        const std::string name = normalizedObjectName(object.name);
        if ((name != "DETAILVIEWSTYLE"
                && name != "ACDBDETAILVIEWSTYLE")
            || !visualStyleRawIdentityMatches(object)
            || typed == detailViewStyles.end()
            || typed->second->parentHandle != object.parentHandle
            || object.m_version != data->sourceVersion
            || !rawDetailViewStyles.emplace(object.handle, &object).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "raw DETAILVIEWSTYLE carrier identity/owner/version mismatch at handle "
                + std::to_string(object.handle));
    }
    inventoryFamily = "SECTIONVIEWSTYLE records";
    for (const DRW_SectionViewStyle& style : data->sectionViewStyles) {
        if (!examineSourceRecord())
            return false;
        if (style.handle == 0 || style.handle == DRW::NoHandle
            || !sourceHandles.insert(style.handle).second
            || !sectionViewStyles.emplace(style.handle, &style).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate SECTIONVIEWSTYLE handle "
                + std::to_string(style.handle));
    }
    inventoryFamily = "raw SECTIONVIEWSTYLE carrier records";
    for (const DRW_RawDxfObject& object : data->rawSectionViewStyles) {
        if (!examineSourceRecord())
            return false;
        const auto typed = sectionViewStyles.find(object.handle);
        const std::string name = normalizedObjectName(object.name);
        if ((name != "SECTIONVIEWSTYLE"
                && name != "ACDBSECTIONVIEWSTYLE")
            || !visualStyleRawIdentityMatches(object)
            || typed == sectionViewStyles.end()
            || typed->second->parentHandle != object.parentHandle
            || object.m_version != data->sourceVersion
            || !rawSectionViewStyles.emplace(object.handle, &object).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "raw SECTIONVIEWSTYLE carrier identity/owner/version mismatch at handle "
                + std::to_string(object.handle));
    }
    const bool hasModelDocViewStyleRecords =
        !detailViewStyles.empty() || !sectionViewStyles.empty()
        || !rawDetailViewStyles.empty() || !rawSectionViewStyles.empty();
    const bool completeDxfStyleCarriers =
        data->sourceFormat == dx_source_format::DXF
        && rawDetailViewStyles.size() == detailViewStyles.size()
        && rawSectionViewStyles.size() == sectionViewStyles.size();
    const bool typedDwgStylesOnly =
        data->sourceFormat == dx_source_format::DWG
        && rawDetailViewStyles.empty() && rawSectionViewStyles.empty();
    if (hasModelDocViewStyleRecords
        && (!data->hasSingleSuccessfulModelDocViewStyleImport()
            || (!completeDxfStyleCarriers && !typedDwgStylesOnly))) {
        inventoryFamily = "ModelDocViewStyle source carrier coverage";
        return reject(ExtensionGraphFailure::InvalidGraph,
            "ModelDocViewStyle output requires complete DXF carriers or a typed-only DWG capture");
    }
    return true;
}

template<typename SourceInventoryContext>
bool dx_iface::indexExtensionGraphVersionedRecordsAndOwners(SourceInventoryContext& graphContext) {
    auto& sourceInventoryState = std::get<3>(graphContext);
    auto& data = std::get<0>(graphContext);
    auto& inventoryFamily = std::get<2>(graphContext);
    auto& reject = std::get<4>(graphContext);
    auto& examineSourceRecord = std::get<5>(graphContext);
    auto& dynamicBlockObjectsByHandle = std::get<12>(sourceInventoryState);
    auto& plotSettings = std::get<34>(sourceInventoryState);
    auto& rasterVariables = std::get<35>(sourceInventoryState);
    auto& wipeoutVariables = std::get<36>(sourceInventoryState);
    auto& sunStudies = std::get<37>(sourceInventoryState);
    auto& renderSettings = std::get<38>(sourceInventoryState);
    auto& rawRenderSettings = std::get<39>(sourceInventoryState);
    auto& blockRepresentationData = std::get<40>(sourceInventoryState);
    auto& sourceHandles = std::get<42>(sourceInventoryState);
    auto& selectedAcdsHistoryOwners = std::get<43>(sourceInventoryState);
    auto& backgroundHandles = std::get<53>(sourceInventoryState);
    inventoryFamily = "standalone PLOTSETTINGS records";
    for (const DRW_PlotSettings& settings : data->plotSettings) {
        if (!examineSourceRecord())
            return false;
        if (settings.handle == 0 || settings.handle == DRW::NoHandle
            || !sourceHandles.insert(settings.handle).second
            || !plotSettings.emplace(settings.handle, &settings).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate standalone PLOTSETTINGS handle "
                + std::to_string(settings.handle));
    }
    inventoryFamily = "standalone RASTERVARIABLES records";
    if (data->sourceFormat == dx_source_format::DWG) {
        const auto first = data->dwgRasterVariables.lower_bound(
            {data->importGeneration, 0u});
        for (auto current = first;
             current != data->dwgRasterVariables.end()
                 && current->first.first == data->importGeneration;
             ++current) {
            if (!examineSourceRecord())
                return false;
            const DRW_RasterVariables& variables = current->second;
            if (current->first.second == 0u
                || current->first.second == DRW::NoHandle
                || variables.handle != current->first.second
                || !sourceHandles.insert(variables.handle).second
                || !rasterVariables.emplace(
                    variables.handle, &variables).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid, duplicate, or colliding RASTERVARIABLES identity");
        }
    } else if (data->sourceFormat == dx_source_format::DXF) {
        const auto first = data->dxfRasterVariables.lower_bound(
            {data->importGeneration, 0u});
        for (auto current = first;
             current != data->dxfRasterVariables.end()
                 && current->first.first == data->importGeneration;
             ++current) {
            if (!examineSourceRecord())
                return false;
            const DRW_RasterVariables& variables = current->second;
            if (current->first.second == 0u
                || current->first.second == DRW::NoHandle
                || variables.handle != current->first.second
                || !sourceHandles.insert(variables.handle).second
                || !rasterVariables.emplace(
                    variables.handle, &variables).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid, duplicate, or colliding DXF RASTERVARIABLES identity");
        }
    }
    inventoryFamily = "standalone WIPEOUTVARIABLES records";
    if (data->sourceFormat == dx_source_format::DWG) {
        const auto first = data->dwgWipeoutVariables.lower_bound(
            {data->importGeneration, 0u});
        for (auto current = first;
             current != data->dwgWipeoutVariables.end()
                 && current->first.first == data->importGeneration;
             ++current) {
            if (!examineSourceRecord())
                return false;
            const DRW_WipeoutVariables& variables = current->second;
            if (current->first.second == 0u
                || current->first.second == DRW::NoHandle
                || variables.handle != current->first.second
                || !sourceHandles.insert(variables.handle).second
                || !wipeoutVariables.emplace(
                    variables.handle, &variables).second)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid, duplicate, or colliding WIPEOUTVARIABLES identity");
        }
    }
    inventoryFamily = "SUNSTUDY records";
    if (!data->sunStudies.empty()) {
        if (!data->hasBoundDxfSunStudyGraph())
            return reject(ExtensionGraphFailure::InvalidGraph, "unqualified SUNSTUDY source graph");
        for (const auto& study : data->sunStudies) {
            if (!examineSourceRecord() || !sourceHandles.insert(study.handle).second
                || !sunStudies.emplace(study.handle, &study).second)
                return reject(ExtensionGraphFailure::InvalidGraph, "duplicate SUNSTUDY identity");
        }
    }
    inventoryFamily = "standalone RenderSettings records";
    for (const DRW_RenderSettings& settings : data->renderSettings) {
        if (!examineSourceRecord())
            return false;
        if (settings.handle == 0 || settings.handle == DRW::NoHandle
            || !sourceHandles.insert(settings.handle).second
            || !renderSettings.emplace(settings.handle, &settings).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate RenderSettings handle "
                + std::to_string(settings.handle));
    }
    inventoryFamily = "raw RenderSettings carrier records";
    for (const DRW_RawDxfObject& object : data->rawRenderSettingsObjects) {
        if (!examineSourceRecord())
            return false;
        const auto typed = renderSettings.find(object.handle);
        if (!visualStyleRawIdentityMatches(object)
            || typed == renderSettings.end()
            || typed->second->parentHandle != object.parentHandle
            || !renderSettingsNameMatchesKind(object.name,
                                               typed->second->m_kind)
            || !rawRenderSettings.emplace(object.handle, &object).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "raw RenderSettings carrier identity/type/owner mismatch at handle "
                + std::to_string(object.handle));
    }
    if (renderSettings.size() != rawRenderSettings.size()) {
        inventoryFamily = "RenderSettings typed/raw carrier coverage";
        return reject();
    }
    inventoryFamily = "dynamic-block object records";
    for (const DRW_DynamicBlockObject& object : data->dynamicBlockObjects) {
        if (!examineSourceRecord())
            return false;
        if (object.handle == 0 || object.handle == DRW::NoHandle
            || !sourceHandles.insert(object.handle).second
            || !dynamicBlockObjectsByHandle.emplace(
                object.handle, &object).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate dynamic-block object handle "
                + std::to_string(object.handle));
    }
    inventoryFamily = "BLOCKREPRESENTATIONDATA source identities";
    for (const DRW_BlockRepresentationData& object :
         data->blockRepresentationData) {
        if (!examineSourceRecord())
            return false;
        if (object.handle == 0u || object.handle == DRW::NoHandle
            || !sourceHandles.insert(object.handle).second
            || !blockRepresentationData.emplace(
                object.handle, &object).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate BLOCKREPRESENTATIONDATA handle "
                + std::to_string(object.handle));
    }
    inventoryFamily = "EvaluationGraph records";
    for (const DRW_EvaluationGraph& graph : data->evaluationGraphs) {
        if (!examineSourceRecord())
            return false;
        if (graph.handle == 0
            || !sourceHandles.insert(graph.handle).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate EvaluationGraph handle "
                + std::to_string(graph.handle));
    }
    inventoryFamily = "selected raw ACSH records";
    for (const auto& raw : m_acdsDxfHistoryObjects) {
        if (!examineSourceRecord()) return false;
        if (raw.name != "ACAD_EVALUATION_GRAPH" && !sourceHandles.insert(raw.handle).second)
            return reject(ExtensionGraphFailure::InvalidGraph, "selected ACSH handle collision");
        if (raw.name == "ACSH_HISTORY_CLASS") selectedAcdsHistoryOwners.insert(raw.handle);
    }
    inventoryFamily = "Background records";
    for (const DRW_Background& background : data->backgrounds) {
        if (!examineSourceRecord())
            return false;
        if (background.handle == 0
            || background.handle == DRW::NoHandle
            || !sourceHandles.insert(background.handle).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "invalid or duplicate Background handle "
                + std::to_string(background.handle));
        backgroundHandles.insert(background.handle);
    }

    return indexExtensionGraphGeneratedOwners(graphContext);
}

template<typename SourceInventoryContext>
bool dx_iface::indexExtensionGraphGeneratedOwners(SourceInventoryContext& graphContext) {
    auto& sourceInventoryState = std::get<3>(graphContext);
    auto& data = std::get<0>(graphContext);
    auto& includeNamedObjectRoot = std::get<1>(graphContext);
    auto& inventoryFamily = std::get<2>(graphContext);
    auto& reject = std::get<4>(graphContext);
    auto& examineSourceRecord = std::get<5>(graphContext);
    auto& examineEdge = std::get<6>(graphContext);
    auto& preflightEdgeCandidateCount = std::get<7>(graphContext);
    auto& dictionaries = std::get<0>(sourceInventoryState);
    auto& sourceHandles = std::get<42>(sourceInventoryState);
    auto& sourceEntityHandles = std::get<44>(sourceInventoryState);
    auto& imageDefinitionOwners = std::get<48>(sourceInventoryState);
    auto& generatedDictionaryOwners = std::get<49>(sourceInventoryState);
    auto& sourceImageReactors = std::get<50>(sourceInventoryState);
    auto& rootedImageDictionary = std::get<51>(sourceInventoryState);
    auto& blockDelimiterHandles = std::get<54>(sourceInventoryState);
    auto& blockRecordHandles = std::get<55>(sourceInventoryState);
    inventoryFamily = "BLOCK and ENDBLK delimiter roots";
    const auto indexDelimiter = [&](const DRW_Block& delimiter,
                                    const char* kind) {
        if (!examineSourceRecord())
            return false;
        const bool hasReferences = delimiter.xDictHandle != 0
            || !delimiter.reactorHandles.empty();
        if (delimiter.handle == 0 || delimiter.handle == DRW::NoHandle) {
            if (hasReferences)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    std::string(kind)
                    + " has retained references but no source handle");
            return true;
        }
        if (!sourceHandles.insert(delimiter.handle).second
            || !blockDelimiterHandles.insert(delimiter.handle).second)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "duplicate source handle "
                + std::to_string(delimiter.handle)
                + " while indexing " + kind);
        return true;
    };
    for (const dx_ifaceBlock* block : data->blocks) {
        if (block == nullptr)
            continue;
        if (!indexDelimiter(*block, "BLOCK"))
            return false;
        if (block->hasEndBlockData
            && !indexDelimiter(block->endBlockData, "ENDBLK"))
            return false;
    }
    if (!data->evaluationGraphs.empty()
        && data->dataStorageSections.empty()) {
        inventoryFamily = "EvaluationGraph BLOCK_RECORD owners";
        for (const DRW_Block_Record& record : data->blockRecords) {
            if (!examineSourceRecord())
                return false;
            if (record.handle == 0 || record.handle == DRW::NoHandle
                || !sourceHandles.insert(record.handle).second
                || !blockRecordHandles.insert(record.handle).second) {
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "invalid or duplicate BLOCK_RECORD handle in "
                    "EvaluationGraph owner inventory");
            }
        }
        inventoryFamily = "EvaluationGraph entity expression targets";
        const auto indexEntityHandles = [&](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (!examineSourceRecord())
                    return false;
                if (entity == nullptr)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "null entity in EvaluationGraph target inventory");
                if (entity->handle == 0 || entity->handle == DRW::NoHandle)
                    continue;
                if (!sourceHandles.insert(entity->handle).second
                    || !sourceEntityHandles.insert(entity->handle).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "duplicate source handle in EvaluationGraph target inventory: "
                        + std::to_string(entity->handle));
            }
            return true;
        };
        if (!indexEntityHandles(data->mBlock))
            return false;
        for (const dx_ifaceBlock* block : data->blocks) {
            if (block != data->mBlock && !indexEntityHandles(block))
                return false;
        }
    }

    // Generated NOD/GROUP records are emitted outside DFS; their common
    // references are not optional merely because their bodies are rebuilt.
    if (data->hasNamedObjectDictionary) {
        const auto& nod = data->namedObjectDictionary;
        const DRW_Dictionary* groupDictionary = nullptr;
        std::size_t ownerNameBytes = 0u;
        inventoryFamily = "generated NOD/GROUP owner lookup";
        if (nod.m_entries.size() > DRW_Dictionary::kMaxEntries
            || !preflightEdgeCandidateCount(nod.m_entries.size(),
                "generated NOD/GROUP owner lookup limit")) return reject();
        for (const auto& entry : nod.m_entries) {
            if (!examineEdge()) return false;
            if (!addStringPayloadBytes(entry.m_name, ownerNameBytes))
                return reject(ExtensionGraphFailure::SourceRecordLimit,
                    "generated NOD/GROUP owner name byte budget");
            if (!asciiIdentifierEquals(entry.m_name, "ACAD_GROUP")) continue;
            const auto found = dictionaries.find(entry.m_handle);
            if (groupDictionary || found == dictionaries.end()) return reject();
            groupDictionary = found->second;
        }
        const bool commonReferences = nod.xDictHandle || !nod.reactorHandles.empty()
            || (groupDictionary && (groupDictionary->xDictHandle || !groupDictionary->reactorHandles.empty()));
        // An included generated root is also a valid incoming reactor
        // target when it has no outgoing common links of its own. Keep
        // the same bounded identity/completeness checks for that binding.
        if (commonReferences || includeNamedObjectRoot) {
            inventoryFamily = "generated NOD/GROUP common owners";
            if (!examineSourceRecord() || !validateNamedObjectRootForExport(*data, "ACAD_GROUP")
                || !nod.hasCompleteDwgEntries() || !nod.hasCompleteDxfEntries()
                || (groupDictionary && (!groupDictionary->hasCompleteDwgEntries() || !groupDictionary->hasCompleteDxfEntries())))
                return reject();
            const auto header = data->headerC.dwgNamedObjectDictionaryReference();
            if (header && (!DRW_Header::isUsableDwgNamedObjectDictionaryReference(*header)
                || (header->ref64 && header->ref64 != nod.handle))) return reject();
            if (!includeNamedObjectRoot && !sourceHandles.insert(nod.handle).second) return reject();
            generatedDictionaryOwners.emplace(nod.handle, &nod);
            if (groupDictionary) generatedDictionaryOwners.emplace(groupDictionary->handle, groupDictionary);
        }
    }

    // The generated IMAGE dictionary is deliberately outside this DFS, but
    // selected IMAGEDEF extension dictionaries are real source graph roots.
    // Use the same generation-qualified entity selection as the image plan;
    // the temporary callback index is not an authoritative emission list.
    {
        std::map<dx_data::ImageDefinitionKey, const DRW_ImageDef*> selected;
        if (!collectRootedImageDefinitions(*data, rootedImageDictionary, selected, examineSourceRecord, examineEdge))
            return reject(ExtensionGraphFailure::InvalidGraph, "IMAGEDEF dictionary inventory is incomplete, ambiguous, or cross-generation");
        bool hasImageCommonReferences = false;
        const auto selectImages = [&](const dx_ifaceBlock* block) {
            if (block == nullptr) return true;
            for (const DRW_Entity* entity : block->ent) {
                if (!examineSourceRecord()) return false;
                if (entity == nullptr || entity->eType != DRW::IMAGE) continue;
                const auto* image = dynamic_cast<const dx_ifaceImg*>(entity);
                if (image == nullptr) return reject();
                const auto* definition = data->findImageDefinition(
                    image->sourceImportGeneration, image->ref);
                if (definition == nullptr) continue; // image-plan validation owns this refusal
                const dx_data::ImageDefinitionKey key{image->sourceImportGeneration, image->ref};
                if (selected.count(key) == 0u) {
                    if (selected.size() >= ImageDefinitionCaptureMaxRecords
                        || !examineSourceRecord())
                        return reject(ExtensionGraphFailure::SourceRecordLimit,
                            "IMAGEDEF selected owner inventory limit");
                    selected.emplace(key, definition);
                }
                hasImageCommonReferences = hasImageCommonReferences || definition->xDictHandle != 0u;
                if (image->m_imageDefReactorHandle != 0u) {
                    if (!examineSourceRecord()) return false;
                    const dx_data::ImageDefinitionKey reactorKey{
                        image->sourceImportGeneration, image->m_imageDefReactorHandle};
                    const auto found = data->imageDefinitionReactors.find(reactorKey);
                    if (found == data->imageDefinitionReactors.end()
                        || image->m_imageDefReactorHandle == image->ref
                        || sourceHandles.count(image->m_imageDefReactorHandle) != 0u
                        || found->second.handle != reactorKey.second
                        || image->handle == 0u || image->handle == DRW::NoHandle || found->second.parentHandle != image->handle
                        || found->second.m_classVersion != 2
                        || found->second.hasDataStorageBinaryData()
                        || !found->second.pendingAppIdResolutions.empty()
                        || !found->second.pendingLayerRefResolutions.empty()
                        || sourceImageReactors.size() >= ImageDefinitionCaptureMaxRecords
                        || !sourceImageReactors.emplace(reactorKey, key).second)
                        return reject(ExtensionGraphFailure::InvalidGraph,
                            "IMAGE source reactor is missing, ambiguous, nonreciprocal, or has unsupported metadata");
                    hasImageCommonReferences = hasImageCommonReferences
                        || found->second.xDictHandle != 0u || !found->second.reactorHandles.empty();
                    unsigned reactorGroups = 0u, dictionaryGroups = 0u;
                    for (const auto& group : found->second.appData) {
                        const auto name = dx_standard_output::appName(group);
                        if ((name == "ACAD_REACTORS" && (++reactorGroups != 1u
                                || !dx_standard_output::reservedGroupExact(group, found->second, true)))
                            || (name == "ACAD_XDICTIONARY" && (++dictionaryGroups != 1u
                                || !dx_standard_output::reservedGroupExact(group, found->second, false))))
                            return reject(ExtensionGraphFailure::InvalidGraph,
                                "selected IMAGEDEF_REACTOR common appdata disagrees with its typed links");
                    }
                }
            }
            return true;
        };
        inventoryFamily = "IMAGEDEF selected extension owners";
        if (!data->imageDefinitions.empty()) {
            if (!selectImages(data->mBlock)) return false;
            for (const dx_ifaceBlock* block : data->blocks)
                if (block != data->mBlock && !selectImages(block)) return false;
        }
        for (const auto& entry : selected) {
            hasImageCommonReferences = hasImageCommonReferences || entry.second->xDictHandle != 0u;
            for (const auto reactor : entry.second->reactorHandles) {
                if (!examineEdge()) return false;
                const auto found = sourceImageReactors.find({entry.first.first, reactor});
                if (found == sourceImageReactors.end() || found->second != entry.first)
                    hasImageCommonReferences = true;
            }
        }
        if (hasImageCommonReferences || rootedImageDictionary) {
            // Global source aliases exist only for the owned, current-
            // generation image dictionary. Never guess a cross-generation
            // extension owner from its low-word handle or equal filename.
            if (!data->hasNamedObjectDictionary
                || !preflightEdgeCandidateCount(data->namedObjectDictionary.m_entries.size(),
                    "IMAGEDEF source dictionary root inspection limit")
                || !validateNamedObjectRootForExport(*data, "ACAD_IMAGE_DICT", true))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "IMAGEDEF extensions require a unique rooted source image dictionary");
            const DRW_Dictionary* imageDictionary = nullptr;
            for (const auto& entry : data->namedObjectDictionary.m_entries) {
                if (!examineEdge()) return false;
                if (!asciiIdentifierEquals(entry.m_name, "ACAD_IMAGE_DICT")) continue;
                const auto found = dictionaries.find(entry.m_handle);
                if (found != dictionaries.end()) imageDictionary = found->second;
            }
            if (imageDictionary == nullptr
                || imageDictionary->parentHandle != data->namedObjectDictionary.handle)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "IMAGEDEF source image dictionary is missing or nonreciprocal");
            for (const auto& entry : selected) {
                const auto& definition = *entry.second;
                // Preserve the established authored multi-key IMAGE route:
                // it has no native import/root authority to compose. Only
                // isolated, reference-free authored companions may use it.
                if (data->sourceFormat == dx_source_format::Unknown && entry.first.first != data->importGeneration
                    && !definition.xDictHandle && definition.reactorHandles.empty()) continue;
                if (entry.first.first != data->importGeneration
                    || definition.handle == 0u || definition.handle == DRW::NoHandle
                    || definition.handle != entry.first.second
                    || definition.parentHandle != imageDictionary->handle
                    || !sourceHandles.insert(definition.handle).second
                    || !imageDefinitionOwners.emplace(definition.handle, &definition).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "IMAGEDEF extension owner is ambiguous, nonreciprocal, or cross-generation");
            }
            for (const auto& entry : sourceImageReactors) {
                const auto& reactor = data->imageDefinitionReactors.at(entry.first);
                if (entry.first.first != data->importGeneration
                    || !sourceHandles.insert(reactor.handle).second
                    || !imageDefinitionOwners.emplace(reactor.handle, &reactor).second)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "selected IMAGEDEF_REACTOR extension owner is ambiguous or cross-generation");
            }
            // Generated image dictionary metadata is emitted outside DFS,
            // but its extension/reactor targets must participate in closure.
            imageDefinitionOwners.emplace(imageDictionary->handle, imageDictionary);
        }
    }
    return true;
}

template<typename GraphContext>
bool dx_iface::validateExtensionGraphSelectedObjectOwnership(
        GraphContext& graphContext) {
    auto& data = std::get<0>(graphContext);
    auto& includeNamedObjectRoot = std::get<1>(graphContext);
    auto& reject = std::get<5>(graphContext);
    auto& examineEdge = std::get<6>(graphContext);
    auto& preflightEdgeCandidateCount = std::get<8>(graphContext);
    auto& visit = std::get<10>(graphContext);
    auto& hasParent = std::get<11>(graphContext);
    auto& graphState = std::get<3>(graphContext);
    auto& sourceInventoryState = std::get<4>(graphContext);
    auto& associativeRecords = std::get<9>(graphState);
    auto& dbColors = std::get<37>(graphState);
    auto& detailViewStyles = std::get<26>(graphState);
    auto& dictionaries = std::get<0>(graphState);
    auto& dictionariesWithDefault = std::get<2>(graphState);
    auto& dictionaryVarMemberships = std::get<48>(graphState);
    auto& dictionaryVars = std::get<13>(graphState);
    auto& dimensionAssociations = std::get<10>(graphState);
    auto& extensionDictionaryOwners = std::get<56>(sourceInventoryState);
    auto& generatedDictionaryOwners = std::get<41>(graphState);
    auto& groups = std::get<2>(sourceInventoryState);
    auto& imageDefinitionOwners = std::get<40>(graphState);
    auto& mleaderStyles = std::get<19>(graphState);
    auto& mlineStyles = std::get<17>(graphState);
    auto& plotSettings = std::get<30>(graphState);
    auto& rasterVariables = std::get<31>(graphState);
    auto& renderSettings = std::get<34>(graphState);
    auto& rootedImageDictionary = std::get<51>(sourceInventoryState);
    auto& scales = std::get<15>(graphState);
    auto& sectionViewStyles = std::get<28>(graphState);
    auto& tableStyles = std::get<23>(graphState);
    auto& visitedAssociatives = std::get<66>(graphState);
    auto& visitedDictionaries = std::get<44>(graphState);
    auto& visitedDictionaryVars = std::get<47>(graphState);
    auto& visualStyles = std::get<21>(graphState);
    auto& wipeoutVariables = std::get<32>(graphState);
    auto& xrecords = std::get<6>(graphState);
    std::size_t variableDictionaryRootCount = 0;
    std::uint32_t variableDictionaryRootHandle = 0;
    if (includeNamedObjectRoot && data->hasNamedObjectDictionary) {
        if (!preflightEdgeCandidateCount(
                data->namedObjectDictionary.m_entries.size(),
                "NOD root entry inspection limit"))
            return false;
        for (const DRW_Dictionary::Entry& entry :
             data->namedObjectDictionary.m_entries) {
            std::string key = entry.m_name;
            for (char& character : key) {
                if (character >= 'a' && character <= 'z')
                    character = static_cast<char>(
                        character - 'a' + 'A');
            }
            if (key == "ACDBVARIABLEDICTIONARY") {
                ++variableDictionaryRootCount;
                const auto variableDictionary =
                    dictionaries.find(entry.m_handle);
                if (variableDictionaryRootCount != 1u
                    || entry.m_handle == 0
                    || entry.m_handle == DRW::NoHandle
                    || variableDictionary == dictionaries.end()
                    || variableDictionary->second->parentHandle
                        != data->namedObjectDictionary.handle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "AcDbVariableDictionary NOD entry must uniquely target a NOD-owned DICTIONARY");
                variableDictionaryRootHandle = entry.m_handle;
            }
            if (key == "ACAD_BACKGROUND"
                && (!data->backgrounds.empty()
                    || !data->rawBackgroundObjects.empty()))
                continue;
            if (key == "ACAD_POINTCLOUD_EX_DICT") {
                const bool extendedPointCloudRoot =
                    m_pointCloudExDictionaryHandle != 0u
                    && entry.m_handle
                        == m_pointCloudExDictionaryHandle;
                const bool classicPointCloudRoot =
                    m_pointCloudClassicDictionaryHandle != 0u
                    && entry.m_handle
                        == m_pointCloudClassicDictionaryHandle
                    && layoutSymbolKey(m_pointCloudClassicRootKey) == key;
                if (!extendedPointCloudRoot && !classicPointCloudRoot)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "ACAD_POINTCLOUD_EX_DICT lacks the dedicated closed output graph");
                // Its dictionary and DefinitionEx/ReactorEx records are
                // validated and emitted by the point-cloud graph plan.
                continue;
            }
            if (m_pointCloudClassicDictionaryHandle != 0u
                && key == layoutSymbolKey(m_pointCloudClassicRootKey)) {
                if (entry.m_handle
                    != m_pointCloudClassicDictionaryHandle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "classic point-cloud dictionary root is duplicated or retargeted");
                // The bounded classic point-cloud graph owns this exact
                // dictionary and its Definition/Reactor leaves.
                continue;
            }
            if (key == "ACAD_LAYOUT" || key == "ACAD_GROUP"
                || (key == "ACAD_IMAGE_DICT" && rootedImageDictionary)
                || (key == "ACAD_MATERIAL"
                    && !data->dataStorageSections.empty()))
                continue;
            if (entry.m_handle == 0 || entry.m_handle == DRW::NoHandle)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "NOD entry has a null target: key=" + key);
            if (!examineEdge())
                return false;
            std::size_t matches = 0;
            std::uint32_t targetOwner = DRW::NoHandle;
            const auto dictionary = dictionaries.find(entry.m_handle);
            if (dictionary != dictionaries.end()) {
                ++matches;
                targetOwner = dictionary->second->parentHandle;
            }
            const auto dictionaryWithDefault =
                dictionariesWithDefault.find(entry.m_handle);
            if (dictionaryWithDefault != dictionariesWithDefault.end()) {
                ++matches;
                targetOwner = dictionaryWithDefault->second->parentHandle;
            }
            const auto record = xrecords.find(entry.m_handle);
            if (record != xrecords.end()) {
                ++matches;
                targetOwner = record->second->parentHandle;
            }
            const auto dictionaryVar = dictionaryVars.find(entry.m_handle);
            if (dictionaryVar != dictionaryVars.end()) {
                ++matches;
                targetOwner = dictionaryVar->second->parentHandle;
            }
            const auto dbColor = dbColors.find(entry.m_handle);
            if (dbColor != dbColors.end()) {
                ++matches;
                targetOwner = dbColor->second->parentHandle;
            }
            const auto dimensionAssociation =
                dimensionAssociations.find(entry.m_handle);
            if (dimensionAssociation != dimensionAssociations.end()) {
                ++matches;
                targetOwner =
                    dimensionAssociation->second->parentHandle;
            }
            const auto scale = scales.find(entry.m_handle);
            if (scale != scales.end()) {
                ++matches;
                targetOwner = scale->second->parentHandle;
            }
            const auto mlineStyle = mlineStyles.find(entry.m_handle);
            if (mlineStyle != mlineStyles.end()) {
                ++matches;
                targetOwner = mlineStyle->second->parentHandle;
            }
            const auto mleaderStyle = mleaderStyles.find(entry.m_handle);
            if (mleaderStyle != mleaderStyles.end()) {
                ++matches;
                targetOwner = mleaderStyle->second->parentHandle;
            }
            const auto visualStyle = visualStyles.find(entry.m_handle);
            if (visualStyle != visualStyles.end()) {
                ++matches;
                targetOwner = visualStyle->second->parentHandle;
            }
            const auto tableStyle = tableStyles.find(entry.m_handle);
            if (tableStyle != tableStyles.end()) {
                ++matches;
                targetOwner = tableStyle->second->parentHandle;
            }
            const auto detailViewStyle =
                detailViewStyles.find(entry.m_handle);
            if (detailViewStyle != detailViewStyles.end()) {
                ++matches;
                targetOwner = detailViewStyle->second->parentHandle;
            }
            const auto sectionViewStyle =
                sectionViewStyles.find(entry.m_handle);
            if (sectionViewStyle != sectionViewStyles.end()) {
                ++matches;
                targetOwner = sectionViewStyle->second->parentHandle;
            }
            const auto plotSetting = plotSettings.find(entry.m_handle);
            if (plotSetting != plotSettings.end()) {
                ++matches;
                targetOwner = plotSetting->second->parentHandle;
            }
            const auto renderSetting = renderSettings.find(entry.m_handle);
            if (renderSetting != renderSettings.end()) {
                ++matches;
                targetOwner = renderSetting->second->parentHandle;
            }
            const auto rasterVariablesTarget =
                rasterVariables.find(entry.m_handle);
            if (rasterVariablesTarget != rasterVariables.end()) {
                ++matches;
                targetOwner =
                    rasterVariablesTarget->second->parentHandle;
            }
            const auto wipeoutVariablesTarget =
                wipeoutVariables.find(entry.m_handle);
            if (wipeoutVariablesTarget != wipeoutVariables.end()) {
                ++matches;
                targetOwner = wipeoutVariablesTarget->second->parentHandle;
            }
            if (layoutSymbolKey(entry.m_name) == "ACAD_FIELDLIST"
                && data->hasCompleteAutoCadFieldGraph()
                && data->fieldLists.size() == 1u
                && data->rawFieldLists.size() == 1u
                && data->fieldLists.front().handle == entry.m_handle
                && data->fieldLists.front().parentHandle
                    == data->namedObjectDictionary.handle
                && data->rawFieldLists.front().handle == entry.m_handle
                && data->rawFieldLists.front().parentHandle
                    == data->namedObjectDictionary.handle) {
                ++matches;
                targetOwner = data->fieldLists.front().parentHandle;
            }
            if (matches != 1u)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "NOD dictionary entry target is missing or ambiguous: key="
                        + entry.m_name + " handle="
                        + std::to_string(entry.m_handle)
                        + " matches=" + std::to_string(matches));
            if (targetOwner != data->namedObjectDictionary.handle)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "NOD dictionary entry target does not name the NOD as its owner");
            if (!visit(entry.m_handle, false))
                return false;
        }
        if (variableDictionaryRootCount == 1u) {
            for (const DRW_Dictionary::Entry& entry :
                 data->namedObjectDictionary.m_entries) {
                std::string key = entry.m_name;
                for (char& character : key) {
                    if (character >= 'a' && character <= 'z')
                        character = static_cast<char>(
                            character - 'a' + 'A');
                }
                if (key != "ACDBVARIABLEDICTIONARY"
                    && entry.m_handle == variableDictionaryRootHandle)
                    return reject(ExtensionGraphFailure::InvalidGraph,
                        "AcDbVariableDictionary NOD target is aliased by another key");
            }
        }
    }
    if (!associativeRecords.empty()) {
        for (const std::uint32_t handle : m_sortDictionaryHandles) {
            if (!examineEdge() || !visit(handle, true))
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "validated SORTENTSTABLE dictionary is not a closed associative output root");
        }
    }
    if (includeNamedObjectRoot
        && data->sourceFormat == dx_source_format::DWG
        && m_selectedDwgAssociativeSource == data) {
        for (const auto& object : associativeRecords) {
            const bool visited =
                visitedAssociatives.count(object.first) != 0u;
            const bool explicitlyExcluded =
                m_selectedDwgAssociativeExcludedHandles.count(
                    object.first) != 0u;
            if (visited == explicitlyExcluded)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    "selected associative records are missing from or overlap the frozen output/exclusion closure: handle="
                        + std::to_string(object.first));
        }
    } else if (includeNamedObjectRoot
        && data->sourceFormat == dx_source_format::DWG
        && visitedAssociatives.size() != associativeRecords.size()) {
        return reject(ExtensionGraphFailure::InvalidGraph,
            "one or more DWG associative records are outside the rooted, fully admitted output graph");
    }
    if (!dictionaryVars.empty()) {
        if (!includeNamedObjectRoot || !data->hasNamedObjectDictionary)
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DICTIONARYVAR records require the NOD AcDbVariableDictionary route");
        std::uint32_t customDwgOwner = 0u;
        std::size_t customDwgRoots = 0u;
        if (data->sourceFormat == dx_source_format::DWG
            && data->sourceVersion == DRW::AC1024) {
            for (const DRW_Dictionary::Entry& entry :
                 data->namedObjectDictionary.m_entries) {
                if (entry.m_name == "EZDXF_META") {
                    customDwgOwner = entry.m_handle;
                    ++customDwgRoots;
                }
            }
        }
        for (const auto& variable : dictionaryVars) {
            const auto owner = variable.second->parentHandle;
            const bool systemVariable = variableDictionaryRootCount == 1u
                && owner == variableDictionaryRootHandle;
            const auto membership = dictionaryVarMemberships.find(variable.first);
            // Preserve imported application data (for example EZDXF_META)
            // as an owned DXF graph. This does not give custom keys setvar/
            // getvar semantics or qualify a new native DWG owner profile.
            const bool customDxfVariable = data->sourceFormat == dx_source_format::DXF
                && owner != data->namedObjectDictionary.handle
                && dictionaries.count(owner) != 0u
                && visitedDictionaries.count(owner) != 0u
                && visitedDictionaryVars.count(variable.first) != 0u
                && membership != dictionaryVarMemberships.end()
                && membership->second == 1u;
            const bool customDwgVariable = data->sourceFormat == dx_source_format::DWG
                && data->sourceVersion == DRW::AC1024
                && customDwgRoots == 1u && owner == customDwgOwner
                && owner != data->namedObjectDictionary.handle
                && dictionaries.count(owner) != 0u
                && visitedDictionaries.count(owner) != 0u
                && visitedDictionaryVars.count(variable.first) != 0u
                && membership != dictionaryVarMemberships.end()
                && membership->second == 1u;
            if (!systemVariable && !customDxfVariable && !customDwgVariable)
                return reject(ExtensionGraphFailure::InvalidGraph,
                    (variableDictionaryRootCount == 1u
                        ? "DICTIONARYVAR owner is not the NOD's AcDbVariableDictionary"
                        : "DICTIONARYVAR records require the NOD AcDbVariableDictionary route")
                    + std::string(": handle=") + std::to_string(variable.first)
                    + " owner=" + std::to_string(owner)
                    + " customRoots=" + std::to_string(customDwgRoots)
                    + " customOwner=" + std::to_string(customDwgOwner)
                    + " visitedOwner=" + std::to_string(visitedDictionaries.count(owner))
                    + " visitedVariable=" + std::to_string(visitedDictionaryVars.count(variable.first))
                    + " memberships=" + std::to_string(membership == dictionaryVarMemberships.end()
                        ? 0u : membership->second));
            if (customDxfVariable)
                m_customDxfDictionaryVarHandles.insert(variable.first);
        }
    }
    for (std::uint32_t handle : m_extensionDictionaryHandles) {
        const auto dictionarySource = dictionaries.find(handle);
        if (dictionarySource == dictionaries.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "extension DICTIONARY output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_Dictionary* dictionary = dictionarySource->second;
        if (!examineEdge())
            return false;
        const auto sourceExtensionOwner =
            extensionDictionaryOwners.find(handle);
        const bool selectedSourceOwner =
            sourceExtensionOwner != extensionDictionaryOwners.end()
            && sourceExtensionOwner->second == dictionary->parentHandle;
        const auto group = groups.find(dictionary->parentHandle);
        const bool groupExtension = group != groups.end()
            && group->second->xDictHandle == handle;
        const auto image = imageDefinitionOwners.find(dictionary->parentHandle);
        const bool imageExtension = image != imageDefinitionOwners.end()
            && image->second->xDictHandle == handle;
        const auto generated = generatedDictionaryOwners.find(dictionary->parentHandle);
        const bool generatedExtension = generated != generatedDictionaryOwners.end() && generated->second->xDictHandle == handle;
        if (!groupExtension && !imageExtension && !generatedExtension
            && !selectedSourceOwner
            && !hasParent(dictionary->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "extension DICTIONARY has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(dictionary->parentHandle));
    }
    for (std::uint32_t handle :
         m_extensionDictionaryWithDefaultHandles) {
        const auto dictionarySource = dictionariesWithDefault.find(handle);
        if (dictionarySource == dictionariesWithDefault.end())
            return reject(ExtensionGraphFailure::InvalidGraph,
                "extension DICTIONARYWDFLT output identity disappeared: handle="
                    + std::to_string(handle));
        const DRW_DictionaryWithDefault* dictionary =
            dictionarySource->second;
        if (!examineEdge())
            return false;
        if (!hasParent(dictionary->parentHandle))
            return reject(ExtensionGraphFailure::InvalidGraph,
                "DICTIONARYWDFLT has an unresolved owner: handle="
                    + std::to_string(handle) + " parent="
                    + std::to_string(dictionary->parentHandle));
    }
    return true;
}

bool dx_iface::extensionGraphStandardFrameMatches(
        const dx_data* data, const DRW_TableEntry& object, int objectType) {
    const dx_data::StandardDwgFrameKey key{
        data->importGeneration, object.handle};
    const auto frame =
        data->m_standardDwgObjectFrames.find(key);
    if (data->m_opaqueDwgSourceFrameIdentities.count(key)
            != 1u
        || frame
            == data->m_standardDwgObjectFrames.end()
        || frame->second.raw.m_objectType
            != objectType
        || frame->second.raw.m_handle
            != object.handle
        || frame->second.raw.m_version
            != data->sourceVersion
        || frame->second.raw.m_isEntity
        || frame->second.raw.m_hasDataStorage
        || !frame->second.payloadMatched
        || !frame->second.typedBaseline
        || frame->second.opaquePayload)
        return false;
    return standardDwgModelsEqual(
        object, *frame->second.typedBaseline,
        data->sourceVersion,
        objectType);
}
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
