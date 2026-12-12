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

std::uint32_t dx_iface::rawEntityOwnerToWrite(
        const DRW_RawDxfObject& entity,
        const dx_ifaceBlock* containingBlock) const {
    if (dxfW == nullptr || cData == nullptr || entity.parentHandle == 0
        || entity.parentHandle == DRW::NoHandle)
        return DRW::NoHandle;

    std::string ownerName;
    bool ambiguousOwner = false;
    const auto consider = [&ownerName, &ambiguousOwner](
                              std::uint32_t handle,
                              const std::string& name,
                              std::uint32_t wanted) {
        if (handle != wanted)
            return;
        if (ownerName.empty())
            ownerName = name;
        else if (layoutSymbolKey(ownerName) != layoutSymbolKey(name))
            ambiguousOwner = true;
    };
    for (const DRW_Block_Record& record : cData->blockRecords)
        consider(record.handle, record.name, entity.parentHandle);
    // BLOCK_RECORD is authoritative for DXF ownership. BLOCK wrappers are a
    // fallback only for DWG adapters that do not expose table records; their
    // parentHandle can carry that identity, but their own handle cannot.
    if (ownerName.empty()) {
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block != nullptr)
                consider(block->parentHandle, block->name,
                         entity.parentHandle);
        }
    }
    if (ownerName.empty()) {
        // These canonical IDs are useful only when source identity metadata is
        // absent. A user BLOCK_RECORD may legitimately have the same numeric
        // source handle and must take precedence over the target's fixed IDs.
        if (entity.parentHandle == DRW::DxfModelSpaceBlockRecordHandle)
            consider(entity.parentHandle, "*Model_Space",
                     entity.parentHandle);
        if (entity.parentHandle == DRW::DxfPaperSpaceBlockRecordHandle)
            consider(entity.parentHandle, "*Paper_Space",
                     entity.parentHandle);
    }
    if (ambiguousOwner || ownerName.empty())
        return DRW::NoHandle;

    if (containingBlock != nullptr && containingBlock != cData->mBlock
        && layoutSymbolKey(containingBlock->name)
            != layoutSymbolKey(ownerName))
        return DRW::NoHandle;
    const std::string ownerKey = layoutSymbolKey(ownerName);
    if (ownerKey == "*MODEL_SPACE")
        return DRW::DxfModelSpaceBlockRecordHandle;
    if (ownerKey == "*PAPER_SPACE")
        return DRW::DxfPaperSpaceBlockRecordHandle;
    return dxfW->getBlockRecordHandleToWrite(ownerName);
}

bool dx_iface::writeEntitySequence(dx_ifaceBlock* block) {
    if (block == nullptr || dxfW == nullptr)
        return dxfW != nullptr
            ? dxfW->writeRawDxfEntity(nullptr) : false;
    const std::size_t typedCount = block->ent.size();
    std::size_t rawIndex = 0;
    std::size_t typedIndex = 0;
    auto entity = block->ent.begin();
    while (typedIndex <= typedCount) {
        while (rawIndex < block->rawEntities.size()
               && block->rawEntities[rawIndex].typedEntityIndex == typedIndex) {
            DRW_RawDxfObject& raw = block->rawEntities[rawIndex].record;
            const std::uint32_t owner = rawEntityOwnerToWrite(raw, block);
            if (!dxfW->writeRawDxfEntity(&raw, owner))
                return false;
            ++rawIndex;
        }
        if (typedIndex == typedCount)
            break;
        if (rawIndex < block->rawEntities.size()
            && block->rawEntities[rawIndex].typedEntityIndex < typedIndex)
            return dxfW->writeRawDxfEntity(nullptr);
        writeEntityOrTableFallback(*entity);
        ++entity;
        ++typedIndex;
    }
    return rawIndex == block->rawEntities.size()
        ? true : dxfW->writeRawDxfEntity(nullptr);
}

