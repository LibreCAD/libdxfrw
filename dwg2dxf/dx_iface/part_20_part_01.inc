
bool dx_iface::hasUnchangedDxfDynamicBlockReplaySources() const noexcept {
    if (!m_dxfDynamicReplayPrepared)
        return m_dxfDynamicBlockReplaySources.empty();
    if (cData == nullptr || cData != m_dxfDynamicReplayOwner
        || cData->sourceFormat != dx_source_format::DXF
        || cData->importGeneration != m_dxfDynamicReplayGeneration
        || cData->sourceVersion != m_dxfDynamicReplayVersion
        || cData->rawDynamicBlockObjects.size()
            != m_dxfDynamicBlockReplaySources.size())
        return false;
    try {
        std::unordered_map<std::uint32_t,
            const DRW_DynamicBlockObject*> typedByHandle;
        typedByHandle.reserve(cData->dynamicBlockObjects.size());
        for (const DRW_DynamicBlockObject& model :
             cData->dynamicBlockObjects)
            if (!typedByHandle.emplace(model.handle, &model).second)
                return false;
        std::size_t typedSnapshots = 0u;
        for (std::size_t index = 0u;
             index < m_dxfDynamicBlockReplaySources.size(); ++index) {
            const DxfDynamicBlockReplaySource& source =
                m_dxfDynamicBlockReplaySources[index];
            if (!retainedRawDxfObjectsEqual(
                    source.raw, cData->rawDynamicBlockObjects[index]))
                return false;
            const auto typed = typedByHandle.find(source.raw.handle);
            if (source.hasTypedModel) {
                if (typed == typedByHandle.end()
                    || !dxfDynamicReplayModelEqual(
                        source.model, *typed->second))
                    return false;
                ++typedSnapshots;
            } else if (typed != typedByHandle.end()) {
                return false;
            }
        }
        std::size_t blockRepresentationSnapshots = 0u;
        std::unordered_set<std::uint32_t> blockRepresentationHandles;
        blockRepresentationHandles.reserve(
            cData->blockRepresentationData.size());
        for (const DRW_BlockRepresentationData& object :
             cData->blockRepresentationData)
            if (!blockRepresentationHandles.insert(object.handle).second)
                return false;
        for (const DxfDynamicBlockReplaySource& source :
             m_dxfDynamicBlockReplaySources) {
            const bool hasBlockRepresentationModel =
                blockRepresentationHandles.count(source.raw.handle) != 0u;
            if (hasBlockRepresentationModel
                != source.hasBlockRepresentationModel)
                return false;
            if (hasBlockRepresentationModel)
                ++blockRepresentationSnapshots;
        }
        return typedSnapshots == cData->dynamicBlockObjects.size()
            && blockRepresentationSnapshots
                == cData->blockRepresentationData.size();
    } catch (...) {
        return false;
    }
}

bool dx_iface::prepareDxfAssociativeReplaySources(
        DRW::Version version, bool debug) noexcept {
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "DXF associative replay preparation rejected: "
                      << reason << '\n';
        return false;
    };
    if (cData == nullptr || cData->sourceFormat != dx_source_format::DXF
        || cData->associativeObjects.empty()) {
        m_dxfAssociativeReplaySources.clear();
        m_dxfAssociativeReplayOwner = nullptr;
        m_dxfAssociativeReplayGeneration = 0u;
        m_dxfAssociativeReplayVersion = DRW::UNKNOWNV;
        m_dxfAssociativeReplayPreparedRecords = 0u;
        m_dxfAssociativeReplayPrepared = false;
        m_dxfAssociativeReplayInspected = false;
        return true;
    }
    if (m_dxfAssociativeReplayPrepared
        && m_dxfAssociativeReplayOwner == cData
        && m_dxfAssociativeReplayGeneration == cData->importGeneration
        && m_dxfAssociativeReplayVersion == version
        && hasUnchangedDxfAssociativeReplaySources())
        return true;

    m_dxfAssociativeReplaySources.clear();
    m_dxfAssociativeReplayOwner = nullptr;
    m_dxfAssociativeReplayGeneration = 0u;
    m_dxfAssociativeReplayVersion = DRW::UNKNOWNV;
    m_dxfAssociativeReplayPreparedRecords = 0u;
    m_dxfAssociativeReplayPrepared = false;
    m_dxfAssociativeReplayInspected = false;
    if (version != DRW::AC1024 || version != cData->sourceVersion
        || !hasCompleteDxfAssociativeCarrierPairs(*cData))
        return reject("same-version AC1024 typed/raw identity");
    try {
        std::size_t retainedBytes = 0u;
        m_dxfAssociativeReplaySources.reserve(
            cData->associativeObjects.size());
        for (std::size_t index = 0u;
             index < cData->associativeObjects.size(); ++index) {
            const DRW_AssociativeObject& model =
                cData->associativeObjects[index];
            const DRW_RawDxfObject& raw =
                cData->rawAssociativeObjects[index];
            if (!associativeDxfReplayModelEqual(model, model))
                return reject("unsupported associative typed profile");
            std::size_t typedBytes = 0u;
            std::size_t rawBytes = 0u;
            if (!estimateAssociativeTypedBytes(model, typedBytes)
                || !estimateRawDxfObjectListNodeBytes(raw, rawBytes)
                || typedBytes > kMaxAssociativeDxfRetainedBytes
                    - retainedBytes
                || rawBytes > kMaxAssociativeDxfRetainedBytes
                    - retainedBytes - typedBytes)
                return reject("bounded associative typed/raw source snapshot");
            retainedBytes += typedBytes + rawBytes;
            m_dxfAssociativeReplaySources.push_back(
                DxfAssociativeReplaySource{model, raw});
        }
        m_dxfAssociativeReplayOwner = cData;
        m_dxfAssociativeReplayGeneration = cData->importGeneration;
        m_dxfAssociativeReplayVersion = version;
        m_dxfAssociativeReplayPreparedRecords =
            m_dxfAssociativeReplaySources.size();
        m_dxfAssociativeReplayPrepared = true;
        return true;
    } catch (...) {
        m_dxfAssociativeReplaySources.clear();
        m_dxfAssociativeReplayOwner = nullptr;
        m_dxfAssociativeReplayGeneration = 0u;
        m_dxfAssociativeReplayVersion = DRW::UNKNOWNV;
        m_dxfAssociativeReplayPreparedRecords = 0u;
        m_dxfAssociativeReplayPrepared = false;
        return reject("bounded source snapshot allocation");
    }
}

bool dx_iface::hasUnchangedDxfAssociativeReplaySources() const noexcept {
    if (!m_dxfAssociativeReplayPrepared)
        return m_dxfAssociativeReplaySources.empty();
    if (cData == nullptr || cData != m_dxfAssociativeReplayOwner
        || cData->sourceFormat != dx_source_format::DXF
        || cData->importGeneration != m_dxfAssociativeReplayGeneration
        || cData->sourceVersion != m_dxfAssociativeReplayVersion
        || cData->associativeObjects.size()
            != m_dxfAssociativeReplaySources.size()
        || cData->rawAssociativeObjects.size()
            != m_dxfAssociativeReplaySources.size())
        return false;
    for (std::size_t index = 0u;
         index < m_dxfAssociativeReplaySources.size(); ++index) {
        const DxfAssociativeReplaySource& source =
            m_dxfAssociativeReplaySources[index];
        if (!associativeDxfReplayModelEqual(
                source.model, cData->associativeObjects[index])
            || !retainedRawDxfObjectsEqual(
                source.raw, cData->rawAssociativeObjects[index]))
            return false;
    }
    return true;
}

