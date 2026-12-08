namespace {

void completeAssociativeDwgImportReceipt(dx_data& data,
                                         bool success) noexcept {
    dx_associativeDwgImportReceipt& receipt = data.associativeDwgImport;
    receipt.sourceVersion = success
        ? data.sourceVersion : data.dwgReadOutcome.sourceVersion;
    receipt.typedRange.end = data.dwgAssociativeObjects.size();
    receipt.successful = success;
    receipt.captureComplete = false;
    receipt.captureFailed = receipt.captureFailed
        || data.dwgAssociativeCaptureFailed;
    if (!success || receipt.captureFailed || receipt.resourceLimitExceeded
        || receipt.generation != data.importGeneration
        || receipt.sourceVersion == DRW::UNKNOWNV
        || receipt.typedRange.end < receipt.typedRange.begin)
        return;
    const std::size_t retained =
        receipt.typedRange.end - receipt.typedRange.begin;
    if (retained != receipt.typedCallbacks)
        return;
    receipt.captureComplete = true;
    if (receipt.sourceVersion != DRW::AC1024)
        return;

    receipt.graphAuditAttempted = true;
    try {
        std::unordered_map<std::uint32_t, const DRW_AssociativeObject*> byHandle;
        std::unordered_map<std::uint32_t, std::size_t> dependencyBodyOwners;
        byHandle.reserve(retained);
        dependencyBodyOwners.reserve(retained);
        bool uniqueAssociativeHandles = true;
        const auto isRecord = [](const DRW_AssociativeObject& object,
                                 const char* fullName,
                                 const char* shortName) {
            return sameAsciiName(object.m_recordName, fullName)
                || sameAsciiName(object.m_recordName, shortName);
        };
        const auto hasCompletePrefix = [](
                const DRW_AssociativeObject& object,
                DRW_AssociativePrefixStatus::Kind kind) {
            return std::any_of(
                object.m_prefixStatuses.begin(), object.m_prefixStatuses.end(),
                [kind](const DRW_AssociativePrefixStatus& status) {
                    return status.m_kind == kind
                        && status.m_status
                            == DRW_AssociativePrefixStatus::ParseStatus::Complete;
                });
        };
        for (std::size_t index = receipt.typedRange.begin;
             index < receipt.typedRange.end; ++index) {
            const DRW_AssociativeObject& object =
                data.dwgAssociativeObjects[index];
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !byHandle.emplace(object.handle, &object).second)
                uniqueAssociativeHandles = false;
            if (isRecord(object, "ACDBASSOCDEPENDENCY", "ASSOCDEPENDENCY")
                && object.m_dependencyBodyHandle != 0u
                && object.m_dependencyBodyHandle != DRW::NoHandle)
                ++dependencyBodyOwners[object.m_dependencyBodyHandle];
            if (isRecord(object, "ACDBASSOCDIMDEPENDENCYBODY",
                         "ASSOCDIMDEPENDENCYBODY"))
                ++receipt.dimensionDependencyBodies;
        }
        if (!uniqueAssociativeHandles)
            return;

        const auto hasRecordSuffix = [](const std::string& recordName,
                                        const char* suffix) {
            const std::string suffixName(suffix);
            return recordName.size() >= suffixName.size()
                && sameAsciiName(
                    recordName.substr(recordName.size() - suffixName.size()),
                    suffixName);
        };
        const auto isAssociativeActionRecord =
            [&](const DRW_AssociativeObject& object) {
                return hasRecordSuffix(object.m_recordName, "ACTION")
                    || hasRecordSuffix(object.m_recordName, "NETWORK")
                    || hasRecordSuffix(object.m_recordName, "VARIABLE")
                    || hasRecordSuffix(object.m_recordName,
                                       "2DCONSTRAINTGROUP");
            };
        bool associativeActionEmptyReferenceProfileComplete = true;
        std::size_t associativeActionReferenceWork = 0u;
        for (std::size_t index = receipt.typedRange.begin;
             index < receipt.typedRange.end; ++index) {
            const DRW_AssociativeObject& action =
                data.dwgAssociativeObjects[index];
            if (!isAssociativeActionRecord(action))
                continue;
            ++receipt.associativeActionRecords;
            if (!hasCompletePrefix(
                    action, DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)) {
                associativeActionEmptyReferenceProfileComplete = false;
                continue;
            }
            if (action.m_actionBodyHandle != 0u) {
                if (associativeActionReferenceWork
                    >= kMaxAssociativeDwgActionReferences) {
                    receipt.associativeActionReferenceLimitExceeded = true;
                    associativeActionEmptyReferenceProfileComplete = false;
                } else {
                    ++associativeActionReferenceWork;
                    ++receipt.associativeActionBodyReferences;
                }
                associativeActionEmptyReferenceProfileComplete = false;
            }
            if (action.m_dependencies.size()
                > kMaxAssociativeDwgActionReferences
                    - associativeActionReferenceWork) {
                receipt.associativeActionReferenceLimitExceeded = true;
                associativeActionEmptyReferenceProfileComplete = false;
            } else {
                associativeActionReferenceWork +=
                    action.m_dependencies.size();
                receipt.associativeActionDependencyReferences +=
                    action.m_dependencies.size();
            }
            if (!action.m_dependencies.empty())
                associativeActionEmptyReferenceProfileComplete = false;
            if (action.m_classVersion > 1u) {
                if (action.m_ownedParamPrefixCount
                        != action.m_ownedParams.size()
                    || !action.m_valueParamsParsed
                    || action.m_valueParamCount != 0u)
                    associativeActionEmptyReferenceProfileComplete = false;
            } else if (!action.m_ownedParams.empty()
                       || action.m_valueParamsParsed
                       || action.m_valueParamCount != 0u) {
                associativeActionEmptyReferenceProfileComplete = false;
            }
            if (action.m_ownedParams.size()
                > kMaxAssociativeDwgActionReferences
                    - associativeActionReferenceWork) {
                receipt.associativeActionReferenceLimitExceeded = true;
                associativeActionEmptyReferenceProfileComplete = false;
            } else {
                associativeActionReferenceWork += action.m_ownedParams.size();
                receipt.associativeActionOwnedParamReferences +=
                    action.m_ownedParams.size();
            }
            if (!action.m_ownedParams.empty())
                associativeActionEmptyReferenceProfileComplete = false;
        }
        receipt.associativeActionEmptyReferenceProfileComplete =
            receipt.associativeActionRecords > 0u
            && associativeActionEmptyReferenceProfileComplete
            && !receipt.associativeActionReferenceLimitExceeded
            && receipt.associativeActionBodyReferences == 0u
            && receipt.associativeActionDependencyReferences == 0u
            && receipt.associativeActionOwnedParamReferences == 0u;

        DwgAssociativeObjectMap networksByHandle;
        DwgAssociativeBlockRecordMap blockRecordsByHandle;
        bool blockRecordHandlesUnique = false;
        bool blockRecordControlMembershipComplete = false;
        auditAssociativeDwgNetworkClosure(
            data, receipt, retained, byHandle, networksByHandle,
            blockRecordsByHandle, blockRecordHandlesUnique,
            blockRecordControlMembershipComplete);

        std::unordered_map<std::uint32_t, DwgAssociativeEntityLocation>
            associativeEntitiesByHandle;
        bool associativeEntityInventoryComplete =
            !data.typedEntityCaptureFailed && data.mBlock != nullptr;
        std::size_t associativeEntityWork = 0u;
        const auto indexAssociativeEntities =
            [&](const dx_ifaceBlock* block) {
                if (block == nullptr) {
                    associativeEntityInventoryComplete = false;
                    return;
                }
                for (const DRW_Entity* entity : block->ent) {
                    if (associativeEntityWork
                        >= kMaxAssociativeDwgOwnerChainWork) {
                        receipt.constraintGroupGeometryDependencyLimitExceeded =
                            true;
                        associativeEntityInventoryComplete = false;
                        return;
                    }
                    ++associativeEntityWork;
                    if (entity == nullptr || entity->handle == 0u
                        || entity->handle == DRW::NoHandle
                        || !associativeEntitiesByHandle.emplace(
                            entity->handle,
                            DwgAssociativeEntityLocation{entity, block}).second)
                        associativeEntityInventoryComplete = false;
                }
            };
        indexAssociativeEntities(data.mBlock);
        for (const dx_ifaceBlock* block : data.blocks) {
            if (receipt.constraintGroupGeometryDependencyLimitExceeded)
                break;
            indexAssociativeEntities(block);
        }
        const auto hasOneReactorBacklink = [](
                const DRW_Entity& entity, std::uint32_t handle) {
            return std::count(entity.reactorHandles.begin(),
                              entity.reactorHandles.end(), handle) == 1;
        };
        const auto hasAssociativeEntityOwnerRoute =
            [&](const DwgAssociativeEntityLocation& location) {
                if (location.entity == nullptr || location.block == nullptr)
                    return false;
                const DRW_Entity& entity = *location.entity;
                if (location.block == data.mBlock) {
                    if (entity.space != DRW::ModelSpace
                        && entity.space != DRW::PaperSpace)
                        return false;
                    const std::string expectedName = layoutSymbolKey(
                        entity.space == DRW::PaperSpace
                            ? "*PAPER_SPACE" : "*MODEL_SPACE");
                    if (entity.parentHandle == 0u
                        || entity.parentHandle == DRW::NoHandle) {
                        return blockRecordHandlesUnique
                            && blockRecordControlMembershipComplete
                            && std::count_if(
                            blockRecordsByHandle.begin(),
                            blockRecordsByHandle.end(),
                            [&expectedName](const auto& entry) {
                                return layoutSymbolKey(entry.second->name)
                                    == expectedName;
                            }) == 1;
                    }
                    const auto owner =
                        blockRecordsByHandle.find(entity.parentHandle);
                    return blockRecordHandlesUnique
                        && blockRecordControlMembershipComplete
                        && owner != blockRecordsByHandle.end()
                        && layoutSymbolKey(owner->second->name)
                            == expectedName;
                }
                if (entity.parentHandle == 0u
                    || entity.parentHandle == DRW::NoHandle
                    || location.block->parentHandle != entity.parentHandle
                    || !blockRecordHandlesUnique
                    || !blockRecordControlMembershipComplete)
                    return false;
                return blockRecordsByHandle.find(entity.parentHandle)
                    != blockRecordsByHandle.end();
            };

        bool actionListsComplete = true;
        bool actionTargetsComplete = true;
        bool constraintNodeGraphComplete = true;
        bool constraintGeometryDependencyGraphComplete =
            associativeEntityInventoryComplete;
        std::size_t constraintNodeGroupsAudited = 0u;
        for (std::size_t index = receipt.typedRange.begin;
             index < receipt.typedRange.end; ++index) {
            const DRW_AssociativeObject& group =
                data.dwgAssociativeObjects[index];
            if (!isRecord(group, "ACDBASSOC2DCONSTRAINTGROUP",
                          "ASSOC2DCONSTRAINTGROUP"))
                continue;
            ++receipt.constraintGroupRecords;
            ++constraintNodeGroupsAudited;
            if (group.m_constraintGroupVersion != 0) {
                // Nonempty registered-node layouts are not covered by the
                // AC1024 inline-node graph audit.
                if (!group.m_constraintNodesParsed
                    || group.m_constraintNodeCount != 0
                    || !group.m_constraintNodes.empty()) {
                    constraintNodeGraphComplete = false;
                    constraintGeometryDependencyGraphComplete = false;
                }
            } else if (!group.m_constraintGroupBodyParsed
                       || !group.m_constraintNodesParsed
                       || group.m_constraintNodeCount < 0
                       || static_cast<std::size_t>(
                              group.m_constraintNodeCount)
                           != group.m_constraintNodes.size()) {
                constraintNodeGraphComplete = false;
                constraintGeometryDependencyGraphComplete = false;
            } else {
                const auto& nodes = group.m_constraintNodes;
                if (nodes.size()
                    > kMaxAssociativeDwgConstraintNodeWork
                        - receipt.constraintGroupNodeRecords) {
                    receipt.constraintGroupNodeLimitExceeded = true;
                    constraintNodeGraphComplete = false;
                } else {
                    receipt.constraintGroupNodeRecords += nodes.size();
                    std::unordered_map<
                        std::int32_t,
                        const DRW_AssociativeConstraintNode*> nodesById;
                    nodesById.reserve(nodes.size());
                    for (const DRW_AssociativeConstraintNode& node : nodes) {
                        if (!node.m_classDataParsed
                            || !nodesById.emplace(node.m_nodeId, &node).second)
                            constraintNodeGraphComplete = false;
                    }
                    const bool uniqueNodeIds =
                        nodesById.size() == nodes.size();
                    std::size_t connectionCount = 0u;
                    for (const DRW_AssociativeConstraintNode& node : nodes) {
                        if (node.m_connections.size()
                            > kMaxAssociativeDwgConstraintNodeWork
                                - connectionCount) {
                            receipt.constraintGroupNodeLimitExceeded = true;
                            constraintNodeGraphComplete = false;
                            break;
                        }
                        connectionCount += node.m_connections.size();
                    }
                    if (connectionCount
                        > kMaxAssociativeDwgConstraintNodeWork
                            - receipt
                                  .constraintGroupNodeConnectionReferences) {
                        receipt.constraintGroupNodeLimitExceeded = true;
                        constraintNodeGraphComplete = false;
                    } else {
                        receipt.constraintGroupNodeConnectionReferences +=
                            connectionCount;
                        std::unordered_set<std::uint64_t> directedEdges;
                        directedEdges.reserve(connectionCount);
                        for (const DRW_AssociativeConstraintNode& node : nodes) {
                            std::unordered_set<std::int32_t> uniqueConnections;
                            uniqueConnections.reserve(node.m_connections.size());
                            for (std::int32_t targetId : node.m_connections) {
                                if (!uniqueConnections.insert(targetId).second)
                                    constraintNodeGraphComplete = false;
                                const auto target = nodesById.find(targetId);
                                if (!uniqueNodeIds || target == nodesById.end()) {
                                    constraintNodeGraphComplete = false;
                                } else {
                                    ++receipt
                                          .constraintGroupNodeConnectionTargetsVerified;
                                }
                                const std::uint64_t edge =
                                    (static_cast<std::uint64_t>(
                                         static_cast<std::uint32_t>(
                                             node.m_nodeId))
                                     << 32)
                                    | static_cast<std::uint32_t>(targetId);
                                directedEdges.insert(edge);
                            }
                        }
                        for (const DRW_AssociativeConstraintNode& node : nodes) {
                            for (std::int32_t targetId : node.m_connections) {
                                const std::uint64_t reverseEdge =
                                    (static_cast<std::uint64_t>(
                                         static_cast<std::uint32_t>(targetId))
                                     << 32)
                                    | static_cast<std::uint32_t>(node.m_nodeId);
                                if (directedEdges.count(reverseEdge) == 0u)
                                    constraintNodeGraphComplete = false;
                                else
                                    ++receipt
                                          .constraintGroupNodeUndirectedEdgesVerified;
                            }
                        }
                    }

                    std::unordered_set<std::uint32_t>
                        uniqueGeometryDependencies;
                    uniqueGeometryDependencies.reserve(nodes.size());
                    for (const DRW_AssociativeConstraintNode& node : nodes) {
                        if (node.m_geometryDependencyHandle == 0u) {
                            if (node.m_hasGeometryDependency
                                && node.m_geometryDependencyCode
                                    != DRW::DwgSoftPointer)
                                constraintGeometryDependencyGraphComplete =
                                    false;
                            continue;
                        }
                        if (!node.m_hasGeometryDependency
                            || node.m_geometryDependencyCode
                                != DRW::DwgSoftPointer
                            || node.m_geometryDependencyHandle
                                > std::numeric_limits<std::uint32_t>::max()
                            || receipt.constraintGroupGeometryDependencyReferences
                                >= kMaxAssociativeDwgConstraintNodeWork) {
                            constraintGeometryDependencyGraphComplete = false;
                            if (receipt.constraintGroupGeometryDependencyReferences
                                >= kMaxAssociativeDwgConstraintNodeWork)
                                receipt.constraintGroupGeometryDependencyLimitExceeded =
                                    true;
                            continue;
                        }

                        const std::uint32_t dependencyHandle =
                            static_cast<std::uint32_t>(
                                node.m_geometryDependencyHandle);
                        ++receipt.constraintGroupGeometryDependencyReferences;
                        if (dependencyHandle == 0u
                            || dependencyHandle == DRW::NoHandle
                            || !uniqueGeometryDependencies.insert(
                                dependencyHandle).second) {
                            constraintGeometryDependencyGraphComplete =
                                false;
                            continue;
                        }

                        const auto dependencyIt =
                            byHandle.find(dependencyHandle);
                        if (dependencyIt == byHandle.end()) {
                            constraintGeometryDependencyGraphComplete =
                                false;
                            continue;
                        }
                        const DRW_AssociativeObject& dependency =
                            *dependencyIt->second;
                        if (!isRecord(dependency,
                                      "ACDBASSOCGEOMDEPENDENCY",
                                      "ASSOCGEOMDEPENDENCY")
                            || dependency.parentHandle != group.handle
                            || !hasCompletePrefix(
                                dependency,
                                DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency)
                            || !hasCompletePrefix(
                                dependency,
                                DRW_AssociativePrefixStatus::Kind::AcDbAssocGeomDependency)) {
                            constraintGeometryDependencyGraphComplete =
                                false;
                            continue;
                        }
                        ++receipt
                              .constraintGroupGeometryDependencyTargetsVerified;

                        const std::size_t groupActionReferences =
                            static_cast<std::size_t>(std::count(
                                group.m_constraintActions.begin(),
                                group.m_constraintActions.end(),
                                dependencyHandle));
                        if (!group.m_constraintActionsParsed
                            || groupActionReferences != 1u) {
                            constraintGeometryDependencyGraphComplete =
                                false;
                        } else {
                            ++receipt
                                  .constraintGroupGeometryDependencyActionEdgesVerified;
                        }

                        ++receipt.constraintGroupDependentOnObjectReferences;
                        const auto dependentOn =
                            associativeEntitiesByHandle.find(
                                dependency.m_dependencyHandle);
                        if (dependency.m_dependencyHandle == 0u
                            || dependency.m_dependencyHandle
                                == DRW::NoHandle
                            || dependentOn
                                == associativeEntitiesByHandle.end()) {
                            constraintGeometryDependencyGraphComplete =
                                false;
                        } else {
                            const DwgAssociativeEntityLocation& location =
                                dependentOn->second;
                            ++receipt
                                  .constraintGroupDependentOnObjectTargetsVerified;
                            if (hasAssociativeEntityOwnerRoute(location))
                                ++receipt
                                      .constraintGroupDependentOnObjectOwnerRoutesVerified;
                            else
                                constraintGeometryDependencyGraphComplete =
                                    false;
                            if (hasOneReactorBacklink(
                                    *location.entity, dependencyHandle))
                                ++receipt
                                      .constraintGroupDependentOnObjectReactorBacklinksVerified;
                            else
                                constraintGeometryDependencyGraphComplete =
                                    false;
                        }

                        const auto auditDependencyLink =
                            [&](std::uint32_t targetHandle,
                                bool isReadDependency) {
                                if (targetHandle == 0u)
                                    return;
                                if (isReadDependency)
                                    ++receipt
                                          .constraintGroupReadDependencyReferences;
                                else
                                    ++receipt
                                          .constraintGroupNodeHandleReferences;
                                if (targetHandle == DRW::NoHandle
                                    || receipt
                                           .constraintGroupDependencyLinkReferences
                                        >= kMaxAssociativeDwgConstraintNodeWork) {
                                    constraintGeometryDependencyGraphComplete =
                                        false;
                                    if (receipt
                                            .constraintGroupDependencyLinkReferences
                                        >= kMaxAssociativeDwgConstraintNodeWork)
                                        receipt
                                            .constraintGroupGeometryDependencyLimitExceeded =
                                            true;
                                    return;
                                }
                                ++receipt
                                      .constraintGroupDependencyLinkReferences;

                                const auto targetObject =
                                    byHandle.find(targetHandle);
                                const auto targetEntity =
                                    associativeEntitiesByHandle.find(
                                        targetHandle);
                                if (targetObject != byHandle.end()
                                    && targetEntity
                                        != associativeEntitiesByHandle.end()) {
                                    constraintGeometryDependencyGraphComplete =
                                        false;
                                    return;
                                }
                                if (targetObject != byHandle.end()) {
                                    const DRW_AssociativeObject& linked =
                                        *targetObject->second;
                                    if (!isRecord(
                                            linked,
                                            "ACDBASSOCGEOMDEPENDENCY",
                                            "ASSOCGEOMDEPENDENCY")
                                        || linked.parentHandle != group.handle
                                        || linked.m_dependencyHandle
                                            != dependency.m_dependencyHandle
                                        || !hasCompletePrefix(
                                            linked,
                                            DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency)
                                        || !hasCompletePrefix(
                                            linked,
                                            DRW_AssociativePrefixStatus::Kind::AcDbAssocGeomDependency)) {
                                        constraintGeometryDependencyGraphComplete =
                                            false;
                                        return;
                                    }
                                    ++receipt
                                          .constraintGroupDependencyLinkTargetsVerified;
                                    const std::size_t linkedActionReferences =
                                        static_cast<std::size_t>(std::count(
                                            group.m_constraintActions.begin(),
                                            group.m_constraintActions.end(),
                                            targetHandle));
                                    if (!group.m_constraintActionsParsed
                                        || linkedActionReferences != 1u) {
                                        constraintGeometryDependencyGraphComplete =
                                            false;
                                        return;
                                    }
                                    ++receipt
                                          .constraintGroupDependencyLinkActionEdgesVerified;
                                    const bool reciprocal = isReadDependency
                                        ? linked.m_writeDependencyHandle
                                            == dependency.handle
                                        : linked.m_readDependencyHandle
                                            == dependency.handle;
                                    if (!reciprocal) {
                                        constraintGeometryDependencyGraphComplete =
                                            false;
                                        return;
                                    }
                                    ++receipt
                                          .constraintGroupDependencyLinkReciprocalEdgesVerified;
                                    return;
                                }
                                if (targetEntity ==
                                    associativeEntitiesByHandle.end()) {
                                    constraintGeometryDependencyGraphComplete =
                                        false;
                                    return;
                                }
                                const DwgAssociativeEntityLocation& location =
                                    targetEntity->second;
                                ++receipt
                                      .constraintGroupDependencyLinkTargetsVerified;
                                ++receipt
                                      .constraintGroupDependencyLinkEntityTargetsVerified;
                                if (hasAssociativeEntityOwnerRoute(location))
                                    ++receipt
                                          .constraintGroupDependencyLinkEntityOwnerRoutesVerified;
                                else
                                    constraintGeometryDependencyGraphComplete =
                                        false;
                                if (hasOneReactorBacklink(
                                        *location.entity,
                                        dependencyHandle))
                                    ++receipt
                                          .constraintGroupDependencyLinkEntityReactorBacklinksVerified;
                                else
                                    constraintGeometryDependencyGraphComplete =
                                        false;
                                if (!isReadDependency
                                    || dependentOn
                                        == associativeEntitiesByHandle.end())
                                    return;
                                const DRW_Insert* insert =
                                    dynamic_cast<const DRW_Insert*>(
                                        dependentOn->second.entity);
                                if (insert == nullptr
                                    || location.block == data.mBlock)
                                    return;
                                const std::uint32_t referencedBlockRecord =
                                    insert->blockRecH.ref;
                                if (referencedBlockRecord != 0u
                                    && referencedBlockRecord != DRW::NoHandle
                                    && location.entity->parentHandle
                                        == referencedBlockRecord
                                    && location.block->parentHandle
                                        == referencedBlockRecord
                                    && blockRecordHandlesUnique
                                    && blockRecordsByHandle.find(
                                           referencedBlockRecord)
                                        != blockRecordsByHandle.end()) {
                                    ++receipt
                                          .constraintGroupNestedReadOwnerEdgesVerified;
                                } else {
                                    constraintGeometryDependencyGraphComplete =
                                        false;
                                }
                            };
                        auditDependencyLink(
                            dependency.m_readDependencyHandle, true);
                        auditDependencyLink(
                            dependency.m_writeDependencyHandle, false);
                    }

                    std::unordered_map<std::int32_t, std::int32_t>
                        rigidSetOwnerByMember;
                    rigidSetOwnerByMember.reserve(nodes.size());
                    for (const DRW_AssociativeConstraintNode& rigidSet : nodes) {
                        if (rigidSet.m_dataKind
                            != DRW_AssociativeConstraintNode::DataKind::RigidSet)
                            continue;
                        if (!rigidSet.m_hasRigidSetReservedFlag
                            || !rigidSet.m_hasRigidSetTransform
                            || rigidSet.m_rigidSetGeometryIds.size()
                                > kMaxAssociativeDwgConstraintNodeWork
                                    - receipt
                                          .constraintGroupRigidSetMemberReferences) {
                            if (rigidSet.m_rigidSetGeometryIds.size()
                                > kMaxAssociativeDwgConstraintNodeWork
                                    - receipt
                                          .constraintGroupRigidSetMemberReferences)
                                receipt.constraintGroupNodeLimitExceeded = true;
                            constraintNodeGraphComplete = false;
                            continue;
                        }
                        receipt.constraintGroupRigidSetMemberReferences +=
                            rigidSet.m_rigidSetGeometryIds.size();
                        std::unordered_set<std::int32_t> uniqueMembers;
                        uniqueMembers.reserve(
                            rigidSet.m_rigidSetGeometryIds.size());
                        for (std::int32_t memberId :
                             rigidSet.m_rigidSetGeometryIds) {
                            if (!uniqueMembers.insert(memberId).second)
                                constraintNodeGraphComplete = false;
                            const auto memberIt = nodesById.find(memberId);
                            if (!uniqueNodeIds || memberIt == nodesById.end()) {
                                constraintNodeGraphComplete = false;
                                continue;
                            }
                            const DRW_AssociativeConstraintNode& member =
                                *memberIt->second;
                            const bool supportedGeometryKind =
                                member.m_dataKind
                                    == DRW_AssociativeConstraintNode::DataKind::BoundedLine
                                || member.m_dataKind
                                    == DRW_AssociativeConstraintNode::DataKind::ImplicitPoint
                                || member.m_dataKind
                                    == DRW_AssociativeConstraintNode::DataKind::Line
                                || member.m_dataKind
                                    == DRW_AssociativeConstraintNode::DataKind::Circle
                                || member.m_dataKind
                                    == DRW_AssociativeConstraintNode::DataKind::Arc;
                            if (!member.m_classDataParsed
                                || !supportedGeometryKind
                                || !member.m_hasGeometryDependency
                                || member.m_geometryDependencyCode
                                    != DRW::DwgSoftPointer
                                || member.m_geometryNodeId != rigidSet.m_nodeId
                                || !rigidSetOwnerByMember.emplace(
                                        memberId, rigidSet.m_nodeId).second) {
                                constraintNodeGraphComplete = false;
                                continue;
                            }
                            ++receipt
                                  .constraintGroupRigidSetMembersVerified;
                            ++receipt
                                  .constraintGroupRigidSetOwnershipEdgesVerified;
                            if (member.m_dataKind
                                == DRW_AssociativeConstraintNode::DataKind::ImplicitPoint) {
                                const auto curve = nodesById.find(
                                    member.m_curveNodeId);
                                const bool curveKindMatches =
                                    curve != nodesById.end()
                                    && (curve->second->m_dataKind
                                            == DRW_AssociativeConstraintNode::DataKind::BoundedLine
                                        || curve->second->m_dataKind
                                            == DRW_AssociativeConstraintNode::DataKind::Line
                                        || curve->second->m_dataKind
                                            == DRW_AssociativeConstraintNode::DataKind::Circle
                                        || curve->second->m_dataKind
                                            == DRW_AssociativeConstraintNode::DataKind::Arc);
                                if (!curveKindMatches
                                    || curve->second->m_geometryNodeId
                                        != rigidSet.m_nodeId
                                    || uniqueMembers.count(member.m_curveNodeId)
                                        == 0u)
                                    constraintNodeGraphComplete = false;
                            }
                        }
                    }
                }
            }
            if (!group.m_constraintActionsParsed
                || group.m_constraintActionCount < 0
                || static_cast<std::size_t>(group.m_constraintActionCount)
                    != group.m_constraintActions.size()) {
                actionListsComplete = false;
                actionTargetsComplete = false;
                continue;
            }
            ++receipt.constraintGroupActionListsParsed;
            if (group.m_constraintActions.size()
                > kMaxAssociativeDwgActionReferences
                    - receipt.constraintGroupActionReferences) {
                receipt.constraintGroupActionLimitExceeded = true;
                actionTargetsComplete = false;
                continue;
            }
            receipt.constraintGroupActionReferences +=
                group.m_constraintActions.size();

            std::unordered_set<std::uint32_t> uniqueActions;
            uniqueActions.reserve(group.m_constraintActions.size());
            for (std::uint32_t actionHandle : group.m_constraintActions) {
                if (actionHandle == 0u || actionHandle == DRW::NoHandle
                    || !uniqueActions.insert(actionHandle).second) {
                    actionTargetsComplete = false;
                    continue;
                }
                const auto actionIt = byHandle.find(actionHandle);
                if (actionIt == byHandle.end()) {
                    actionTargetsComplete = false;
                    continue;
                }
                const DRW_AssociativeObject& action = *actionIt->second;
                if ((!isRecord(action, "ACDBASSOCGEOMDEPENDENCY",
                               "ASSOCGEOMDEPENDENCY")
                     && !isRecord(action, "ACDBASSOCDEPENDENCY",
                                  "ASSOCDEPENDENCY")
                     && !isRecord(action, "ACDBASSOCVALUEDEPENDENCY",
                                  "ASSOCVALUEDEPENDENCY"))
                    || action.parentHandle != group.handle) {
                    actionTargetsComplete = false;
                    continue;
                }
                ++receipt.constraintGroupActionTargetsVerified;
            }
        }
        receipt.constraintGroupActionClosureComplete =
            receipt.constraintGroupRecords > 0u
            && actionListsComplete && actionTargetsComplete
            && !receipt.constraintGroupActionLimitExceeded
            && receipt.constraintGroupActionListsParsed
                == receipt.constraintGroupRecords
            && receipt.constraintGroupActionTargetsVerified
                == receipt.constraintGroupActionReferences;
        receipt.constraintGroupNodeGraphClosureComplete =
            receipt.constraintGroupRecords > 0u
            && constraintNodeGroupsAudited == receipt.constraintGroupRecords
            && constraintNodeGraphComplete
            && !receipt.constraintGroupNodeLimitExceeded
            && receipt.constraintGroupNodeConnectionTargetsVerified
                == receipt.constraintGroupNodeConnectionReferences
            && receipt.constraintGroupNodeUndirectedEdgesVerified
                == receipt.constraintGroupNodeConnectionReferences
            && receipt.constraintGroupRigidSetMembersVerified
                == receipt.constraintGroupRigidSetMemberReferences
            && receipt.constraintGroupRigidSetOwnershipEdgesVerified
                == receipt.constraintGroupRigidSetMemberReferences;
        receipt.constraintGroupGeometryDependencyClosureComplete =
            receipt.constraintGroupRecords > 0u
            && constraintNodeGroupsAudited == receipt.constraintGroupRecords
            && receipt.constraintGroupNodeGraphClosureComplete
            && receipt.constraintGroupActionClosureComplete
            && associativeEntityInventoryComplete
            && constraintGeometryDependencyGraphComplete
            && !receipt.constraintGroupGeometryDependencyLimitExceeded
            && receipt.constraintGroupGeometryDependencyReferences > 0u
            && receipt.constraintGroupGeometryDependencyTargetsVerified
                == receipt.constraintGroupGeometryDependencyReferences
            && receipt.constraintGroupGeometryDependencyActionEdgesVerified
                == receipt.constraintGroupGeometryDependencyReferences
            && receipt.constraintGroupDependentOnObjectReferences
                == receipt.constraintGroupGeometryDependencyReferences
            && receipt.constraintGroupDependentOnObjectTargetsVerified
                == receipt.constraintGroupGeometryDependencyReferences
            && receipt.constraintGroupDependentOnObjectOwnerRoutesVerified
                == receipt.constraintGroupGeometryDependencyReferences
            && receipt.constraintGroupDependentOnObjectReactorBacklinksVerified
                == receipt.constraintGroupGeometryDependencyReferences
            && receipt.constraintGroupDependencyLinkReferences
                == receipt.constraintGroupReadDependencyReferences
                    + receipt.constraintGroupNodeHandleReferences
            && receipt.constraintGroupDependencyLinkTargetsVerified
                == receipt.constraintGroupDependencyLinkReferences
            && receipt.constraintGroupDependencyLinkActionEdgesVerified
                == receipt.constraintGroupDependencyLinkReciprocalEdgesVerified
            && receipt.constraintGroupDependencyLinkActionEdgesVerified
                + receipt.constraintGroupDependencyLinkEntityTargetsVerified
                == receipt.constraintGroupDependencyLinkReferences
            && receipt.constraintGroupDependencyLinkEntityOwnerRoutesVerified
                == receipt.constraintGroupDependencyLinkEntityTargetsVerified
            && receipt.constraintGroupDependencyLinkEntityReactorBacklinksVerified
                == receipt.constraintGroupDependencyLinkEntityTargetsVerified;

        std::unordered_map<std::uint32_t,
            DwgAssociativeActionMembership> actionMembershipByHandle;
        std::unordered_map<std::uint32_t, DwgConstraintActionMembership>
            constraintActionMembershipByHandle;
        auditAssociativeDwgValueDependencies(
            data, receipt, byHandle, networksByHandle,
            actionMembershipByHandle,
            constraintActionMembershipByHandle);

        auditAssociativeDwgDependencyClosure(
            data, receipt, byHandle, dependencyBodyOwners, networksByHandle,
            associativeEntitiesByHandle, associativeEntityInventoryComplete,
            actionMembershipByHandle, constraintActionMembershipByHandle,
            blockRecordsByHandle, blockRecordHandlesUnique,
            blockRecordControlMembershipComplete);
    } catch (...) {
        receipt.selectedGraphEdgesComplete = false;
        receipt.constraintGroupActionClosureComplete = false;
        receipt.constraintGroupNodeGraphClosureComplete = false;
        receipt.constraintGroupGeometryDependencyClosureComplete = false;
        receipt.associativeNetworkActionClosureComplete = false;
        receipt.associativeNetworkDictionaryEntryClosureComplete = false;
        receipt.associativeNetworkDictionaryOwnerChainsComplete = false;
        receipt.associativeNetworkParentChainsComplete = false;
        receipt.associativeActionEmptyReferenceProfileComplete = false;
        receipt.associativeValueDependencyClosureComplete = false;
        receipt.associativeDependencyClosureComplete = false;
    }
}