bool dx_iface::planLeaderAnnotationHandles() {
    if (cData == nullptr || dxfW == nullptr)
        return false;
    try {
        struct EntityHandleTarget {
            const DRW_Entity* entity;
            std::size_t occurrences;
        };
        std::unordered_set<const DRW_Entity*> seenEntities;
        std::unordered_map<std::uint32_t, EntityHandleTarget> entitiesByHandle;
        std::unordered_set<std::uint32_t> annotationHandles;

        const auto inspect = [&](const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                if (entity == nullptr || !seenEntities.insert(entity).second)
                    continue;
                if (entity->handle != 0
                    && entity->handle != DRW::NoHandle) {
                    auto target = entitiesByHandle.emplace(
                        entity->handle, EntityHandleTarget{entity, 0u});
                    if (target.first->second.occurrences
                        == (std::numeric_limits<std::size_t>::max)())
                        return false;
                    ++target.first->second.occurrences;
                }
                if (entity->eType != DRW::LEADER)
                    continue;
                const auto* leader = dynamic_cast<const DRW_Leader*>(entity);
                if (leader == nullptr)
                    return false;
                if (leader->annotHandle != 0)
                    annotationHandles.insert(leader->annotHandle);
            }
            return true;
        };

        if (cData->mBlock != nullptr) {
            if (!inspect(cData->mBlock->ent))
                return false;
        }
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block != nullptr) {
                if (!inspect(block->ent))
                    return false;
            }
        }

        std::unordered_set<std::uint32_t> rawEntityCollisions;
        if (!annotationHandles.empty()) {
            const auto inspectRaw = [&annotationHandles,
                    &rawEntityCollisions](const dx_ifaceBlock* block) {
                if (block == nullptr)
                    return;
                for (const dx_ifaceRawEntityEvent& event : block->rawEntities) {
                    const std::uint32_t handle = event.record.handle;
                    if (handle != 0 && handle != DRW::NoHandle
                        && annotationHandles.count(handle) != 0u)
                        rawEntityCollisions.insert(handle);
                }
            };
            inspectRaw(cData->mBlock);
            for (const dx_ifaceBlock* block : cData->blocks)
                inspectRaw(block);
        }

        std::unordered_set<std::uint32_t> objectHandleCollisions;
        if (!annotationHandles.empty()) {
            // Only annotation targets can collide with non-entity handles.
            // Retain those collisions, not a second index of every object.
            const auto inventoryObjectHandleConflicts = [&annotationHandles,
                    &objectHandleCollisions](const auto& records) {
                for (const auto& record : records) {
                    if (record.handle != 0
                        && record.handle != DRW::NoHandle
                        && annotationHandles.count(record.handle) != 0u)
                        objectHandleCollisions.insert(record.handle);
                }
            };
            inventoryObjectHandleConflicts(cData->lineTypes);
            inventoryObjectHandleConflicts(cData->layers);
            inventoryObjectHandleConflicts(cData->dimStyles);
            inventoryObjectHandleConflicts(cData->VPorts);
            inventoryObjectHandleConflicts(cData->views);
            inventoryObjectHandleConflicts(cData->ucsList);
            inventoryObjectHandleConflicts(cData->textStyles);
            inventoryObjectHandleConflicts(cData->appIds);
            inventoryObjectHandleConflicts(cData->blockRecords);
            inventoryObjectHandleConflicts(cData->layouts);
            inventoryObjectHandleConflicts(cData->plotSettings);
            inventoryObjectHandleConflicts(cData->renderSettings);
            inventoryObjectHandleConflicts(cData->dictionaries);
            inventoryObjectHandleConflicts(cData->sortEntsTables);
            inventoryObjectHandleConflicts(cData->dataLinks);
            inventoryObjectHandleConflicts(cData->tableContents);
            inventoryObjectHandleConflicts(cData->fields);
            inventoryObjectHandleConflicts(cData->fieldLists);
            inventoryObjectHandleConflicts(cData->dictionaryWithDefaults);
            inventoryObjectHandleConflicts(cData->placeholders);
            inventoryObjectHandleConflicts(cData->mLineStyles);
            inventoryObjectHandleConflicts(cData->mLeaderStyles);
            inventoryObjectHandleConflicts(cData->tableStyles);
            inventoryObjectHandleConflicts(cData->detailViewStyles);
            inventoryObjectHandleConflicts(cData->sectionViewStyles);
            inventoryObjectHandleConflicts(cData->scales);
            inventoryObjectHandleConflicts(cData->dictionaryVars);
            inventoryObjectHandleConflicts(cData->xRecords);
            inventoryObjectHandleConflicts(cData->materials);
            inventoryObjectHandleConflicts(cData->backgrounds);
            inventoryObjectHandleConflicts(cData->suns);
            inventoryObjectHandleConflicts(cData->visualStyles);
            inventoryObjectHandleConflicts(cData->rawBackgroundObjects);
            inventoryObjectHandleConflicts(cData->rawSunObjects);
            inventoryObjectHandleConflicts(cData->rawVisualStyleObjects);
            inventoryObjectHandleConflicts(cData->rawRenderSettingsObjects);
            inventoryObjectHandleConflicts(cData->rawTableStyles);
            inventoryObjectHandleConflicts(cData->rawSortEntsTables);
            inventoryObjectHandleConflicts(cData->rawFields);
            inventoryObjectHandleConflicts(cData->rawFieldLists);
            inventoryObjectHandleConflicts(cData->rawNamedResourceObjects);
            inventoryObjectHandleConflicts(cData->rawDictionaryWithDefaults);
            inventoryObjectHandleConflicts(cData->rawPlaceholders);
            inventoryObjectHandleConflicts(cData->proxyObjects);
            inventoryObjectHandleConflicts(cData->rawProxyObjects);
            if (cData->namedObjectDictionary.handle != 0
                && cData->namedObjectDictionary.handle != DRW::NoHandle
                && annotationHandles.count(
                    cData->namedObjectDictionary.handle) != 0u)
                objectHandleCollisions.insert(
                    cData->namedObjectDictionary.handle);
            for (const dx_ifaceImg* image : cData->images) {
                if (image != nullptr && image->handle != 0
                    && image->handle != DRW::NoHandle
                    && annotationHandles.count(image->handle) != 0u)
                    objectHandleCollisions.insert(image->handle);
            }
            for (const dx_ifaceBlock* block : cData->blocks) {
                if (block != nullptr && block->handle != 0
                    && block->handle != DRW::NoHandle
                    && annotationHandles.count(block->handle) != 0u)
                    objectHandleCollisions.insert(block->handle);
            }
        }

        for (const std::uint32_t sourceHandle : annotationHandles) {
            const auto target = entitiesByHandle.find(sourceHandle);
            if (target == entitiesByHandle.end()
                || target->second.occurrences != 1u
                || objectHandleCollisions.count(sourceHandle) != 0u
                || rawEntityCollisions.count(sourceHandle) != 0u) {
                dxfW->markSourceHandleAmbiguous(sourceHandle);
                return false;
            }
            const DRW_Entity* annotation = target->second.entity;
            if (annotation == nullptr
                || (annotation->eType != DRW::MTEXT
                    && annotation->eType != DRW::TOLERANCE
                    && annotation->eType != DRW::INSERT)) {
                dxfW->markSourceHandleAmbiguous(sourceHandle);
                return false;
            }
            if (dxfW->preallocateEntityHandle(sourceHandle) == 0)
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

std::string dx_iface::dwgProxyEntityRecordName(
        const DRW_Entity* entity) const {
    if (entity == nullptr)
        return {};
    if (entity->eType == DRW::PROXYENTITY) {
        const auto* proxy = dynamic_cast<const DRW_ProxyEntity*>(entity);
        if (proxy == nullptr || typeid(*entity) != typeid(DRW_ProxyEntity)
            || !proxy->m_hasProxyClassId || proxy->m_proxyClassId < 500
            || m_dwgProxyEntityClassIdToOutput.count(
                   static_cast<std::uint32_t>(proxy->m_proxyClassId)) == 0u)
            return {};
        return "ACAD_PROXY_ENTITY";
    }
    if (entity->eType == DRW::INSERT
        && m_tableFallbacks.count(entity->handle) != 0u)
        return "ACAD_TABLE";
    const char* name = commonReferenceRecordName(*entity);
    return name == nullptr ? std::string{} : std::string(name);
}

bool dx_iface::planDwgProxyEntityObjectIds() {
    m_dwgProxyEntityTargets.clear();
    m_dwgProxyEntityOutputs.clear();
    m_dwgProxyEntityGraphPlanned = false;
    if (cData == nullptr || dxfW == nullptr)
        return false;
    if (!cData->dwgProxyEntityPresent) {
        m_dwgProxyEntityGraphPlanned = true;
        return true;
    }
    if (cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != dxfW->getVersion()
        || m_dwgProxyEntityClassIdToOutput.empty())
        return false;

    constexpr std::size_t maxInventoryRecords = 1000000u;
    constexpr std::size_t maxReferenceEdges = 1000000u;
    try {
        std::unordered_set<std::uint32_t> referencedHandles;
        std::unordered_map<std::uint32_t, DwgProxyEntityTarget> inventory;
        std::unordered_set<std::uint32_t> nonEntityCollisions;
        std::unordered_set<std::uint32_t> rawEntityCollisions;
        std::size_t inventoryRecords = 0u;
        std::size_t referenceEdges = 0u;

        const auto outputSection = [this](const dx_ifaceBlock* block) {
            return block == cData->mBlock || isFixedSpaceBlock(block)
                ? std::string("ENTITIES") : std::string("BLOCKS");
        };
        const auto outputOwner = [this](const dx_ifaceBlock* block) {
            if (block == cData->mBlock)
                return DRW::DxfModelSpaceBlockRecordHandle;
            if (block == nullptr)
                return 0u;
            if (isFixedSpaceBlock(block)) {
                std::string key = layoutSymbolKey(block->name);
                if (key == "*MODEL_SPACE")
                    return DRW::DxfModelSpaceBlockRecordHandle;
                if (key == "*PAPER_SPACE")
                    return DRW::DxfPaperSpaceBlockRecordHandle;
                return 0u;
            }
            const std::uint32_t handle =
                dxfW->getBlockRecordHandleToWrite(block->name);
            return handle == DRW::NoHandle ? 0u : handle;
        };

        const auto inspectEntities = [&](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            const std::string section = outputSection(block);
            const std::uint32_t owner = outputOwner(block);
            for (const DRW_Entity* entity : block->ent) {
                if (++inventoryRecords > maxInventoryRecords || entity == nullptr)
                    return false;
                if (entity->handle == 0u || entity->handle == DRW::NoHandle)
                    continue;
                auto inserted = inventory.emplace(
                    entity->handle, DwgProxyEntityTarget{});
                DwgProxyEntityTarget& target = inserted.first->second;
                if (target.occurrences == 0u) {
                    target.entity = entity;
                    target.block = block;
                    target.sourceHandle = entity->handle;
                    target.sourceOwnerHandle = entity->parentHandle;
                    target.blockSourceHandle = block->parentHandle;
                    target.type = entity->eType;
                    target.recordName = dwgProxyEntityRecordName(entity);
                    target.sectionName = section;
                    target.ownerHandle = owner;
                }
                if (target.occurrences == maxInventoryRecords)
                    return false;
                ++target.occurrences;
                if (target.entity != entity || target.type != entity->eType
                    || target.sectionName != section
                    || target.ownerHandle != owner)
                    target.recordName.clear();
                if (entity->parentHandle != 0u
                    && entity->parentHandle != DRW::NoHandle
                    && block->parentHandle != 0u
                    && block->parentHandle != DRW::NoHandle
                    && entity->parentHandle != block->parentHandle)
                    target.recordName.clear();

                if (entity->eType != DRW::PROXYENTITY)
                    continue;
                const auto* proxy = dynamic_cast<const DRW_ProxyEntity*>(entity);
                if (proxy == nullptr || typeid(*entity) != typeid(DRW_ProxyEntity)
                    || entity->handle == 0u || entity->handle == DRW::NoHandle
                    || !proxy->m_hasProxyClassId || proxy->m_proxyClassId < 500)
                    return false;
                if (proxy->parentHandle != 0u
                    && proxy->parentHandle != DRW::NoHandle
                    && block->parentHandle != 0u
                    && block->parentHandle != DRW::NoHandle
                    && proxy->parentHandle != block->parentHandle)
                    return false;
                const std::uint32_t sourceClassId =
                    static_cast<std::uint32_t>(proxy->m_proxyClassId);
                const auto outputClass =
                    m_dwgProxyEntityClassIdToOutput.find(sourceClassId);
                if (outputClass == m_dwgProxyEntityClassIdToOutput.end())
                    return false;
                DwgProxyEntityOutput plan;
                plan.entity = proxy;
                plan.block = block;
                plan.sourceHandle = proxy->handle;
                plan.sourceOwnerHandle = proxy->parentHandle;
                plan.blockSourceHandle = block->parentHandle;
                plan.sourceClassId = sourceClassId;
                plan.outputClassId = outputClass->second;
                plan.sectionName = section;
                plan.ownerHandle = owner;
                if (proxy->m_objectIdRefs.size()
                    > maxReferenceEdges - referenceEdges)
                    return false;
                plan.references.reserve(proxy->m_objectIdRefs.size());
                for (const DRW_ProxyObjectIdRef& reference :
                     proxy->m_objectIdRefs) {
                    ++referenceEdges;
                    const int expectedCode =
                        DRW_ProxyObjectIdRef::dxfGroupCodeForDwgHandleCode(
                            reference.m_handleCode);
                    if ((expectedCode != 330 && expectedCode != 340)
                        || reference.m_dxfCode != expectedCode
                        || reference.m_handle == 0u
                        || reference.m_handle == DRW::NoHandle
                        || reference.m_handle
                            > std::numeric_limits<std::uint32_t>::max())
                        return false;
                    const std::uint32_t targetHandle =
                        static_cast<std::uint32_t>(reference.m_handle);
                    referencedHandles.insert(targetHandle);
                    plan.references.push_back({reference.m_handleCode,
                        reference.m_dxfCode, targetHandle,
                        reference.m_rawHandle});
                }
                if (!m_dwgProxyEntityOutputs.emplace(proxy,
                                                     std::move(plan)).second)
                    return false;
            }
            return true;
        };

        if (!inspectEntities(cData->mBlock))
            return false;
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (!inspectEntities(block))
                return false;
        }
        const auto inspectRawEntities = [&](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const dx_ifaceRawEntityEvent& event : block->rawEntities) {
                if (++inventoryRecords > maxInventoryRecords)
                    return false;
                if (event.record.handle != 0u
                    && event.record.handle != DRW::NoHandle
                    && referencedHandles.count(event.record.handle) != 0u)
                    rawEntityCollisions.insert(event.record.handle);
            }
            return true;
        };
        if (!inspectRawEntities(cData->mBlock))
            return false;
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (!inspectRawEntities(block))
                return false;
        }
        // Check BLOCK/ENDBLK identities only after every proxy has contributed
        // its references. A block encountered before the proxy that references
        // it must not escape the source-namespace collision check.
        const auto inspectBlockIdentities = [&](const dx_ifaceBlock* block) {
            if (block == nullptr)
                return true;
            for (const std::uint32_t handle : {
                     block->handle,
                     block->hasEndBlockData ? block->endBlockData.handle : 0u}) {
                if (++inventoryRecords > maxInventoryRecords)
                    return false;
                if (handle != 0u && handle != DRW::NoHandle
                    && referencedHandles.count(handle) != 0u)
                    nonEntityCollisions.insert(handle);
            }
            return true;
        };
        if (!inspectBlockIdentities(cData->mBlock))
            return false;
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (!inspectBlockIdentities(block))
                return false;
        }

        const auto inspectHandles = [&](const auto& records) {
            for (const auto& record : records) {
                if (++inventoryRecords > maxInventoryRecords)
                    return false;
                const std::uint64_t handle = record.handle;
                if (handle != 0u && handle != DRW::NoHandle
                    && handle <= std::numeric_limits<std::uint32_t>::max()
                    && referencedHandles.count(
                           static_cast<std::uint32_t>(handle)) != 0u)
                    nonEntityCollisions.insert(
                        static_cast<std::uint32_t>(handle));
            }
            return true;
        };
        const auto inspectRawHandles = [&](const auto& records) {
            return inspectHandles(records);
        };
        const auto inspectMapValues = [&](const auto& records) {
            for (const auto& entry : records) {
                if (++inventoryRecords > maxInventoryRecords)
                    return false;
                const std::uint64_t handle = entry.second.handle;
                if (handle != 0u && handle != DRW::NoHandle
                    && handle <= std::numeric_limits<std::uint32_t>::max()
                    && referencedHandles.count(
                           static_cast<std::uint32_t>(handle)) != 0u)
                    nonEntityCollisions.insert(
                        static_cast<std::uint32_t>(handle));
            }
            return true;
        };
        const auto inspectFrameMapKeys = [&](const auto& records) {
            for (const auto& entry : records) {
                if (++inventoryRecords > maxInventoryRecords)
                    return false;
                const std::uint32_t handle = entry.first.second;
                if (handle != 0u && handle != DRW::NoHandle
                    && referencedHandles.count(handle) != 0u)
                    nonEntityCollisions.insert(handle);
            }
            return true;
        };
        const auto inspectFrameSetKeys = [&](const auto& records) {
            for (const auto& key : records) {
                if (++inventoryRecords > maxInventoryRecords)
                    return false;
                const std::uint32_t handle = key.second;
                if (handle != 0u && handle != DRW::NoHandle
                    && referencedHandles.count(handle) != 0u)
                    nonEntityCollisions.insert(handle);
            }
            return true;
        };
        const auto inspectHandleValues = [&](const auto& records) {
            for (const auto& entry : records) {
                if (++inventoryRecords > maxInventoryRecords)
                    return false;
                const std::uint32_t handle = entry.second;
                if (handle != 0u && handle != DRW::NoHandle
                    && referencedHandles.count(handle) != 0u)
                    nonEntityCollisions.insert(handle);
            }
            return true;
        };
        // A pointer target that is also a table or OBJECTS identity is
        // ambiguous even if the competing record is not selected for output.
        if (!inspectHandles(cData->lineTypes)
            || !inspectHandles(cData->layers)
            || !inspectHandles(cData->dimStyles)
            || !inspectHandles(cData->VPorts)
            || !inspectHandles(cData->views)
            || !inspectHandles(cData->ucsList)
            || !inspectHandles(cData->textStyles)
            || !inspectHandles(cData->appIds)
            || !inspectHandles(cData->blockRecords)
            || !inspectHandles(cData->layouts)
            || !inspectHandles(cData->plotSettings)
            || !inspectHandles(cData->renderSettings)
            || !inspectHandles(cData->backgrounds)
            || !inspectHandles(cData->suns)
            || !inspectHandles(cData->dictionaries)
            || !inspectHandles(cData->sortEntsTables)
            || !inspectHandles(cData->groups)
            || !inspectHandles(cData->tableContents)
            || !inspectHandles(cData->tableGeometries)
            || !inspectHandles(cData->dataLinks)
            || !inspectHandles(cData->fields)
            || !inspectHandles(cData->fieldLists)
            || !inspectHandles(cData->dictionaryWithDefaults)
            || !inspectHandles(cData->placeholders)
            || !inspectHandles(cData->mLineStyles)
            || !inspectHandles(cData->mLeaderStyles)
            || !inspectHandles(cData->tableStyles)
            || !inspectHandles(cData->cellStyleMaps)
            || !inspectHandles(cData->detailViewStyles)
            || !inspectHandles(cData->sectionViewStyles)
            || !inspectHandles(cData->scales)
            || !inspectHandles(cData->dictionaryVars)
            || !inspectHandles(cData->xRecords)
            || !inspectHandles(cData->materials)
            || !inspectHandles(cData->visualStyles)
            || !inspectHandles(cData->associativeObjects)
            || !inspectHandles(cData->dwgAssociativeObjects)
            || !inspectHandles(cData->spatialFilters)
            || !inspectHandles(cData->dynamicBlockObjects)
            || !inspectHandles(cData->evaluationGraphs)
            || !inspectHandles(cData->blockRepresentationData)
            || !inspectHandles(cData->acshHistoryObjects)
            || !inspectMapValues(cData->imageDefinitions)
            || !inspectMapValues(cData->imageDefinitionReactors)
            || !inspectMapValues(cData->underlayDefinitions)
            || !inspectHandles(cData->proxyObjects)
            || !inspectRawHandles(cData->rawMaterialObjects)
            || !inspectRawHandles(cData->rawVisualStyleObjects)
            || !inspectRawHandles(cData->rawBackgroundObjects)
            || !inspectRawHandles(cData->rawSunObjects)
            || !inspectRawHandles(cData->rawRenderSettingsObjects)
            || !inspectRawHandles(cData->rawDetailViewStyles)
            || !inspectRawHandles(cData->rawSectionViewStyles)
            || !inspectRawHandles(cData->rawTableStyles)
            || !inspectRawHandles(cData->rawCellStyleMaps)
            || !inspectRawHandles(cData->rawSortEntsTables)
            || !inspectRawHandles(cData->rawFields)
            || !inspectRawHandles(cData->rawFieldLists)
            || !inspectRawHandles(cData->rawNamedResourceObjects)
            || !inspectRawHandles(cData->rawDictionaryWithDefaults)
            || !inspectRawHandles(cData->rawPlaceholders)
            || !inspectRawHandles(cData->rawProxyObjects)
            || !inspectRawHandles(cData->rawAssociativeObjects)
            || !inspectRawHandles(cData->rawSpatialFilterObjects)
            || !inspectRawHandles(cData->rawDynamicBlockObjects)
            || !inspectRawHandles(cData->rawAcdsHistoryObjects))
            return false;
        for (const DRW_UnsupportedObject& frame :
             cData->acdsHistoryDwgFrames) {
            if (++inventoryRecords > maxInventoryRecords)
                return false;
            if (frame.m_handle != 0u && frame.m_handle != DRW::NoHandle
                && referencedHandles.count(frame.m_handle) != 0u)
                nonEntityCollisions.insert(frame.m_handle);
        }
        if (cData->hasNamedObjectDictionary
            && cData->namedObjectDictionary.handle != 0u
            && cData->namedObjectDictionary.handle != DRW::NoHandle
            && referencedHandles.count(
                   cData->namedObjectDictionary.handle) != 0u)
            nonEntityCollisions.insert(
                cData->namedObjectDictionary.handle);
        if (!inspectFrameMapKeys(cData->m_standardDwgObjectFrames)
            || !inspectFrameMapKeys(cData->m_standardDwgAppIdSources)
            || !inspectFrameMapKeys(cData->m_standardDwgLayerSources)
            || !inspectFrameMapKeys(cData->m_dwgPlotSettingsSources)
            || !inspectFrameMapKeys(cData->m_rasterDwgSources)
            || !inspectFrameMapKeys(cData->m_opaqueDwgSourceFrames)
            || !inspectFrameSetKeys(cData->m_opaqueDwgSourceFrameIdentities)
            || !inspectFrameSetKeys(
                cData->m_opaqueDwgOutputQualifiedFrameIdentities)
            || !inspectHandleValues(cData->m_rasterDwgOrdinals)
            || !inspectHandleValues(cData->m_rasterDwgLocations)
            || !inspectHandleValues(cData->m_standardDwgObjectOrdinals)
            || !inspectHandleValues(cData->m_standardDwgObjectLocations))
            return false;

        if (m_dwgProxyEntityOutputs.empty())
            return false;
        for (const std::uint32_t sourceHandle : referencedHandles) {
            const auto target = inventory.find(sourceHandle);
            if (target == inventory.end() || target->second.entity == nullptr
                || target->second.occurrences != 1u
                || target->second.recordName.empty()
                || target->second.ownerHandle == 0u
                || target->second.ownerHandle == DRW::NoHandle
                || rawEntityCollisions.count(sourceHandle) != 0u
                || nonEntityCollisions.count(sourceHandle) != 0u) {
                dxfW->markSourceHandleAmbiguous(sourceHandle);
                return false;
            }
            const std::uint32_t emitted =
                dxfW->preallocateEntityHandle(sourceHandle);
            if (emitted == 0u || emitted == DRW::NoHandle)
                return false;
            target->second.emittedHandle = emitted;
            if (!m_dwgProxyEntityTargets.emplace(
                    sourceHandle, target->second).second)
                return false;
        }
        m_dwgProxyEntityGraphPlanned = true;
        return true;
    } catch (...) {
        m_dwgProxyEntityTargets.clear();
        m_dwgProxyEntityOutputs.clear();
        return false;
    }
}