bool dx_iface::inspectDxfDynamicBlockReplay(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dxfDynamicReplayInspected = false;
    if (!m_dxfDynamicReplayPrepared)
        return true;
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "DXF dynamic-block replay output rejected: "
                      << reason << '\n';
        return false;
    };
    if (dxfW == nullptr || cData == nullptr
        || view.version != m_dxfDynamicReplayVersion
        || !hasUnchangedDxfDynamicBlockReplaySources())
        return reject("source snapshot/version");
    try {
        std::unordered_map<std::uint32_t,
            const DxfDynamicBlockReplaySource*> expected;
        expected.reserve(m_dxfDynamicBlockReplaySources.size());
        for (const DxfDynamicBlockReplaySource& source :
             m_dxfDynamicBlockReplaySources)
            if (!expected.emplace(source.raw.handle, &source).second)
                return reject("duplicate source identity");
        std::unordered_set<std::uint32_t> seen;
        seen.reserve(expected.size());
        std::string_view selectedName;
        const auto mapHandle = [this](std::uint32_t source,
                                      std::uint32_t& emitted) {
            emitted = source == 0u || source == DRW::NoHandle
                ? source : dxfW->remapHandle(source);
            if (emitted == 0u || emitted == DRW::NoHandle)
                return source == emitted;
            return dxfW->dxfWriteRecordHandleCount(emitted) == 1u;
        };
        const auto inspectRecord = [&](const dx_standard_output::Shape& shape,
                                       std::string_view body) {
            const auto found = expected.find(shape.handle);
            if (found == expected.end()
                || found->second->raw.name != selectedName
                || !seen.insert(shape.handle).second
                || !dx_standard_output::rawScalarTransportEqual(
                    found->second->raw.groups, body, view, mapHandle,
                    false, DRW::kMaxDxfBinaryPayloadBytes, false,
                    dx_standard_output::RawHandleTransport::ObjectScopes))
                return false;
            return true;
        };
        if (!dx_standard_output::inspectSelected(view,
                [&selectedName](std::string_view name, std::uint32_t) {
                    selectedName = name;
                    const UTF8STRING recordName(name.data(), name.size());
                    return DRW_DynamicBlockObject::isDynamicBlockRecName(
                        recordName);
                }, inspectRecord)
            || seen.size() != expected.size())
            return reject("exact staged dynamic bodies and references");
        m_dxfDynamicReplayInspected = true;
        return true;
    } catch (...) {
        return reject("bounded staged inspection");
    }
}