void completeSpatialFilterImportReceipt(dx_data& data,
                                        bool success) noexcept {
    dx_spatialFilterImportReceipt& receipt = data.spatialFilterImport;
    receipt.sourceFormat = data.sourceFormat;
    receipt.sourceVersion = success ? data.sourceVersion
        : data.sourceFormat == dx_source_format::DWG
            ? data.dwgReadOutcome.sourceVersion
            : data.dxfReadOutcome.sourceVersion;
    receipt.typedRange.end = data.spatialFilters.size();
    receipt.rawRange.end = data.rawSpatialFilterObjects.size();
    receipt.dictionaryRange.end = data.dictionaries.size();
    receipt.successful = success;
    receipt.captureComplete = false;
    if (!success || receipt.captureFailed || receipt.resourceLimitExceeded
        || receipt.generation != data.importGeneration
        || receipt.sourceFormat == dx_source_format::Unknown
        || receipt.sourceVersion == DRW::UNKNOWNV
        || receipt.typedRange.end < receipt.typedRange.begin
        || receipt.rawRange.end < receipt.rawRange.begin)
        return;

    const std::size_t typedCount =
        receipt.typedRange.end - receipt.typedRange.begin;
    const std::size_t rawCount = receipt.rawRange.end - receipt.rawRange.begin;
    if (typedCount != receipt.typedCallbacks
        || rawCount != receipt.rawCallbacks)
        return;
    if (receipt.sourceFormat == dx_source_format::DXF) {
        if (typedCount != rawCount || typedCount != receipt.rawCallbacks
            || typedCount != receipt.typedCallbacks)
            return;
    } else if (receipt.sourceFormat == dx_source_format::DWG) {
        if (rawCount != 0u || receipt.rawCallbacks != 0u)
            return;
    } else {
        return;
    }

    try {
        std::unordered_set<std::uint32_t> seenHandles;
        seenHandles.reserve(typedCount);
        for (std::size_t index = 0; index < typedCount; ++index) {
            const DRW_SpatialFilter& typed = data.spatialFilters[
                receipt.typedRange.begin + index];
            if (typed.handle == 0 || typed.handle == DRW::NoHandle
                || !seenHandles.insert(typed.handle).second)
                return;
            if (receipt.sourceFormat == dx_source_format::DXF
                && !typed.hasValidDxfFields())
                return;
            if (receipt.sourceFormat != dx_source_format::DXF)
                continue;
            const DRW_RawDxfObject& raw = data.rawSpatialFilterObjects[
                receipt.rawRange.begin + index];
            if (!sameAsciiName("SPATIAL_FILTER", raw.name)
                || typed.handle != raw.handle
                || typed.parentHandle != raw.parentHandle
                || raw.m_version != receipt.sourceVersion
                || (raw.hasRawValues
                    && raw.rawValues.size() != raw.groups.size()))
                return;
            for (const DRW_Variant& group : raw.groups) {
                const int code = group.code();
                const bool supported = code == 5 || code == 70
                    || code == 71 || code == 72 || code == 73
                    || code == 100 || code == 102 || code == 330
                    || code == 360
                    || code == 10 || code == 11 || code == 20
                    || code == 21 || code == 31 || code == 40
                    || code == 41 || code == 210 || code == 220
                    || code == 230 || (code >= 1000 && code <= 1071);
                if (!supported)
                    return;
            }
        }
        if (receipt.sourceFormat == dx_source_format::DXF) {
            std::size_t scannedGroups = 0;
            for (std::size_t index = 0; index < rawCount; ++index) {
                const DRW_RawDxfObject& raw = data.rawSpatialFilterObjects[
                    receipt.rawRange.begin + index];
                if (raw.groups.size()
                    > kMaxAdapterSpatialFilterRawGroups - scannedGroups)
                    return;
                scannedGroups += raw.groups.size();
            }
            if (scannedGroups != receipt.rawGroupCount)
                return;
        }
    } catch (...) {
        receipt.captureFailed = true;
        return;
    }
    receipt.captureComplete = true;
}