bool dx_iface::finalizeDwgProxyEntityObjectIds() {
    if (cData == nullptr || dxfW == nullptr)
        return false;
    if (!cData->dwgProxyEntityPresent)
        return m_dwgProxyEntityGraphPlanned
            && m_dwgProxyEntityTargets.empty()
            && m_dwgProxyEntityOutputs.empty();
    if (!m_dwgProxyEntityGraphPlanned || m_dwgProxyEntityOutputs.empty())
        return false;
    const auto appearsOnceInBlock = [](const dx_ifaceBlock* block,
                                       const DRW_Entity* entity) {
        if (block == nullptr || entity == nullptr)
            return false;
        std::size_t count = 0u;
        for (const DRW_Entity* current : block->ent) {
            if (current == entity)
                ++count;
        }
        return count == 1u;
    };
    for (const auto& selected : m_dwgProxyEntityTargets) {
        const DwgProxyEntityTarget& target = selected.second;
        if (target.entity == nullptr
            || !appearsOnceInBlock(target.block, target.entity)
            || target.block->parentHandle != target.blockSourceHandle
            || target.entity->parentHandle != target.sourceOwnerHandle
            || target.sourceHandle != selected.first
            || target.entity->handle != target.sourceHandle
            || target.entity->eType != target.type
            || target.occurrences != 1u || target.recordName.empty()
            || target.emittedHandle == 0u
            || target.emittedHandle == DRW::NoHandle
            || dxfW->remapEntityHandle(target.sourceHandle)
                != target.emittedHandle
            || !dxfW->dxfWriteSourceEntityHasIdentity(
                target.sourceHandle, target.emittedHandle,
                target.recordName, target.sectionName, target.ownerHandle))
            return false;
    }
    for (const auto& selected : m_dwgProxyEntityOutputs) {
        const DwgProxyEntityOutput& output = selected.second;
        const DRW_ProxyEntity* proxy = selected.first;
        if (proxy == nullptr || output.entity != proxy
            || !appearsOnceInBlock(output.block, proxy)
            || output.block->parentHandle != output.blockSourceHandle
            || proxy->parentHandle != output.sourceOwnerHandle
            || proxy->handle != output.sourceHandle
            || proxy->eType != DRW::PROXYENTITY
            || !proxy->m_hasProxyClassId
            || proxy->m_proxyClassId < 500
            || static_cast<std::uint32_t>(proxy->m_proxyClassId)
                != output.sourceClassId
            || output.references.size() != proxy->m_objectIdRefs.size())
            return false;
        const auto outputClass = m_dwgProxyEntityClassIdToOutput.find(
            output.sourceClassId);
        if (outputClass == m_dwgProxyEntityClassIdToOutput.end()
            || outputClass->second != output.outputClassId)
            return false;
        for (std::size_t index = 0u; index < output.references.size(); ++index) {
            const DwgProxyEntityReference& expected = output.references[index];
            const DRW_ProxyObjectIdRef& actual = proxy->m_objectIdRefs[index];
            if (actual.m_handleCode != expected.handleCode
                || actual.m_dxfCode != expected.dxfCode
                || actual.m_handle != expected.sourceHandle
                || actual.m_rawHandle != expected.rawHandle)
                return false;
            const auto target = m_dwgProxyEntityTargets.find(
                expected.sourceHandle);
            if (target == m_dwgProxyEntityTargets.end()
                || target->second.emittedHandle == 0u
                || target->second.emittedHandle == DRW::NoHandle)
                return false;
        }
        const std::uint32_t emitted =
            dxfW->remapEntityHandle(output.sourceHandle);
        if (emitted == 0u || emitted == DRW::NoHandle
            || !dxfW->dxfWriteSourceEntityHasIdentity(
                output.sourceHandle, emitted, "ACAD_PROXY_ENTITY",
                output.sectionName, output.ownerHandle))
            return false;
    }
    return true;
}