bool dx_iface::inspectDxfAssociativeReplay(
        const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept {
    m_dxfAssociativeReplayInspected = false;
    if (!m_dxfAssociativeReplayPrepared)
        return true;
    const auto reject = [debug](const char* reason) {
        if (debug)
            std::cerr << "DXF associative replay output rejected: "
                      << reason << '\n';
        return false;
    };
    if (dxfW == nullptr || cData == nullptr)
        return reject("writer/context");
    if (view.version != m_dxfAssociativeReplayVersion)
        return reject("target version");
    if (!hasUnchangedDxfAssociativeReplaySources()) {
        if (cData != m_dxfAssociativeReplayOwner
            || cData->sourceFormat != dx_source_format::DXF
            || cData->importGeneration != m_dxfAssociativeReplayGeneration
            || cData->sourceVersion != m_dxfAssociativeReplayVersion
            || cData->associativeObjects.size()
                != m_dxfAssociativeReplaySources.size()
            || cData->rawAssociativeObjects.size()
                != m_dxfAssociativeReplaySources.size())
            return reject("source import identity/cardinality");
        for (std::size_t index = 0u;
             index < m_dxfAssociativeReplaySources.size(); ++index) {
            const DxfAssociativeReplaySource& source =
                m_dxfAssociativeReplaySources[index];
            if (!associativeDxfReplayModelEqual(
                    source.model, cData->associativeObjects[index])) {
                const DRW_AssociativeObject& actual =
                    cData->associativeObjects[index];
                if (debug)
                    std::cerr << "DXF associative replay changed typed record: "
                              << actual.m_recordName << " handle="
                              << actual.handle << '\n';
                return reject("typed source record changed");
            }
            if (!retainedRawDxfObjectsEqual(
                    source.raw, cData->rawAssociativeObjects[index]))
                return reject("raw source record changed");
        }
        return reject("source snapshot state");
    }
    try {
        std::unordered_map<std::uint32_t,
            const DxfAssociativeReplaySource*> expected;
        expected.reserve(m_dxfAssociativeReplaySources.size());
        for (const DxfAssociativeReplaySource& source :
             m_dxfAssociativeReplaySources)
            if (!expected.emplace(source.raw.handle, &source).second)
                return reject("duplicate source identity");
        std::unordered_set<std::uint32_t> seen;
        seen.reserve(expected.size());
        std::string_view selectedName;
        const auto mapHandle = [this](std::uint32_t source,
                                      std::uint32_t& emitted) {
            emitted = source == 0u || source == DRW::NoHandle
                ? source : dxfW->remapHandle(source);
            if (emitted == 0u || emitted == DRW::NoHandle)
                return source == emitted;
            return dxfW->dxfWriteRecordHandleCount(emitted) == 1u;
        };
        const auto inspectRecord = [&](const dx_standard_output::Shape& shape,
                                       std::string_view body) {
            const auto found = expected.find(shape.handle);
            if (found == expected.end()
                || found->second->raw.name != selectedName
                || !seen.insert(shape.handle).second
                || !dx_standard_output::rawScalarTransportEqual(
                    found->second->raw.groups, body, view, mapHandle,
                    false, DRW::kMaxDxfBinaryPayloadBytes, false,
                    dx_standard_output::RawHandleTransport::ObjectScopes))
                return false;
            return true;
        };
        if (!dx_standard_output::inspectSelected(view,
                [&selectedName](std::string_view name, std::uint32_t) {
                    selectedName = name;
                    return isDxfDynamicReplayAssociativeName(name);
                }, inspectRecord)
            || seen.size() != expected.size())
            return reject("exact staged associative bodies and references");
        m_dxfAssociativeReplayInspected = true;
        return true;
    } catch (...) {
        return reject("bounded staged inspection");
    }
}

bool dx_iface::prepareDwgDynamicBlockOutputSources(bool debug) noexcept {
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
    if (cData == nullptr || dxfW == nullptr
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024
        || !cData->dwgReadOutcome.attempted
        || cData->importGeneration == 0u
        || cData->dynamicBlockObjects.empty())
        return true;
    if (!hasCompleteAc1024TitleBlockVisibilityProfile(*cData))
        return prepareDwgDynamicBlockOutputGraphSet(debug);
    const auto reject = [debug](const char* stage) {
        if (debug)
            std::cerr << "dynamic-block output source preparation rejected: "
                      << stage << '\n';
        return false;
    };

    try {
        const DRW_Dictionary* owner = nullptr;
        std::size_t ownerCount = 0u;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (!hasAc1024TitleBlockVisibilityOwnerGraph(
                    *cData, dictionary.handle))
                continue;
            owner = &dictionary;
            ++ownerCount;
        }
        if (ownerCount != 1u || owner == nullptr)
            return reject("unique enhanced-block owner DICTIONARY");

        const DRW_EvaluationGraph* graph = nullptr;
        std::size_t graphCount = 0u;
        for (const DRW_EvaluationGraph& candidate : cData->evaluationGraphs) {
            if (candidate.handle != owner->m_entries[0].m_handle)
                continue;
            graph = &candidate;
            ++graphCount;
        }
        if (graphCount != 1u || graph == nullptr)
            return reject("unique EvaluationGraph target");

        const DRW_Block_Record* block = nullptr;
        std::size_t blockCount = 0u;
        for (const DRW_Block_Record& candidate : cData->blockRecords) {
            if (candidate.handle != owner->parentHandle)
                continue;
            block = &candidate;
            ++blockCount;
        }
        const dx_ifaceBlock* definition = nullptr;
        std::size_t definitionCount = 0u;
        for (const dx_ifaceBlock* candidate : cData->blocks) {
            if (candidate == nullptr || block == nullptr
                || candidate->parentHandle != block->handle
                || candidate->name != block->name)
                continue;
            definition = candidate;
            ++definitionCount;
        }
        if (blockCount != 1u || block == nullptr || definitionCount != 1u
            || definition == nullptr)
            return reject("unique owning BLOCK_RECORD and block definition");

        std::map<std::uint32_t, const DRW_DynamicBlockObject*> objects;
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects) {
            if (!objects.emplace(object.handle, &object).second)
                return reject("unique dynamic-block object identities");
        }
        std::set<std::uint32_t> expectedHandles;
        expectedHandles.insert(graph->handle);
        for (const DRW_EvaluationGraphNode& node : graph->m_nodes)
            if (!expectedHandles.insert(node.m_expressionHandle).second)
                return reject("unique EvaluationGraph expression identities");
        if (!expectedHandles.insert(owner->m_entries[2].m_handle).second
            || expectedHandles.size() != 6u)
            return reject("six selected graph/object handles");

        for (const std::uint32_t handle : expectedHandles) {
            const dx_data::StandardDwgFrameKey key{
                cData->importGeneration, handle};
            if (cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u)
                return true; // Keep partial export available; strict gate refuses.
        }
        const auto identityCount = [this](std::uint32_t handle) {
            return cData->m_opaqueDwgSourceFrameIdentities.count(
                {cData->importGeneration, handle});
        };

        DRW_UnsupportedObject graphFrame;
        std::size_t graphFrameCount = 0u;
        for (const DRW_UnsupportedObject& candidate :
             cData->acdsHistoryDwgFrames) {
            if (candidate.m_handle != graph->handle)
                continue;
            graphFrame = candidate;
            ++graphFrameCount;
        }
        if (graphFrameCount != 1u
            || graphFrame.m_objectType
                != kAc1024TitleBlockEvaluationGraphObjectType
            || graphFrame.m_version != DRW::AC1024
            || graphFrame.m_recordName != "ACAD_EVALUATION_GRAPH"
            || graphFrame.m_className != "AcDbEvalGraph"
            || graphFrame.m_handle != graph->handle
            || graphFrame.m_parentHandle != graph->parentHandle
            || !graphFrame.m_isCustomClass
            || graphFrame.m_isEntity
            || graphFrame.m_rawBytes.size() != graphFrame.m_objectSize
            || graphFrame.m_bodyBitSize
                > static_cast<std::uint64_t>(graphFrame.m_objectSize) * 8u)
            return reject("retained EvaluationGraph ACDS-history source frame");
        m_dwgDynamicBlockSourceFrameSnapshots.emplace(
            graphFrame.m_handle, graphFrame);

        std::map<std::uint32_t, const DRW_DynamicBlockObject*> selected;
        for (const std::uint32_t handle : graph->m_nodes.empty()
                 ? std::vector<std::uint32_t>{}
                 : std::vector<std::uint32_t>{
                       graph->m_nodes[0].m_expressionHandle,
                       graph->m_nodes[1].m_expressionHandle,
                       graph->m_nodes[2].m_expressionHandle,
                       graph->m_nodes[3].m_expressionHandle,
                       owner->m_entries[2].m_handle}) {
            const auto object = objects.find(handle);
            if (object == objects.end()
                || !selected.emplace(handle, object->second).second)
                return reject("unique graph-node object binding");
        }
        if (selected.size() != 5u)
            return reject("five graph-node object records");

        for (const auto& item : selected) {
            const DRW_DynamicBlockObject& object = *item.second;
            int expectedType = 0;
            switch (object.m_kind) {
            case DRW_DynamicBlockObject::Kind::VisibilityParameter:
                expectedType = 513;
                break;
            case DRW_DynamicBlockObject::Kind::Grip:
                expectedType = 514;
                break;
            case DRW_DynamicBlockObject::Kind::GripLocationComponent:
                expectedType = 515;
                break;
            case DRW_DynamicBlockObject::Kind::PurgePreventer:
                expectedType = 519;
                break;
            default:
                return reject("admitted dynamic-block object kind");
            }
            const dx_data::StandardDwgFrameKey key{
                cData->importGeneration, object.handle};
            const auto frame = cData->m_opaqueDwgSourceFrames.find(key);
            if (identityCount(object.handle) != 1u
                || frame == cData->m_opaqueDwgSourceFrames.end()
                || frame->second.m_handle != object.handle
                || frame->second.m_objectType != expectedType
                || frame->second.m_version != DRW::AC1024
                || frame->second.m_recordName != object.m_recordName
                || frame->second.m_parentHandle != object.parentHandle
                || !frame->second.m_isCustomClass
                || frame->second.m_isEntity
                || frame->second.m_rawBytes.size()
                    != frame->second.m_objectSize
                || frame->second.m_bodyBitSize
                    > static_cast<std::uint64_t>(
                           frame->second.m_objectSize) * 8u)
                return reject("retained dynamic-block object source frame");
            if (!m_dwgDynamicBlockSourceFrameSnapshots.emplace(
                    object.handle, frame->second).second)
                return false;

            DwgDynamicBlockOutputSource output;
            output.recordName = object.m_recordName;
            output.ownerHandle = object.parentHandle;
            if (!makeDwgDynamicOutputGroups(object, *dxfW, output.groups)
                || !m_dwgDynamicBlockOutputSources.emplace(
                    object.handle, std::move(output)).second)
                return reject("dynamic-block object output field projection");
        }

        DwgDynamicBlockOutputSource graphOutput;
        graphOutput.recordName = "ACAD_EVALUATION_GRAPH";
        graphOutput.ownerHandle = graph->parentHandle;
        if (!makeDwgDynamicOutputGroups(*graph, *dxfW, graphOutput.groups)
            || !m_dwgDynamicBlockOutputSources.emplace(
                    graph->handle, std::move(graphOutput)).second)
            return reject("EvaluationGraph output field projection");

        const DRW_DynamicBlockObject* visibility = nullptr;
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects) {
            if (object.handle == graph->m_nodes[0].m_expressionHandle
                && object.m_kind
                    == DRW_DynamicBlockObject::Kind::VisibilityParameter) {
                visibility = &object;
                break;
            }
        }
        if (visibility == nullptr || visibility->m_blockHandles.size() != 117u)
            return reject("117 source visibility targets");
        m_dwgDynamicBlockEntityOutputSources.reserve(
            visibility->m_blockHandles.size());
        std::unordered_set<std::uint32_t> entityHandles;
        entityHandles.reserve(visibility->m_blockHandles.size());
        for (const std::uint32_t handle : visibility->m_blockHandles) {
            if (!entityHandles.insert(handle).second)
                return reject("unique visibility target handles");
            const DRW_Entity* entity = nullptr;
            std::size_t matches = 0u;
            for (const DRW_Entity* candidate : definition->ent) {
                if (candidate == nullptr)
                    return false;
                if (candidate->handle != handle)
                    continue;
                entity = candidate;
                ++matches;
            }
            const char* recordName = entity == nullptr
                ? nullptr : commonReferenceRecordName(*entity);
            if (matches != 1u || entity == nullptr || recordName == nullptr)
                return reject("unique emitted visibility target entity identity");
            m_dwgDynamicBlockEntityOutputSources.push_back(
                {handle, block->handle, recordName});
        }

        m_dwgDynamicBlockOutputSourceOwner = cData;
        m_dwgDynamicBlockOutputGeneration = cData->importGeneration;
        m_dwgDynamicBlockOutputDictionary = owner->handle;
        m_dwgDynamicBlockOutputBlock = block->handle;
        m_dwgDynamicBlockOutputPrepared = true;
        if (!hasUnchangedDwgDynamicBlockOutputSources()) {
            return reject("immutable physical source snapshot closure");
        }
        return true;
    } catch (...) {
        m_dwgDynamicBlockOutputSources.clear();
        m_dwgDynamicAssociativeDependencies.clear();
        m_dwgDynamicAssociativeGroups.clear();
        m_dwgDynamicAssociativeOutputProofs.clear();
        m_dwgDynamicBlockSourceFrameSnapshots.clear();
        m_dwgDynamicBlockEntityOutputSources.clear();
        m_dwgDynamicBlockOutputSourceOwner = nullptr;
        m_dwgDynamicBlockOutputGeneration = 0u;
        m_dwgDynamicBlockOutputDictionary = 0u;
        m_dwgDynamicBlockOutputBlock = 0u;
        m_dwgDynamicBlockOutputPrepared = false;
        m_dwgDynamicBlockOutputInspected = false;
        return reject("allocation or source-projection exception");
    }
}