bool validateSpatialFilterOwnerGraph(
        const dx_data& data, DRW::Version targetVersion,
        std::string& failure,
        std::vector<std::uint32_t>& dictionaryHandles,
        std::vector<std::uint32_t>& xRecordHandles,
        std::vector<std::uint32_t>& filterHandles) noexcept {
    failure = "spatial-filter-owner-graph-invalid";
    const auto reject = [&failure](const char* reason) {
        failure = reason;
        return false;
    };
    const dx_spatialFilterImportReceipt& receipt = data.spatialFilterImport;
    if (!receipt.successful || !receipt.captureComplete
        || receipt.captureFailed || receipt.resourceLimitExceeded
        || receipt.generation != data.importGeneration
        || receipt.sourceFormat != data.sourceFormat
        || receipt.sourceVersion == DRW::UNKNOWNV
        || receipt.sourceVersion != data.sourceVersion)
        return reject("spatial-filter-capture-receipt-incomplete");
    if (targetVersion != receipt.sourceVersion)
        return reject("spatial-filter-target-version-mismatch");
    if (receipt.generation != 1u || receipt.typedRange.begin != 0u
        || receipt.rawRange.begin != 0u || receipt.dictionaryRange.begin != 0u
        || receipt.dictionaryRange.end != data.dictionaries.size()
        || receipt.typedRange.end != data.spatialFilters.size()
        || receipt.rawRange.end != data.rawSpatialFilterObjects.size())
        return reject("spatial-filter-current-import-range-unproven");
    if (data.spatialFilters.empty())
        return reject("spatial-filter-record-missing");
    if (data.dictionaries.size() > kMaxAssociativeOwnerNodes
        || data.xRecords.size()
            > kMaxAssociativeOwnerNodes - data.dictionaries.size()
        || data.spatialFilters.size()
            > kMaxAssociativeOwnerNodes - data.dictionaries.size()
                - data.xRecords.size())
        return reject("spatial-filter-owner-graph-node-limit");

    try {
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> dictionaries;
        std::unordered_map<std::uint32_t, const DRW_XRecord*> xrecords;
        std::unordered_map<std::uint32_t, const DRW_SpatialFilter*> filters;
        std::unordered_map<std::uint32_t, std::size_t> filterOwnerCounts;
        std::unordered_set<const dx_ifaceBlock*> visitedBlocks;
        std::unordered_map<std::uint32_t, const DRW_Insert*> inserts;
        std::size_t dictionaryEdges = 0;
        std::vector<std::uint32_t> stagedDictionaryHandles;
        std::vector<std::uint32_t> stagedXRecordHandles;
        std::vector<std::uint32_t> stagedFilterHandles;
        const auto appendUnique = [](std::vector<std::uint32_t>& handles,
                                    std::uint32_t handle) {
            if (handle == 0 || handle == DRW::NoHandle)
                return false;
            if (std::find(handles.begin(), handles.end(), handle)
                == handles.end())
                handles.push_back(handle);
            return true;
        };
        dictionaries.reserve(data.dictionaries.size());
        xrecords.reserve(data.xRecords.size());
        filters.reserve(data.spatialFilters.size());

        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle == 0 || dictionary.handle == DRW::NoHandle
                || !dictionaries.emplace(dictionary.handle, &dictionary).second)
                return reject("spatial-filter-dictionary-handle-ambiguous");
            const bool entriesComplete = data.sourceFormat == dx_source_format::DXF
                ? dictionary.hasCompleteDxfEntries()
                : dictionary.hasCompleteDwgEntries();
            if (!entriesComplete)
                return reject("spatial-filter-dictionary-entries-incomplete");
            if (dictionary.m_entries.size()
                > kMaxAssociativeDictionaryEdges - dictionaryEdges)
                return reject("spatial-filter-owner-graph-edge-limit");
            dictionaryEdges += dictionary.m_entries.size();
            std::unordered_set<std::string> foldedKeys;
            foldedKeys.reserve(dictionary.m_entries.size());
            for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
                std::string folded(entry.m_name);
                for (char& character : folded) {
                    const unsigned char byte =
                        static_cast<unsigned char>(character);
                    if (byte >= 'a' && byte <= 'z')
                        character = static_cast<char>(byte - 'a' + 'A');
                }
                if (folded.empty() || !foldedKeys.insert(folded).second)
                    return reject("spatial-filter-dictionary-key-ambiguous");
            }
        }
        for (const DRW_XRecord& record : data.xRecords) {
            if (record.handle == 0 || record.handle == DRW::NoHandle
                || !xrecords.emplace(record.handle, &record).second)
                return reject("spatial-filter-xrecord-handle-ambiguous");
        }
        for (const DRW_SpatialFilter& filter : data.spatialFilters) {
            if (filter.handle == 0 || filter.handle == DRW::NoHandle
                || filter.parentHandle == 0
                || filter.parentHandle == DRW::NoHandle
                || !filters.emplace(filter.handle, &filter).second)
                return reject("spatial-filter-handle-or-owner-ambiguous");
            if (dictionaries.count(filter.handle) != 0u
                || xrecords.count(filter.handle) != 0u)
                return reject("spatial-filter-handle-cross-type-collision");
            if (data.sourceFormat == dx_source_format::DXF
                && !filter.hasValidDxfFields())
                return reject("spatial-filter-typed-fields-invalid");
            filterOwnerCounts.emplace(filter.handle, 0u);
        }

        const auto visitBlock = [&](const dx_ifaceBlock* block) {
            if (block == nullptr || !visitedBlocks.insert(block).second)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (entity == nullptr)
                    continue;
                if (entity->handle != 0 && entity->handle != DRW::NoHandle
                    && (filters.count(entity->handle) != 0u
                        || dictionaries.count(entity->handle) != 0u
                        || xrecords.count(entity->handle) != 0u))
                    return false;
                const auto* insert = dynamic_cast<const DRW_Insert*>(entity);
                if (insert == nullptr)
                    continue;
                if (insert->handle == 0 || insert->handle == DRW::NoHandle
                    || inserts.size() >= kMaxAssociativeOwnerNodes
                    || !inserts.emplace(insert->handle, insert).second)
                    return false;
                if (filters.count(insert->handle) != 0u
                    || dictionaries.count(insert->handle) != 0u
                    || xrecords.count(insert->handle) != 0u)
                    return false;
            }
            return true;
        };
        if (!visitBlock(data.mBlock))
            return reject("spatial-filter-insert-handle-ambiguous");
        for (const dx_ifaceBlock* block : data.blocks) {
            if (!visitBlock(block))
                return reject("spatial-filter-insert-handle-ambiguous");
        }

        const auto dictionaryEntry = [](const DRW_Dictionary& dictionary,
                                        const char* key,
                                        std::uint32_t& handle) {
            std::size_t matches = 0;
            for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
                if (!sameAsciiName(entry.m_name, key))
                    continue;
                ++matches;
                handle = entry.m_handle;
            }
            return matches;
        };
        for (const auto& insertEntry : inserts) {
            const DRW_Insert& insert = *insertEntry.second;
            if (insert.xDictHandle == 0
                || insert.xDictHandle == DRW::NoHandle)
                continue;
            const auto extension = dictionaries.find(insert.xDictHandle);
            if (extension == dictionaries.end())
                return reject("spatial-filter-insert-extension-dictionary-missing");
            if (extension->second->parentHandle != insert.handle)
                return reject("spatial-filter-insert-extension-owner-mismatch");
            std::uint32_t filterDictionaryHandle = 0;
            const std::size_t filterDictionaryEdges = dictionaryEntry(
                *extension->second, "ACAD_FILTER", filterDictionaryHandle);
            if (filterDictionaryEdges == 0u)
                continue;
            if (filterDictionaryEdges != 1u
                || extension->second->m_entries.size() != 1u
                || filterDictionaryHandle == 0
                || filterDictionaryHandle == DRW::NoHandle)
                return reject("spatial-filter-insert-extension-entries-unsupported");
            const auto filterDictionary = dictionaries.find(
                filterDictionaryHandle);
            if (filterDictionary == dictionaries.end())
                return reject("spatial-filter-acad-filter-dictionary-missing");
            if (filterDictionary->second->parentHandle
                != extension->second->handle)
                return reject("spatial-filter-acad-filter-owner-mismatch");
            std::uint32_t filterHandle = 0;
            const std::size_t filterEdges = dictionaryEntry(
                *filterDictionary->second, "SPATIAL", filterHandle);
            if (filterEdges != 1u
                || filterDictionary->second->m_entries.size() != 1u
                || filterHandle == 0
                || filterHandle == DRW::NoHandle)
                return reject("spatial-filter-dictionary-entries-unsupported");
            const auto filter = filters.find(filterHandle);
            if (filter == filters.end())
                return reject("spatial-filter-target-missing-or-wrong-kind");
            if (filter->second->parentHandle != filterDictionary->second->handle)
                return reject("spatial-filter-owner-mismatch");
            ++filterOwnerCounts[filterHandle];
            if (!appendUnique(stagedDictionaryHandles,
                              extension->second->handle)
                || !appendUnique(stagedDictionaryHandles,
                                 filterDictionary->second->handle)
                || !appendUnique(stagedFilterHandles, filterHandle))
                return reject("spatial-filter-output-handle-invalid");
        }

        for (const DRW_SpatialFilter& filter : data.spatialFilters) {
            if (filterOwnerCounts[filter.handle] != 1u)
                return reject("spatial-filter-orphan-or-multiple-insert-owners");
            if (filter.xDictHandle == 0
                || filter.xDictHandle == DRW::NoHandle)
                continue;
            const auto extension = dictionaries.find(filter.xDictHandle);
            if (extension == dictionaries.end())
                return reject("spatial-filter-extension-dictionary-missing");
            if (extension->second->parentHandle != filter.handle)
                return reject("spatial-filter-extension-owner-mismatch");
            if (!appendUnique(stagedDictionaryHandles,
                              extension->second->handle))
                return reject("spatial-filter-extension-handle-invalid");
            for (const DRW_Dictionary::Entry& entry
                    : extension->second->m_entries) {
                const auto child = xrecords.find(entry.m_handle);
                if (child == xrecords.end()
                    || child->second->parentHandle != extension->second->handle
                    || child->second->m_rawDataValid
                    || child->second->hasDwgRawDataSourceRecord()
                    || !appendUnique(stagedXRecordHandles, entry.m_handle))
                    return reject("spatial-filter-extension-child-unsupported-or-unresolved");
            }
        }
        dictionaryHandles.swap(stagedDictionaryHandles);
        xRecordHandles.swap(stagedXRecordHandles);
        filterHandles.swap(stagedFilterHandles);
    } catch (...) {
        return reject("spatial-filter-owner-graph-validation-failed");
    }
    failure.clear();
    return true;
}

