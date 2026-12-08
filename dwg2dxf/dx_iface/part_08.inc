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

#include <iostream>
#include <algorithm>
#include <charconv>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include "../dx_iface.h"
#include "../dx_partial_dwg_integrity.h"
#include "intern/dwgreader.h"
#include "intern/dwg_table_model.h"
#include "../dwg_table_projection_ac1018_candidate.h"
#include "../dx_ac1024_byblock_material_wire.h"
#include "../dx_ac1024_material_eed_wire.h"
#include "../dx_ac1024_aerial_appid_wire.h"
#include "../dx_ac1024_aerial_tile_wire.h"
#include "../dx_ac1024_mechanical_tile_wire.h"
#include "../dx_ac1024_aerial_fbxasset_wire.h"
#include "../dx_ac1024_aerial_advmaterial_wire.h"
#include "../dx_ac1014_dictionaryvar_wire.h"
#include "../dx_legacy_mlinestyle_wire.h"
#include "../dx_ac1021_dictionaryvar_wire.h"
#include "../dx_ac1024_dictionaryvar_wire.h"
#include "../dx_current_tablestyle_reference.h"
#include "../dx_ac1024_mentalray_wire.h"
#include "../dx_ac1024_mleaderstyle_wire.h"
#include "../dx_ac1024_mlinestyle_wire.h"
#include "../dx_ac1024_renderglobal_wire.h"
#include "../dx_ac1024_tablestyle_wire.h"
#include "../dx_ac1024_visualstyle_wire.h"
#include "../dx_ac1027_plotstyle_wire.h"
#include "../dx_ac1027_material_wire.h"
#include "../dx_ac1027_layer_wire.h"
#include "../dx_wide_dictionary_source.h"
#include "../dx_raster_dwg_wire.h"
#include "../dx_layerstates_dwg_wire.h"
#include "../dx_mline_dictionary_source_live.h"
#include "../dx_sunstudy_dxf_profile.h"
#include "../dx_mline_layer_source_live.h"
#include "intern/dwg_ac1024_oda_line_source.h"
#include "../dx_mline_ltype_source_live.h"
#include "../dx_legacy_blockref_source_relation.h"
#include "../dx_layout_associations.h"
#include "../dx_legacy_layout_wire.h"
#include "../dx_legacy_block_record_wire.h"
#include "../dx_standard_output.h"
#include "../dx_material_body.h"
#include "../dx_legacy_identity_join.h"
#include "../dx_legacy_attribute_compound_join.h"
#include "../dx_raster_output.h"
#include "../dx_symbol_output.h"
#include "../dx_symbol_name_key.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/drw_dbg.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/sabheader.h"
#include "intern/dwgreader.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfmleadercolor.h"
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