bool dx_iface::indexDwgDynamicGraphIdentities(
        std::unordered_map<std::uint32_t,std::uint32_t>& roleCounts,
        std::unordered_map<std::uint32_t,const DRW_Entity*>& entities,
        std::unordered_map<std::uint32_t,std::uint32_t>& entityOwners,
        bool debug) {
    const auto reject = [debug](const char* stage) {
        if (debug)
            std::cerr << "dynamic-block graph-set preparation rejected: "
                      << stage << '\n';
        return false;
    };
    const auto addRole = [&roleCounts](std::uint32_t handle) {
        if (handle == 0u || handle == DRW::NoHandle)
            return false;
        return ++roleCounts[handle] == 1u;
    };
    const auto addEntities = [&entities, &entityOwners, &addRole](
            const std::list<DRW_Entity*>& records,
            std::uint32_t ownerBlock) {
        for (const DRW_Entity* entity : records) {
            if (entity == nullptr || !addRole(entity->handle)
                || !entities.emplace(entity->handle, entity).second
                || !entityOwners.emplace(
                    entity->handle, ownerBlock).second)
                return false;
        }
        return true;
    };
    for (const DRW_DynamicBlockObject& object :
         cData->dynamicBlockObjects)
        if (!addRole(object.handle))
            return reject("unique dynamic-block source identities");
    for (const DRW_EvaluationGraph& graph : cData->evaluationGraphs)
        if (!addRole(graph.handle))
            return reject("unique EvaluationGraph source identities");
    for (const DRW_Dictionary& dictionary : cData->dictionaries)
        if (!addRole(dictionary.handle))
            return reject("unique dictionary source identities");
    for (const DRW_Block_Record& block : cData->blockRecords)
        if (!addRole(block.handle))
            return reject("unique BLOCK_RECORD source identities");
    for (const DRW_AssociativeObject& object :
         cData->dwgAssociativeObjects)
        if (!addRole(object.handle))
            return reject("unique associative source identities");
    for (const DRW_AppId& appId : cData->appIds)
        if (!addRole(appId.handle))
            return reject("unique APPID source identities");
    for (const DRW_Layer& layer : cData->layers)
        if (!addRole(layer.handle))
            return reject("unique LAYER source identities");
    if (cData->mBlock != nullptr
        && !addEntities(cData->mBlock->ent,
                        cData->mBlock->parentHandle))
        return reject("unique model-space entity identities");
    for (const dx_ifaceBlock* block : cData->blocks)
        if (block == nullptr
            || !addEntities(block->ent, block->parentHandle))
            return reject("unique block-definition entity identities");

    return true;
}