template <typename Receipt>
void incrementAssociativeCallbackCount(
        std::size_t& count, Receipt& receipt) noexcept {
    if (count >= kMaxAssociativeRecords) {
        receipt.resourceLimitExceeded = true;
        return;
    }
    ++count;
}

} // namespace

bool dx_iface::estimateTypedEntityRetainedBytes(
        const DRW_Entity& entity, std::size_t inlineBytes,
        std::size_t& estimatedBytes) const noexcept {
    return ::estimateTypedEntityRetainedBytes(
        entity, inlineBytes, estimatedBytes);
}

bool dx_iface::estimateTypedBlockRetainedBytes(
        const DRW_Block& block, bool includeContainerStorage,
        std::size_t& estimatedBytes) const noexcept {
    return ::estimateTypedBlockRetainedBytes(
        block, includeContainerStorage, estimatedBytes);
}

void dx_iface::addImageDefinitionReactor(const DRW_ImageDefinitionReactor& data) {
    if (cData == nullptr || cData->imageDefinitionReactorCaptureFailed) return;
    const auto reject = [this]() {
        cData->imageDefinitionReactorCaptureFailed = true;
    };
    std::size_t bytes = sizeof(std::pair<const dx_data::ImageDefinitionKey,
        DRW_ImageDefinitionReactor>) + 3u * sizeof(void*);
    if (data.handle == 0u || cData->imageDefinitionReactorRetainedRecords >= ImageDefinitionCaptureMaxRecords
        || cData->imageDefinitionReactors.size() >= ImageDefinitionCaptureMaxRecords
        || !addTableEntryRetainedBytes(data, bytes)
        || cData->imageDefinitionReactorRetainedBytes > ImageDefinitionCaptureMaxRetainedBytes
        || bytes > ImageDefinitionCaptureMaxRetainedBytes - cData->imageDefinitionReactorRetainedBytes) {
        reject(); return;
    }
    try {
        if (!cData->imageDefinitionReactors.emplace(
                dx_data::ImageDefinitionKey{cData->importGeneration, data.handle}, data).second) {
            reject(); return;
        }
        ++cData->imageDefinitionReactorRetainedRecords;
        cData->imageDefinitionReactorRetainedBytes += bytes;
    } catch (...) { reject(); }
}

