/******************************************************************************
**  dwg2dxf - Program to convert dwg/dxf to dxf(ascii & binary)              **
**                                                                           **
**  Copyright (C) 2015 José F. Soriano, rallazz@gmail.com                    **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#line 104
namespace {
struct DwgAssociativeEntityLocation {
    const DRW_Entity* entity{nullptr};
    const dx_ifaceBlock* block{nullptr};
};

struct DwgConstraintActionMembership {
    std::uint32_t m_groupHandle{0u};
    std::size_t m_references{0u};
    bool m_multipleGroups{false};
};

struct DwgAssociativeActionMembership {
    std::uint32_t m_networkHandle{0u};
    std::size_t m_references{0u};
    std::size_t m_ownedReferences{0u};
    bool m_multipleNetworks{false};
};

using DwgAssociativeObjectMap =
    std::unordered_map<std::uint32_t, const DRW_AssociativeObject*>;
using DwgAssociativeBlockRecordMap =
    std::unordered_map<std::uint32_t, const DRW_Block_Record*>;

// All indexes refer to the same retained AC1024 import range. Keep them local
// to the audit so partial results can never be reused by a later import.
class DwgAssociativeAudit {
public:
    explicit DwgAssociativeAudit(const dx_data& source,
                                 dx_associativeDwgImportReceipt& result)
        : data(source), receipt(result) {}

    void run(std::size_t retained);

private:
    using Prefix = DRW_AssociativePrefixStatus::Kind;
    using Object = DRW_AssociativeObject;
    enum class DependencyKind { Value, Regular };
    enum class TargetKind { Unknown, Dimension, BlockParameter };
    struct OwnerRoute {
        std::uint32_t network{0u};
        bool group{false};
        bool verified{false};
    };

    static bool isRecord(const Object& object, const char* fullName,
                         const char* shortName) {
        return sameAsciiName(object.m_recordName, fullName)
            || sameAsciiName(object.m_recordName, shortName);
    }

    static bool hasCompletePrefix(const Object& object, Prefix kind);
    static bool hasCompleteActionList(const Object& network);
    static bool hasGroupAction(const Object& group, std::uint32_t handle);
    static bool isGroupGeometry(const Object& group, const Object& dependency);
    static bool reciprocalLink(const Object& source, const Object& target,
                               bool read);
    static bool verified(bool valid, std::size_t& counter) {
        if (valid)
            ++counter;
        return valid;
    }

    void auditEmptyActionReferences();
    void indexNetworks(std::size_t retained);
    void auditNetworkOwners();
    void auditNetworkActions();
    void auditNetworkParents();
    bool indexEntities();
    bool hasEntityOwnerRoute(const DwgAssociativeEntityLocation& location) const;
    void auditConstraintGroups(bool inventoryComplete);
    void auditConstraintNodes(const Object& group, bool& nodesComplete,
                              bool& geometryComplete);
    bool auditGeometryDependencies(const Object& group);
    bool auditGeometryLink(const Object& group, const Object& dependency,
                           std::uint32_t handle, bool read);
    bool indexActionMemberships();
    bool hasNetworkMembership(const Object& action) const;
    OwnerRoute dependencyOwner(const Object& dependency, DependencyKind kind) const;
    bool auditLink(const Object& dependency, DependencyKind kind,
                   std::uint32_t ownerNetwork, std::uint32_t targetHandle,
                   bool read);
    void auditValueDependencies();
    bool auditValueTarget(const Object& dependency, std::uint32_t ownerNetwork);
    void auditDependencies(bool inventoryComplete);
    bool indexDynamicObjects();
    bool auditDependencyTarget(const Object& dependency, TargetKind& kind,
                               std::size_t& reactorWork);
    bool auditDependencyBody(const Object& dependency, TargetKind kind);
    void auditDimensionEdges();

    const dx_data& data;
    dx_associativeDwgImportReceipt& receipt;
    DwgAssociativeObjectMap byHandle;
    DwgAssociativeObjectMap networksByHandle;
    DwgAssociativeBlockRecordMap blockRecordsByHandle;
    bool blockRecordHandlesUnique{false};
    bool blockRecordControlMembershipComplete{false};
    std::unordered_map<std::uint32_t, std::size_t> dependencyBodyOwners;
    std::unordered_map<std::uint32_t, DwgAssociativeEntityLocation> entities;
    std::unordered_map<std::uint32_t, DwgAssociativeActionMembership> networkActions;
    std::unordered_map<std::uint32_t, DwgConstraintActionMembership> groupActions;
    std::unordered_map<std::uint32_t, const DRW_DynamicBlockObject*> dynamicObjects;
    std::unordered_map<std::uint32_t, const DRW_EvaluationGraph*> evaluationGraphs;
    std::unordered_map<std::uint64_t, std::size_t> expressionReferences;
};

bool DwgAssociativeAudit::hasCompletePrefix(const Object& object, Prefix kind) {
    for (const auto& status : object.m_prefixStatuses) {
        if (status.m_kind == kind
            && status.m_status == DRW_AssociativePrefixStatus::ParseStatus::Complete)
            return true;
    }
    return false;
}

bool DwgAssociativeAudit::hasCompleteActionList(const Object& network) {
    if (!hasCompletePrefix(network, Prefix::AcDbAssocAction))
        return false;
    for (const auto& status : network.m_prefixStatuses) {
        if (status.m_kind == Prefix::AcDbAssocNetwork
            && status.m_status == DRW_AssociativePrefixStatus::ParseStatus::Complete
            && status.m_decodedCountValue >= 0
            && static_cast<std::size_t>(status.m_decodedCountValue)
                == network.m_actions.size())
            return true;
    }
    return false;
}

void DwgAssociativeAudit::indexNetworks(std::size_t retained) {
    networksByHandle.reserve(retained);
    bool networkDictionaryEntriesComplete = true;
    for (std::size_t index = receipt.typedRange.begin;
         index < receipt.typedRange.end; ++index) {
        const Object& object = data.dwgAssociativeObjects[index];
        if (isRecord(object, "ACDBASSOCNETWORK", "ASSOCNETWORK")) {
            networksByHandle.emplace(object.handle, &object);
            ++receipt.associativeNetworkRecords;
            if (object.m_owningNetworkHandle == 0u)
                ++receipt.associativeNetworkRootRecords;
            ++receipt.associativeNetworkDictionaryEntryReferences;
            if (data.hasCompleteDwgDictionaryEntry(
                    object.parentHandle, "ACAD_ASSOCNETWORK",
                    object.handle))
                ++receipt.associativeNetworkDictionaryEntriesVerified;
            else
                networkDictionaryEntriesComplete = false;
        }
    }
    receipt.associativeNetworkDictionaryEntryClosureComplete =
        receipt.associativeNetworkRecords > 0u
        && networkDictionaryEntriesComplete
        && receipt.associativeNetworkDictionaryEntriesVerified
            == receipt.associativeNetworkDictionaryEntryReferences;
}

void DwgAssociativeAudit::auditNetworkOwners() {
    bool networkDictionaryOwnerChainsComplete =
        receipt.associativeNetworkRecords > 0u;
    const std::uint32_t nodHandle = data.namedObjectDictionary.handle;
    std::uint32_t nodOwnerHandle = DRW::NoHandle;
    const bool nodReady = data.hasNamedObjectDictionary
        && data.associativeDxfImport.namedObjectDictionaryCallbackSeen
        && !data.associativeDxfImport.namedObjectDictionaryCallbackAmbiguous
        && nodHandle != 0u && nodHandle != DRW::NoHandle
        && data.namedObjectDictionary.parentHandle == 0u
        && data.namedObjectDictionary.hasCompleteDwgEntries()
        && data.getCompleteDwgDictionaryOwner(nodHandle, nodOwnerHandle)
        && nodOwnerHandle == 0u;
    blockRecordControlMembershipComplete =
        data.hasCompleteDwgBlockRecordControlMembership();
    blockRecordHandlesUnique =
        data.blockRecords.size() <= kMaxAdapterBasicTableRecords;
    if (blockRecordHandlesUnique) {
        blockRecordsByHandle.reserve(data.blockRecords.size());
        for (const DRW_Block_Record& record : data.blockRecords) {
            if (record.handle == 0u || record.handle == DRW::NoHandle
                || record.tType != DRW::BLOCK_RECORD
                || !blockRecordsByHandle.emplace(
                    record.handle, &record).second) {
                blockRecordHandlesUnique = false;
                break;
            }
        }
    }
    std::size_t ownerChainWork = 0u;
    std::unordered_set<std::uint32_t> visitedDictionaries;
    visitedDictionaries.reserve(8u);
    for (const auto& networkEntry : networksByHandle) {
        const Object& network = *networkEntry.second;
        ++receipt.associativeNetworkDictionaryOwnerChainReferences;
        visitedDictionaries.clear();
        std::uint32_t currentDictionary = network.parentHandle;
        bool chainAnchored = false;
        while (true) {
            if (ownerChainWork >= kMaxAssociativeDwgOwnerChainWork) {
                receipt.associativeNetworkDictionaryOwnerChainLimitExceeded = true;
                networkDictionaryOwnerChainsComplete = false;
                break;
            }
            ++ownerChainWork;
            if (currentDictionary == 0u
                || currentDictionary == DRW::NoHandle
                || !visitedDictionaries.insert(currentDictionary).second) {
                networkDictionaryOwnerChainsComplete = false;
                break;
            }

            std::uint32_t ownerHandle = DRW::NoHandle;
            if (!data.getCompleteDwgDictionaryOwner(
                    currentDictionary, ownerHandle)
                || ownerHandle == 0u || ownerHandle == DRW::NoHandle) {
                networkDictionaryOwnerChainsComplete = false;
                break;
            }

            if (nodReady && ownerHandle == nodHandle) {
                if (data.hasCompleteDwgDictionaryEntry(
                        nodHandle, "ACAD_ASSOCNETWORK",
                        currentDictionary)) {
                    ++receipt.associativeNetworkDictionaryOwnerEdgesVerified;
                    ++receipt.associativeNetworkDictionaryNodAnchorsVerified;
                    chainAnchored = true;
                }
                networkDictionaryOwnerChainsComplete &= chainAnchored;
                break;
            }

            std::uint32_t parentDictionaryOwner = DRW::NoHandle;
            if (data.getCompleteDwgDictionaryOwner(
                    ownerHandle, parentDictionaryOwner)) {
                if (!data.hasCompleteDwgDictionaryEntry(
                        ownerHandle, "ACAD_ASSOCNETWORK",
                        currentDictionary)) {
                    networkDictionaryOwnerChainsComplete = false;
                    break;
                }
                ++receipt.associativeNetworkDictionaryOwnerEdgesVerified;
                currentDictionary = ownerHandle;
                continue;
            }

            const auto blockRecord = blockRecordsByHandle.find(ownerHandle);
            if (blockRecordControlMembershipComplete
                && blockRecordHandlesUnique
                && blockRecord != blockRecordsByHandle.end()
                && blockRecord->second->xDictHandle
                    == currentDictionary) {
                ++receipt.associativeNetworkDictionaryOwnerEdgesVerified;
                ++receipt.associativeNetworkDictionaryBlockRecordAnchorsVerified;
                chainAnchored = true;
            }
            networkDictionaryOwnerChainsComplete &= chainAnchored;
            break;
        }
    }
    receipt.associativeNetworkDictionaryOwnerChainsComplete =
        networkDictionaryOwnerChainsComplete
        && !receipt.associativeNetworkDictionaryOwnerChainLimitExceeded
        && receipt.associativeNetworkDictionaryOwnerChainReferences
            == receipt.associativeNetworkRecords
        && receipt.associativeNetworkDictionaryNodAnchorsVerified
            + receipt.associativeNetworkDictionaryBlockRecordAnchorsVerified
            == receipt.associativeNetworkDictionaryOwnerChainReferences;
}

void DwgAssociativeAudit::auditNetworkActions() {
    bool networkActionListsComplete = true;
    bool networkActionTargetsComplete = true;
    for (const auto& networkEntry : networksByHandle) {
        const Object& network = *networkEntry.second;
        if (!hasCompleteActionList(network)) {
            networkActionListsComplete = false;
            networkActionTargetsComplete = false;
            continue;
        }
        ++receipt.associativeNetworkActionListsParsed;
        if (network.m_actions.size()
            > kMaxAssociativeDwgActionReferences
                - receipt.associativeNetworkActionReferences) {
            receipt.associativeNetworkActionLimitExceeded = true;
            networkActionTargetsComplete = false;
            continue;
        }
        receipt.associativeNetworkActionReferences +=
            network.m_actions.size();

        std::unordered_set<std::uint32_t> uniqueActions;
        uniqueActions.reserve(network.m_actions.size());
        for (const DRW_AssociativeHandleRef& actionRef : network.m_actions) {
            if (actionRef.m_handle == 0u
                || actionRef.m_handle == DRW::NoHandle
                || !uniqueActions.insert(actionRef.m_handle).second) {
                networkActionTargetsComplete = false;
                continue;
            }
            const auto actionIt = byHandle.find(actionRef.m_handle);
            if (actionIt == byHandle.end()) {
                networkActionTargetsComplete = false;
                continue;
            }
            const Object& action = *actionIt->second;
            if (isRecord(action, "ACDBASSOCNETWORK", "ASSOCNETWORK")) {
                const auto childNetwork = networksByHandle.find(action.handle);
                if (!hasCompletePrefix(action, Prefix::AcDbAssocAction)
                    || actionRef.m_isOwned
                    || childNetwork == networksByHandle.end()
                    || action.m_owningNetworkHandle != network.handle) {
                    networkActionTargetsComplete = false;
                    continue;
                }
                ++receipt.associativeNetworkParentEdgesVerified;
            } else if (isRecord(action, "ACDBASSOC2DCONSTRAINTGROUP",
                                "ASSOC2DCONSTRAINTGROUP")
                       || isRecord(action, "ACDBASSOCVARIABLE",
                                   "ASSOCVARIABLE")) {
                if (!hasCompletePrefix(action, Prefix::AcDbAssocAction)
                    || !actionRef.m_isOwned
                    || action.m_owningNetworkHandle != network.handle
                    || action.parentHandle != network.handle) {
                    networkActionTargetsComplete = false;
                    continue;
                }
            } else {
                networkActionTargetsComplete = false;
                continue;
            }
            ++receipt.associativeNetworkActionTargetsVerified;
        }
    }
    receipt.associativeNetworkActionClosureComplete =
        receipt.associativeNetworkRecords > 0u
        && networkActionListsComplete && networkActionTargetsComplete
        && !receipt.associativeNetworkActionLimitExceeded
        && receipt.associativeNetworkActionListsParsed
            == receipt.associativeNetworkRecords
        && receipt.associativeNetworkActionTargetsVerified
            == receipt.associativeNetworkActionReferences;
}

void DwgAssociativeAudit::auditNetworkParents() {
    bool networkParentChainsComplete =
        receipt.associativeNetworkRecords > 0u
        && receipt.associativeNetworkRootRecords > 0u
        && receipt.associativeNetworkParentEdgesVerified
            == receipt.associativeNetworkRecords
                - receipt.associativeNetworkRootRecords;
    std::unordered_map<std::uint32_t, std::uint8_t> networkChainState;
    networkChainState.reserve(networksByHandle.size());
    std::vector<std::uint32_t> networkChain;
    for (const auto& networkEntry : networksByHandle) {
        std::uint32_t currentHandle = networkEntry.first;
        networkChain.clear();
        bool reachesRoot = false;
        while (networkChain.size() <= networksByHandle.size()) {
            const auto stateIt = networkChainState.find(currentHandle);
            if (stateIt != networkChainState.end()) {
                reachesRoot = stateIt->second == 2u;
                break;
            }
            const auto currentIt = networksByHandle.find(currentHandle);
            if (currentIt == networksByHandle.end())
                break;
            networkChainState.emplace(currentHandle, 1u);
            networkChain.push_back(currentHandle);
            const std::uint32_t parentHandle =
                currentIt->second->m_owningNetworkHandle;
            if (parentHandle == 0u) {
                reachesRoot = true;
                break;
            }
            if (parentHandle == DRW::NoHandle
                || networksByHandle.find(parentHandle)
                    == networksByHandle.end())
                break;
            currentHandle = parentHandle;
        }
        const std::uint8_t finalState = reachesRoot ? 2u : 3u;
        for (std::uint32_t handle : networkChain)
            networkChainState[handle] = finalState;
        if (!reachesRoot)
            networkParentChainsComplete = false;
    }
    receipt.associativeNetworkParentChainsComplete =
        networkParentChainsComplete
        && receipt.associativeNetworkActionClosureComplete
        && receipt.associativeNetworkDictionaryEntryClosureComplete;
}

bool DwgAssociativeAudit::indexActionMemberships() {
    networkActions.reserve(receipt.associativeNetworkActionReferences);
    std::size_t networkActionMembershipWork = 0u;
    bool complete =
        receipt.associativeNetworkActionClosureComplete
        && receipt.constraintGroupActionClosureComplete;
    for (const auto& networkEntry : networksByHandle) {
        const Object& network = *networkEntry.second;
        if (network.m_actions.size()
            > kMaxAssociativeDwgActionReferences
                - networkActionMembershipWork) {
            receipt.associativeValueDependencyLimitExceeded = true;
            complete = false;
            break;
        }
        networkActionMembershipWork += network.m_actions.size();
        for (const DRW_AssociativeHandleRef& actionRef : network.m_actions) {
            if (actionRef.m_handle == 0u
                || actionRef.m_handle == DRW::NoHandle) {
                complete = false;
                continue;
            }
            DwgAssociativeActionMembership& membership =
                networkActions[actionRef.m_handle];
            if (membership.m_references == 0u)
                membership.m_networkHandle = network.handle;
            else if (membership.m_networkHandle != network.handle)
                membership.m_multipleNetworks = true;
            ++membership.m_references;
            if (actionRef.m_isOwned)
                ++membership.m_ownedReferences;
        }
    }

    groupActions.reserve(receipt.constraintGroupActionReferences);
    std::size_t constraintActionMembershipWork = 0u;
    for (std::size_t index = receipt.typedRange.begin;
         index < receipt.typedRange.end; ++index) {
        const Object& group = data.dwgAssociativeObjects[index];
        if (!isRecord(group, "ACDBASSOC2DCONSTRAINTGROUP",
                      "ASSOC2DCONSTRAINTGROUP")
            || !group.m_constraintActionsParsed)
            continue;
        if (group.m_constraintActions.size()
            > kMaxAssociativeDwgActionReferences
                - constraintActionMembershipWork) {
            receipt.associativeValueDependencyLimitExceeded = true;
            complete = false;
            break;
        }
        constraintActionMembershipWork +=
            group.m_constraintActions.size();
        for (std::uint32_t actionHandle : group.m_constraintActions) {
            if (actionHandle == 0u || actionHandle == DRW::NoHandle) {
                complete = false;
                continue;
            }
            DwgConstraintActionMembership& membership =
                groupActions[actionHandle];
            if (membership.m_references == 0u)
                membership.m_groupHandle = group.handle;
            else if (membership.m_groupHandle != group.handle)
                membership.m_multipleGroups = true;
            ++membership.m_references;
        }
    }
    return complete;
}

bool DwgAssociativeAudit::hasNetworkMembership(const Object& action) const {
    const auto networkHandle = action.m_owningNetworkHandle;
    if (networkHandle == 0u || networkHandle == DRW::NoHandle
        || action.parentHandle != networkHandle)
        return false;
    const auto networkIt = networksByHandle.find(networkHandle);
    if (networkIt == networksByHandle.end()
        || !hasCompletePrefix(*networkIt->second, Prefix::AcDbAssocAction)
        || !hasCompletePrefix(*networkIt->second, Prefix::AcDbAssocNetwork))
        return false;
    const auto membership = networkActions.find(action.handle);
    return membership != networkActions.end()
        && membership->second.m_references == 1u
        && membership->second.m_ownedReferences == 1u
        && !membership->second.m_multipleNetworks
        && membership->second.m_networkHandle == networkHandle;
}

DwgAssociativeAudit::OwnerRoute DwgAssociativeAudit::dependencyOwner(
        const Object& dependency, DependencyKind kind) const {
    // Only nonzero, unique handles enter byHandle.
    const auto ownerIt = byHandle.find(dependency.parentHandle);
    if (ownerIt == byHandle.end())
        return {};
    const Object& owner = *ownerIt->second;
    const bool group = isRecord(owner, "ACDBASSOC2DCONSTRAINTGROUP",
                                "ASSOC2DCONSTRAINTGROUP");
    if (!hasCompletePrefix(owner, Prefix::AcDbAssocAction))
        return {};
    if (group) {
        const auto entry = groupActions.find(dependency.handle);
        if (!owner.m_constraintActionsParsed
            || owner.m_owningNetworkHandle == 0u
            || owner.m_owningNetworkHandle == DRW::NoHandle
            || entry == groupActions.end()
            || entry->second.m_references != 1u
            || entry->second.m_multipleGroups
            || entry->second.m_groupHandle != owner.handle)
            return {};
    } else {
        if (kind != DependencyKind::Value
            || !isRecord(owner, "ACDBASSOCVARIABLE", "ASSOCVARIABLE")
            || !owner.m_variableOwnedDependenciesParsed)
            return {};
        const auto& owned = owner.m_variableOwnedDependencies;
        if (std::count_if(owned.begin(), owned.end(), [&](const auto& ref) {
                return ref.m_isOwned && ref.m_handle == dependency.handle;
            }) != 1)
            return {};
    }
    // Value-edge diagnostics also compare the declared network when the
    // owner's own membership is incomplete.
    return {owner.m_owningNetworkHandle, group, hasNetworkMembership(owner)};
}

bool DwgAssociativeAudit::reciprocalLink(
        const Object& source, const Object& target, bool read) {
    return (read ? target.m_writeDependencyHandle : target.m_readDependencyHandle)
        == source.handle;
}

bool DwgAssociativeAudit::auditLink(
        const Object& dependency, DependencyKind kind, std::uint32_t ownerNetwork,
        std::uint32_t targetHandle, bool read) {
    if (targetHandle == 0u)
        return true;
    const bool value = kind == DependencyKind::Value;
    auto& references = value ? receipt.associativeValueDependencyLinkReferences
                             : receipt.associativeDependencyLinkReferences;
    if (references >= kMaxAssociativeDwgActionReferences) {
        if (value)
            receipt.associativeValueDependencyLimitExceeded = true;
        else
            receipt.associativeDependencyLimitExceeded = true;
        return false;
    }
    ++references;
    const auto target = byHandle.find(targetHandle);
    if (target == byHandle.end())
        return false;
    const Object& linked = *target->second;
    const bool expectedKind = value
        ? isRecord(linked, "ACDBASSOCVALUEDEPENDENCY", "ASSOCVALUEDEPENDENCY")
        : isRecord(linked, "ACDBASSOCDEPENDENCY", "ASSOCDEPENDENCY");
    if (!expectedKind || !hasCompletePrefix(linked, Prefix::AcDbAssocDependency))
        return false;

    // Count every check independently, including edges of incomplete graphs.
    const bool sameTarget = linked.m_dependencyHandle == dependency.m_dependencyHandle;
    const bool reciprocal = reciprocalLink(dependency, linked, read);
    bool complete = true;
    if (value) {
        ++receipt.associativeValueDependencyLinkTargetsVerified;
        complete &= verified(sameTarget,
            receipt.associativeValueDependencyLinkSourceEdgesVerified);
        complete &= verified(reciprocal,
            receipt.associativeValueDependencyLinkReciprocalEdgesVerified);
        const OwnerRoute owner = dependencyOwner(linked, kind);
        complete &= verified(owner.verified && owner.network == ownerNetwork,
            receipt.associativeValueDependencyLinkNetworkEdgesVerified);
    } else {
        ++receipt.associativeDependencyLinkTargetsVerified;
        complete &= verified(sameTarget,
            receipt.associativeDependencyLinkTargetEdgesVerified);
        complete &= verified(reciprocal,
            receipt.associativeDependencyLinkReciprocalEdgesVerified);
        complete &= verified(dependencyOwner(linked, kind).verified,
            receipt.associativeDependencyLinkOwnerRoutesVerified);
    }
    return complete;
}

bool DwgAssociativeAudit::auditValueTarget(
        const Object& dependency, std::uint32_t ownerNetwork) {
    ++receipt.associativeValueDependencyReferences;
    const auto target = byHandle.find(dependency.m_dependencyHandle);
    if (target == byHandle.end())
        return false;
    const Object& variable = *target->second;
    if (!isRecord(variable, "ACDBASSOCVARIABLE", "ASSOCVARIABLE")
        || !hasCompletePrefix(variable, Prefix::AcDbAssocAction)
        || !hasNetworkMembership(variable))
        return false;
    ++receipt.associativeValueDependencyTargetsVerified;
    const bool sameNetwork = verified(
        variable.m_owningNetworkHandle == ownerNetwork,
        receipt.associativeValueDependencyNetworkEdgesVerified);
    const bool backlink = verified(
        std::count(variable.reactorHandles.begin(), variable.reactorHandles.end(),
                   dependency.handle) == 1,
        receipt.associativeValueDependencyReactorBacklinksVerified);
    return sameNetwork && backlink;
}

void DwgAssociativeAudit::auditValueDependencies() {
    bool complete = indexActionMemberships();
    for (std::size_t index = receipt.typedRange.begin;
         index < receipt.typedRange.end; ++index) {
        const Object& dependency = data.dwgAssociativeObjects[index];
        if (!isRecord(dependency, "ACDBASSOCVALUEDEPENDENCY",
                      "ASSOCVALUEDEPENDENCY"))
            continue;
        if (receipt.associativeValueDependencyRecords
            >= kMaxAssociativeDwgActionReferences) {
            receipt.associativeValueDependencyLimitExceeded = true;
            complete = false;
            break;
        }
        ++receipt.associativeValueDependencyRecords;
        if (!hasCompletePrefix(dependency, Prefix::AcDbAssocDependency)) {
            complete = false;
            continue;
        }

        const OwnerRoute owner = dependencyOwner(dependency, DependencyKind::Value);
        if (owner.verified) {
            ++receipt.associativeValueDependencyOwnerRoutesVerified;
            if (owner.group)
                ++receipt.associativeValueDependencyGroupActionEdgesVerified;
            else
                ++receipt.associativeValueDependencyVariableOwnerEdgesVerified;
        } else {
            complete = false;
        }
        complete &= auditValueTarget(dependency, owner.network);
        complete &= auditLink(dependency, DependencyKind::Value,
            owner.network, dependency.m_readDependencyHandle, true);
        complete &= auditLink(dependency, DependencyKind::Value,
            owner.network, dependency.m_writeDependencyHandle, false);
    }
    receipt.associativeValueDependencyClosureComplete =
        receipt.associativeValueDependencyRecords > 0u
        && complete
        && !receipt.associativeValueDependencyLimitExceeded
        && receipt.associativeValueDependencyReferences
            == receipt.associativeValueDependencyRecords
        && receipt.associativeValueDependencyTargetsVerified
            == receipt.associativeValueDependencyRecords
        && receipt.associativeValueDependencyOwnerRoutesVerified
            == receipt.associativeValueDependencyRecords
        && receipt.associativeValueDependencyGroupActionEdgesVerified
            + receipt.associativeValueDependencyVariableOwnerEdgesVerified
            == receipt.associativeValueDependencyRecords
        && receipt.associativeValueDependencyNetworkEdgesVerified
            == receipt.associativeValueDependencyRecords
        && receipt.associativeValueDependencyReactorBacklinksVerified
            == receipt.associativeValueDependencyRecords
        && receipt.associativeValueDependencyLinkTargetsVerified
            == receipt.associativeValueDependencyLinkReferences
        && receipt.associativeValueDependencyLinkReciprocalEdgesVerified
            == receipt.associativeValueDependencyLinkReferences
        && receipt.associativeValueDependencyLinkSourceEdgesVerified
            == receipt.associativeValueDependencyLinkReferences
        && receipt.associativeValueDependencyLinkNetworkEdgesVerified
            == receipt.associativeValueDependencyLinkReferences;
}

bool DwgAssociativeAudit::hasEntityOwnerRoute(
        const DwgAssociativeEntityLocation& location) const {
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
            && layoutSymbolKey(owner->second->name) == expectedName;
    }
    if (entity.parentHandle == 0u
        || entity.parentHandle == DRW::NoHandle
        || location.block->parentHandle != entity.parentHandle
        || !blockRecordHandlesUnique
        || !blockRecordControlMembershipComplete)
        return false;
    return blockRecordsByHandle.find(entity.parentHandle)
        != blockRecordsByHandle.end();
}

void DwgAssociativeAudit::auditDimensionEdges() {
    if (receipt.dimensionDependencyBodies == 0u)
        return;

    for (std::size_t index = receipt.typedRange.begin;
         index < receipt.typedRange.end; ++index) {
        const Object& body = data.dwgAssociativeObjects[index];
        if (!isRecord(body, "ACDBASSOCDIMDEPENDENCYBODY",
                      "ASSOCDIMDEPENDENCYBODY"))
            continue;
        if (!body.m_dimensionDependencyBodyParsed
            || body.handle == 0u || body.handle == DRW::NoHandle
            || body.parentHandle == 0u
            || body.parentHandle == DRW::NoHandle)
            continue;
        const auto dependencyIt = byHandle.find(body.parentHandle);
        if (dependencyIt == byHandle.end())
            continue;
        const Object& dependency = *dependencyIt->second;
        const auto bodyReferenceCount =
            dependencyBodyOwners.find(body.handle);
        if (!isRecord(dependency, "ACDBASSOCDEPENDENCY",
                      "ASSOCDEPENDENCY")
            || dependency.m_dependencyBodyHandle != body.handle
            || bodyReferenceCount == dependencyBodyOwners.end()
            || bodyReferenceCount->second != 1u
            || !hasCompletePrefix(dependency, Prefix::AcDbAssocDependency))
            continue;
        ++receipt.bodyDependencyEdges;

        const auto groupIt = byHandle.find(dependency.parentHandle);
        if (groupIt == byHandle.end())
            continue;
        const Object& group = *groupIt->second;
        if (!isRecord(group, "ACDBASSOC2DCONSTRAINTGROUP",
                      "ASSOC2DCONSTRAINTGROUP")
            || !hasCompletePrefix(group, Prefix::AcDbAssocAction))
            continue;
        ++receipt.dependencyGroupEdges;

        if (group.m_owningNetworkHandle == 0u
            || group.m_owningNetworkHandle == DRW::NoHandle
            || group.parentHandle != group.m_owningNetworkHandle)
            continue;
        const auto networkIt = byHandle.find(
            group.m_owningNetworkHandle);
        if (networkIt == byHandle.end())
            continue;
        const Object& network = *networkIt->second;
        if (!isRecord(network, "ACDBASSOCNETWORK", "ASSOCNETWORK")
            || !hasCompletePrefix(network, Prefix::AcDbAssocAction)
            || !hasCompletePrefix(network, Prefix::AcDbAssocNetwork))
            continue;
        const std::size_t groupReferences = static_cast<std::size_t>(
            std::count_if(
                network.m_actions.begin(), network.m_actions.end(),
                [&group](const DRW_AssociativeHandleRef& action) {
                    return action.m_handle == group.handle;
                }));
        const std::size_t ownedGroupReferences = static_cast<std::size_t>(
            std::count_if(
                network.m_actions.begin(), network.m_actions.end(),
                [&group](const DRW_AssociativeHandleRef& action) {
                    return action.m_handle == group.handle
                        && action.m_isOwned;
                }));
        if (groupReferences != 1u || ownedGroupReferences != 1u)
            continue;
        ++receipt.groupNetworkEdges;
    }
    receipt.selectedGraphEdgesComplete =
        receipt.dimensionDependencyBodies > 0u
        && receipt.bodyDependencyEdges
            == receipt.dimensionDependencyBodies
        && receipt.dependencyGroupEdges
            == receipt.dimensionDependencyBodies
        && receipt.groupNetworkEdges
            == receipt.dimensionDependencyBodies;
}

bool DwgAssociativeAudit::indexDynamicObjects() {
    bool complete = true;
    dynamicObjects.reserve(data.dynamicBlockObjects.size());
    std::size_t dynamicAssociativeObjectWork = 0u;
    for (const DRW_DynamicBlockObject& object : data.dynamicBlockObjects) {
        const bool parameterTarget =
            object.m_kind
                == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
            || object.m_kind
                == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter;
        const bool parameterBody =
            object.m_kind
                == DRW_DynamicBlockObject::Kind::ParameterDependencyBody;
        if (!parameterTarget && !parameterBody)
            continue;
        if (dynamicAssociativeObjectWork
            >= kMaxAssociativeDwgActionReferences) {
            receipt.associativeDependencyLimitExceeded = true;
            complete = false;
            break;
        }
        ++dynamicAssociativeObjectWork;
        if (object.handle == 0u || object.handle == DRW::NoHandle
            || entities.find(object.handle)
                != entities.end()
            || !dynamicObjects.emplace(
                object.handle, &object).second) {
            complete = false;
        }
    }
    evaluationGraphs.reserve(data.evaluationGraphs.size());
    expressionReferences.reserve(data.evaluationGraphs.size());
    std::size_t evaluationGraphNodeWork = 0u;
    for (const DRW_EvaluationGraph& graph : data.evaluationGraphs) {
        if (graph.handle == 0u || graph.handle == DRW::NoHandle
            || byHandle.find(graph.handle) != byHandle.end()
            || dynamicObjects.find(graph.handle)
                != dynamicObjects.end()
            || !evaluationGraphs.emplace(
                graph.handle, &graph).second) {
            complete = false;
        }
        if (graph.m_nodes.size()
            > kMaxAssociativeDwgActionReferences
                - evaluationGraphNodeWork) {
            receipt.associativeDependencyLimitExceeded = true;
            complete = false;
            break;
        }
        evaluationGraphNodeWork += graph.m_nodes.size();
        for (const DRW_EvaluationGraphNode& node : graph.m_nodes) {
            if (node.m_expressionHandle == 0u
                || node.m_expressionHandle == DRW::NoHandle)
                continue;
            const std::uint64_t key =
                (static_cast<std::uint64_t>(graph.handle) << 32)
                | node.m_expressionHandle;
            ++expressionReferences[key];
        }
    }
    return complete;
}

bool DwgAssociativeAudit::auditDependencyTarget(
        const Object& dependency, TargetKind& kind, std::size_t& reactorWork) {
    ++receipt.associativeDependencyTargetReferences;
    if (dependency.m_dependencyHandle == 0u
        || dependency.m_dependencyHandle == DRW::NoHandle)
        return false;
    const auto handle = dependency.m_dependencyHandle;
    const auto entity = entities.find(handle);
    const auto dynamic = dynamicObjects.find(handle);
    bool ownerVerified = false;
    const std::vector<std::uint32_t>* reactors = nullptr;
    if (entity != entities.end() && dynamic == dynamicObjects.end()) {
        const DRW_Entity& target = *entity->second.entity;
        if ((target.eType == DRW::DIMLINEAR && dynamic_cast<const DRW_DimLinear*>(&target))
            || (target.eType == DRW::DIMDIAMETRIC
                && dynamic_cast<const DRW_DimDiametric*>(&target))) {
            kind = TargetKind::Dimension;
            ++receipt.associativeDependencyDimensionTargetsVerified;
            ownerVerified = hasEntityOwnerRoute(entity->second);
            reactors = &target.reactorHandles;
        }
    } else if (dynamic != dynamicObjects.end() && entity == entities.end()) {
        const auto& target = *dynamic->second;
        using Kind = DRW_DynamicBlockObject::Kind;
        if ((sameAsciiName(target.m_recordName, "BLOCKHORIZONTALCONSTRAINTPARAMETER")
             && target.m_kind == Kind::HorizontalConstraintParameter)
            || (sameAsciiName(target.m_recordName, "BLOCKVERTICALCONSTRAINTPARAMETER")
                && target.m_kind == Kind::VerticalConstraintParameter)) {
            kind = TargetKind::BlockParameter;
            ++receipt.associativeDependencyBlockParameterTargetsVerified;
            if (target.m_bodyFullyDecoded && target.parentHandle != 0u
                && target.parentHandle != DRW::NoHandle) {
                const auto graph = evaluationGraphs.find(target.parentHandle);
                const std::uint64_t key =
                    (static_cast<std::uint64_t>(target.parentHandle) << 32)
                    | target.handle;
                const auto reference = expressionReferences.find(key);
                ownerVerified = graph != evaluationGraphs.end()
                    && data.hasCompleteDwgDictionaryEntry(graph->second->parentHandle,
                        "ACAD_ENHANCEDBLOCK", graph->second->handle)
                    && reference != expressionReferences.end()
                    && reference->second == 1u;
                reactors = &target.reactorHandles;
            }
        }
    }
    if (ownerVerified)
        ++receipt.associativeDependencyTargetOwnerRoutesVerified;
    if (!reactors || reactors->size() > kMaxAssociativeDwgActionReferences - reactorWork) {
        receipt.associativeDependencyLimitExceeded = true;
        return false;
    }
    reactorWork += reactors->size();
    const bool backlink = verified(
        std::count(reactors->begin(), reactors->end(), dependency.handle) == 1,
        receipt.associativeDependencyReactorBacklinksVerified);
    return ownerVerified && backlink;
}

bool DwgAssociativeAudit::auditDependencyBody(
        const Object& dependency, TargetKind kind) {
    ++receipt.associativeDependencyBodyReferences;
    if (dependency.m_dependencyBodyHandle == 0u
        || dependency.m_dependencyBodyHandle == DRW::NoHandle)
        return false;
    bool complete = true;
    const auto bodyReferenceCount = dependencyBodyOwners.find(
        dependency.m_dependencyBodyHandle);
    const bool uniquelyOwnedBody =
        bodyReferenceCount != dependencyBodyOwners.end()
        && bodyReferenceCount->second == 1u;
    const auto associativeBody = byHandle.find(
        dependency.m_dependencyBodyHandle);
    const auto dynamicBody = dynamicObjects.find(dependency.m_dependencyBodyHandle);
    const bool dimensionBody =
        associativeBody != byHandle.end()
        && isRecord(*associativeBody->second,
                    "ACDBASSOCDIMDEPENDENCYBODY",
                    "ASSOCDIMDEPENDENCYBODY")
        && associativeBody->second->m_dimensionDependencyBodyParsed;
    const bool blockParameterBody =
        dynamicBody != dynamicObjects.end()
        && sameAsciiName(dynamicBody->second->m_recordName, "BLOCKPARAMDEPENDENCYBODY")
        && dynamicBody->second->m_kind
            == DRW_DynamicBlockObject::Kind::ParameterDependencyBody
        && dynamicBody->second->m_bodyFullyDecoded;
    if (dimensionBody && !blockParameterBody && kind == TargetKind::Dimension) {
        ++receipt.associativeDependencyDimensionBodiesVerified;
    } else if (blockParameterBody && !dimensionBody
               && kind == TargetKind::BlockParameter) {
        ++receipt.associativeDependencyBlockParameterBodiesVerified;
    } else {
        complete = false;
    }
    const DRW_TableEntry* bodyEntry = dimensionBody
        ? static_cast<const DRW_TableEntry*>(associativeBody->second)
        : blockParameterBody
            ? static_cast<const DRW_TableEntry*>(dynamicBody->second)
            : nullptr;
    if (!uniquelyOwnedBody || bodyEntry == nullptr
        || bodyEntry->parentHandle != dependency.handle) {
        complete = false;
    } else {
        ++receipt.associativeDependencyBodyOwnerEdgesVerified;
    }
    return complete;
}

void DwgAssociativeAudit::auditDependencies(bool inventoryComplete) {
    bool complete =
        !data.dynamicBlockCaptureFailed
        && !data.evaluationGraphCaptureFailed
        && inventoryComplete;
    complete &= indexDynamicObjects();
    std::size_t reactorWork = 0u;
    for (std::size_t index = receipt.typedRange.begin;
         index < receipt.typedRange.end; ++index) {
        const Object& dependency = data.dwgAssociativeObjects[index];
        if (!isRecord(dependency, "ACDBASSOCDEPENDENCY",
                      "ASSOCDEPENDENCY"))
            continue;
        if (receipt.associativeDependencyRecords
            >= kMaxAssociativeDwgActionReferences) {
            receipt.associativeDependencyLimitExceeded = true;
            complete = false;
            break;
        }
        ++receipt.associativeDependencyRecords;
        if (!hasCompletePrefix(dependency, Prefix::AcDbAssocDependency)) {
            complete = false;
            continue;
        }

        const OwnerRoute owner = dependencyOwner(dependency, DependencyKind::Regular);
        if (owner.verified) {
            ++receipt.associativeDependencyOwnerGroupRoutesVerified;
            ++receipt.associativeDependencyNetworkEdgesVerified;
        } else {
            complete = false;
        }

        TargetKind kind = TargetKind::Unknown;
        complete &= auditDependencyTarget(dependency, kind, reactorWork);
        complete &= auditDependencyBody(dependency, kind);
        complete &= auditLink(dependency, DependencyKind::Regular,
                              owner.network, dependency.m_readDependencyHandle, true);
        complete &= auditLink(dependency, DependencyKind::Regular,
                              owner.network, dependency.m_writeDependencyHandle, false);
    }
    receipt.associativeDependencyClosureComplete =
        receipt.associativeDependencyRecords > 0u
        && complete
        && !receipt.associativeDependencyLimitExceeded
        && receipt.associativeDependencyTargetReferences
            == receipt.associativeDependencyRecords
        && receipt.associativeDependencyDimensionTargetsVerified
            + receipt.associativeDependencyBlockParameterTargetsVerified
            == receipt.associativeDependencyRecords
        && receipt.associativeDependencyTargetOwnerRoutesVerified
            == receipt.associativeDependencyRecords
        && receipt.associativeDependencyOwnerGroupRoutesVerified
            == receipt.associativeDependencyRecords
        && receipt.associativeDependencyNetworkEdgesVerified
            == receipt.associativeDependencyRecords
        && receipt.associativeDependencyBodyReferences
            == receipt.associativeDependencyRecords
        && receipt.associativeDependencyDimensionBodiesVerified
            + receipt.associativeDependencyBlockParameterBodiesVerified
            == receipt.associativeDependencyRecords
        && receipt.associativeDependencyBodyOwnerEdgesVerified
            == receipt.associativeDependencyRecords
        && receipt.associativeDependencyReactorBacklinksVerified
            == receipt.associativeDependencyRecords
        && receipt.associativeDependencyLinkTargetsVerified
            == receipt.associativeDependencyLinkReferences
        && receipt.associativeDependencyLinkReciprocalEdgesVerified
            == receipt.associativeDependencyLinkReferences
        && receipt.associativeDependencyLinkTargetEdgesVerified
            == receipt.associativeDependencyLinkReferences
        && receipt.associativeDependencyLinkOwnerRoutesVerified
            == receipt.associativeDependencyLinkReferences;
    auditDimensionEdges();
}
}