bool dx_iface::prepareDwgDynamicBlockOutputGraphSet(bool debug) noexcept {
    const auto reject = [debug](const char* stage) {
        if (debug)
            std::cerr << "dynamic-block graph-set preparation rejected: "
                      << stage << '\n';
        return false;
    };
    if (cData == nullptr || dxfW == nullptr
        || !hasCompleteAc1024DynamicBlockGraphSet(*cData, debug))
        return reject("complete AC1024 dynamic-block graph set");
    try {
        std::unordered_map<std::uint32_t, std::uint32_t> roleCounts;
        std::unordered_map<std::uint32_t, const DRW_Entity*> entities;
        std::unordered_map<std::uint32_t, std::uint32_t> entityOwners;
        if (!indexDwgDynamicGraphIdentities(
                roleCounts, entities, entityOwners, debug))
            return false;

        const auto findEntry = [](const DRW_Dictionary& dictionary,
                                  std::string_view key)
                -> const DRW_Dictionary::Entry* {
            const auto found = std::find_if(
                dictionary.m_entries.begin(), dictionary.m_entries.end(),
                [key](const DRW_Dictionary::Entry& entry) {
                    return layoutSymbolKey(entry.m_name) == key;
                });
            return found == dictionary.m_entries.end() ? nullptr : &*found;
        };

        std::size_t roots = 0u;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            const DRW_Dictionary::Entry* graphEntry =
                findEntry(dictionary, "ACAD_ENHANCEDBLOCK");
            if (graphEntry == nullptr)
                continue;
            if (!hasAc1024DynamicBlockOwnerDictionary(
                    *cData, dictionary.handle))
                return reject("validated dynamic-block owner dictionary");
            const DRW_Block_Record* block = nullptr;
            std::size_t blockMatches = 0u;
            for (const DRW_Block_Record& candidate : cData->blockRecords) {
                if (candidate.handle != dictionary.parentHandle)
                    continue;
                block = &candidate;
                ++blockMatches;
            }
            const DRW_EvaluationGraph* graph = nullptr;
            std::size_t graphMatches = 0u;
            for (const DRW_EvaluationGraph& candidate :
                 cData->evaluationGraphs) {
                if (candidate.handle != graphEntry->m_handle)
                    continue;
                graph = &candidate;
                ++graphMatches;
            }
            const DRW_Dictionary::Entry* sortEntry =
                findEntry(dictionary, "ACAD_SORTENTS");
            const DRW_Dictionary::Entry* purgeEntry =
                findEntry(dictionary,
                    "ACDBDYNAMICBLOCKROUNDTRIPPURGEPREVENTER");
            const DRW_Dictionary::Entry* networkEntry =
                findEntry(dictionary, "ACAD_ASSOCNETWORK");
            if (blockMatches != 1u || block == nullptr || graphMatches != 1u
                || graph == nullptr || purgeEntry == nullptr
                || (sortEntry == nullptr && networkEntry == nullptr))
                return reject("unique root graph, block and dictionary entries");

            DwgDynamicBlockOwnerOutputSource route;
            route.blockHandle = block->handle;
            route.graphHandle = graph->handle;
            route.sortEntsHandle = sortEntry == nullptr
                ? 0u : sortEntry->m_handle;
            route.purgeHandle = purgeEntry->m_handle;
            route.blockName = block->name;
            if (networkEntry != nullptr) {
                const DRW_Dictionary* nested = nullptr;
                std::size_t nestedMatches = 0u;
                for (const DRW_Dictionary& candidate : cData->dictionaries) {
                    if (candidate.handle != networkEntry->m_handle)
                        continue;
                    nested = &candidate;
                    ++nestedMatches;
                }
                if (nestedMatches != 1u || nested == nullptr
                    || nested->parentHandle != dictionary.handle
                    || nested->m_entries.size() != 1u
                    || layoutSymbolKey(nested->m_entries.front().m_name)
                        != "ACAD_ASSOCNETWORK")
                    return reject("nested associative-network dictionary route");
                route.nestedNetworkDictionaryHandle = nested->handle;
                if (!m_dwgDynamicBlockOutputDictionaries.emplace(
                        nested->handle, nested->parentHandle).second)
                    return reject("unique nested dictionary identity");
            }
            if (!m_dwgDynamicBlockOutputOwners.emplace(
                    dictionary.handle, route).second
                || !m_dwgDynamicBlockOutputDictionaries.emplace(
                    dictionary.handle, block->handle).second
                || !m_dwgDynamicBlockOutputBlocks.emplace(
                    block->handle, block->name).second)
                return reject("unique root dictionary/block routes");
            ++roots;
        }
        if (roots != cData->evaluationGraphs.size()
            || roots != m_dwgDynamicBlockOutputOwners.size()
            || roots == 0u)
            return reject("one validated owner route per EvaluationGraph");

        std::map<std::uint32_t, const DRW_DynamicBlockObject*> objects;
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects)
            if (!objects.emplace(object.handle, &object).second)
                return reject("unique dynamic-block object map");

        // Freeze the dynamic-parameter associative callbacks alongside the
        // dynamic objects they connect. The dimension-dependency proof below
        // intentionally covers only dimension bodies; these parameter bodies
        // use BLOCKPARAMDEPENDENCYBODY and need their own role bindings.
        std::unordered_map<std::uint32_t,
                           const DRW_AssociativeObject*> associative;
        associative.reserve(cData->dwgAssociativeObjects.size());
        for (const DRW_AssociativeObject& object :
             cData->dwgAssociativeObjects)
            if (!associative.emplace(object.handle, &object).second)
                return reject("unique dynamic associative object map");
        std::unordered_set<std::uint32_t> dynamicBodyHandles;
        for (const DRW_AssociativeObject& dependency :
             cData->dwgAssociativeObjects) {
            if (!asciiIdentifierEquals(dependency.m_recordName,
                                       "ACDBASSOCDEPENDENCY"))
                continue;
            const auto body = objects.find(
                dependency.m_dependencyBodyHandle);
            if (body == objects.end()
                || body->second->m_kind
                    != DRW_DynamicBlockObject::Kind::ParameterDependencyBody)
                continue;
            const auto parameter = objects.find(
                dependency.m_dependencyHandle);
            if (dependency.parentHandle == 0u
                || dependency.parentHandle >
                    (std::numeric_limits<std::uint32_t>::max)())
                return reject("dynamic dependency owning group handle range");
            const auto owner = associative.find(
                static_cast<std::uint32_t>(dependency.parentHandle));
            const DRW_DynamicBlockObject& bodySource = *body->second;
            const bool parameterProfile = parameter != objects.end()
                && parameter->second->m_bodyFullyDecoded
                && parameter->second->m_evalExprParsed
                && parameter->second->m_elementParsed
                && (parameter->second->m_kind
                        == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                    || parameter->second->m_kind
                        == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter);
            const bool bodyProfile = bodySource.m_recordName
                    == "BLOCKPARAMDEPENDENCYBODY"
                && bodySource.m_bodyFullyDecoded
                && bodySource.parentHandle == dependency.handle
                && bodySource.m_adbVersion == 1
                && bodySource.m_dimensionBaseVersion == 1
                && bodySource.m_classVersion == 0
                && !bodySource.m_dependencyName.empty()
                && bodySource.xDictHandle == 0u
                && bodySource.appData.empty()
                && bodySource.extData.empty()
                && bodySource.reactorHandles.empty();
            if (!parameterProfile || !bodyProfile
                || dependency.tType != DRW::ASSOCIATIVEOBJECT
                || !dependency.m_dependencyFieldsParsed
                || !dependency.m_dependencyWireComplete
                || dependency.m_classVersion != 1u
                || dependency.m_status != 0
                || dependency.m_dependencyOrder != 0
                || dependency.m_dependencyIsRead
                || !dependency.m_dependencyIsWrite
                || dependency.m_dependencyIsAttachedToObject
                || !dependency.m_dependencyIsDelegatingToOwningAction
                || dependency.m_dependencyNamePresent
                || !dependency.m_dependencyName.empty()
                || dependency.xDictHandle != 0u
                || !dependency.appData.empty()
                || !dependency.extData.empty()
                || !dependency.reactorHandles.empty()
                || owner == associative.end()
                || !asciiIdentifierEquals(owner->second->m_recordName,
                    "ACDBASSOC2DCONSTRAINTGROUP")
                || !owner->second->m_constraintGroupBodyParsed
                || !owner->second->m_constraintActionsParsed
                || std::count(owner->second->m_constraintActions.begin(),
                    owner->second->m_constraintActions.end(),
                    dependency.handle) != 1
                || !dynamicBodyHandles.insert(
                    dependency.m_dependencyBodyHandle).second)
                return reject("dynamic parameter dependency/body/group profile");

            const auto groupInsert = m_dwgDynamicAssociativeGroups.emplace(
                owner->first, *owner->second);
            if (!groupInsert.second
                && !associativeConstraintGroupSourceModelEqual(
                    groupInsert.first->second, *owner->second))
                return reject("consistent dynamic dependency constraint-group source");
            DwgDynamicAssociativeDependencySource source;
            source.dependency = dependency;
            source.constraintGroup = *owner->second;
            source.dependencyBodyHandle = bodySource.handle;
            source.parameterHandle = parameter->second->handle;
            if (!m_dwgDynamicAssociativeDependencies.emplace(
                    dependency.handle, std::move(source)).second)
                return reject("unique dynamic dependency source identity");
        }
        if (m_dwgDynamicAssociativeDependencies.empty()
            != m_dwgDynamicAssociativeGroups.empty())
            return reject("complete dynamic dependency/group source set");

        for (const auto& root : m_dwgDynamicBlockOutputOwners) {
            const auto graph = std::find_if(
                cData->evaluationGraphs.begin(), cData->evaluationGraphs.end(),
                [&root](const DRW_EvaluationGraph& candidate) {
                    return candidate.handle == root.second.graphHandle;
                });
            if (graph == cData->evaluationGraphs.end())
                return reject("root EvaluationGraph snapshot");
            DRW_UnsupportedObject graphFrame;
            std::size_t graphFrameMatches = 0u;
            for (const DRW_UnsupportedObject& candidate :
                 cData->acdsHistoryDwgFrames) {
                if (candidate.m_handle != graph->handle)
                    continue;
                graphFrame = candidate;
                ++graphFrameMatches;
            }
            if (graphFrameMatches != 1u || graphFrame.m_objectType == 0
                || graphFrame.m_version != DRW::AC1024
                || graphFrame.m_recordName != "ACAD_EVALUATION_GRAPH"
                || graphFrame.m_className != "AcDbEvalGraph"
                || graphFrame.m_handle != graph->handle
                || graphFrame.m_parentHandle != graph->parentHandle
                || !graphFrame.m_isCustomClass || graphFrame.m_isEntity
                || graphFrame.m_rawBytes.size() != graphFrame.m_objectSize
                || graphFrame.m_bodyBitSize
                    > static_cast<std::uint64_t>(graphFrame.m_objectSize) * 8u
                || cData->m_opaqueDwgSourceFrameIdentities.count(
                       {cData->importGeneration, graph->handle}) != 1u
                || !m_dwgDynamicBlockSourceFrameSnapshots.emplace(
                    graph->handle, graphFrame).second)
                return reject("retained physical EvaluationGraph source frame");
            DwgDynamicBlockOutputSource graphOutput;
            graphOutput.recordName = "ACAD_EVALUATION_GRAPH";
            graphOutput.ownerHandle = graph->parentHandle;
            if (!makeDwgDynamicOutputGroups(
                    *graph, *dxfW, graphOutput.groups)
                || !m_dwgDynamicBlockOutputSources.emplace(
                    graph->handle, std::move(graphOutput)).second)
                return reject("EvaluationGraph output-field projection");
        }

        std::unordered_set<std::uint32_t> referencedEntities;
        referencedEntities.reserve(cData->dynamicBlockObjects.size() * 4u);
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects) {
            if (object.m_kind
                    == DRW_DynamicBlockObject::Kind::VisibilityParameter) {
                const auto graphRoute = std::find_if(
                    m_dwgDynamicBlockOutputOwners.begin(),
                    m_dwgDynamicBlockOutputOwners.end(),
                    [&object](const auto& owner) {
                        return owner.second.graphHandle == object.parentHandle;
                    });
                if (graphRoute == m_dwgDynamicBlockOutputOwners.end())
                    return reject("visibility parameter graph owner route");
                const auto collectEntity = [&](std::uint32_t handle) {
                    if (handle == 0u || handle == DRW::NoHandle)
                        return false;
                    const auto entity = entities.find(handle);
                    const auto entityOwner = entityOwners.find(handle);
                    if (entity == entities.end()
                        || entityOwner == entityOwners.end()
                        || entityOwner->second != graphRoute->second.blockHandle)
                        return false;
                    referencedEntities.insert(handle);
                    return true;
                };
                for (const std::uint32_t handle : object.m_blockHandles)
                    if (!collectEntity(handle))
                        return reject("visibility flat block entity target");
                for (const auto& state : object.m_stateBlockHandles)
                    for (const std::uint32_t handle : state)
                        if (!collectEntity(handle))
                            return reject("visibility-state block entity target");
                for (const auto& state : object.m_stateParameterHandles)
                    for (const std::uint32_t handle : state) {
                        const auto target = objects.find(handle);
                        if (target == objects.end()
                            || target->second->parentHandle
                                != object.parentHandle)
                            return reject("visibility-state parameter target");
                    }
            }

            const dx_data::StandardDwgFrameKey key{
                cData->importGeneration, object.handle};
            const auto frame = cData->m_opaqueDwgSourceFrames.find(key);
            if (cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u
                || frame == cData->m_opaqueDwgSourceFrames.end()
                || frame->second.m_handle != object.handle
                || frame->second.m_recordName != object.m_recordName
                || frame->second.m_parentHandle != object.parentHandle
                || frame->second.m_version != DRW::AC1024
                || !frame->second.m_isCustomClass
                || frame->second.m_isEntity
                || frame->second.m_rawBytes.size()
                    != frame->second.m_objectSize
                || frame->second.m_bodyBitSize
                    > static_cast<std::uint64_t>(
                           frame->second.m_objectSize) * 8u
                || !m_dwgDynamicBlockSourceFrameSnapshots.emplace(
                    object.handle, frame->second).second)
                return reject("retained dynamic-block object source frame");
            DwgDynamicBlockOutputSource output;
            output.recordName = object.m_recordName;
            output.ownerHandle = object.parentHandle;
            std::string projectionFailure;
            const bool outputFieldsBuilt = makeDwgDynamicOutputGroups(
                object, *dxfW, output.groups, &projectionFailure);
            const bool outputSourceInserted = outputFieldsBuilt
                && m_dwgDynamicBlockOutputSources.emplace(
                    object.handle, std::move(output)).second;
            if (!outputSourceInserted) {
                if (debug)
                    std::cerr << "dynamic-block projection detail: record="
                              << object.m_recordName << " handle="
                              << object.handle << " kind="
                              << static_cast<unsigned>(object.m_kind)
                              << " body-decoded="
                              << (object.m_bodyFullyDecoded ? 1 : 0)
                              << " fields-built="
                              << (outputFieldsBuilt ? 1 : 0)
                              << " reason=" << projectionFailure << '\n';
                return reject("dynamic-block object output-field projection");
            }
        }
        for (const std::uint32_t handle : referencedEntities) {
            const auto entity = entities.find(handle);
            const auto owner = entityOwners.find(handle);
            if (entity == entities.end() || owner == entityOwners.end())
                return reject("unique visibility entity source");
            const char* recordName = commonReferenceRecordName(*entity->second);
            if (recordName == nullptr)
                return reject("visibility entity DXF identity");
            m_dwgDynamicBlockEntityOutputSources.push_back(
                {handle, owner->second, recordName});
        }

        m_dwgDynamicBlockOutputSourceOwner = cData;
        m_dwgDynamicBlockOutputGeneration = cData->importGeneration;
        m_dwgDynamicBlockOutputPrepared = true;
        m_dwgDynamicBlockOutputInspected = false;
        if (!hasUnchangedDwgDynamicBlockOutputGraphSet())
            return reject("immutable graph-set source snapshot closure");
        return true;
    } catch (...) {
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
        m_dwgDynamicBlockOutputPrepared = false;
        m_dwgDynamicBlockOutputInspected = false;
        return reject("graph-set source-projection exception");
    }
}