bool dx_iface::dispatchCoreDxfEntity(DRW_Entity* e, bool& written) {
    switch (e->eType) {
    case DRW::POINT: {
        auto* entity = exactEntityForDxfWrite<DRW_Point>(e, DRW::POINT);
        if (entity) written = dxfW->writePoint(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::LINE: {
        auto* entity = exactEntityForDxfWrite<DRW_Line>(e, DRW::LINE);
        if (entity) written = dxfW->writeLine(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::THREEDLINE: {
        auto* entity = exactEntityForDxfWrite<DRW_3DLine>(e, DRW::THREEDLINE);
        if (entity) written = dxfW->write3DLine(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::RAY: {
        auto* entity = exactEntityForDxfWrite<DRW_Ray>(e, DRW::RAY);
        if (entity) written = dxfW->writeRay(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::XLINE: {
        auto* entity = exactEntityForDxfWrite<DRW_Xline>(e, DRW::XLINE);
        if (entity) written = dxfW->writeXline(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::CIRCLE: {
        auto* entity = exactEntityForDxfWrite<DRW_Circle>(e, DRW::CIRCLE);
        if (entity) written = dxfW->writeCircle(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::ARC: {
        auto* entity = exactEntityForDxfWrite<DRW_Arc>(e, DRW::ARC);
        if (entity) written = dxfW->writeArc(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::SOLID: {
        auto* entity = exactEntityForDxfWrite<DRW_Solid>(e, DRW::SOLID);
        if (entity) written = dxfW->writeSolid(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::DXF_TRACE: {
        auto* entity = exactEntityForDxfWrite<DRW_Trace>(e, DRW::DXF_TRACE);
        if (entity) written = dxfW->writeTrace(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::E3DFACE: {
        auto* entity = exactEntityForDxfWrite<DRW_3Dface>(e, DRW::E3DFACE);
        if (entity) written = dxfW->write3dface(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::ELLIPSE: {
        auto* entity = exactEntityForDxfWrite<DRW_Ellipse>(e, DRW::ELLIPSE);
        if (entity) written = dxfW->writeEllipse(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::LWPOLYLINE: {
        auto* entity = exactEntityForDxfWrite<DRW_LWPolyline>(e, DRW::LWPOLYLINE);
        if (entity) written = dxfW->writeLWPolyline(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::POLYLINE: {
        auto* entity = exactEntityForDxfWrite<DRW_Polyline>(e, DRW::POLYLINE);
        if (entity) written = dxfW->writePolyline(entity);
        else dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::MLINE: {
        const auto* source = exactEntityForDxfWrite<DRW_MLine>(e, DRW::MLINE);
        if (source == nullptr) {
            dxfW->writeRawDxfEntity(nullptr);
            break;
        }
        const auto style = m_mlineStyleNamesToWrite.find(source->styleHandle);
        if (style == m_mlineStyleNamesToWrite.end()) {
            written = dxfW->writeMLine(nullptr);
            break;
        }
        DRW_MLine output(*source);
        const auto planned=m_dxfMLineConsumers.find(source->handle);
        if (planned!=m_dxfMLineConsumers.end() && planned->second.geometryProjected) {
            // Keep the caller's live model untouched. The preflight projection
            // is bound to the source consumer; recheck its borrowed model at
            // this synchronous callback before writing the derived parameters.
            const auto variant=[&](const DRW_Variant& a,const DRW_Variant& b) {
                return standardDwgVariantEqual(a,b,cData->sourceVersion);
            };
            if (planned->second.live!=source || source->styleName!=planned->second.model.styleName
                || source->styleHandle!=planned->second.model.styleHandle
                || !mlineGeometryEqual(*source,planned->second.model)
                || !dxfAttdef::Decoder::sameEntityModel(*source,planned->second.model,variant)) {
                written=dxfW->writeMLine(nullptr);break;
            }
            output=planned->second.projection;
        }
        // A source-bound DXF group2 is redundant text, not a key mirror.
        // Keep the established generated name on DWG/legacy/manual routes
        // until their own original-consumer evidence is qualified.
        if (!m_dxfMLineConsumers.count(source->handle)) output.styleName=style->second;
        written = dxfW->writeMLine(&output);
        break;
    }
    case DRW::MESH:
        if (auto* mesh = exactEntityForDxfWrite<DRW_Mesh>(e, DRW::MESH))
            written = dxfW->writeMesh(mesh);
        else
            dxfW->writeRawDxfEntity(nullptr);
        break;
    case DRW::HELIX:
        if (auto* helix = exactEntityForDxfWrite<DRW_Helix>(e, DRW::HELIX))
            written = dxfW->writeHelix(helix);
        else
            dxfW->writeRawDxfEntity(nullptr);
        break;
    case DRW::SPLINE:
        if (auto* spline = exactEntityForDxfWrite<DRW_Spline>(e, DRW::SPLINE))
            written = dxfW->writeSpline(spline);
        else
            dxfW->writeRawDxfEntity(nullptr);
        break;
//    case RS2::EntitySplinePoints:
//        writeSplinePoints(static_cast<DRW_Point*>(e));
//        break;
//    case RS2::EntityVertex:
//        break;
    case DRW::INSERT:
        if (auto* insert = dynamic_cast<DRW_Insert*>(e)) {
            if (typeid(*e) == typeid(DRW_Insert)
                && e->eType == DRW::INSERT)
                written = dxfW->writeInsert(insert);
            else
                dxfW->writeRawDxfEntity(nullptr);
        } else {
            dxfW->writeRawDxfEntity(nullptr);
        }
        break;
    case DRW::TABLE: {
        auto* table = dynamic_cast<DRW_Table*>(e);
        const auto& source = cData->m_tableDxfSource;
        const auto found = source.tables.find(e->handle);
        if (dxfW->getVersion() == DRW::AC1018 && source.generation != 0u
            && source.version == DRW::AC1018 && found != source.tables.end()) {
            std::vector<std::uint8_t> presence;
            const auto profile = legacyTableZeroPresence(found->second.raw,found->second.typed,presence);
            if (profile == LegacyZeroPresence::Invalid) written = dxfW->writeTable(nullptr);
            else if (profile == LegacyZeroPresence::Selected) {
                if (!table || !source.closed || !source.successful || source.failed || source.contextFailed
                    || source.generation != 1u || source.generation != cData->importGeneration
                    || cData->sourceFormat != dx_source_format::DXF || cData->sourceVersion != source.version
                    || !sameTableBodyModel(*table,found->second.typed,DRW::AC1018))
                    written = dxfW->writeTable(nullptr);
                else written = dxfW->writeTableWithLegacySourcePresence(table,presence);
            } else written = dxfW->writeTable(table);
        } else written = dxfW->writeTable(table);
        break;
    }
    case DRW::ATTDEF:
        if (auto* entity = exactEntityForDxfWrite<DRW_Attdef>(e, DRW::ATTDEF))
            written = dxfW->writeAttdef(entity);
        else
            dxfW->writeRawDxfEntity(nullptr);
        break;
    case DRW::MTEXT:
        if (auto* entity = exactEntityForDxfWrite<DRW_MText>(e, DRW::MTEXT))
            written = dxfW->writeMText(entity);
        else
            dxfW->writeRawDxfEntity(nullptr);
        break;
    case DRW::TOLERANCE:
        if (auto* entity = exactEntityForDxfWrite<DRW_Tolerance>(e, DRW::TOLERANCE))
            written = dxfW->writeTolerance(entity);
        else
            dxfW->writeRawDxfEntity(nullptr);
        break;
    case DRW::CAMERA:
        if (auto* camera = dynamic_cast<DRW_Camera*>(e))
            written = dxfW->writeCamera(camera);
        else
            written = dxfW->writeCamera(nullptr);
        break;
    case DRW::LIGHT:
        if (auto* light = dynamic_cast<DRW_Light*>(e)) {
            const auto* dwgLight = dynamic_cast<const dx_ifaceDwgLight*>(e);
            if (dwgLight != nullptr) {
                const auto& source = dwgLight->source;
                const double hotspot = light->m_hotspotAngle * ARAD;
                const double falloff = light->m_falloffAngle * ARAD;
                if (!source || !source->accepted
                    || source != dwgLight->capturedSource.lock()
                    || source->version != source->sealedVersion
                    || dwgLight->sourceGeneration != source->generation
                    || source->version != DRW::AC1027
                    || !std::isfinite(hotspot) || !std::isfinite(falloff)) {
                    dxfW->writeRawDxfEntity(nullptr);
                } else {
                    DRW_Light output(*light);
                    output.m_hotspotAngle = hotspot;
                    output.m_falloffAngle = falloff;
                    written = dxfW->writeLight(&output);
                }
            } else if (light->validateDxf())
                written = dxfW->writeLight(light);
            else
                dxfW->writeRawDxfEntity(nullptr);
        } else {
            dxfW->writeRawDxfEntity(nullptr);
        }
        break;
    case DRW::SHAPE:
        if (auto* shape = dynamic_cast<DRW_Shape*>(e)) {
            // DWG stores a glyph index plus a SHAPEFILE table handle, not the
            // SHX symbol name required by DXF group 2. The current DWG reader
            // can resolve the STYLE row but cannot recover that glyph name.
            // Keep this source profile fail-closed until an SHX-backed map is
            // available; DXF-origin shape names remain directly writable.
            if (cData != nullptr
                && cData->sourceFormat == dx_source_format::DWG
                && shape->m_shapeFileHandle != 0u) {
                written = dxfW->writeShape(nullptr);
            } else {
                written = dxfW->writeShape(shape);
            }
        } else {
            written = dxfW->writeShape(nullptr);
        }
        break;
    case DRW::OLE2FRAME:
        if (auto* ole2 = dynamic_cast<DRW_Ole2Frame*>(e))
            written = dxfW->writeOle2Frame(ole2);
        else
            written = dxfW->writeOle2Frame(nullptr);
        break;
    case DRW::OLEFRAME:
        if (auto* ole = dynamic_cast<DRW_OleFrame*>(e))
            written = dxfW->writeOleFrame(ole);
        else
            written = dxfW->writeOleFrame(nullptr);
        break;
    case DRW::GEOPOSITIONMARKER:
        if (auto* marker = dynamic_cast<DRW_GeoPositionMarker*>(e))
            written = dxfW->writeGeoPositionMarker(marker);
        else
            written = dxfW->writeGeoPositionMarker(nullptr);
        break;
    case DRW::SECTION:
        if (auto* section = dynamic_cast<DRW_SectionObject*>(e))
            written = dxfW->writeSectionObject(section);
        else
            written = dxfW->writeSectionObject(nullptr);
        break;
    default:
        return false;
    }
    return true;
}

bool dx_iface::dispatchAnnotationDxfEntity(DRW_Entity* e, bool& written) {
    switch (e->eType) {
    case DRW::TEXT:
        if (auto* rtext = exactEntityForDxfWrite<DRW_RText>(e, DRW::TEXT))
            written = dxfW->writeRText(rtext);
        else if (auto* arcText = exactEntityForDxfWrite<DRW_ArcAlignedText>(e, DRW::TEXT))
            written = dxfW->writeArcAlignedText(arcText);
        else if (auto* text = exactEntityForDxfWrite<DRW_Text>(e, DRW::TEXT))
            written = dxfW->writeText(text);
        else
            dxfW->writeRawDxfEntity(nullptr);
        break;
    case DRW::DIMLINEAR:
    case DRW::DIMALIGNED:
    case DRW::DIMANGULAR:
    case DRW::DIMANGULAR3P:
    case DRW::DIMRADIAL:
    case DRW::DIMDIAMETRIC:
    case DRW::DIMORDINATE:
    case DRW::DIMARC:
    {
        DRW_Dimension* dimension = nullptr;
        switch (e->eType) {
        case DRW::DIMLINEAR:
            dimension = exactDwgDimensionForDxfWrite<DRW_DimLinear>(e, DRW::DIMLINEAR);
            break;
        case DRW::DIMALIGNED:
            dimension = exactDwgDimensionForDxfWrite<DRW_DimAligned>(e, DRW::DIMALIGNED);
            break;
        case DRW::DIMANGULAR:
            dimension = exactDwgDimensionForDxfWrite<DRW_DimAngular>(e, DRW::DIMANGULAR);
            break;
        case DRW::DIMANGULAR3P:
            dimension = exactDwgDimensionForDxfWrite<DRW_DimAngular3p>(e, DRW::DIMANGULAR3P);
            break;
        case DRW::DIMRADIAL:
            if (typeid(*e) == typeid(DRW_DimLargeRadial))
                dimension = dynamic_cast<DRW_DimLargeRadial*>(e);
            else
                dimension = exactDwgDimensionForDxfWrite<DRW_DimRadial>(e, DRW::DIMRADIAL);
            break;
        case DRW::DIMDIAMETRIC:
            dimension = exactDwgDimensionForDxfWrite<DRW_DimDiametric>(e, DRW::DIMDIAMETRIC);
            break;
        case DRW::DIMORDINATE:
            dimension = exactDwgDimensionForDxfWrite<DRW_DimOrdinate>(e, DRW::DIMORDINATE);
            break;
        case DRW::DIMARC:
            dimension = exactEntityForDxfWrite<DRW_DimArc>(e, DRW::DIMARC);
            break;
        default:
            break;
        }
        const auto* origin = dynamic_cast<const dx_ifaceDwgDimensionOrigin*>(e);
        if (origin != nullptr && (cData == nullptr || !origin->source
            || !origin->source->accepted
            || origin->source != origin->capturedSource.lock()
            || origin->source->version != origin->source->sealedVersion
            || origin->sourceGeneration != origin->source->generation)) {
            dxfW->writeRawDxfEntity(nullptr);
            break;
        }
        if (dimension != nullptr && origin != nullptr
            && origin->source->version == DRW::AC1024) {
            const double rotation = dimension->getDir() * ARAD;
            const double horizontal = dimension->getHDir() * ARAD;
            if (!std::isfinite(rotation) || !std::isfinite(horizontal)) {
                dxfW->writeRawDxfEntity(nullptr);
                break;
            }
            std::unique_ptr<DRW_Dimension> output;
            switch (e->eType) {
            case DRW::DIMLINEAR: output.reset(new DRW_DimLinear(*dimension)); break;
            case DRW::DIMALIGNED: output.reset(new DRW_DimAligned(*dimension)); break;
            case DRW::DIMANGULAR: output.reset(new DRW_DimAngular(*dimension)); break;
            case DRW::DIMANGULAR3P: output.reset(new DRW_DimAngular3p(*dimension)); break;
            case DRW::DIMRADIAL: output.reset(new DRW_DimRadial(*dimension)); break;
            case DRW::DIMDIAMETRIC: output.reset(new DRW_DimDiametric(*dimension)); break;
            case DRW::DIMORDINATE: output.reset(new DRW_DimOrdinate(*dimension)); break;
            default: break;
            }
            if (output) {
                output->setDir(rotation);
                output->setHDir(horizontal);
                written = dxfW->writeDimension(output.get());
            } else {
                dxfW->writeRawDxfEntity(nullptr);
            }
        } else if (dimension != nullptr) {
            written = dxfW->writeDimension(dimension);
        } else {
            dxfW->writeRawDxfEntity(nullptr);
        }
        break;
    }
    case DRW::LEADER:
        if (auto* entity = exactEntityForDxfWrite<DRW_Leader>(e, DRW::LEADER))
            written = dxfW->writeLeader(entity);
        else
            dxfW->writeRawDxfEntity(nullptr);
        break;
    case DRW::MLEADER:
        if (auto* source = exactEntityForDxfWrite<DRW_MLeader>(
                e, DRW::MLEADER)) {
            DRW_MLeader output(*source);
            if (source->numProxyGraph != 0
                || !source->proxyGraphics.empty()) {
                bool proxyReady = false;
                try {
                    if (cData != nullptr
                        && cData->sourceFormat == dx_source_format::DWG
                        && cData->sourceVersion == DRW::AC1021
                        && dxfW->getVersion() == DRW::AC1021
                        && cData->dwgProxyResourceOrderCaptured
                        && !cData->dwgProxyResourceOrderCaptureFailed) {
                        std::vector<std::string> targetLayerNames;
                        targetLayerNames.reserve(cData->layers.size() + 1u);
                        bool hasLayerZero = false;
                        for (const DRW_Layer& layer : cData->layers) {
                            targetLayerNames.push_back(layer.name);
                            hasLayerZero = hasLayerZero || layer.name == "0";
                        }
                        if (!hasLayerZero)
                            targetLayerNames.emplace_back("0");
                        std::string remapped;
                        std::size_t layerReferences = 0u;
                        std::size_t linetypeReferences = 0u;
                        if (DRW_ProxyGraphicDecoder::remapResourceIndices(
                                source->proxyGraphics,
                                cData->dwgProxyLayerNameOrder,
                                targetLayerNames,
                                cData->dwgProxyLinetypeNameOrder, {}, remapped,
                                layerReferences, linetypeReferences)
                            && layerReferences != 0u
                            && remapped.size()
                                <= static_cast<std::size_t>(
                                       std::numeric_limits<int>::max())) {
                            output.proxyGraphics.swap(remapped);
                            output.numProxyGraph = static_cast<int>(
                                output.proxyGraphics.size());
                            proxyReady = output
                                .authorizeRemappedDwgMLeaderProxyGraphicsReplay();
                        }
                    }
                } catch (...) {
                    proxyReady = false;
                }
                if (!proxyReady) {
                    written = dxfW->writeMultiLeader(nullptr);
                    break;
                }
            }
            written = dxfW->writeMultiLeader(&output);
        } else {
            dxfW->writeRawDxfEntity(nullptr);
        }
        break;
    default:
        return false;
    }
    return true;
}

bool dx_iface::dispatchGraphicalDxfEntity(DRW_Entity* e, bool& written) {
    switch (e->eType) {
    case DRW::HATCH:
        if (auto* hatch = dynamic_cast<DRW_Hatch*>(e)) {
            // MPOLYGON inherits the common boundary model, but writing it as a
            // HATCH drops its distinct version/fill/annotated-boundary data.
            if (dynamic_cast<DRW_MPolygon*>(e) != nullptr)
                dxfW->writeRawDxfEntity(nullptr);
            else
                written = dxfW->writeHatch(hatch);
        } else {
            dxfW->writeRawDxfEntity(nullptr);
        }
        break;
    case DRW::MPOLYGON:
        if (auto* polygon = dynamic_cast<DRW_MPolygon*>(e))
            written = dxfW->writeMPolygon(polygon);
        else
            dxfW->writeRawDxfEntity(nullptr);
        break;
    case DRW::VIEWPORT: {
        auto* viewport = dynamic_cast<DRW_Viewport*>(e);
        if (viewport == nullptr) {
            // eType is public and may have been mutated independently of the
            // runtime object. Refuse rather than reinterpret a different
            // entity through the viewport writer.
            dxfW->writeRawDxfEntity(nullptr);
            break;
        }
        const auto projection = m_dwgViewportProjections.find(viewport);
        if (projection != m_dwgViewportProjections.end()) {
            DRW_Viewport projected(*viewport);
            projected.vpstatus = projection->second.first;
            projected.vpID = projection->second.second;
            written = dxfW->writeViewport(&projected);
        } else {
            written = dxfW->writeViewport(viewport);
        }
        break;
    }
    case DRW::IMAGE:
        if (auto* image = dynamic_cast<dx_ifaceImg*>(e)) {
            if (image->eType != DRW::IMAGE) {
                dxfW->writeRawDxfEntity(nullptr);
                break;
            }
            const bool hasSourceDefinition = cData != nullptr
                && image->ref != 0 && image->ref != DRW::NoHandle
                && cData->findImageDefinition(
                       image->sourceImportGeneration, image->ref) != nullptr;
            if (hasSourceDefinition) {
                written = dxfW->writeImage(
                    image, image->path, image->sourceImportGeneration,
                    image->ref) != nullptr;
            } else {
                written = dxfW->writeImage(image, image->path) != nullptr;
            }
        } else if (auto* image = exactEntityForDxfWrite<DRW_Image>(e, DRW::IMAGE)) {
            written = dxfW->writeImage(image, {}) != nullptr;
        } else {
            dxfW->writeRawDxfEntity(nullptr);
        }
        break;
    case DRW::UNDERLAY:
        if (auto* underlay = dynamic_cast<dx_ifaceUnderlay*>(e)) {
            if (cData == nullptr) {
                dxfW->writeRawDxfEntity(nullptr);
            } else {
                const auto definition = cData->underlayDefinitions.find(
                    {underlay->sourceImportGeneration,
                     underlay->definitionHandle});
                if (definition == cData->underlayDefinitions.end()
                    || static_cast<int>(definition->second.kind)
                        != static_cast<int>(underlay->kind)
                    || definition->second.handle
                        != underlay->definitionHandle) {
                    dxfW->writeRawDxfEntity(nullptr);
                } else if (underlay->sourceDwgPdfRotationRadians
                           && underlay->sourceDwgPdfVersion == DRW::AC1024
                           && underlay->kind == DRW_Underlay::PDF) {
                    const double degrees = underlay->rotation * ARAD;
                    if (!std::isfinite(degrees)) {
                        dxfW->writeRawDxfEntity(nullptr);
                    } else {
                        DRW_Underlay output(*underlay);
                        output.rotation = degrees;
                        written = dxfW->writeUnderlay(&output);
                    }
                } else {
                    written = dxfW->writeUnderlay(underlay);
                }
            }
        } else {
            dxfW->writeRawDxfEntity(nullptr);
        }
        break;
    case DRW::WIPEOUT:
        if (auto* entity = exactEntityForDxfWrite<DRW_Wipeout>(e, DRW::WIPEOUT))
            written = dxfW->writeWipeout(entity);
        else
            dxfW->writeRawDxfEntity(nullptr);
        break;
    case DRW::POINTCLOUD:
        if (auto* cloud = dynamic_cast<DRW_PointCloud*>(e)) {
            if (typeid(*e) == typeid(DRW_PointCloud)
                && ((cloud->definitionHandle == 0u
                     && cloud->reactorHandle == 0u)
                    || (m_pointCloudClassicDictionaryHandle != 0u
                        && cloud->definitionHandle != 0u
                        && cloud->reactorHandle != 0u)))
                written = dxfW->writePointCloud(cloud);
            else
                dxfW->writeRawDxfEntity(nullptr);
        } else {
            dxfW->writeRawDxfEntity(nullptr);
        }
        break;
    case DRW::POINTCLOUDEX:
        if (auto* cloud = dynamic_cast<DRW_PointCloudEx*>(e)) {
            if (typeid(*e) == typeid(DRW_PointCloudEx)
                && ((cloud->definitionHandle == 0u
                     && cloud->reactorHandle == 0u)
                    || (m_pointCloudExDictionaryHandle != 0u
                        && cloud->definitionHandle != 0u
                        && cloud->reactorHandle != 0u)))
                written = dxfW->writePointCloudEx(cloud);
            else
                dxfW->writeRawDxfEntity(nullptr);
        } else {
            dxfW->writeRawDxfEntity(nullptr);
        }
        break;
    case DRW::NAVISWORKSMODEL:
        if (auto* model = dynamic_cast<DRW_NavisworksModel*>(e)) {
            if (typeid(*e) == typeid(DRW_NavisworksModel)
                && model->definitionHandle == 0u)
                written = dxfW->writeNavisworksModel(model);
            else
                dxfW->writeRawDxfEntity(nullptr);
        } else {
            dxfW->writeRawDxfEntity(nullptr);
        }
        break;
    case DRW::PROXYENTITY: {
        auto* proxy = exactEntityForDxfWrite<DRW_ProxyEntity>(
            e, DRW::PROXYENTITY);
        const auto outputClass = proxy == nullptr
            ? m_dwgProxyEntityClassIdToOutput.end()
            : m_dwgProxyEntityClassIdToOutput.find(
                  static_cast<std::uint32_t>(proxy->m_proxyClassId));
        if (proxy == nullptr
            || outputClass == m_dwgProxyEntityClassIdToOutput.end()) {
            dxfW->writeRawDxfEntity(nullptr);
            break;
        }
        if (cData != nullptr && cData->dwgProxyEntityPresent) {
            const auto planned = m_dwgProxyEntityOutputs.find(proxy);
            bool unchanged = planned != m_dwgProxyEntityOutputs.end()
                && planned->second.sourceHandle == proxy->handle
                && planned->second.sourceClassId
                    == static_cast<std::uint32_t>(proxy->m_proxyClassId)
                && planned->second.outputClassId == outputClass->second
                && planned->second.references.size()
                    == proxy->m_objectIdRefs.size();
            if (unchanged) {
                for (std::size_t index = 0u;
                     index < planned->second.references.size(); ++index) {
                    const DwgProxyEntityReference& expected =
                        planned->second.references[index];
                    const DRW_ProxyObjectIdRef& actual =
                        proxy->m_objectIdRefs[index];
                    if (actual.m_handleCode != expected.handleCode
                        || actual.m_dxfCode != expected.dxfCode
                        || actual.m_handle != expected.sourceHandle
                        || actual.m_rawHandle != expected.rawHandle) {
                        unchanged = false;
                        break;
                    }
                }
            }
            if (!unchanged) {
                dxfW->writeRawDxfEntity(nullptr);
                break;
            }
            const auto resolver = [this](std::uint32_t sourceHandle) {
                const auto target = m_dwgProxyEntityTargets.find(sourceHandle);
                return target == m_dwgProxyEntityTargets.end()
                    ? 0u : target->second.emittedHandle;
            };
            written = dxfW->writeProxyEntity(
                proxy, outputClass->second, resolver);
        } else {
            written = dxfW->writeProxyEntity(proxy, outputClass->second);
        }
        break;
    }
    case DRW::PLANESURFACE:
    case DRW::EXTRUDEDSURFACE:
    case DRW::REVOLVEDSURFACE:
    case DRW::SWEPTSURFACE:
    case DRW::LOFTEDSURFACE:
    case DRW::NURBSURFACE: {
        DRW_Surface* surface = nullptr;
        switch (e->eType) {
        case DRW::PLANESURFACE:
            surface = exactEntityForDxfWrite<DRW_PlaneSurface>(
                e, DRW::PLANESURFACE);
            break;
        case DRW::EXTRUDEDSURFACE:
            surface = exactEntityForDxfWrite<DRW_ExtrudedSurface>(
                e, DRW::EXTRUDEDSURFACE);
            break;
        case DRW::REVOLVEDSURFACE:
            surface = exactEntityForDxfWrite<DRW_RevolvedSurface>(
                e, DRW::REVOLVEDSURFACE);
            break;
        case DRW::SWEPTSURFACE:
            surface = exactEntityForDxfWrite<DRW_SweptSurface>(
                e, DRW::SWEPTSURFACE);
            break;
        case DRW::LOFTEDSURFACE:
            surface = exactEntityForDxfWrite<DRW_LoftedSurface>(
                e, DRW::LOFTEDSURFACE);
            break;
        case DRW::NURBSURFACE:
            surface = exactEntityForDxfWrite<DRW_NurbsSurface>(
                e, DRW::NURBSURFACE);
            break;
        default:
            break;
        }
        if (surface != nullptr)
            written = dxfW->writeSurface(surface);
        else
            dxfW->writeRawDxfEntity(nullptr);
        break;
    }
    case DRW::E3DSOLID:
    case DRW::REGION:
    case DRW::BODY:
        if (auto* modeler = exactEntityForDxfWrite<DRW_ModelerGeometry>(
                e, e->eType)) {
            written = dxfW->writeModelerGeometry(modeler);
        } else {
            // The public eType can be changed independently of the runtime
            // object. Do not reinterpret a different entity as a modeler body.
            dxfW->writeRawDxfEntity(nullptr);
        }
        break;
    default:
        return false;
    }
    return true;
}

void dx_iface::writeEntity(DRW_Entity* e){
    if(!checkDxfCommonEntity(e)){dxfW->writeRawDxfEntity(nullptr);return;}
    if (e == nullptr) {
        failHatchPublication();
        return;
    }
    if (!hasClosedDwgEntityLayerReferenceTree(e)
        || !hasClosedDwgEntityLinetypeReferenceTree(e)) {
        (void)dxfW->writeRawDxfEntity(nullptr);
        return;
    }
    const auto selected = m_hatchTargets.find(e->handle);
    const std::uint32_t sourceHandle = e->handle;
    if (selected != m_hatchTargets.end()) {
        std::string owner;
        if (e->parentHandle != DRW::NoHandle) {
            const auto alias = m_hatchOwnerAliases.find(e->parentHandle);
            if (alias != m_hatchOwnerAliases.end()) owner = alias->second;
        } else if (!m_hatchOwnerContext.empty()) {
            owner = layoutSymbolKey(m_hatchOwnerContext);
        } else {
            owner = e->space == DRW::PaperSpace ? "*PAPER_SPACE" : "*MODEL_SPACE";
        }
        const HatchPublication& target = selected->second;
        if (target.published || target.emitted == 0 || target.type != e->eType
            || target.owner != owner
            || dxfW->getWritingContext()->writtenSourceEntityHandles.count(sourceHandle) != 0) {
            failHatchPublication();
            return;
        }
    }
    // Scope restoration to this one borrowed-record call. Child shared_ptrs
    // keep their objects alive; no pointer journal survives a callback.
    struct EntityIdentityScope {
        DRW_Entity& entity;
        std::uint32_t source;
        bool active;
        std::vector<std::pair<std::shared_ptr<DRW_Vertex>, std::uint32_t>> vertices;
        std::vector<std::pair<std::shared_ptr<DRW_Attrib>, std::uint32_t>> attributes;
        ~EntityIdentityScope() {
            if (!active) return;
            for (const auto& vertex : vertices) vertex.first->handle = vertex.second;
            for (const auto& attribute : attributes) attribute.first->handle = attribute.second;
            entity.handle = source;
        }
    } identities{*e, sourceHandle, m_preserveGraphSourceIdentities, {}, {}};
    if (identities.active) {
        std::size_t snapshots = 1;
        const std::size_t snapshotLimit = m_hatchTargets.empty()
            ? ExtensionGraphLimits{}.maxSourceRecords
            : m_hatchGraphLimits.maxSourceRecords;
        const auto admit = [this, &snapshots, snapshotLimit](std::size_t children) {
            if (snapshots > snapshotLimit
                || children > snapshotLimit - snapshots) {
                failHatchPublication();
                m_hatchGraphFailure = ExtensionGraphFailure::SourceRecordLimit;
                return false;
            }
            snapshots += children;
            return true;
        };
        if (!admit(0)) return;
        if (const auto* polyline = dynamic_cast<const DRW_Polyline*>(e)) {
            if (!admit(polyline->vertlist.size())) return;
            identities.vertices.reserve(polyline->vertlist.size());
            for (const auto& vertex : polyline->vertlist) {
                if (!vertex) { failHatchPublication(); return; }
                identities.vertices.emplace_back(vertex, vertex->handle);
            }
        }
        if (const auto* insert = dynamic_cast<const DRW_Insert*>(e)) {
            if (!admit(insert->attlist.size())) return;
            identities.attributes.reserve(insert->attlist.size());
            for (const auto& attribute : insert->attlist) {
                if (!attribute) { failHatchPublication(); return; }
                identities.attributes.emplace_back(attribute, attribute->handle);
            }
        }
    }
    bool written = false;
    (void)(dispatchCoreDxfEntity(e, written)
        || dispatchAnnotationDxfEntity(e, written)
        || dispatchGraphicalDxfEntity(e, written));
    if (selected != m_hatchTargets.end()) {
        // Entity writers restore caller-owned handles before returning; prove
        // publication through the source map and write ledger, not e->handle.
        if (!written
            || selected->second.emitted
                != dxfW->remapEntityHandle(sourceHandle)
            || dxfW->getWritingContext()->writtenSourceEntityHandles.count(
                   sourceHandle) != 1u)
            failHatchPublication();
        else
            selected->second.published = true;
    }
}
