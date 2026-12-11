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

bool associativeDwgEntityOwnerRoute(
        const dx_data& data, const DwgAssociativeEntityLocation& location,
        const DwgAssociativeBlockRecordMap& blockRecordsByHandle,
        bool blockRecordHandlesUnique,
        bool blockRecordControlMembershipComplete) {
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

template<typename IsRecord, typename HasCompletePrefix>
void auditAssociativeDwgDimensionEdges(
        dx_data& data, dx_associativeDwgImportReceipt& receipt,
        const DwgAssociativeObjectMap& byHandle,
        const std::unordered_map<std::uint32_t, std::size_t>& dependencyBodyOwners,
        const IsRecord& isRecord, const HasCompletePrefix& hasCompletePrefix) {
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

template<typename HasCompletePrefix>
bool associativeDwgHasNetworkActionMembership(
        const DRW_AssociativeObject& action, std::uint32_t networkHandle,
        const DwgAssociativeObjectMap& networksByHandle,
        const std::unordered_map<std::uint32_t,
            DwgAssociativeActionMembership>& actionMembershipByHandle,
        const HasCompletePrefix& hasCompletePrefix) {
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
}

void indexAssociativeDwgDynamicObjects(
        const dx_data& data, dx_associativeDwgImportReceipt& receipt,
        const std::unordered_map<std::uint32_t,
            DwgAssociativeEntityLocation>& associativeEntitiesByHandle,
        std::unordered_map<std::uint32_t,
            const DRW_DynamicBlockObject*>& dynamicAssociativeObjectsByHandle,
        bool& associativeDependencyGraphComplete) {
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
            return associativeDwgHasNetworkActionMembership(
                action, networkHandle, networksByHandle,
                actionMembershipByHandle, hasCompletePrefix);
        };
    const auto hasAssociativeEntityOwnerRoute =
        [&](const DwgAssociativeEntityLocation& location) {
            return associativeDwgEntityOwnerRoute(
                data, location, blockRecordsByHandle, blockRecordHandlesUnique,
                blockRecordControlMembershipComplete);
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
    indexAssociativeDwgDynamicObjects(
        data, receipt, associativeEntitiesByHandle,
        dynamicAssociativeObjectsByHandle, associativeDependencyGraphComplete);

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
    auditAssociativeDwgDimensionEdges(
        data, receipt, byHandle, dependencyBodyOwners, isRecord,
        hasCompletePrefix);
}
}