void dx_iface::linkImage(const DRW_ImageDef* data) {
    if (data == nullptr || cData == nullptr
        || cData->typedEntityCaptureFailed
        || cData->imageDefinitionCaptureFailed)
        return;

    const std::uint64_t generation = cData->importGeneration;
    if (data->handle == 0u || data->handle == DRW::NoHandle) {
        try {
            (void)cData->retainImageDefinition(generation, *data);
            if (cData->imageDefinitionCaptureFailed)
                cData->typedEntityCaptureFailed = true;
        } catch (...) {
            cData->imageDefinitionCaptureFailed = true;
            cData->typedEntityCaptureFailed = true;
        }
        return;
    }

    const dx_data::ImageDefinitionKey key{generation, data->handle};
    const auto existing = cData->imageDefinitions.find(key);
    if (existing != cData->imageDefinitions.end()) {
        try {
            (void)cData->retainImageDefinition(generation, *data);
            if (cData->imageDefinitionCaptureFailed)
                cData->typedEntityCaptureFailed = true;
        } catch (...) {
            cData->imageDefinitionCaptureFailed = true;
            cData->typedEntityCaptureFailed = true;
        }
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (cData->imageDefinitionRetainedRecords
            >= ImageDefinitionCaptureMaxRecords
        || cData->imageDefinitions.size()
            >= ImageDefinitionCaptureMaxRecords
        || !addImageDefinitionRetainedBytes(*data, estimatedBytes)
        || cData->imageDefinitionRetainedBytes
            > ImageDefinitionCaptureMaxRetainedBytes
        || estimatedBytes > ImageDefinitionCaptureMaxRetainedBytes
            - cData->imageDefinitionRetainedBytes) {
        cData->imageDefinitionCaptureFailed = true;
        cData->typedEntityCaptureFailed = true;
        return;
    }

    try {
        if (!cData->retainImageDefinition(generation, *data)) {
            if (cData->imageDefinitionCaptureFailed)
                cData->typedEntityCaptureFailed = true;
            return;
        }
        ++cData->imageDefinitionRetainedRecords;
        cData->imageDefinitionRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->imageDefinitionCaptureFailed = true;
        cData->typedEntityCaptureFailed = true;
        return;
    }

    std::size_t pathBytes = data->name.size();
    if (pathBytes == std::numeric_limits<std::size_t>::max()) {
        cData->typedEntityCaptureFailed = true;
        return;
    }
    ++pathBytes; // include the string terminator in the logical estimate
    std::size_t updatedTotal = cData->typedEntityRetainedBytes;
    for (dx_ifaceImg* image : cData->images) {
        if (image == nullptr
            || image->sourceImportGeneration != generation
            || image->ref != data->handle)
            continue;
        if (image->retainedPathBytes > updatedTotal) {
            cData->typedEntityCaptureFailed = true;
            return;
        }
        updatedTotal -= image->retainedPathBytes;
        if (updatedTotal > TypedEntityCaptureMaxRetainedBytes
            || pathBytes > TypedEntityCaptureMaxRetainedBytes - updatedTotal) {
            cData->typedEntityCaptureFailed = true;
            return;
        }
        updatedTotal += pathBytes;
    }

    for (dx_ifaceImg* image : cData->images) {
        if (image == nullptr
            || image->sourceImportGeneration != generation
            || image->ref != data->handle)
            continue;
        const std::size_t previousPathBytes = image->retainedPathBytes;
        try {
            image->path.assign(data->name);
        } catch (...) {
            cData->typedEntityCaptureFailed = true;
            return;
        }
        image->retainedPathBytes = pathBytes;
        cData->typedEntityRetainedBytes =
            cData->typedEntityRetainedBytes - previousPathBytes + pathBytes;
    }
}

void dx_iface::linkUnderlay(const DRW_UnderlayDefinition* data) {
    if (data == nullptr || cData == nullptr
        || cData->underlayDefinitionCaptureFailed)
        return;
    const std::uint64_t generation = cData->importGeneration;
    if (data->handle == 0u || data->handle == DRW::NoHandle) {
        cData->underlayDefinitionCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = sizeof(std::pair<
        const dx_data::UnderlayDefinitionKey, DRW_UnderlayDefinition>)
        + 3u * sizeof(void*);
    if (data->filename.size() == std::numeric_limits<std::size_t>::max()
        || data->sheetName.size() == std::numeric_limits<std::size_t>::max()
        || !addTableEntryRetainedBytes(*data, estimatedBytes)
        || !addAssociativeRetainedBytes(data->filename.size() + 1u,
                                        estimatedBytes)
        || !addAssociativeRetainedBytes(data->sheetName.size() + 1u,
                                        estimatedBytes)
        || cData->underlayDefinitionRetainedRecords
            >= ImageDefinitionCaptureMaxRecords
        || cData->underlayDefinitions.size()
            >= ImageDefinitionCaptureMaxRecords
        || cData->underlayDefinitionRetainedBytes
            > ImageDefinitionCaptureMaxRetainedBytes
        || estimatedBytes > ImageDefinitionCaptureMaxRetainedBytes
            - cData->underlayDefinitionRetainedBytes) {
        cData->underlayDefinitionCaptureFailed = true;
        return;
    }

    const dx_data::UnderlayDefinitionKey key{generation, data->handle};
    try {
        const auto inserted = cData->underlayDefinitions.emplace(key, *data);
        if (!inserted.second) {
            cData->conflictingUnderlayDefinitions.insert(key);
            cData->underlayDefinitionCaptureFailed = true;
            return;
        }
        ++cData->underlayDefinitionRetainedRecords;
        cData->underlayDefinitionRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->underlayDefinitionCaptureFailed = true;
    }
}

void dx_iface::addAssociativeObject(
        const DRW_AssociativeObject& data) {
    if (cData == nullptr)
        return;
    if (cData->sourceFormat != dx_source_format::DXF) {
        if (cData->sourceFormat == dx_source_format::DWG) {
            dx_associativeDwgImportReceipt& receipt =
                cData->associativeDwgImport;
            if (receipt.generation != cData->importGeneration)
                receipt.captureFailed = true;
            incrementAssociativeCallbackCount(receipt.typedCallbacks,
                                              receipt);
            if (receipt.resourceLimitExceeded || receipt.captureFailed
                || cData->dwgAssociativeCaptureFailed)
                return;
            std::size_t estimatedBytes = 0;
            if (!estimateAssociativeTypedBytes(data, estimatedBytes)
                || cData->dwgAssociativeObjects.size()
                       >= kMaxAssociativeRecords
                || cData->dwgAssociativeTypedRetainedBytes
                       > kMaxAssociativeDxfRetainedBytes
                || estimatedBytes
                       > kMaxAssociativeDxfRetainedBytes
                             - cData->dwgAssociativeTypedRetainedBytes) {
                receipt.resourceLimitExceeded = true;
                cData->dwgAssociativeCaptureFailed = true;
                return;
            }
            try {
                cData->dwgAssociativeObjects.push_back(data);
                cData->dwgAssociativeTypedRetainedBytes += estimatedBytes;
                receipt.retainedBytes += estimatedBytes;
            } catch (...) {
                receipt.captureFailed = true;
                cData->dwgAssociativeCaptureFailed = true;
            }
        }
        return;
    }
    dx_associativeDxfImportReceipt& receipt = cData->associativeDxfImport;
    if (receipt.generation != cData->importGeneration)
        receipt.captureFailed = true;
    incrementAssociativeCallbackCount(receipt.typedCallbacks, receipt);
    if (receipt.resourceLimitExceeded || receipt.captureFailed)
        return;
    std::size_t estimatedBytes = 0;
    if (!estimateAssociativeTypedBytes(data, estimatedBytes)
        || receipt.retainedBytes > kMaxAssociativeDxfRetainedBytes
        || estimatedBytes > kMaxAssociativeDxfRetainedBytes
                               - receipt.retainedBytes) {
        receipt.resourceLimitExceeded = true;
        return;
    }
    try {
        cData->associativeObjects.push_back(data);
        receipt.retainedBytes += estimatedBytes;
    } catch (...) {
        receipt.captureFailed = true;
    }
}

void dx_iface::addSpatialFilter(const DRW_SpatialFilter& data) {
    if (cData == nullptr)
        return;
    dx_spatialFilterImportReceipt& receipt = cData->spatialFilterImport;
    if (receipt.generation != cData->importGeneration
        || cData->sourceFormat == dx_source_format::Unknown)
        receipt.captureFailed = true;
    if (receipt.typedCallbacks >= kMaxAdapterSpatialFilterRecords) {
        receipt.resourceLimitExceeded = true;
        return;
    }
    ++receipt.typedCallbacks;
    if (receipt.resourceLimitExceeded || receipt.captureFailed)
        return;

    std::size_t estimatedBytes = 0;
    if (!estimateSpatialFilterTypedBytes(data, estimatedBytes)
        || receipt.retainedBytes > kMaxAdapterSpatialFilterRetainedBytes
        || estimatedBytes > kMaxAdapterSpatialFilterRetainedBytes
                                   - receipt.retainedBytes) {
        receipt.resourceLimitExceeded = true;
        return;
    }
    try {
        cData->spatialFilters.push_back(data);
        receipt.retainedBytes += estimatedBytes;
    } catch (...) {
        receipt.captureFailed = true;
    }
}

void dx_iface::addAcShHistoryObject(const DRW_AcShHistoryObject& data) {
    if (cData == nullptr || cData->acshHistoryCaptureFailed)
        return;
    if (cData->acshHistoryObjects.size() >= kMaxAdapterAcShHistoryRecords) {
        cData->acshHistoryCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0;
    if (!estimateAcShHistoryTypedBytes(data, estimatedBytes)
        || cData->acshHistoryRetainedBytes
            > kMaxAdapterAcShHistoryRetainedBytes
        || estimatedBytes > kMaxAdapterAcShHistoryRetainedBytes
                               - cData->acshHistoryRetainedBytes) {
        cData->acshHistoryCaptureFailed = true;
        return;
    }
    try {
        cData->acshHistoryObjects.push_back(data);
        cData->acshHistoryRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->acshHistoryCaptureFailed = true;
    }
}

void dx_iface::addEvaluationGraph(const DRW_EvaluationGraph& data) {
    if (cData == nullptr || cData->evaluationGraphCaptureFailed)
        return;
    if (cData->evaluationGraphs.size() >= kMaxAdapterEvaluationGraphRecords) {
        cData->evaluationGraphCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0;
    if (!estimateEvaluationGraphTypedBytes(data, estimatedBytes)
        || cData->evaluationGraphRetainedBytes
            > kMaxAdapterEvaluationGraphRetainedBytes
        || estimatedBytes > kMaxAdapterEvaluationGraphRetainedBytes
                               - cData->evaluationGraphRetainedBytes) {
        cData->evaluationGraphCaptureFailed = true;
        return;
    }
    try {
        cData->evaluationGraphs.push_back(data);
        cData->evaluationGraphRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->evaluationGraphCaptureFailed = true;
    }
}

void dx_iface::addBlockRepresentationData(
        const DRW_BlockRepresentationData& data) {
    if (cData == nullptr || cData->blockRepresentationDataCaptureFailed)
        return;
    if (cData->blockRepresentationData.size()
        >= kMaxAdapterDynamicBlockRecords) {
        cData->blockRepresentationDataCaptureFailed = true;
        return;
    }
    if (cData->blockRepresentationDataRetainedBytes
        > DRW::kMaxDxfBinaryPayloadBytes
        || sizeof(DRW_BlockRepresentationData)
            > DRW::kMaxDxfBinaryPayloadBytes
                - cData->blockRepresentationDataRetainedBytes) {
        cData->blockRepresentationDataCaptureFailed = true;
        return;
    }
    try {
        cData->blockRepresentationData.push_back(data);
        cData->blockRepresentationDataRetainedBytes
            += sizeof(DRW_BlockRepresentationData);
    } catch (...) {
        cData->blockRepresentationDataCaptureFailed = true;
    }
}

void dx_iface::addDynamicBlockObject(const DRW_DynamicBlockObject& data) {
    if (cData == nullptr || cData->dynamicBlockCaptureFailed)
        return;
    if (cData->dynamicBlockObjects.size() >= kMaxAdapterDynamicBlockRecords) {
        cData->dynamicBlockCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0;
    if (!estimateDynamicBlockTypedBytes(data, estimatedBytes)
        || cData->dynamicBlockRetainedBytes
            > kMaxAdapterDynamicBlockRetainedBytes
        || estimatedBytes > kMaxAdapterDynamicBlockRetainedBytes
                               - cData->dynamicBlockRetainedBytes) {
        cData->dynamicBlockCaptureFailed = true;
        return;
    }
    try {
        cData->dynamicBlockObjects.push_back(data);
        cData->dynamicBlockRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->dynamicBlockCaptureFailed = true;
    }
}

void dx_iface::rejectStandardDwgObjectCapture() noexcept {
    if (cData != nullptr) {
        cData->m_standardDwgObjectCaptureFailed = true;
        cData->dwgReadOutcome.standardObjectCaptureFailed = true;
    }
}

void dx_iface::retainStandardDwgAppIdSource(const DRW_AppId& data) {
    if (cData == nullptr || cData->m_standardDwgObjectCaptureFailed
        || cData->sourceFormat != dx_source_format::DWG
        || cData->importGeneration == 0u
        || cData->importGeneration <= cData->m_standardDwgNamesClosedThrough)
        return;
    try {
        std::size_t bytes = 0u, items = 0u;
        const dx_data::StandardDwgFrameKey key{cData->importGeneration, data.handle};
        const auto names = cData->m_standardDwgAppIdSources.size()
            + cData->m_standardDwgLayerSources.size();
        if (data.handle == 0u || data.handle == DRW::NoHandle
            || cData->m_standardDwgAppIdSources.count(key) != 0u
            || cData->m_standardDwgObjectFrames.count(key) != 0u
            || cData->m_standardDwgLayerSources.count(key) != 0u
            || names >= StandardDwgObjectCaptureMaxRecords
            || cData->m_standardDwgObjectFrames.size()
                >= StandardDwgObjectCaptureMaxRecords
                    - names
            || !estimateAppIdTypedBytes(data, bytes, items)
            || !addAssociativeRetainedBytes(
                sizeof(dx_data::StandardDwgFrameKey) + 6u * sizeof(void*), bytes)
            || !standardDwgCaptureFits(cData->m_standardDwgObjectRetainedBytes, bytes)) {
            rejectStandardDwgObjectCapture();
            return;
        }
        auto snapshot = std::make_shared<const DRW_AppId>(data);
        cData->m_standardDwgAppIdSources.emplace(key, std::move(snapshot));
        cData->m_standardDwgObjectRetainedBytes += bytes;
    } catch (...) {
        rejectStandardDwgObjectCapture();
    }
}

void dx_iface::retainStandardDwgLayerSource(const DRW_Layer& data) {
    if (cData == nullptr || cData->m_standardDwgObjectCaptureFailed
        || cData->sourceFormat != dx_source_format::DWG
        || cData->importGeneration == 0u
        || cData->importGeneration <= cData->m_standardDwgNamesClosedThrough)
        return;
    try {
        std::size_t bytes = 0u, items = 0u;
        const dx_data::StandardDwgFrameKey key{cData->importGeneration, data.handle};
        const auto names = cData->m_standardDwgAppIdSources.size()
            + cData->m_standardDwgLayerSources.size();
        if (data.handle == 0u || data.handle == DRW::NoHandle
            || cData->m_standardDwgAppIdSources.count(key) != 0u
            || cData->m_standardDwgLayerSources.count(key) != 0u
            || cData->m_standardDwgObjectFrames.count(key) != 0u
            || names >= StandardDwgObjectCaptureMaxRecords
            || cData->m_standardDwgObjectFrames.size() >= StandardDwgObjectCaptureMaxRecords - names
            || !estimateLayerTypedBytes(data, bytes, items)
            || !addAssociativeRetainedBytes(
                sizeof(dx_data::StandardDwgFrameKey) + 6u * sizeof(void*), bytes)
            || !standardDwgCaptureFits(cData->m_standardDwgObjectRetainedBytes, bytes)) {
            rejectStandardDwgObjectCapture();
            return;
        }
        auto snapshot = std::make_shared<const DRW_Layer>(data);
        cData->m_standardDwgLayerSources.emplace(key, std::move(snapshot));
        cData->m_standardDwgObjectRetainedBytes += bytes;
    } catch (...) {
        rejectStandardDwgObjectCapture();
    }
}