void auditAssociativeDwgNetworkClosure(
        dx_data& data, dx_associativeDwgImportReceipt& receipt,
        std::size_t retained, const DwgAssociativeObjectMap& byHandle,
        DwgAssociativeObjectMap& networksByHandle,
        DwgAssociativeBlockRecordMap& blockRecordsByHandle,
        bool& blockRecordHandlesUnique,
        bool& blockRecordControlMembershipComplete) {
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
    const auto hasCompletePrefixCount = [](
            const DRW_AssociativeObject& object,
            DRW_AssociativePrefixStatus::Kind kind,
            std::size_t count) {
        return std::any_of(
            object.m_prefixStatuses.begin(), object.m_prefixStatuses.end(),
            [kind, count](const DRW_AssociativePrefixStatus& status) {
                return status.m_kind == kind
                    && status.m_status
                        == DRW_AssociativePrefixStatus::ParseStatus::Complete
                    && status.m_decodedCountValue >= 0
                    && static_cast<std::size_t>(
                           status.m_decodedCountValue) == count;
            });
    };

    networksByHandle.reserve(retained);
    bool networkDictionaryEntriesComplete = true;
    for (std::size_t index = receipt.typedRange.begin;
         index < receipt.typedRange.end; ++index) {
        const DRW_AssociativeObject& object =
            data.dwgAssociativeObjects[index];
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
        const DRW_AssociativeObject& network = *networkEntry.second;
        ++receipt.associativeNetworkDictionaryOwnerChainReferences;
        visitedDictionaries.clear();
        std::uint32_t currentDictionary = network.parentHandle;
        bool chainAnchored = false;
        while (true) {
            if (ownerChainWork >= kMaxAssociativeDwgOwnerChainWork) {
                receipt.associativeNetworkDictionaryOwnerChainLimitExceeded =
                    true;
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
                    ++receipt
                        .associativeNetworkDictionaryOwnerEdgesVerified;
                    ++receipt
                        .associativeNetworkDictionaryNodAnchorsVerified;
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
                ++receipt
                    .associativeNetworkDictionaryOwnerEdgesVerified;
                currentDictionary = ownerHandle;
                continue;
            }

            const auto blockRecord = blockRecordsByHandle.find(ownerHandle);
            if (blockRecordControlMembershipComplete
                && blockRecordHandlesUnique
                && blockRecord != blockRecordsByHandle.end()
                && blockRecord->second->xDictHandle
                    == currentDictionary) {
                ++receipt
                    .associativeNetworkDictionaryOwnerEdgesVerified;
                ++receipt
                    .associativeNetworkDictionaryBlockRecordAnchorsVerified;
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
            + receipt
                .associativeNetworkDictionaryBlockRecordAnchorsVerified
            == receipt.associativeNetworkDictionaryOwnerChainReferences;

    bool networkActionListsComplete = true;
    bool networkActionTargetsComplete = true;
    for (const auto& networkEntry : networksByHandle) {
        const DRW_AssociativeObject& network = *networkEntry.second;
        if (!hasCompletePrefix(
                network, DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
            || !hasCompletePrefixCount(
                network, DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork,
                network.m_actions.size())) {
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
            const DRW_AssociativeObject& action = *actionIt->second;
            if (isRecord(action, "ACDBASSOCNETWORK", "ASSOCNETWORK")) {
                const auto childNetwork = networksByHandle.find(action.handle);
                if (!hasCompletePrefix(
                        action,
                        DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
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
                if (!hasCompletePrefix(
                        action,
                        DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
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

void auditAssociativeDwgValueDependencies(
        const dx_data& data, dx_associativeDwgImportReceipt& receipt,
        const DwgAssociativeObjectMap& byHandle,
        const DwgAssociativeObjectMap& networksByHandle,
        std::unordered_map<std::uint32_t,
            DwgAssociativeActionMembership>& actionMembershipByHandle,
        std::unordered_map<std::uint32_t,
            DwgConstraintActionMembership>& constraintActionMembershipByHandle) {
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
    actionMembershipByHandle.reserve(
        receipt.associativeNetworkActionReferences);
    std::size_t networkActionMembershipWork = 0u;
    bool valueDependencyGraphComplete =
        receipt.associativeNetworkActionClosureComplete
        && receipt.constraintGroupActionClosureComplete;
    for (const auto& networkEntry : networksByHandle) {
        const DRW_AssociativeObject& network = *networkEntry.second;
        if (network.m_actions.size()
            > kMaxAssociativeDwgActionReferences
                - networkActionMembershipWork) {
            receipt.associativeValueDependencyLimitExceeded = true;
            valueDependencyGraphComplete = false;
            break;
        }
        networkActionMembershipWork += network.m_actions.size();
        for (const DRW_AssociativeHandleRef& actionRef : network.m_actions) {
            if (actionRef.m_handle == 0u
                || actionRef.m_handle == DRW::NoHandle) {
                valueDependencyGraphComplete = false;
                continue;
            }
            DwgAssociativeActionMembership& membership =
                actionMembershipByHandle[actionRef.m_handle];
            if (membership.m_references == 0u)
                membership.m_networkHandle = network.handle;
            else if (membership.m_networkHandle != network.handle)
                membership.m_multipleNetworks = true;
            ++membership.m_references;
            if (actionRef.m_isOwned)
                ++membership.m_ownedReferences;
        }
    }

    constraintActionMembershipByHandle.reserve(
        receipt.constraintGroupActionReferences);
    std::size_t constraintActionMembershipWork = 0u;
    for (std::size_t index = receipt.typedRange.begin;
         index < receipt.typedRange.end; ++index) {
        const DRW_AssociativeObject& group =
            data.dwgAssociativeObjects[index];
        if (!isRecord(group, "ACDBASSOC2DCONSTRAINTGROUP",
                      "ASSOC2DCONSTRAINTGROUP")
            || !group.m_constraintActionsParsed)
            continue;
        if (group.m_constraintActions.size()
            > kMaxAssociativeDwgActionReferences
                - constraintActionMembershipWork) {
            receipt.associativeValueDependencyLimitExceeded = true;
            valueDependencyGraphComplete = false;
            break;
        }
        constraintActionMembershipWork +=
            group.m_constraintActions.size();
        for (std::uint32_t actionHandle : group.m_constraintActions) {
            if (actionHandle == 0u || actionHandle == DRW::NoHandle) {
                valueDependencyGraphComplete = false;
                continue;
            }
            DwgConstraintActionMembership& membership =
                constraintActionMembershipByHandle[actionHandle];
            if (membership.m_references == 0u)
                membership.m_groupHandle = group.handle;
            else if (membership.m_groupHandle != group.handle)
                membership.m_multipleGroups = true;
            ++membership.m_references;
        }
    }

    const auto hasNetworkActionMembership =
        [&](const DRW_AssociativeObject& action,
            std::uint32_t networkHandle) {
            if (networkHandle == 0u || networkHandle == DRW::NoHandle
                || action.parentHandle != networkHandle
                || action.m_owningNetworkHandle != networkHandle)
                return false;
            const auto networkIt = networksByHandle.find(networkHandle);
            if (networkIt == networksByHandle.end()
                || !hasCompletePrefix(
                    *networkIt->second,
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
                || !hasCompletePrefix(
                    *networkIt->second,
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork))
                return false;
            const auto membership =
                actionMembershipByHandle.find(action.handle);
            return membership != actionMembershipByHandle.end()
                && membership->second.m_references == 1u
                && membership->second.m_ownedReferences == 1u
                && !membership->second.m_multipleNetworks
                && membership->second.m_networkHandle == networkHandle;
        };

    const auto valueDependencyOwnerNetwork =
        [&](const DRW_AssociativeObject& dependency,
            std::uint32_t& networkHandle,
            bool& groupOwned) {
            groupOwned = false;
            if (dependency.parentHandle == 0u
                || dependency.parentHandle == DRW::NoHandle)
                return false;
            const auto ownerIt = byHandle.find(dependency.parentHandle);
            if (ownerIt == byHandle.end())
                return false;
            const DRW_AssociativeObject& owner = *ownerIt->second;
            if (isRecord(owner, "ACDBASSOC2DCONSTRAINTGROUP",
                         "ASSOC2DCONSTRAINTGROUP")) {
                if (!hasCompletePrefix(
                        owner,
                        DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
                    || !owner.m_constraintActionsParsed
                    || owner.m_owningNetworkHandle == 0u
                    || owner.m_owningNetworkHandle == DRW::NoHandle)
                    return false;
                const auto actionMembership =
                    constraintActionMembershipByHandle.find(
                        dependency.handle);
                if (actionMembership
                        == constraintActionMembershipByHandle.end()
                    || actionMembership->second.m_references != 1u
                    || actionMembership->second.m_multipleGroups
                    || actionMembership->second.m_groupHandle
                        != owner.handle)
                    return false;
                networkHandle = owner.m_owningNetworkHandle;
                groupOwned = true;
            } else if (isRecord(owner, "ACDBASSOCVARIABLE",
                                "ASSOCVARIABLE")) {
                if (!hasCompletePrefix(
                        owner,
                        DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
                    || !owner.m_variableOwnedDependenciesParsed
                    || std::count_if(
                        owner.m_variableOwnedDependencies.begin(),
                        owner.m_variableOwnedDependencies.end(),
                        [&dependency](
                                const DRW_AssociativeHandleRef& ref) {
                            return ref.m_isOwned
                                && ref.m_handle == dependency.handle;
                        }) != 1)
                    return false;
                networkHandle = owner.m_owningNetworkHandle;
            } else {
                return false;
            }
            return hasNetworkActionMembership(owner, networkHandle);
        };

    std::size_t valueDependencyLinkWork = 0u;
    for (std::size_t index = receipt.typedRange.begin;
         index < receipt.typedRange.end; ++index) {
        const DRW_AssociativeObject& dependency =
            data.dwgAssociativeObjects[index];
        if (!isRecord(dependency, "ACDBASSOCVALUEDEPENDENCY",
                      "ASSOCVALUEDEPENDENCY"))
            continue;
        if (receipt.associativeValueDependencyRecords
            >= kMaxAssociativeDwgActionReferences) {
            receipt.associativeValueDependencyLimitExceeded = true;
            valueDependencyGraphComplete = false;
            break;
        }
        ++receipt.associativeValueDependencyRecords;
        if (!hasCompletePrefix(
                dependency,
                DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency)) {
            valueDependencyGraphComplete = false;
            continue;
        }

        std::uint32_t ownerNetworkHandle = 0u;
        bool groupOwned = false;
        if (valueDependencyOwnerNetwork(
                dependency, ownerNetworkHandle, groupOwned)) {
            ++receipt.associativeValueDependencyOwnerRoutesVerified;
            if (groupOwned)
                ++receipt.associativeValueDependencyGroupActionEdgesVerified;
            else
                ++receipt.associativeValueDependencyVariableOwnerEdgesVerified;
        } else {
            valueDependencyGraphComplete = false;
        }

        ++receipt.associativeValueDependencyReferences;
        if (dependency.m_dependencyHandle == 0u
            || dependency.m_dependencyHandle == DRW::NoHandle) {
            valueDependencyGraphComplete = false;
        } else {
            const auto targetIt = byHandle.find(
                dependency.m_dependencyHandle);
            if (targetIt == byHandle.end()) {
                valueDependencyGraphComplete = false;
            } else {
                const DRW_AssociativeObject& variable = *targetIt->second;
                if (!isRecord(variable, "ACDBASSOCVARIABLE",
                              "ASSOCVARIABLE")
                    || !hasCompletePrefix(
                        variable,
                        DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
                    || !hasNetworkActionMembership(
                        variable, variable.m_owningNetworkHandle)) {
                    valueDependencyGraphComplete = false;
                } else {
                    ++receipt.associativeValueDependencyTargetsVerified;
                    if (ownerNetworkHandle != 0u
                        && ownerNetworkHandle != DRW::NoHandle
                        && variable.m_owningNetworkHandle
                            == ownerNetworkHandle) {
                        ++receipt.associativeValueDependencyNetworkEdgesVerified;
                    } else {
                        valueDependencyGraphComplete = false;
                    }
                    if (std::count(
                            variable.reactorHandles.begin(),
                            variable.reactorHandles.end(), dependency.handle)
                        == 1) {
                        ++receipt
                              .associativeValueDependencyReactorBacklinksVerified;
                    } else {
                        valueDependencyGraphComplete = false;
                    }
                }
            }
        }

        const auto auditValueDependencyLink =
            [&](std::uint32_t targetHandle, bool isReadDependency) {
                if (targetHandle == 0u)
                    return;
                if (receipt.associativeValueDependencyLinkReferences
                    >= kMaxAssociativeDwgActionReferences
                    || valueDependencyLinkWork
                        >= kMaxAssociativeDwgActionReferences) {
                    receipt.associativeValueDependencyLimitExceeded = true;
                    valueDependencyGraphComplete = false;
                    return;
                }
                ++valueDependencyLinkWork;
                ++receipt.associativeValueDependencyLinkReferences;
                if (targetHandle == DRW::NoHandle) {
                    valueDependencyGraphComplete = false;
                    return;
                }
                const auto targetIt = byHandle.find(targetHandle);
                if (targetIt == byHandle.end()) {
                    valueDependencyGraphComplete = false;
                    return;
                }
                const DRW_AssociativeObject& target = *targetIt->second;
                if (!isRecord(target, "ACDBASSOCVALUEDEPENDENCY",
                              "ASSOCVALUEDEPENDENCY")
                    || !hasCompletePrefix(
                        target,
                        DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency)) {
                    valueDependencyGraphComplete = false;
                    return;
                }
                ++receipt.associativeValueDependencyLinkTargetsVerified;
                if (target.m_dependencyHandle
                    == dependency.m_dependencyHandle) {
                    ++receipt
                          .associativeValueDependencyLinkSourceEdgesVerified;
                } else {
                    valueDependencyGraphComplete = false;
                }
                const bool reciprocal = isReadDependency
                    ? target.m_writeDependencyHandle == dependency.handle
                    : target.m_readDependencyHandle == dependency.handle;
                if (reciprocal) {
                    ++receipt
                          .associativeValueDependencyLinkReciprocalEdgesVerified;
                } else {
                    valueDependencyGraphComplete = false;
                }
                std::uint32_t targetOwnerNetworkHandle = 0u;
                bool targetGroupOwned = false;
                if (valueDependencyOwnerNetwork(
                        target, targetOwnerNetworkHandle,
                        targetGroupOwned)
                    && ownerNetworkHandle != 0u
                    && targetOwnerNetworkHandle == ownerNetworkHandle) {
                    ++receipt
                          .associativeValueDependencyLinkNetworkEdgesVerified;
                } else {
                    valueDependencyGraphComplete = false;
                }
            };
        auditValueDependencyLink(
            dependency.m_readDependencyHandle, true);
        auditValueDependencyLink(
            dependency.m_writeDependencyHandle, false);
    }
    receipt.associativeValueDependencyClosureComplete =
        receipt.associativeValueDependencyRecords > 0u
        && valueDependencyGraphComplete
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

void auditAssociativeDwgDependencyClosure(
        dx_data& data, dx_associativeDwgImportReceipt& receipt,
        const DwgAssociativeObjectMap& byHandle,
        const std::unordered_map<std::uint32_t, std::size_t>&
            dependencyBodyOwners,
        const DwgAssociativeObjectMap& networksByHandle,
        const std::unordered_map<std::uint32_t,
            DwgAssociativeEntityLocation>& associativeEntitiesByHandle,
        bool associativeEntityInventoryComplete,
        const std::unordered_map<std::uint32_t,
            DwgAssociativeActionMembership>& actionMembershipByHandle,
        const std::unordered_map<std::uint32_t,
            DwgConstraintActionMembership>& constraintActionMembershipByHandle,
        const DwgAssociativeBlockRecordMap& blockRecordsByHandle,
        bool blockRecordHandlesUnique,
        bool blockRecordControlMembershipComplete) {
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
    const auto hasNetworkActionMembership =
        [&](const DRW_AssociativeObject& action,
            std::uint32_t networkHandle) {
            if (networkHandle == 0u || networkHandle == DRW::NoHandle
                || action.parentHandle != networkHandle
                || action.m_owningNetworkHandle != networkHandle)
                return false;
            const auto networkIt = networksByHandle.find(networkHandle);
            if (networkIt == networksByHandle.end()
                || !hasCompletePrefix(
                    *networkIt->second,
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
                || !hasCompletePrefix(
                    *networkIt->second,
                    DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork))
                return false;
            const auto membership =
                actionMembershipByHandle.find(action.handle);
            return membership != actionMembershipByHandle.end()
                && membership->second.m_references == 1u
                && membership->second.m_ownedReferences == 1u
                && !membership->second.m_multipleNetworks
                && membership->second.m_networkHandle == networkHandle;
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
        };
    bool associativeDependencyGraphComplete =
        !data.dynamicBlockCaptureFailed
        && !data.evaluationGraphCaptureFailed
        && associativeEntityInventoryComplete;
    const auto isDynamicRecord = [](
            const DRW_DynamicBlockObject& object,
            const char* recordName) {
        return sameAsciiName(object.m_recordName, recordName);
    };
    std::unordered_map<std::uint32_t, const DRW_DynamicBlockObject*>
        dynamicAssociativeObjectsByHandle;
    dynamicAssociativeObjectsByHandle.reserve(
        data.dynamicBlockObjects.size());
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
            associativeDependencyGraphComplete = false;
            break;
        }
        ++dynamicAssociativeObjectWork;
        if (object.handle == 0u || object.handle == DRW::NoHandle
            || associativeEntitiesByHandle.find(object.handle)
                != associativeEntitiesByHandle.end()
            || !dynamicAssociativeObjectsByHandle.emplace(
                object.handle, &object).second) {
            associativeDependencyGraphComplete = false;
        }
    }

    std::unordered_map<std::uint32_t, const DRW_EvaluationGraph*>
        evaluationGraphsByHandle;
    evaluationGraphsByHandle.reserve(data.evaluationGraphs.size());
    std::unordered_map<std::uint64_t, std::size_t>
        evaluationGraphExpressionReferences;
    evaluationGraphExpressionReferences.reserve(
        data.evaluationGraphs.size());
    std::size_t evaluationGraphNodeWork = 0u;
    for (const DRW_EvaluationGraph& graph : data.evaluationGraphs) {
        if (graph.handle == 0u || graph.handle == DRW::NoHandle
            || byHandle.find(graph.handle) != byHandle.end()
            || dynamicAssociativeObjectsByHandle.find(graph.handle)
                != dynamicAssociativeObjectsByHandle.end()
            || !evaluationGraphsByHandle.emplace(
                graph.handle, &graph).second) {
            associativeDependencyGraphComplete = false;
        }
        if (graph.m_nodes.size()
            > kMaxAssociativeDwgActionReferences
                - evaluationGraphNodeWork) {
            receipt.associativeDependencyLimitExceeded = true;
            associativeDependencyGraphComplete = false;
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
            ++evaluationGraphExpressionReferences[key];
        }
    }

    std::size_t associativeDependencyLinkWork = 0u;
    std::size_t associativeDependencyReactorWork = 0u;
    for (std::size_t index = receipt.typedRange.begin;
         index < receipt.typedRange.end; ++index) {
        const DRW_AssociativeObject& dependency =
            data.dwgAssociativeObjects[index];
        if (!isRecord(dependency, "ACDBASSOCDEPENDENCY",
                      "ASSOCDEPENDENCY"))
            continue;
        if (receipt.associativeDependencyRecords
            >= kMaxAssociativeDwgActionReferences) {
            receipt.associativeDependencyLimitExceeded = true;
            associativeDependencyGraphComplete = false;
            break;
        }
        ++receipt.associativeDependencyRecords;
        if (!hasCompletePrefix(
                dependency,
                DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency)) {
            associativeDependencyGraphComplete = false;
            continue;
        }

        std::uint32_t ownerNetworkHandle = 0u;
        const auto dependencyOwnerNetwork =
            [&](const DRW_AssociativeObject& candidate,
                std::uint32_t& networkHandle) {
                if (candidate.parentHandle == 0u
                    || candidate.parentHandle == DRW::NoHandle)
                    return false;
                const auto ownerIt =
                    byHandle.find(candidate.parentHandle);
                if (ownerIt == byHandle.end())
                    return false;
                const DRW_AssociativeObject& owner = *ownerIt->second;
                if (!isRecord(owner, "ACDBASSOC2DCONSTRAINTGROUP",
                              "ASSOC2DCONSTRAINTGROUP")
                    || !hasCompletePrefix(
                        owner,
                        DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
                    || !owner.m_constraintActionsParsed
                    || owner.m_owningNetworkHandle == 0u
                    || owner.m_owningNetworkHandle == DRW::NoHandle)
                    return false;
                const auto groupMembership =
                    constraintActionMembershipByHandle.find(
                        candidate.handle);
                if (groupMembership
                        == constraintActionMembershipByHandle.end()
                    || groupMembership->second.m_references != 1u
                    || groupMembership->second.m_multipleGroups
                    || groupMembership->second.m_groupHandle != owner.handle
                    || !hasNetworkActionMembership(
                        owner, owner.m_owningNetworkHandle))
                    return false;
                networkHandle = owner.m_owningNetworkHandle;
                return true;
            };
        if (dependencyOwnerNetwork(dependency, ownerNetworkHandle)) {
            ++receipt.associativeDependencyOwnerGroupRoutesVerified;
            ++receipt.associativeDependencyNetworkEdgesVerified;
        } else {
            associativeDependencyGraphComplete = false;
        }

        ++receipt.associativeDependencyTargetReferences;
        bool dimensionTarget = false;
        bool blockParameterTarget = false;
        if (dependency.m_dependencyHandle == 0u
            || dependency.m_dependencyHandle == DRW::NoHandle) {
            associativeDependencyGraphComplete = false;
        } else {
            const auto entityIt = associativeEntitiesByHandle.find(
                dependency.m_dependencyHandle);
            const auto dynamicIt = dynamicAssociativeObjectsByHandle.find(
                dependency.m_dependencyHandle);
            bool targetOwnerRouteVerified = false;
            const std::vector<std::uint32_t>* targetReactors = nullptr;
            if (entityIt != associativeEntitiesByHandle.end()
                && dynamicIt != dynamicAssociativeObjectsByHandle.end()) {
                associativeDependencyGraphComplete = false;
            } else if (entityIt != associativeEntitiesByHandle.end()
                && entityIt->second.entity != nullptr) {
                const DRW_Entity& target = *entityIt->second.entity;
                if (target.eType == DRW::DIMLINEAR
                    && dynamic_cast<const DRW_DimLinear*>(&target) != nullptr) {
                    dimensionTarget = true;
                } else if (target.eType == DRW::DIMDIAMETRIC
                           && dynamic_cast<const DRW_DimDiametric*>(&target)
                               != nullptr) {
                    dimensionTarget = true;
                }
                if (dimensionTarget) {
                    ++receipt.associativeDependencyDimensionTargetsVerified;
                    targetOwnerRouteVerified =
                        hasAssociativeEntityOwnerRoute(entityIt->second);
                    targetReactors = &target.reactorHandles;
                }
            } else if (dynamicIt != dynamicAssociativeObjectsByHandle.end()) {
                const DRW_DynamicBlockObject& target = *dynamicIt->second;
                blockParameterTarget =
                    (isDynamicRecord(
                         target, "BLOCKHORIZONTALCONSTRAINTPARAMETER")
                     && target.m_kind
                         == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter)
                    || (isDynamicRecord(
                            target, "BLOCKVERTICALCONSTRAINTPARAMETER")
                        && target.m_kind
                            == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter);
                if (blockParameterTarget) {
                    ++receipt.associativeDependencyBlockParameterTargetsVerified;
                    if (target.m_bodyFullyDecoded
                        && target.parentHandle != 0u
                        && target.parentHandle != DRW::NoHandle) {
                        const auto ownerGraph = evaluationGraphsByHandle.find(
                            target.parentHandle);
                        const std::uint64_t expressionKey =
                            (static_cast<std::uint64_t>(target.parentHandle)
                             << 32)
                            | target.handle;
                        const auto expressionReference =
                            evaluationGraphExpressionReferences.find(
                                expressionKey);
                        targetOwnerRouteVerified =
                            ownerGraph != evaluationGraphsByHandle.end()
                            && data.hasCompleteDwgDictionaryEntry(
                                ownerGraph->second->parentHandle,
                                "ACAD_ENHANCEDBLOCK",
                                ownerGraph->second->handle)
                            && expressionReference
                                != evaluationGraphExpressionReferences.end()
                            && expressionReference->second == 1u;
                        targetReactors = &target.reactorHandles;
                    }
                }
            }
            if (!dimensionTarget && !blockParameterTarget) {
                associativeDependencyGraphComplete = false;
            } else if (targetOwnerRouteVerified) {
                ++receipt.associativeDependencyTargetOwnerRoutesVerified;
            } else {
                associativeDependencyGraphComplete = false;
            }
            if (targetReactors != nullptr
                && targetReactors->size()
                    <= kMaxAssociativeDwgActionReferences
                        - associativeDependencyReactorWork) {
                associativeDependencyReactorWork +=
                    targetReactors->size();
                if (std::count(targetReactors->begin(),
                               targetReactors->end(), dependency.handle) == 1)
                    ++receipt.associativeDependencyReactorBacklinksVerified;
                else
                    associativeDependencyGraphComplete = false;
            } else {
                receipt.associativeDependencyLimitExceeded = true;
                associativeDependencyGraphComplete = false;
            }
        }

        ++receipt.associativeDependencyBodyReferences;
        if (dependency.m_dependencyBodyHandle == 0u
            || dependency.m_dependencyBodyHandle == DRW::NoHandle) {
            associativeDependencyGraphComplete = false;
        } else {
            const auto bodyReferenceCount = dependencyBodyOwners.find(
                dependency.m_dependencyBodyHandle);
            const bool uniquelyOwnedBody =
                bodyReferenceCount != dependencyBodyOwners.end()
                && bodyReferenceCount->second == 1u;
            const auto associativeBody = byHandle.find(
                dependency.m_dependencyBodyHandle);
            const auto dynamicBody = dynamicAssociativeObjectsByHandle.find(
                dependency.m_dependencyBodyHandle);
            const bool dimensionBody =
                associativeBody != byHandle.end()
                && isRecord(*associativeBody->second,
                            "ACDBASSOCDIMDEPENDENCYBODY",
                            "ASSOCDIMDEPENDENCYBODY")
                && associativeBody->second->m_dimensionDependencyBodyParsed;
            const bool blockParameterBody =
                dynamicBody != dynamicAssociativeObjectsByHandle.end()
                && isDynamicRecord(*dynamicBody->second,
                                   "BLOCKPARAMDEPENDENCYBODY")
                && dynamicBody->second->m_kind
                    == DRW_DynamicBlockObject::Kind::ParameterDependencyBody
                && dynamicBody->second->m_bodyFullyDecoded;
            if (dimensionBody && !blockParameterBody && dimensionTarget) {
                ++receipt.associativeDependencyDimensionBodiesVerified;
            } else if (blockParameterBody && !dimensionBody
                       && blockParameterTarget) {
                ++receipt.associativeDependencyBlockParameterBodiesVerified;
            } else {
                associativeDependencyGraphComplete = false;
            }
            const DRW_TableEntry* bodyEntry = dimensionBody
                ? static_cast<const DRW_TableEntry*>(associativeBody->second)
                : blockParameterBody
                    ? static_cast<const DRW_TableEntry*>(dynamicBody->second)
                    : nullptr;
            if (!uniquelyOwnedBody || bodyEntry == nullptr
                || bodyEntry->parentHandle != dependency.handle) {
                associativeDependencyGraphComplete = false;
            } else {
                ++receipt.associativeDependencyBodyOwnerEdgesVerified;
            }
        }

        const auto auditDependencyLink =
            [&](std::uint32_t targetHandle, bool isReadDependency) {
                if (targetHandle == 0u)
                    return;
                if (receipt.associativeDependencyLinkReferences
                        >= kMaxAssociativeDwgActionReferences
                    || associativeDependencyLinkWork
                        >= kMaxAssociativeDwgActionReferences) {
                    receipt.associativeDependencyLimitExceeded = true;
                    associativeDependencyGraphComplete = false;
                    return;
                }
                ++associativeDependencyLinkWork;
                ++receipt.associativeDependencyLinkReferences;
                if (targetHandle == DRW::NoHandle) {
                    associativeDependencyGraphComplete = false;
                    return;
                }
                const auto linkedIt = byHandle.find(targetHandle);
                if (linkedIt == byHandle.end()) {
                    associativeDependencyGraphComplete = false;
                    return;
                }
                const DRW_AssociativeObject& linked = *linkedIt->second;
                if (!isRecord(linked, "ACDBASSOCDEPENDENCY",
                              "ASSOCDEPENDENCY")
                    || !hasCompletePrefix(
                        linked,
                        DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency)) {
                    associativeDependencyGraphComplete = false;
                    return;
                }
                ++receipt.associativeDependencyLinkTargetsVerified;
                if (linked.m_dependencyHandle
                    != dependency.m_dependencyHandle) {
                    associativeDependencyGraphComplete = false;
                } else {
                    ++receipt.associativeDependencyLinkTargetEdgesVerified;
                }
                const bool reciprocal = isReadDependency
                    ? linked.m_writeDependencyHandle == dependency.handle
                    : linked.m_readDependencyHandle == dependency.handle;
                if (reciprocal)
                    ++receipt.associativeDependencyLinkReciprocalEdgesVerified;
                else
                    associativeDependencyGraphComplete = false;
                std::uint32_t linkedNetworkHandle = 0u;
                if (dependencyOwnerNetwork(linked, linkedNetworkHandle)
                    && linkedNetworkHandle != 0u
                    && linkedNetworkHandle != DRW::NoHandle)
                    ++receipt.associativeDependencyLinkOwnerRoutesVerified;
                else
                    associativeDependencyGraphComplete = false;
            };
        auditDependencyLink(dependency.m_readDependencyHandle, true);
        auditDependencyLink(dependency.m_writeDependencyHandle, false);
    }
    receipt.associativeDependencyClosureComplete =
        receipt.associativeDependencyRecords > 0u
        && associativeDependencyGraphComplete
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
    if (receipt.dimensionDependencyBodies == 0u)
        return;

    for (std::size_t index = receipt.typedRange.begin;
         index < receipt.typedRange.end; ++index) {
        const DRW_AssociativeObject& body =
            data.dwgAssociativeObjects[index];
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
        const DRW_AssociativeObject& dependency = *dependencyIt->second;
        const auto bodyReferenceCount =
            dependencyBodyOwners.find(body.handle);
        if (!isRecord(dependency, "ACDBASSOCDEPENDENCY",
                      "ASSOCDEPENDENCY")
            || dependency.m_dependencyBodyHandle != body.handle
            || bodyReferenceCount == dependencyBodyOwners.end()
            || bodyReferenceCount->second != 1u
            || !hasCompletePrefix(
                dependency,
                DRW_AssociativePrefixStatus::Kind::AcDbAssocDependency))
            continue;
        ++receipt.bodyDependencyEdges;

        const auto groupIt = byHandle.find(dependency.parentHandle);
        if (groupIt == byHandle.end())
            continue;
        const DRW_AssociativeObject& group = *groupIt->second;
        if (!isRecord(group, "ACDBASSOC2DCONSTRAINTGROUP",
                      "ASSOC2DCONSTRAINTGROUP")
            || !hasCompletePrefix(
                group, DRW_AssociativePrefixStatus::Kind::AcDbAssocAction))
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
        const DRW_AssociativeObject& network = *networkIt->second;
        if (!isRecord(network, "ACDBASSOCNETWORK", "ASSOCNETWORK")
            || !hasCompletePrefix(
                network, DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
            || !hasCompletePrefix(
                network, DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork))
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