bool dx_iface::hasUnchangedDwgDynamicAssociativeSources() const noexcept {
    if (m_dwgDynamicAssociativeDependencies.empty())
        return m_dwgDynamicAssociativeGroups.empty()
            && m_dwgDynamicAssociativeOutputProofs.empty();
    if (cData == nullptr || dxfW == nullptr
        || cData != m_dwgDynamicBlockOutputSourceOwner
        || cData->importGeneration != m_dwgDynamicBlockOutputGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024)
        return false;
    try {
        std::unordered_map<std::uint32_t, const DRW_AssociativeObject*> objects;
        objects.reserve(cData->dwgAssociativeObjects.size());
        for (const DRW_AssociativeObject& object :
             cData->dwgAssociativeObjects)
            if (!objects.emplace(object.handle, &object).second)
                return false;
        std::unordered_map<std::uint32_t, const DRW_DynamicBlockObject*> dynamic;
        dynamic.reserve(cData->dynamicBlockObjects.size());
        for (const DRW_DynamicBlockObject& object :
             cData->dynamicBlockObjects)
            if (!dynamic.emplace(object.handle, &object).second)
                return false;

        std::size_t dynamicDependencyCount = 0u;
        std::unordered_set<std::uint32_t> groups;
        std::unordered_set<std::uint32_t> bodies;
        groups.reserve(m_dwgDynamicAssociativeGroups.size());
        bodies.reserve(m_dwgDynamicAssociativeDependencies.size());
        for (const DRW_AssociativeObject& dependency :
             cData->dwgAssociativeObjects) {
            if (!asciiIdentifierEquals(dependency.m_recordName,
                                       "ACDBASSOCDEPENDENCY"))
                continue;
            const auto body = dynamic.find(
                dependency.m_dependencyBodyHandle);
            if (body == dynamic.end()
                || body->second->m_kind
                    != DRW_DynamicBlockObject::Kind::ParameterDependencyBody)
                continue;
            ++dynamicDependencyCount;
            const auto snapshot = m_dwgDynamicAssociativeDependencies.find(
                dependency.handle);
            const auto parameter = dynamic.find(
                dependency.m_dependencyHandle);
            const auto group = objects.find(
                static_cast<std::uint32_t>(dependency.parentHandle));
            const auto groupSnapshot = m_dwgDynamicAssociativeGroups.find(
                group == objects.end() ? 0u : group->first);
            if (snapshot == m_dwgDynamicAssociativeDependencies.end()
                || parameter == dynamic.end() || group == objects.end()
                || groupSnapshot == m_dwgDynamicAssociativeGroups.end()
                || !associativeDimensionDependencySourceModelEqual(
                    snapshot->second.dependency, dependency)
                || !associativeConstraintGroupSourceModelEqual(
                    groupSnapshot->second, *group->second)
                || snapshot->second.dependencyBodyHandle
                    != dependency.m_dependencyBodyHandle
                || snapshot->second.parameterHandle
                    != dependency.m_dependencyHandle
                || body->second->parentHandle != dependency.handle
                || body->second->m_recordName != "BLOCKPARAMDEPENDENCYBODY"
                || !body->second->m_bodyFullyDecoded
                || (parameter->second->m_kind
                        != DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                    && parameter->second->m_kind
                        != DRW_DynamicBlockObject::Kind::VerticalConstraintParameter)
                || !parameter->second->m_bodyFullyDecoded
                || !parameter->second->m_evalExprParsed
                || !parameter->second->m_elementParsed
                || !asciiIdentifierEquals(group->second->m_recordName,
                    "ACDBASSOC2DCONSTRAINTGROUP")
                || std::count(group->second->m_constraintActions.begin(),
                    group->second->m_constraintActions.end(),
                    dependency.handle) != 1
                || !bodies.insert(body->first).second)
                return false;
            groups.insert(group->first);
            const auto bodyOutput = m_dwgDynamicBlockOutputSources.find(
                body->first);
            const auto parameterOutput = m_dwgDynamicBlockOutputSources.find(
                parameter->first);
            if (bodyOutput == m_dwgDynamicBlockOutputSources.end()
                || bodyOutput->second.recordName
                    != "BLOCKPARAMDEPENDENCYBODY"
                || parameterOutput == m_dwgDynamicBlockOutputSources.end()
                || parameterOutput->second.recordName
                    != parameter->second->m_recordName)
                return false;
            for (const std::uint32_t peerHandle : {
                    dependency.m_readDependencyHandle,
                    dependency.m_writeDependencyHandle,
                    dependency.m_dependencyNodeHandle}) {
                if (peerHandle == 0u)
                    continue;
                const auto peer = objects.find(peerHandle);
                if (peer == objects.end()
                    || !asciiIdentifierEquals(
                        peer->second->m_recordName,
                        "ACDBASSOCDEPENDENCY")
                    || peer->second->m_dependencyHandle
                        != dependency.m_dependencyHandle)
                    return false;
            }
        }
        if (dynamicDependencyCount
                != m_dwgDynamicAssociativeDependencies.size()
            || groups.size() != m_dwgDynamicAssociativeGroups.size()
            || bodies.size() != dynamicDependencyCount)
            return false;
        for (const auto& source : m_dwgDynamicAssociativeGroups) {
            const auto current = objects.find(source.first);
            if (current == objects.end()
                || !associativeConstraintGroupSourceModelEqual(
                    source.second, *current->second))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasUnchangedDwgDynamicBlockOutputSources() const noexcept {
    if (!m_dwgDynamicBlockOutputOwners.empty())
        return hasUnchangedDwgDynamicBlockOutputGraphSet();
    if (!m_dwgDynamicBlockOutputPrepared)
        return m_dwgDynamicBlockOutputSources.empty()
            && m_dwgDynamicBlockSourceFrameSnapshots.empty()
            && m_dwgDynamicBlockEntityOutputSources.empty()
            && m_dwgDynamicBlockOutputSourceOwner == nullptr
            && m_dwgDynamicBlockOutputGeneration == 0u
            && m_dwgDynamicBlockOutputDictionary == 0u
            && m_dwgDynamicBlockOutputBlock == 0u;
    if (cData == nullptr || cData != m_dwgDynamicBlockOutputSourceOwner
        || cData->importGeneration != m_dwgDynamicBlockOutputGeneration
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != DRW::AC1024
        || !cData->dwgReadOutcome.attempted
        || cData->acdsHistoryDwgFrameCaptureFailed
        || cData->dynamicBlockCaptureFailed
        || !hasCompleteAc1024TitleBlockVisibilityProfile(*cData)
        || m_dwgDynamicBlockOutputSources.size() != 6u
        || m_dwgDynamicBlockSourceFrameSnapshots.size() != 6u
        || m_dwgDynamicBlockEntityOutputSources.size() != 117u
        || m_dwgDynamicBlockOutputDictionary == 0u
        || m_dwgDynamicBlockOutputBlock == 0u)
        return false;
    try {
        const DRW_Dictionary* owner = nullptr;
        std::size_t ownerMatches = 0u;
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (dictionary.handle != m_dwgDynamicBlockOutputDictionary)
                continue;
            owner = &dictionary;
            ++ownerMatches;
        }
        if (ownerMatches != 1u || owner == nullptr
            || owner->parentHandle != m_dwgDynamicBlockOutputBlock
            || !hasAc1024TitleBlockVisibilityOwnerGraph(
                *cData, m_dwgDynamicBlockOutputDictionary))
            return false;
        const DRW_Block_Record* ownerBlock = nullptr;
        std::size_t ownerBlockMatches = 0u;
        for (const DRW_Block_Record& block : cData->blockRecords) {
            if (block.handle != m_dwgDynamicBlockOutputBlock)
                continue;
            ownerBlock = &block;
            ++ownerBlockMatches;
        }
        if (ownerBlockMatches != 1u || ownerBlock == nullptr
            || ownerBlock->name != "Title_Block-ARCH"
            || ownerBlock->xDictHandle != owner->handle)
            return false;
        const DRW_EvaluationGraph* graph = nullptr;
        std::size_t graphMatches = 0u;
        for (const DRW_EvaluationGraph& candidate : cData->evaluationGraphs) {
            if (candidate.handle != owner->m_entries[0].m_handle)
                continue;
            graph = &candidate;
            ++graphMatches;
        }
        if (graphMatches != 1u || graph == nullptr
            || graph->parentHandle != owner->handle)
            return false;
        std::set<std::uint32_t> sourceHandles;
        for (const auto& source : m_dwgDynamicBlockOutputSources) {
            if (source.first == 0u || source.first == DRW::NoHandle
                || source.second.recordName.empty()
                || source.second.ownerHandle == 0u
                || source.second.ownerHandle == DRW::NoHandle
                || !sourceHandles.insert(source.first).second
                || cData->m_opaqueDwgSourceFrameIdentities.count(
                       {cData->importGeneration, source.first}) != 1u)
                return false;
        }
        std::set<std::uint32_t> expectedHandles{graph->handle};
        for (const DRW_EvaluationGraphNode& node : graph->m_nodes)
            if (!expectedHandles.insert(node.m_expressionHandle).second)
                return false;
        if (!expectedHandles.insert(owner->m_entries[2].m_handle).second
            || expectedHandles != sourceHandles)
            return false;
        for (const auto& source : m_dwgDynamicBlockOutputSources) {
            if (source.first == graph->handle) {
                if (source.second.recordName != "ACAD_EVALUATION_GRAPH"
                    || source.second.ownerHandle != graph->parentHandle)
                    return false;
                continue;
            }
            const DRW_DynamicBlockObject* object = nullptr;
            std::size_t objectMatches = 0u;
            for (const DRW_DynamicBlockObject& candidate :
                 cData->dynamicBlockObjects) {
                if (candidate.handle != source.first)
                    continue;
                object = &candidate;
                ++objectMatches;
            }
            if (objectMatches != 1u || object == nullptr
                || object->m_recordName != source.second.recordName
                || object->parentHandle != source.second.ownerHandle)
                return false;
        }
        std::size_t genericDynamicFrames = 0u;
        for (const auto& item : cData->m_opaqueDwgSourceFrames) {
            if (item.first.first != cData->importGeneration)
                continue;
            const DRW_UnsupportedObject& frame = item.second;
            if (frame.m_objectType < 513 || frame.m_objectType > 519)
                continue;
            if (sourceHandles.count(frame.m_handle) != 1u)
                return false;
            ++genericDynamicFrames;
        }
        if (genericDynamicFrames != 5u)
            return false;

        for (const auto& snapshot : m_dwgDynamicBlockSourceFrameSnapshots) {
            const dx_data::StandardDwgFrameKey key{
                cData->importGeneration, snapshot.first};
            if (snapshot.first == 0u || snapshot.first == DRW::NoHandle
                || snapshot.second.m_handle != snapshot.first
                || cData->m_opaqueDwgSourceFrameIdentities.count(key) != 1u)
                return false;
            const DRW_UnsupportedObject* current = nullptr;
            std::size_t matches = 0u;
            if (snapshot.second.m_objectType
                == kAc1024TitleBlockEvaluationGraphObjectType) {
                for (const DRW_UnsupportedObject& frame :
                     cData->acdsHistoryDwgFrames) {
                    if (frame.m_handle != snapshot.first)
                        continue;
                    current = &frame;
                    ++matches;
                }
            } else {
                const auto frame = cData->m_opaqueDwgSourceFrames.find(key);
                if (frame != cData->m_opaqueDwgSourceFrames.end()) {
                    current = &frame->second;
                    matches = 1u;
                }
            }
            if (matches != 1u || current == nullptr
                || !sameOpaqueDwgSourceFrame(snapshot.second, *current))
                return false;
        }

        const DRW_DynamicBlockObject* visibility = nullptr;
        for (const DRW_DynamicBlockObject& object : cData->dynamicBlockObjects) {
            if (object.m_kind
                    != DRW_DynamicBlockObject::Kind::VisibilityParameter)
                continue;
            if (visibility != nullptr)
                return false;
            visibility = &object;
        }
        if (visibility == nullptr
            || visibility->m_blockHandles.size()
                != m_dwgDynamicBlockEntityOutputSources.size())
            return false;
        std::set<std::uint32_t> entityHandles;
        for (const DwgDynamicBlockEntityOutputSource& expected :
             m_dwgDynamicBlockEntityOutputSources) {
            if (expected.handle == 0u || expected.handle == DRW::NoHandle
                || expected.recordName.empty()
                || !entityHandles.insert(expected.handle).second
                || std::find(visibility->m_blockHandles.begin(),
                             visibility->m_blockHandles.end(), expected.handle)
                    == visibility->m_blockHandles.end())
                return false;
        }
        return entityHandles.size() == visibility->m_blockHandles.size();
    } catch (...) {
        return false;
    }
}
