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

        const auto entityRecordName = [this](const DRW_Entity* entity) {
            if (entity == nullptr)
                return std::string{};
            if (entity->eType == DRW::PROXYENTITY) {
                const auto* proxy = dynamic_cast<const DRW_ProxyEntity*>(entity);
                if (proxy == nullptr || typeid(*entity) != typeid(DRW_ProxyEntity)
                    || !proxy->m_hasProxyClassId || proxy->m_proxyClassId < 500
                    || m_dwgProxyEntityClassIdToOutput.count(
                           static_cast<std::uint32_t>(proxy->m_proxyClassId)) == 0u)
                    return std::string{};
                return std::string("ACAD_PROXY_ENTITY");
            }
            if (entity->eType == DRW::INSERT
                && m_tableFallbacks.count(entity->handle) != 0u)
                return std::string("ACAD_TABLE");
            const char* name = commonReferenceRecordName(*entity);
            return name == nullptr ? std::string{} : std::string(name);
        };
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
                    target.recordName = entityRecordName(entity);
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
        break;
    }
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

bool dx_iface::usesAc1024DefaultLayersProfile() const noexcept {
    return cData && hasStrictDxfExportLease(cData)
        && cData->sourceFormat == dx_source_format::DWG
        && cData->sourceVersion == DRW::AC1024
        && !cData->layers.empty()
        && cData->layers.size() <= kMaxAc1024LayerSourceRecords
        && m_extensionMaterialSources.size() == 3u
        && m_dwgDictionaryDefaultOutputSources.size() == 1u;
}

bool dx_iface::validateAc1024DefaultLayer(const DRW_Layer& layer,
                                         std::uint32_t& plot) const noexcept {
    plot = 0u;
    if (!usesAc1024DefaultLayersProfile() || !cData
        || !hasCompleteAc1024LayerSourceEvidence(*cData)
        || !hasCompleteAc1024DefaultMaterialSourceEvidence(*cData)
        || !hasUnchangedExtensionMaterialSources()
        || !hasUnchangedDwgDictionaryDefaultOutputSources()) return false;
    try {
        const auto& proof = m_dwgDictionaryDefaultOutputSources.begin()->second;
        if (!proof.ac1024OneReactorWireProof
            && (proof.dictionary.reactorCount() != 0 || !proof.dictionary.reactorHandles.empty()
                || proof.placeholder.reactorCount() != 0 || !proof.placeholder.reactorHandles.empty()))
            return false;
        const DRW_Material* global = nullptr;
        for (const auto& material : m_extensionMaterialSources) {
            if (material.m_name != "Global") continue;
            if (global != nullptr) return false;
            global = &material;
        }
        if (global == nullptr || layer.plotStyleHandle.code != 5u
            || layer.plotStyleHandle.ref != proof.placeholder.handle
            || layer.plotStyleHandle.ref64 != layer.plotStyleHandle.ref
            || layer.materialHandle.code != 5u || layer.materialHandle.ref != global->handle
            || layer.materialHandle.ref64 != layer.materialHandle.ref
            || layer.handlePlotS != DRW::toHexStr(layer.plotStyleHandle.ref)
            || layer.handleMaterialS != DRW::toHexStr(layer.materialHandle.ref)) return false;
        plot = proof.placeholder.handle;
        return plot != 0u && plot != DRW::NoHandle;
    } catch (...) { return false; }
}

bool dx_iface::inspectAc1024DefaultLayersOutput(const dxfRW::DxfTablesWriteView& view) noexcept {
    if (!usesAc1024DefaultLayersProfile()) return true;
    if (!cData || !dxfW || view.version != DRW::AC1024
        || m_ac1024DefaultLayersInspected) return false;
    try {
        struct Expected { std::uint32_t material; std::uint32_t plot; bool seen; };
        std::map<std::uint32_t, Expected> expected;
        for (const DRW_Layer& layer : cData->layers) {
            std::uint32_t plot = 0u;
            if (!validateAc1024DefaultLayer(layer, plot)) return false;
            const auto row = dxfW->dxfWriteEmittedSourceTableHandle(layer.handle);
            const auto material = dxfW->remapHandle(layer.materialHandle.ref);
            const auto plotTarget = dxfW->remapHandle(plot);
            if (!row || !material || material == DRW::NoHandle
                || !plotTarget || plotTarget == DRW::NoHandle
                || !expected.emplace(row, Expected{material, plotTarget, false}).second)
                return false;
        }
        const bool inspected = dx_standard_output::inspectSelected(view,
            [](std::string_view name, std::uint32_t) { return name == "LAYER"; },
            [&](const auto& shape, std::string_view body) {
                auto row = expected.find(shape.handle);
                if (row == expected.end() || row->second.seen) return false;
                dx_standard_output::RecordCursor cursor(body, view);
                cursor.setRecordContext(shape.name);
                dx_standard_output::RecordCursor::Token token;
                unsigned depth = 0u, materialCount = 0u, plotCount = 0u;
                bool layerSubclass = false, xdata = false;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (token.code == 102) {
                        if (token.text == "}") { if (!depth) return false; --depth; }
                        else if (!token.text.empty() && token.text.front() == '{') ++depth;
                        else return false;
                        continue;
                    }
                    if (depth) continue;
                    if (token.code >= 1000) { xdata = true; continue; }
                    if (xdata) return false;
                    if (token.code == 100) layerSubclass = token.text == "AcDbLayerTableRecord";
                    if (token.code != 347 && token.code != 390) continue;
                    std::uint32_t actual = 0u;
                    const auto parsed = std::from_chars(token.text.data(),
                        token.text.data() + token.text.size(), actual, 16);
                    if (!layerSubclass || token.text.empty() || parsed.ec != std::errc{}
                        || parsed.ptr != token.text.data() + token.text.size()) return false;
                    if (token.code == 347) {
                        if (++materialCount != 1u || actual != row->second.material) return false;
                    } else if (++plotCount != 1u || actual != row->second.plot) return false;
                }
                row->second.seen = true;
                return depth == 0u && materialCount == 1u && plotCount == 1u;
            });
        if (!inspected || std::any_of(expected.begin(), expected.end(),
                [](const auto& item) { return !item.second.seen; })) return false;
        m_ac1024DefaultLayersInspected = true;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::finalizeAc1024DefaultLayersOutput() const noexcept {
    if (!usesAc1024DefaultLayersProfile()) return true;
    if (!m_ac1024DefaultLayersInspected || !dxfW || !cData
        || !m_dxfMaterialWriteInspected
        || !m_dwgDictionaryDefaultOutputInspected) return false;
    for (const DRW_Layer& layer : cData->layers) {
        std::uint32_t plot = 0u;
        if (!validateAc1024DefaultLayer(layer, plot)) return false;
        const auto material = std::find_if(m_extensionMaterialSources.begin(),
            m_extensionMaterialSources.end(), [](const DRW_Material& item) {
                return item.m_name == "Global";
            });
        if (material == m_extensionMaterialSources.end()) return false;
        const auto emittedPlot = dxfW->remapHandle(plot);
        const auto emittedMaterial = dxfW->remapHandle(material->handle);
        if (!dxfW->dxfWriteSourceObjectHasIdentity(material->handle, emittedMaterial,
                "MATERIAL", "OBJECTS", dxfW->remapHandle(material->parentHandle))
            || !dxfW->dxfWriteRecordHasIdentity(emittedPlot, "ACDBPLACEHOLDER", "OBJECTS")
            || !dxfW->dxfWriteRecordHasOwner(emittedPlot,
                dxfW->remapHandle(m_dwgDictionaryDefaultOutputSources.begin()->second.dictionary.handle)))
            return false;
    }
    return true;
}

bool dx_iface::usesAc1027DefaultLayerProfile() const noexcept {
    return cData && cData->sourceFormat == dx_source_format::DWG
        && cData->sourceVersion == DRW::AC1027
        && m_extensionMaterialSources.size() == 3u
        && m_dwgDictionaryDefaultOutputSources.size() == 1u;
}

bool dx_iface::validateAc1027DefaultLayer(const DRW_Layer& layer,
                                           std::uint32_t& plot) const noexcept {
    plot = 0u;
    if (!usesAc1027DefaultLayerProfile() || !cData || cData->layers.size() != 1u
        || layer.name != "0" || layer.handle == 0u || layer.handle == DRW::NoHandle)
        return false;
    try {
        const auto& publication = cData->m_ac1027LayerPublication;
        const auto& source = cData->m_ac1027DefaultLayerSource;
        if (!source || cData->m_ac1027DefaultLayerDuplicate
            || cData->m_ac1027DefaultLayerGeneration != cData->importGeneration
            || !publication.valid || publication.duplicate
            || publication.generation != cData->importGeneration
            || publication.handle != layer.handle || source->m_raw.m_handle != layer.handle
            || publication.offset != source->m_sourceOffset
            || source->m_raw.m_objectOffset != source->m_sourceOffset
            || source->m_raw.m_objectSize != source->m_raw.m_rawBytes.size()
            || publication.ordinal != source->m_sourceMapOrdinal
            || publication.space != source->m_sourceOffsetSpace
            || (publication.space != DRW_DwgFrameOffsetSpace::PhysicalFile
                && publication.space != DRW_DwgFrameOffsetSpace::DecodedBuffer)) return false;
        const auto original = cData->m_standardDwgLayerSources.find(
            {cData->importGeneration, layer.handle});
        if (original == cData->m_standardDwgLayerSources.end() || !original->second
            || !layerSourceEqual(layer, *original->second, DRW::AC1027)
            || !hasUnchangedExtensionMaterialSources()
            || !hasUnchangedDwgDictionaryDefaultOutputSources()) return false;
        const auto& proof = m_dwgDictionaryDefaultOutputSources.begin()->second;
        const DRW_Material* global = nullptr;
        for (const auto& material : m_extensionMaterialSources) {
            if (material.m_name != "Global") continue;
            if (global != nullptr) return false;
            global = &material;
        }
        if (!global || !dx_ac1027_layer_wire::matches(source->m_raw, layer,
                proof.placeholder.handle, global->handle)
            || layer.plotStyleHandle.code != 5u
            || layer.plotStyleHandle.ref != proof.placeholder.handle
            || layer.plotStyleHandle.ref64 != layer.plotStyleHandle.ref
            || layer.materialHandle.code != 5u || layer.materialHandle.ref != global->handle
            || layer.materialHandle.ref64 != layer.materialHandle.ref
            || layer.handlePlotS != DRW::toHexStr(layer.plotStyleHandle.ref)
            || layer.handleMaterialS != DRW::toHexStr(layer.materialHandle.ref)) return false;
        plot = proof.placeholder.handle;
        return plot != 0u && plot != DRW::NoHandle;
    } catch (...) { return false; }
}

bool dx_iface::inspectAc1027DefaultLayerOutput(const dxfRW::DxfTablesWriteView& view) noexcept {
    if (!usesAc1027DefaultLayerProfile()) return true;
    if (!cData || !dxfW || view.version != DRW::AC1027
        || m_ac1027DefaultLayerInspected || cData->layers.size() != 1u) return false;
    try {
        const DRW_Layer& layer = cData->layers.front();
        std::uint32_t plot = 0u;
        if (!validateAc1027DefaultLayer(layer, plot)) return false;
        const auto expectedLayer = dxfW->dxfWriteEmittedSourceTableHandle(layer.handle);
        const auto expectedPlot = dxfW->remapHandle(plot);
        const auto expectedMaterial = dxfW->remapHandle(layer.materialHandle.ref);
        if (!expectedLayer || !expectedPlot || expectedPlot == DRW::NoHandle
            || !expectedMaterial || expectedMaterial == DRW::NoHandle) return false;
        std::size_t rows = 0u;
        const bool inspected = dx_standard_output::inspectSelected(view,
            [](std::string_view name, std::uint32_t) { return name == "LAYER"; },
            [&](const auto& shape, std::string_view body) {
                if (++rows != 1u || shape.handle != expectedLayer) return false;
                dx_standard_output::RecordCursor cursor(body, view);
                cursor.setRecordContext(shape.name);
                dx_standard_output::RecordCursor::Token token;
                unsigned depth = 0u, materialCount = 0u, plotCount = 0u;
                bool layerSubclass = false, xdata = false;
                while (!cursor.done()) {
                    if (!cursor.next(token)) return false;
                    if (token.code == 102) {
                        if (token.text == "}") { if (!depth) return false; --depth; }
                        else if (!token.text.empty() && token.text.front() == '{') ++depth;
                        else return false;
                        continue;
                    }
                    if (depth) continue;
                    if (token.code >= 1000) { xdata = true; continue; }
                    if (xdata) return false;
                    if (token.code == 100) layerSubclass = token.text == "AcDbLayerTableRecord";
                    if (token.code != 347 && token.code != 390) continue;
                    std::uint32_t actual = 0u;
                    const auto parsed = std::from_chars(token.text.data(), token.text.data()+token.text.size(), actual, 16);
                    if (!layerSubclass || token.text.empty() || parsed.ec != std::errc{}
                        || parsed.ptr != token.text.data()+token.text.size()) return false;
                    if (token.code == 347) { if (++materialCount != 1u || actual != expectedMaterial) return false; }
                    else { if (++plotCount != 1u || actual != expectedPlot) return false; }
                }
                return depth == 0u && materialCount == 1u && plotCount == 1u;
            });
        if (!inspected || rows != 1u) return false;
        m_ac1027DefaultLayerInspected = true;
        return true;
    } catch (...) { return false; }
}

bool dx_iface::finalizeAc1027DefaultLayerOutput() const noexcept {
    if (!usesAc1027DefaultLayerProfile()) return true;
    if (!m_ac1027DefaultLayerInspected || !dxfW || !cData || cData->layers.size() != 1u
        || !m_dxfMaterialWriteInspected || !m_dwgDictionaryDefaultOutputInspected) return false;
    std::uint32_t plot = 0u;
    const auto& layer = cData->layers.front();
    if (!validateAc1027DefaultLayer(layer, plot)) return false;
    const auto& material = *std::find_if(m_extensionMaterialSources.begin(), m_extensionMaterialSources.end(),
        [](const DRW_Material& item) { return item.m_name == "Global"; });
    const auto emittedPlot = dxfW->remapHandle(plot);
    const auto emittedMaterial = dxfW->remapHandle(material.handle);
    return dxfW->dxfWriteSourceObjectHasIdentity(material.handle, emittedMaterial,
               "MATERIAL", "OBJECTS", dxfW->remapHandle(material.parentHandle))
        && dxfW->dxfWriteRecordHasIdentity(emittedPlot, "ACDBPLACEHOLDER", "OBJECTS")
        && dxfW->dxfWriteRecordHasOwner(emittedPlot,
               dxfW->remapHandle(m_dwgDictionaryDefaultOutputSources.begin()->second.dictionary.handle));
}


bool dx_iface::validateAc1027HeaderMaterial(std::uint32_t& target) const noexcept {
    target = 0u;
    if (!usesAc1027DefaultLayerProfile() || !cData || cData->m_ac1027HeaderMaterialDuplicate
        || cData->m_ac1027HeaderMaterialGeneration != cData->importGeneration
        || !cData->m_ac1027HeaderMaterialSource) return false;
    const auto& source = *cData->m_ac1027HeaderMaterialSource;
    if (source.code != 5u || source.size == 0u || source.size > 4u
        || source.ref == 0u || source.ref == DRW::NoHandle || source.ref64 != source.ref
        || (source.ref64 >> (source.size * 8u)) != 0u)
        return false;
    std::uint32_t existing = 0u; bool present = false;
    if (!cData->headerC.getDxfMaterialReferenceHandle(existing, present) || present) return false;
    const DRW_Material* byLayer = nullptr;
    for (const auto& material : m_extensionMaterialSources) {
        if (material.m_name != "ByLayer") continue;
        if (byLayer) return false;
        byLayer = &material;
    }
    if (!byLayer || source.ref != byLayer->handle) return false;
    target = source.ref;
    return true;
}

bool dx_iface::validateAc1024HeaderMaterial(std::uint32_t& target) const noexcept {
    target = 0u;
    if (!cData || cData->m_ac1024HeaderMaterialDuplicate
        || cData->m_ac1024HeaderMaterialGeneration != cData->importGeneration
        || !cData->m_ac1024HeaderMaterialSource || !cData->m_ac1024HeaderMaterialBaseline
        || !hasUnchangedExtensionMaterialSources()) return false;
    if (usesAc1024DefaultLayersProfile()) {
        if (!hasCompleteAc1024DefaultMaterialSourceEvidence(*cData)
            || !hasUnchangedDwgDictionaryDefaultOutputSources()) return false;
    } else if (!hasStrictDxfExportLease(cData)
               || !hasQualifiedAc1024MechanicalGlobalTileSources(*cData)) return false;
    const auto& source = *cData->m_ac1024HeaderMaterialSource;
    const auto& baseline = *cData->m_ac1024HeaderMaterialBaseline;
    if (source.code != baseline.code || source.rawCode != baseline.rawCode
        || source.size != baseline.size || source.ref != baseline.ref
        || source.ref64 != baseline.ref64) return false;
    if (source.code != DRW::DwgHardPointer || source.rawCode != DRW::DwgHardPointer
        || source.size == 0u || source.size > 4u || source.ref == 0u
        || source.ref == DRW::NoHandle || source.ref64 != source.ref
        || (source.ref64 >> (source.size * 8u)) != 0u) return false;
    std::uint32_t existing = 0u; bool present = false;
    if (!cData->headerC.getDxfMaterialReferenceHandle(existing, present) || present) return false;
    const auto matches = std::count_if(m_extensionMaterialSources.begin(), m_extensionMaterialSources.end(),
        [&source](const DRW_Material& material) { return material.handle == source.ref; });
    if (matches != 1) return false;
    target = source.ref;
    return true;
}

namespace {
bool repeatMaterialSource(const DRW_RawDxfObject& raw) noexcept {
    // Complete group-code sequence of the selected three canonical bodies.
    static constexpr int codes[]={5,102,330,102,330,100,1,2,70,40,71,41,91,42,72,3,73,74,75,43,43,43,43,43,43,43,43,43,43,43,43,43,43,43,43,44,76,45,46,77,4,78,79,170,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,47,48,171,6,172,173,174,49,49,49,49,49,49,49,49,49,49,49,49,49,49,49,49,140,141,175,7,176,177,178,142,142,142,142,142,142,142,142,142,142,142,142,142,142,142,142,143,179,8,270,271,272,144,144,144,144,144,144,144,144,144,144,144,144,144,144,144,144,145,146,273,9,274,275,276,147,147,147,147,147,147,147,147,147,147,147,147,147,147,147,147,94};
    if(raw.name!="MATERIAL" || raw.groups.size()!=sizeof(codes)/sizeof(codes[0]))return false;
    for(std::size_t i=0u;i<raw.groups.size();++i)if(raw.groups[i].code()!=codes[i])return false;
    return true;
}
bool repeatDictionarySource(const DRW_RawDxfObject& raw,const DRW_Dictionary& model,
                            bool allowOmittedHardOwner=false) noexcept {
    try {
        const bool omitted=allowOmittedHardOwner
            && raw.groups.size()==4u+2u*model.m_entries.size();
        if(raw.name!="DICTIONARY" || raw.handle!=model.handle || raw.parentHandle!=model.parentHandle
            || model.hardOwner<0 || model.hardOwner>1
            || (!allowOmittedHardOwner && model.hardOwner!=0)
            || (omitted && model.hardOwner!=0) || model.cloning!=1
            || !model.extData.empty() || !model.appData.empty()
            || !model.reactorHandles.empty() || model.xDictHandle
            || (!omitted && raw.groups.size()!=5u+2u*model.m_entries.size())) return false;
        std::size_t i=0;
        auto number=[&](int code,std::uint64_t expected){if(i>=raw.groups.size()||raw.groups[i].code()!=code)return false;std::uint64_t value=0;return dx_standard_output::handleValue(raw.groups[i++],value)&&value==expected;};
        auto text=[&](int code,std::string_view expected){if(i>=raw.groups.size()||raw.groups[i].code()!=code)return false;return dx_attdef_source::text(raw.groups[i++])==expected;};
        auto integer=[&](int code,int expected){if(i>=raw.groups.size()||raw.groups[i].code()!=code||raw.groups[i].type()!=DRW_Variant::INTEGER)return false;return raw.groups[i++].i_val()==expected;};
        if(!number(5,model.handle)||!number(330,model.parentHandle)||!text(100,"AcDbDictionary")
            ||(!omitted&&!integer(280,model.hardOwner))||!integer(281,1))return false;
        for(const auto& entry:model.m_entries) {
            const int role=static_cast<int>(entry.m_dxfHandleCode);
            if ((role!=350 && (!allowOmittedHardOwner || role!=360))
                ||!text(3,entry.m_name)||!number(role,entry.m_handle))return false;
        }
        return i==raw.groups.size();
    } catch (...) { return false; }
}
}

namespace {
bool legacyPlotHandle(const dx_standard_output::RecordCursor::Token& token, int code, std::uint32_t expected) {
    if(token.code!=code || token.text.empty() || token.text.size()>8u)return false;
    std::uint32_t value=0u;const auto p=std::from_chars(token.text.data(),token.text.data()+token.text.size(),value,16);
    return p.ec==std::errc{} && p.ptr==token.text.data()+token.text.size() && value==expected;
}
bool legacyPlotInt(const dx_standard_output::RecordCursor::Token& token,int code,int expected,bool binary) {
    if(token.code!=code)return false;
    if(binary) {
        if(token.text.size()==1u)return static_cast<unsigned char>(token.text[0])==expected;
        if(token.text.size()!=2u)return false;
        const auto bits=static_cast<unsigned char>(token.text[0]) | (static_cast<unsigned char>(token.text[1])<<8u);
        return (bits>=0x8000 ? bits-0x10000 : bits)==expected;
    }
    auto value=token.text;while(!value.empty() && value.front()==' ')value.remove_prefix(1u);
    while(!value.empty() && value.back()==' ')value.remove_suffix(1u);
    int parsed=0;const auto p=std::from_chars(value.data(),value.data()+value.size(),parsed);
    return !value.empty() && p.ec==std::errc{} && p.ptr==value.data()+value.size() && parsed==expected;
}
}

bool dx_iface::hasLegacyNullPlotLayerProfile(const dx_data& data) noexcept {
    if(data.sourceFormat!=dx_source_format::DXF
        ||data.sourceVersion<DRW::AC1015||data.sourceVersion>DRW::AC1032||data.layers.size()!=2u)return false;
    const auto report=plotStyleSourceReport(data);
    if(!report.legacyLayerInventoryMatched||!report.legacyLiveLayerInventoryMatched||!report.legacyLayerReferencesMatched)return false;
    try {
        unsigned zero=0u;std::set<UTF8STRING> names;
        for(const auto& layer:data.layers) {
            std::uint32_t plot=0u;bool present=false;
            if(!layer.handle||layer.handle==DRW::NoHandle||layer.parentHandle!=2u||layer.name.empty()
                ||!names.insert(layer.name).second||!std::all_of(layer.name.begin(),layer.name.end(),[](unsigned char c) {
                    return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-';
                })||layer.flags!=64||layer.color!=7||layer.color24>=0||!layer.colorName.empty()
                ||layer.lineType!="CONTINUOUS"||!layer.plotF||DRW_LW_Conv::lineWidth2dxfInt(layer.lWeight)!=-3
                ||!layer.getDxfPlotStyleHandle(plot,present)||!present||plot!=0u)return false;
            if(layer.name=="0") {if(layer.handle!=0x10u)return false;++zero;}
        }
        return zero==1u;
    } catch (...) {return false;}
}

bool dx_iface::hasUnchangedLegacyPlot() const noexcept {
    const auto& state=m_dxfLayerMaterialState;
    if(!state.legacyPlotCrossVersion)return true;
    if(!cData || cData!=state.owner || cData->importGeneration!=state.generation || cData->sourceFormat!=dx_source_format::DXF
        ||state.defaultPlotDictionarySource!=0xEu ||state.defaultPlotPlaceholderSource!=0xFu
        ||cData->sourceVersion<DRW::AC1015 ||cData->sourceVersion>DRW::AC1032
        ||state.legacyPlotTargetVersion<DRW::AC1015 ||state.legacyPlotTargetVersion>DRW::AC1032
        ||state.legacyPlotTargetVersion==cData->sourceVersion)return false;
    const auto r=plotStyleSourceReport(*cData);
    return r.originalSourcesMatched&&r.legacyClassRowsMatched&&r.legacyLiveClassesMatched
        &&r.legacyBodiesMatched&&r.legacyLiveBodiesMatched
        &&(state.legacyMultipleNullLayers?hasLegacyNullPlotLayerProfile(*cData):r.legacyLayerMatched&&r.legacyLiveLayerMatched);
}

bool dx_iface::inspectLegacyNullPlotLayers(const dxfRW::DxfTablesWriteView& view,
        const std::map<std::uint32_t,UTF8STRING>& expected) noexcept {
    if(view.version<DRW::AC1015||view.version>DRW::AC1032||expected.size()!=2u)return false;
    try {
        std::set<UTF8STRING> names;
        for(const auto& row:expected) {
            if(!row.first||row.first==DRW::NoHandle||row.second.empty()||!names.insert(row.second).second
                ||!std::all_of(row.second.begin(),row.second.end(),[](unsigned char c){return c>=0x20u&&c<=0x7eu;}))return false;
        }
        if(names.count("0")!=1u)return false;
        std::set<std::uint32_t> seen;
        const bool good=dx_standard_output::inspectSelected(view,[](std::string_view name,std::uint32_t){return name=="LAYER";},
            [&](const auto& shape,std::string_view body) {
                const auto match=expected.find(shape.handle);
                if(match==expected.end()||!seen.insert(shape.handle).second)return false;
                dx_standard_output::RecordCursor c(body,view);dx_standard_output::RecordCursor::Token t;unsigned n=0u;
                c.setRecordContext(shape.name);
                while(!c.done()) {
                    if(!c.next(t))return false;
                    switch(n++) {
                    case 0:if(!legacyPlotHandle(t,5,shape.handle))return false;break;
                    case 1:if(!legacyPlotHandle(t,330,2u))return false;break;
                    case 2:if(t.code!=100||t.text!="AcDbSymbolTableRecord")return false;break;
                    case 3:if(t.code!=100||t.text!="AcDbLayerTableRecord")return false;break;
                    case 4:if(t.code!=2||t.text!=match->second)return false;break;
                    case 5:if(!legacyPlotInt(t,70,64,view.binary))return false;break;
                    case 6:if(!legacyPlotInt(t,62,7,view.binary))return false;break;
                    case 7:if(t.code!=6||t.text!="CONTINUOUS")return false;break;
                    case 8:if(!legacyPlotInt(t,290,1,view.binary))return false;break;
                    case 9:if(!legacyPlotInt(t,370,-3,view.binary))return false;break;
                    case 10:if(!legacyPlotHandle(t,390,0u))return false;break;
                    default:return false;
                    }
                }
                return n==11u;
            });
        return good&&seen.size()==expected.size();
    } catch (...) {return false;}
}

bool dx_iface::inspectLegacyPlotTables(const dxfRW::DxfTablesWriteView& view) noexcept {
    auto& state=m_dxfLayerMaterialState;if(!state.legacyPlotCrossVersion)return true;
    if(!hasUnchangedLegacyPlot()||!dxfW||state.legacyTablesInspected||view.version!=state.legacyPlotTargetVersion)return false;
    try {
        if(state.legacyMultipleNullLayers) {
            std::map<std::uint32_t,UTF8STRING> rows;
            for(const auto& layer:cData->layers) {
                const auto handle=dxfW->dxfWriteEmittedSourceTableHandle(layer.handle);
                if(!handle||!rows.emplace(handle,layer.name).second)return false;
            }
            if(!inspectLegacyNullPlotLayers(view,rows))return false;
            state.legacyTablesInspected=true;return true;
        }
        const auto target=dxfW->remapHandle(0xFu);if(!target||target==DRW::NoHandle)return false;
        unsigned layers=0u;
        const bool good=dx_standard_output::inspectSelected(view,[](std::string_view name,std::uint32_t){return name=="LAYER";},
            [&](const auto& shape,std::string_view body) {
                if(++layers!=1u||shape.handle!=0x10u)return false;
                dx_standard_output::RecordCursor c(body,view);dx_standard_output::RecordCursor::Token t;unsigned n=0u;
                c.setRecordContext(shape.name);
                while(!c.done()) {
                    if(!c.next(t))return false;
                    switch(n++) {
                    case 0:if(!legacyPlotHandle(t,5,0x10u))return false;break;
                    case 1:if(!legacyPlotHandle(t,330,2u))return false;break;
                    case 2:if(t.code!=100||t.text!="AcDbSymbolTableRecord")return false;break;
                    case 3:if(t.code!=100||t.text!="AcDbLayerTableRecord")return false;break;
                    case 4:if(t.code!=2||t.text!="0")return false;break;
                    case 5:if(!legacyPlotInt(t,70,0,view.binary))return false;break;
                    case 6:if(!legacyPlotInt(t,62,7,view.binary))return false;break;
                    case 7:if(t.code!=6||t.text!="CONTINUOUS")return false;break;
                    case 8:if(!legacyPlotInt(t,290,1,view.binary))return false;break;
                    case 9:if(!legacyPlotInt(t,370,-3,view.binary))return false;break;
                    case 10:if(!legacyPlotHandle(t,390,target))return false;break;
                    default:return false;
                    }
                }
                return n==11u;
            });
        if(!good||layers!=1u)return false;
        state.legacyTablesInspected=true;
        return true;
    } catch (...) {return false;}
}

bool dx_iface::inspectLegacyPlotObjects(const dxfRW::DxfObjectsWriteView& view) noexcept {
    auto& state=m_dxfLayerMaterialState;if(!state.legacyPlotCrossVersion)return true;
    if(!hasUnchangedLegacyPlot()||!dxfW||state.legacyObjectsInspected||view.version!=state.legacyPlotTargetVersion)return false;
    try {
        const auto root=dxfW->remapHandle(0xCu), dict=dxfW->remapHandle(0xEu), place=dxfW->remapHandle(0xFu);
        if(!root||!dict||!place||root==dict||root==place||dict==place)return false;
        unsigned roots=0u,dicts=0u,places=0u;bool names=true;
        const bool good=dx_standard_output::inspectSelected(view,[&](std::string_view name,std::uint32_t h) {
            if(h==root && name!="DICTIONARY")names=false;
            if(h==dict && name!="ACDBDICTIONARYWDFLT")names=false;
            if(h==place && name!="ACDBPLACEHOLDER")names=false;
            return h==root||h==dict||h==place;
        },[&](const auto& shape,std::string_view body) {
            dx_standard_output::RecordCursor c(body,view);dx_standard_output::RecordCursor::Token t;unsigned n=0u;
            c.setRecordContext(shape.name);
            if(shape.handle==root) {
                if(++roots!=1u)return false;
                std::string_view key;unsigned owner=0u,edge=0u;
                while(!c.done()) {
                    if(!c.next(t)||t.code==102||t.code>=1000)return false;
                    if(t.code==330){if(++owner!=1u||!legacyPlotHandle(t,330,0u))return false;}
                    else if(t.code==3){if(!key.empty())return false;key=t.text;}
                    else if(t.code==350){if(key.empty())return false;if(key=="ACAD_PLOTSTYLENAME") {if(++edge!=1u||!legacyPlotHandle(t,350,dict))return false;}key={};}
                    else if(t.code!=5&&t.code!=100&&t.code!=280&&t.code!=281)return false;
                }
                return key.empty()&&owner==1u&&edge==1u;
            }
            if(shape.handle==dict) {
                if(++dicts!=1u)return false;
                while(!c.done()) {
                    if(!c.next(t))return false;
                    switch(n++) {
                    case 0:if(!legacyPlotHandle(t,5,dict))return false;break;
                    case 1:if(!legacyPlotHandle(t,330,root))return false;break;
                    case 2:if(t.code!=100||t.text!="AcDbDictionary")return false;break;
                    case 3:if(!legacyPlotInt(t,281,1,view.binary))return false;break;
                    case 4:if(t.code!=3||t.text!="Normal")return false;break;
                    case 5:if(!legacyPlotHandle(t,350,place))return false;break;
                    case 6:if(t.code!=100||t.text!="AcDbDictionaryWithDefault")return false;break;
                    case 7:if(!legacyPlotHandle(t,340,place))return false;break;
                    default:return false;
                    }
                }
                return n==8u;
            }
            if(shape.handle==place) {
                if(++places!=1u)return false;
                while(!c.done()) {
                    if(!c.next(t))return false;
                    if(n==0u&&!legacyPlotHandle(t,5,place))return false;
                    if(n==1u&&!legacyPlotHandle(t,330,dict))return false;
                    if(++n>2u)return false;
                }
                return n==2u;
            }
            return false;
        });
        if(!good||!names||roots!=1u||dicts!=1u||places!=1u)return false;
        state.legacyObjectsInspected=true;return true;
    } catch (...) {return false;}
}

bool dx_iface::finalizeLegacyPlot() const noexcept {
    const auto& state=m_dxfLayerMaterialState;if(!state.legacyPlotCrossVersion)return true;
    if(!hasUnchangedLegacyPlot()||!dxfW||!state.legacyTablesInspected||!state.legacyObjectsInspected)return false;
    try {
        const auto root=dxfW->remapHandle(0xCu), dict=dxfW->remapHandle(0xEu), place=dxfW->remapHandle(0xFu);
        DRW_Class dictionaryClass,placeholderClass;
        if(!dxfRW::dxfClassForRecordName("ACDBDICTIONARYWDFLT",dictionaryClass)
            ||!dxfRW::dxfClassForRecordName("ACDBPLACEHOLDER",placeholderClass))return false;
        dictionaryClass.instanceCount=1;placeholderClass.instanceCount=1;
        if(state.legacyMultipleNullLayers)for(const auto& layer:cData->layers) {
            const auto emitted=dxfW->dxfWriteEmittedSourceTableHandle(layer.handle);
            if(!emitted||!dxfW->dxfWriteSourceTableHasIdentity(layer.handle,emitted,"LAYER",2u))return false;
        }
        return dxfW->dxfWriteClassMatches(dictionaryClass)&&dxfW->dxfWriteClassMatches(placeholderClass)
            &&dxfW->dxfWriteSourceObjectHasIdentity(0xEu,dict,"ACDBDICTIONARYWDFLT","OBJECTS",root)
            &&dxfW->dxfWriteSourceObjectHasIdentity(0xFu,place,"ACDBPLACEHOLDER","OBJECTS",dict)
            &&dxfW->dxfWriteRecordHandleCount(root)==1u&&dxfW->dxfWriteRecordHandleCount(dict)==1u
            &&dxfW->dxfWriteRecordHandleCount(place)==1u
            &&dxfW->dxfWriteRecordHasIdentity(0x10u,"LAYER","TABLES")&&dxfW->dxfWriteRecordHasOwner(0x10u,2u);
    } catch (...) {return false;}
}

bool dx_iface::hasUnchangedDxfWideProjection(bool inspectOutput) const noexcept {
    if (!cData) return false;
    if (!cData->m_dxfWideProjection) return !cData->m_dxfWideProjectionRequired;
    try {
        const auto& proof=*cData->m_dxfWideProjection;
        const auto& frozen=proof.normalized;
        if(proof.owner!=cData || proof.generation!=cData->importGeneration
            ||cData->sourceFormat!=dx_source_format::DXF || cData->sourceVersion!=DRW::AC1027
            ||!m_dxfLayerMaterialState.auditedDefaultPlotSource) return false;
        if(frozen.chains.empty() || frozen.chains.size()!=frozen.source.chains.size())return false;
        if(!inspectOutput) {
            dx_wide_dictionary_source::Normalized rebuilt;
            if(!dx_wide_dictionary_source::normalize(proof.original,"","",rebuilt)
                ||rebuilt.bytes!=frozen.bytes || rebuilt.root!=frozen.root
                ||rebuilt.handSeed!=frozen.handSeed || rebuilt.source.binary!=frozen.source.binary
                ||rebuilt.source.crossEncodingSafe!=frozen.source.crossEncodingSafe
                ||rebuilt.source.root!=frozen.source.root || rebuilt.chains.size()!=frozen.chains.size()
                ||rebuilt.source.chains.size()!=frozen.source.chains.size())return false;
            for(std::size_t i=0;i<frozen.chains.size();++i) {
                const auto& a=rebuilt.source.chains[i];const auto& b=frozen.source.chains[i];
                if(a.dictionaryKey!=b.dictionaryKey || a.recordKey!=b.recordKey
                    ||a.dictionary!=b.dictionary || a.record!=b.record || a.references.size()!=b.references.size()
                    ||a.rootEntry.code!=b.rootEntry.code || a.dictionaryEntry.code!=b.dictionaryEntry.code
                    ||rebuilt.chains[i].dictionary!=frozen.chains[i].dictionary
                    ||rebuilt.chains[i].record!=frozen.chains[i].record
                    ||rebuilt.chains[i].references!=frozen.chains[i].references)return false;
                for(std::size_t n=0;n<a.references.size();++n)
                    if(a.references[n].field.code!=b.references[n].field.code
                        ||a.references[n].value!=b.references[n].value)return false;
            }
        }
        if(!cData->hasNamedObjectDictionary || cData->namedObjectDictionary.handle!=frozen.root)return false;
        if(inspectOutput && (!dxfW || !m_dxfLayerMaterialState.plotObjectsInspected))return false;
        for(std::size_t i=0;i<frozen.chains.size();++i) {
            const auto& source=frozen.source.chains[i];const auto& alias=frozen.chains[i];
            unsigned roots=0u;
            for(const auto& entry:cData->namedObjectDictionary.m_entries)
                if(entry.m_name==source.dictionaryKey) {
                    if(++roots!=1u || entry.m_handle!=alias.dictionary
                        ||static_cast<int>(entry.m_dxfHandleCode)!=source.rootEntry.code)return false;
                }
            if(roots!=1u)return false;
            const DRW_Dictionary* dictionary=nullptr;
            for(const auto& item:cData->dictionaries)if(item.handle==alias.dictionary) {
                if(dictionary)return false;
                dictionary=&item;
            }
            if(!dictionary || dictionary->parentHandle!=frozen.root)return false;
            unsigned entries=0u;
            for(const auto& entry:dictionary->m_entries)if(entry.m_name==source.recordKey) {
                if(++entries!=1u || entry.m_handle!=alias.record
                    ||static_cast<int>(entry.m_dxfHandleCode)!=source.dictionaryEntry.code)return false;
            }
            if(entries!=1u)return false;
            const DRW_XRecord* record=nullptr;
            for(const auto& item:cData->xRecords)if(item.handle==alias.record) {
                if(record)return false;
                record=&item;
            }
            if(!record || record->parentHandle!=alias.dictionary)return false;
            if(source.references.empty() || source.references.size()!=alias.references.size())return false;
            std::size_t references=0u;
            for(const auto& item:record->m_dataEntries)if(item.code()>=320 && item.code()<=369) {
                std::uint64_t value=0u;
                if(references>=source.references.size() || item.code()!=source.references[references].field.code
                    || !dx_standard_output::handleValue(item,value)
                    ||value!=alias.references[references])return false;
                ++references;
            }
            if(references!=source.references.size())return false;
            if(inspectOutput) {
                const auto root=dxfW->remapHandle(frozen.root);
                const auto child=dxfW->remapHandle(alias.dictionary);
                const auto xrecord=dxfW->remapHandle(alias.record);
                if(!root||!child||!xrecord
                    ||dxfW->dxfWriteRecordHandleCount(root)!=1u
                    ||dxfW->dxfWriteRecordHandleCount(child)!=1u
                    ||dxfW->dxfWriteRecordHandleCount(xrecord)!=1u
                    ||!dxfW->dxfWriteRecordHasIdentity(root,"DICTIONARY","OBJECTS")
                    ||!dxfW->dxfWriteRecordHasIdentity(child,"DICTIONARY","OBJECTS")
                    ||!dxfW->dxfWriteRecordHasOwner(child,root)
                    ||!dxfW->dxfWriteRecordHasIdentity(xrecord,"XRECORD","OBJECTS")
                    ||!dxfW->dxfWriteRecordHasOwner(xrecord,child))return false;
            }
        }
        return true;
    }catch(...){return false;}
}

bool dx_iface::hasUnchangedDxfAuditedDefaultPlot() const noexcept {
    const auto& state=m_dxfLayerMaterialState;
    try {
        if (!state.auditedDefaultPlotSource || !state.plotActive
            || !state.defaultPlotSourceActive || !state.active || !cData
            || cData!=state.owner || cData->sourceFormat!=dx_source_format::DXF
            || cData->sourceVersion!=DRW::AC1027 || state.version!=DRW::AC1027
            || cData->importGeneration!=state.generation
            || cData->layers.size()<2u || cData->layers.size()>64u
            || cData->layers.size()!=state.rows.size()
            || cData->dictionaries.size()>64u
            || cData->dictionaryWithDefaults.size()!=1u
            || cData->rawDictionaryWithDefaults.size()!=1u
            || cData->rawPlaceholders.size()!=1u || !cData->placeholders.empty()
            || !cData->hasSingleSuccessfulDictionaryDefaultImport()
            || !hasUnchangedDxfMaterialSources() || !hasUnchangedDxfLayerMaterials()) return false;
        const auto& capture=cData->m_tableDxfSource;
        const auto plot=plotStyleSourceReport(*cData);
        const auto resources=resourceOriginReport(*cData);
        const auto& audit=capture.plotSourceAudit;
        if (!plot.originalSourcesMatched || resources.state!=ResourceOriginState::OriginsBound
            || !audit || !audit->root || !audit->root->input
            || !audit->root->originBound || !audit->root->bodyMatched
            || !audit->root->stateComplete || !audit->root->input->model
            || !audit->root->input->raw || audit->records.size()!=2u
            || audit->namedTargets!=1u || audit->plotTargets.size()!=1u
            || audit->dictionary!=state.plotOwner || audit->defaultTarget!=state.plotTarget
            || !audit->plotTargets.count(state.plotTarget)
            || state.plotOwner!=state.defaultPlotDictionarySource
            || state.plotTarget!=state.defaultPlotPlaceholderSource
            || !state.plotTarget || state.plotTarget==DRW::NoHandle) return false;
        const auto* root=dynamic_cast<const DRW_Dictionary*>(audit->root->input->model.get());
        if (!root || root->parentHandle || root->m_entries.empty() || root->m_entries.size()>16u
            || !cData->hasNamedObjectDictionary
            || !repeatDictionarySource(*audit->root->input->raw,*root,true)
            || !mlineDictionaryKeysEqual(*root,cData->namedObjectDictionary,{},DRW::AC1027)) return false;
        std::unordered_set<std::uint32_t> targets;
        unsigned plotRoots=0u;
        std::size_t childEntries=0u;
        for (const auto& entry:root->m_entries) {
            if (!entry.m_handle || entry.m_handle==DRW::NoHandle
                || !targets.insert(entry.m_handle).second) return false;
            if (entry.m_name=="ACAD_PLOTSTYLENAME") {
                if (entry.m_handle!=state.plotOwner || ++plotRoots!=1u) return false;
                continue;
            }
            const auto original=capture.structuralAudits.find(entry.m_handle);
            if (original==capture.structuralAudits.end() || !original->second
                || !original->second->input || !original->second->input->model
                || !original->second->input->raw
                || !original->second->originBound || !original->second->bodyMatched
                || !original->second->stateComplete) return false;
            const auto* source=dynamic_cast<const DRW_Dictionary*>(original->second->input->model.get());
            const DRW_Dictionary* live=nullptr;
            for (const auto& dictionary:cData->dictionaries) if (dictionary.handle==entry.m_handle) {
                if (live) return false;
                live=&dictionary;
            }
            if (!source || !live || source->parentHandle!=root->handle
                || source->m_entries.size()>256u-childEntries
                || !repeatDictionarySource(*original->second->input->raw,*source,true)
                || !mlineDictionaryKeysEqual(*source,*live,{},DRW::AC1027)) return false;
            childEntries+=source->m_entries.size();
        }
        if (plotRoots!=1u) return false;
        const auto dictionary=audit->records.find(state.plotOwner);
        const auto placeholder=audit->records.find(state.plotTarget);
        if (dictionary==audit->records.end() || placeholder==audit->records.end()
            || !dictionary->second || !placeholder->second
            || !dictionary->second->input || !placeholder->second->input
            || !dictionary->second->input->model || !dictionary->second->input->raw
            || !placeholder->second->input->raw) return false;
        const auto& sourceDictionary=*dictionary->second->input->model;
        const auto& rawDictionary=*dictionary->second->input->raw;
        const auto& rawPlaceholder=*placeholder->second->input->raw;
        const auto number=[](const DRW_Variant& group,int code,std::uint32_t expected) {
            std::uint64_t value=0u;
            return group.code()==code && dx_standard_output::handleValue(group,value) && value==expected;
        };
        const auto text=[](const DRW_Variant& group,int code,std::string_view expected) {
            return group.code()==code && group.type()==DRW_Variant::STRING
                && group.c_str()!=nullptr && std::string_view(group.c_str())==expected;
        };
        if (sourceDictionary.handle!=state.plotOwner || sourceDictionary.parentHandle!=root->handle
            || state.plotOwner==root->handle || state.plotTarget==root->handle
            || state.plotOwner==state.plotTarget
            || sourceDictionary.hardOwner!=0 || sourceDictionary.cloning!=1
            || sourceDictionary.m_entries.size()!=1u || sourceDictionary.m_entries.front().m_name!="Normal"
            || sourceDictionary.m_entries.front().m_handle!=state.plotTarget
            || sourceDictionary.m_entries.front().m_dxfHandleCode!=DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            || sourceDictionary.m_defaultEntryHandle!=state.plotTarget
            || !sourceDictionary.hasCompleteDxfPayload() || !sourceDictionary.extData.empty()
            || !sourceDictionary.appData.empty() || !sourceDictionary.reactorHandles.empty()
            || sourceDictionary.xDictHandle || rawDictionary.name!="ACDBDICTIONARYWDFLT"
            || rawDictionary.groups.size()!=8u || rawPlaceholder.name!="ACDBPLACEHOLDER"
            || rawPlaceholder.groups.size()!=2u || rawPlaceholder.handle!=state.plotTarget
            || rawPlaceholder.parentHandle!=state.plotOwner
            || !number(rawDictionary.groups[0],5,state.plotOwner)
            || !number(rawDictionary.groups[1],330,root->handle)
            || !text(rawDictionary.groups[2],100,"AcDbDictionary")
            || rawDictionary.groups[3].code()!=281
            || rawDictionary.groups[3].type()!=DRW_Variant::INTEGER
            || rawDictionary.groups[3].i_val()!=1
            || !text(rawDictionary.groups[4],3,"Normal")
            || !number(rawDictionary.groups[5],350,state.plotTarget)
            || !text(rawDictionary.groups[6],100,"AcDbDictionaryWithDefault")
            || !number(rawDictionary.groups[7],340,state.plotTarget)
            || !number(rawPlaceholder.groups[0],5,state.plotTarget)
            || !number(rawPlaceholder.groups[1],330,state.plotOwner)
            || !plotSourceModelsEqual(sourceDictionary,cData->dictionaryWithDefaults.front(),DRW::AC1027)
            || !retainedRawDxfObjectsEqual(rawDictionary,cData->rawDictionaryWithDefaults.front())
            || !retainedRawDxfObjectsEqual(rawPlaceholder,cData->rawPlaceholders.front())) return false;
        std::unordered_set<std::uint32_t> layerHandles;
        for (const auto& layer:cData->layers) {
            if (!layer.handle || layer.handle==DRW::NoHandle
                || !layerHandles.insert(layer.handle).second) return false;
            const auto found=capture.resourceOriginAudits.find(layer.handle);
            if (found==capture.resourceOriginAudits.end() || !found->second || !found->second->input
                || !found->second->originBound || !found->second->bodyMatched || !found->second->stateComplete) return false;
            const auto* source=dynamic_cast<const DRW_Layer*>(found->second->input->sourceModel.get());
            std::uint32_t target=0u;bool present=false;
            if (!source || !layerSourceEqual(*source,layer,DRW::AC1027)
                || !layer.getDxfPlotStyleHandle(target,present) || !present || target!=state.plotTarget) return false;
        }
        return true;
    } catch (...) {return false;}
}

bool dx_iface::prepareDxfLayerPlot(DRW::Version version, bool strict) noexcept {
    auto& state = m_dxfLayerMaterialState;
    if (!strict || !cData || cData->sourceFormat != dx_source_format::DXF) return true;
    try {
        // Admit the exact generated, source-bound default plot graph only to
        // the checked target versions. Unrelated drawings keep their path.
        if (cData->sourceVersion>=DRW::AC1015 && cData->sourceVersion<=DRW::AC1032
            &&version>=DRW::AC1015 && version<=DRW::AC1032 && version!=cData->sourceVersion) {
            const auto source=plotStyleSourceReport(*cData);
            const bool hasPlotGraph=source.records || !cData->dictionaryWithDefaults.empty()
                || !cData->rawDictionaryWithDefaults.empty() || !cData->rawPlaceholders.empty()
                || !cData->placeholders.empty() || (cData->hasNamedObjectDictionary
                    &&std::any_of(cData->namedObjectDictionary.m_entries.begin(),cData->namedObjectDictionary.m_entries.end(),
                        [](const auto& entry){return asciiIdentifierEquals(entry.m_name,"ACAD_PLOTSTYLENAME");}));
            if(hasPlotGraph) {
                const bool multipleNullLayers=cData->sourceVersion>=DRW::AC1015&&cData->sourceVersion<=DRW::AC1032
                    &&version>=DRW::AC1015&&version<=DRW::AC1032&&version!=cData->sourceVersion
                    &&hasLegacyNullPlotLayerProfile(*cData);
                if(!source.originalSourcesMatched || !source.legacyClassRowsMatched || !source.legacyLiveClassesMatched
                    || !source.legacyBodiesMatched || !source.legacyLiveBodiesMatched
                    || (!multipleNullLayers&&(!source.legacyLayerMatched || !source.legacyLiveLayerMatched)))
                    return false;
                state.legacyPlotCrossVersion=true;state.legacyMultipleNullLayers=multipleNullLayers;
                state.legacyPlotTargetVersion=version;state.defaultPlotSourceActive=true;
                state.defaultPlotDictionarySource=0xEu;state.defaultPlotPlaceholderSource=0xFu;return true;
            }
        }
        // A layer group-390 value of F is the DXF null/default plot-style
        // reference. If every imported layer uses that value, preserve the
        // references as an exact default-only source profile. The associated
        // ACAD_PLOTSTYLENAME DICTIONARYWDFLT and placeholder must still close
        // through the NOD and agree on both its named and default target.
        // This bypasses only the explicit per-layer plot-style source audit;
        // it does not waive the generic dictionary graph or output bindings.
        const auto hasExactDefaultOnlyPlotStyleGraph = [&]() {
            if (cData->sourceVersion != DRW::AC1021
                || version != DRW::AC1021 || cData->layers.empty()
                || !cData->hasNamedObjectDictionary
                || cData->dictionaryWithDefaults.size() != 1u
                || cData->rawDictionaryWithDefaults.size() != 1u
                || cData->rawPlaceholders.size() != 1u
                || !cData->placeholders.empty()
                || !cData->hasSingleSuccessfulDictionaryDefaultImport()
                || m_extensionDictionaryWithDefaultHandles.size() != 1u
                || m_extensionPlaceholderHandles.size() != 1u)
                return false;
            for (const DRW_Layer& layer : cData->layers) {
                std::uint32_t target = 0u;
                const std::string& text = layer.handlePlotS;
                const auto parsed = std::from_chars(
                    text.data(), text.data() + text.size(), target, 16);
                if (text.empty() || parsed.ec != std::errc{}
                    || parsed.ptr != text.data() + text.size()
                    || target != 0xFu)
                    return false;
            }
            const DRW_Dictionary::Entry* rootEntry = nullptr;
            std::size_t rootMatches = 0u;
            for (const DRW_Dictionary::Entry& entry :
                 cData->namedObjectDictionary.m_entries) {
                if (!asciiIdentifierEquals(
                        entry.m_name, "ACAD_PLOTSTYLENAME"))
                    continue;
                rootEntry = &entry;
                ++rootMatches;
            }
            const DRW_DictionaryWithDefault& dictionary =
                cData->dictionaryWithDefaults.front();
            const DRW_RawDxfObject& rawDictionary =
                cData->rawDictionaryWithDefaults.front();
            const DRW_RawDxfObject& rawPlaceholder =
                cData->rawPlaceholders.front();
            const auto rawString = [](const DRW_Variant& group, int code,
                                      std::string_view expected) {
                return group.code() == code
                    && group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr
                    && std::string_view(group.c_str()) == expected;
            };
            const auto rawInteger = [](const DRW_Variant& group, int code,
                                       std::int32_t expected) {
                return group.code() == code
                    && group.type() == DRW_Variant::INTEGER
                    && group.i_val() == expected;
            };
            const auto rawHandle = [](const DRW_Variant& group, int code,
                                      std::uint32_t expected) {
                if (group.code() != code
                    || group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr)
                    return false;
                const std::string_view text(group.c_str());
                std::uint32_t parsedHandle = 0u;
                const auto parsed = std::from_chars(
                    text.data(), text.data() + text.size(), parsedHandle, 16);
                return !text.empty() && parsed.ec == std::errc{}
                    && parsed.ptr == text.data() + text.size()
                    && parsedHandle == expected;
            };
            // This selected AC1021 source profile may retain its single
            // source-bound NOD reactor. Keep the application group exact and
            // normalize only its three framing groups before checking the
            // typed DICTIONARYWDFLT payload below.
            const bool hasNodReactor =
                (rawDictionary.groups.size() == 11u
                 || rawDictionary.groups.size() == 12u)
                && rawString(rawDictionary.groups[1], 102,
                             "{ACAD_REACTORS")
                && rawHandle(rawDictionary.groups[2], 330,
                             cData->namedObjectDictionary.handle)
                && rawString(rawDictionary.groups[3], 102, "}")
                && dictionary.reactorHandles
                    == std::vector<std::uint32_t>{
                        cData->namedObjectDictionary.handle};
            const std::size_t reactorFramingGroups =
                hasNodReactor ? 3u : 0u;
            const std::size_t normalizedGroupCount =
                rawDictionary.groups.size() - reactorFramingGroups;
            const auto rawGroup = [&](std::size_t index)
                    -> const DRW_Variant& {
                return rawDictionary.groups[
                    index + (hasNodReactor && index != 0u
                                 ? reactorFramingGroups : 0u)];
            };
            const auto hasExactNodReactorAppData = [&]() {
                if (!hasNodReactor)
                    return dictionary.appData.empty();
                if (dictionary.appData.size() != 1u)
                    return false;
                const auto& group = dictionary.appData.front();
                if (group.size() != 3u)
                    return false;
                auto field = group.begin();
                // parseDxfGroups stores the application-group opener without
                // its leading brace; the raw object preserves the brace.
                if (!rawString(*field, 102, "ACAD_REACTORS"))
                    return false;
                ++field;
                if (!rawHandle(*field, 330,
                               cData->namedObjectDictionary.handle))
                    return false;
                ++field;
                return rawString(*field, 102, "}");
            };
            // Only normalize group 280 when the imported value is exactly the
            // default soft-owner value and every other source field is covered
            // by the typed writer. Unknown groups, XDATA and xdicts remain
            // outside this adapter profile.
            // The typed writer omits group 280 when hardOwner is its default
            // zero. Accept that form as well as an explicit zero, while still
            // requiring the exact remaining source projection.
            const bool explicitHardOwner = normalizedGroupCount == 9u;
            const std::size_t shift = explicitHardOwner ? 1u : 0u;
            const bool conformantTypedProjection =
                (normalizedGroupCount == 8u || explicitHardOwner)
                && (!hasNodReactor
                    ? (rawDictionary.groups.size() == 8u
                       || rawDictionary.groups.size() == 9u)
                    : (rawDictionary.groups.size() == 11u
                       || rawDictionary.groups.size() == 12u))
                && rawHandle(rawGroup(0u), 5, dictionary.handle)
                && rawHandle(rawGroup(1u), 330,
                             cData->namedObjectDictionary.handle)
                && rawString(rawGroup(2u), 100, "AcDbDictionary")
                && (!explicitHardOwner
                    || rawInteger(rawGroup(3u), 280, 0))
                && rawInteger(rawGroup(3u + shift), 281,
                              dictionary.cloning)
                && rawString(rawGroup(4u + shift), 3, "Normal")
                && rawHandle(rawGroup(5u + shift), 350, 0xFu)
                && rawString(rawGroup(6u + shift), 100,
                             "AcDbDictionaryWithDefault")
                && rawHandle(rawGroup(7u + shift), 340, 0xFu)
                && dictionary.hardOwner == 0
                && dictionary.extData.empty()
                && hasExactNodReactorAppData()
                && (hasNodReactor || dictionary.reactorHandles.empty())
                && dictionary.xDictHandle == 0u;
            if (rootMatches != 1u || rootEntry == nullptr
                || rootEntry->m_handle != dictionary.handle
                || dictionary.handle == 0u
                || dictionary.handle == DRW::NoHandle
                || dictionary.parentHandle
                    != cData->namedObjectDictionary.handle
                || !dictionary.hasCompleteDxfPayload()
                || !conformantTypedProjection
                || m_extensionDictionaryWithDefaultHandles.front()
                    != dictionary.handle
                || m_extensionPlaceholderHandles.front() != 0xFu
                || dictionary.m_defaultEntryHandle != 0xFu
                || dictionary.m_entries.size() != 1u
                || dictionary.m_entries.front().m_name != "Normal"
                || dictionary.m_entries.front().m_handle != 0xFu
                || (hasNodReactor
                    && (dictionary.reactorHandles.size() != 1u
                        || dictionary.reactorHandles.front()
                            != cData->namedObjectDictionary.handle))
                || (!asciiIdentifierEquals(
                        rawDictionary.name, "DICTIONARYWDFLT")
                    && !asciiIdentifierEquals(
                        rawDictionary.name, "ACDBDICTIONARYWDFLT"))
                || rawDictionary.handle != dictionary.handle
                || rawDictionary.parentHandle
                    != cData->namedObjectDictionary.handle
                || rawPlaceholder.name != "ACDBPLACEHOLDER"
                || rawPlaceholder.handle != 0xFu
                || rawPlaceholder.parentHandle != dictionary.handle)
                return false;
            state.defaultPlotSourceActive = true;
            state.defaultPlotDictionarySource = dictionary.handle;
            state.defaultPlotPlaceholderSource = rawPlaceholder.handle;
            return true;
        };
        if (hasExactDefaultOnlyPlotStyleGraph())
            return true;

        // Do not let an AC1021 source that resembles the default-only graph
        // fall through to the generic raw-object path when a field or edge is
        // outside the profile above. That would bypass the explicit source
        // graph contract and could silently retain a nonconformant record.
        if (cData->sourceVersion == DRW::AC1021
            && version == DRW::AC1021) {
            bool referencesDefault = false;
            for (const DRW_Layer& layer : cData->layers) {
                std::uint32_t target = 0u;
                const std::string& text = layer.handlePlotS;
                const auto parsed = std::from_chars(
                    text.data(), text.data() + text.size(), target, 16);
                if (!text.empty() && parsed.ec == std::errc{}
                    && parsed.ptr == text.data() + text.size()
                    && target == 0xFu) {
                    referencesDefault = true;
                    break;
                }
            }
            bool hasPlotStyleRoot = false;
            for (const DRW_Dictionary::Entry& entry :
                 cData->namedObjectDictionary.m_entries) {
                if (asciiIdentifierEquals(
                        entry.m_name, "ACAD_PLOTSTYLENAME")) {
                    hasPlotStyleRoot = true;
                    break;
                }
            }
            const bool hasPlotStyleGraph =
                !cData->dictionaryWithDefaults.empty()
                || !cData->rawDictionaryWithDefaults.empty()
                || !cData->rawPlaceholders.empty() || hasPlotStyleRoot;
            if (referencesDefault && hasPlotStyleGraph)
                return false;
        }

        // Multiple AC1027 layers may share one source-bound default plot
        // placeholder. Admit only the exact immutable graph checked below;
        // the existing staged TABLES/OBJECTS and finalization checks remain
        // mandatory for every selected row and target.
        if (cData->sourceVersion==DRW::AC1027 && version==DRW::AC1027
            && cData->layers.size()>1u && state.active
            && !cData->rawDictionaryWithDefaults.empty()) {
            bool referenced=false;
            for (const auto& layer:cData->layers) {
                std::uint32_t target=0u;bool present=false;
                if (!layer.getDxfPlotStyleHandle(target,present)) return false;
                referenced=referenced||(present && target!=0u);
            }
            if (referenced) {
                const auto& audit=cData->m_tableDxfSource.plotSourceAudit;
                if (!audit || !audit->dictionary || !audit->defaultTarget) return false;
                state.plotActive=true;
                state.auditedDefaultPlotSource=true;
                state.plotOwner=audit->dictionary;
                state.plotTarget=audit->defaultTarget;
                state.defaultPlotSourceActive=true;
                state.defaultPlotDictionarySource=audit->dictionary;
                state.defaultPlotPlaceholderSource=audit->defaultTarget;
                return hasUnchangedDxfAuditedDefaultPlot();
            }
        }

        std::uint32_t selected = 0u; unsigned relevant = 0u;
        for (const auto& layer : cData->layers) {
            if (layer.handlePlotS.empty()) continue;
            std::uint32_t target = 0u;
            const auto& text = layer.handlePlotS;
            const auto parsed = std::from_chars(text.data(), text.data() + text.size(), target, 16);
            if (text.size() > 8u || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
                return false;
            // An explicit null handle is preserved by the LAYER writer and
            // does not name a plot-style object that needs graph closure.
            if (target == 0u) continue;
            if (target == 0xFu && (!state.active || cData->rawDictionaryWithDefaults.empty())) continue;
            selected = target; ++relevant;
        }
        if (!relevant) return true;
        if (relevant != 1u || cData->layers.size() != 1u || !state.active
            || cData->sourceVersion != DRW::AC1027 || version != DRW::AC1027) return false;
        const auto& audit = cData->m_tableDxfSource.plotSourceAudit;
        if (!audit || audit->defaultTarget != selected || !audit->dictionary) return false;
        state.plotActive = true; state.plotTarget = selected; state.plotOwner = audit->dictionary;
        return hasUnchangedDxfLayerPlot();
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedDxfLayerPlot() const noexcept {
    const auto& state = m_dxfLayerMaterialState;
    if (!state.plotActive) return true;
    if (state.auditedDefaultPlotSource) return hasUnchangedDxfAuditedDefaultPlot();
    try {
        if (!cData || cData != state.owner || cData->sourceFormat != dx_source_format::DXF
            || cData->sourceVersion != DRW::AC1027 || cData->importGeneration != state.generation
            || cData->layers.size() != 1u || cData->dictionaryWithDefaults.size() != 1u
            || cData->rawDictionaryWithDefaults.size() != 1u || cData->rawPlaceholders.size() != 1u)
            return false;
        const auto& capture = cData->m_tableDxfSource;
        if(m_dxfMaterialWriteSources.size()!=3u)return false;
        for(const auto& material:m_dxfMaterialWriteSources) {
            if(!material.baseline || !repeatMaterialSource(material.raw)
                || !retainedRawDxfObjectsEqual(material.raw,*material.baseline))return false;
            DRW_Material original;
            if(!dx_material_body::decode(*material.baseline,original,!material.baseline->hasRawValues)
                ||!dxfMaterial::sameState(original,material.common)
                ||!standardDwgCommonEqual(original,material.common,DRW::AC1027))return false;
        }
        if (!capture.repeatClassValid || capture.repeatClassCount!=3u
            || !std::all_of(capture.repeatClassSeen.begin(),capture.repeatClassSeen.end(),[](bool x){return x;})
            || cData->dxfClasses.size()!=3u) return false;
        const char* classNames[]={"MATERIAL","ACDBDICTIONARYWDFLT","ACDBPLACEHOLDER"};
        const int classCounts[]={3,1,1};
        for(unsigned i=0;i<3u;++i) {
            const DRW_Class* live=nullptr;
            for(const auto& cls:cData->dxfClasses) if(cls.recName==classNames[i]) {if(live)return false;live=&cls;}
            DRW_Class canonical;
            if(!live || !dxfRW::dxfClassForRecordName(classNames[i],canonical)
                ||live->className!=canonical.className||live->appName!=canonical.appName
                ||live->proxyFlag!=canonical.proxyFlag||live->entityFlag!=canonical.entityFlag
                ||live->wasaProxyFlag!=0||live->instanceCount!=classCounts[i])return false;
        }
        const auto plot = plotStyleSourceReport(*cData);
        const auto resources = resourceOriginReport(*cData);
        const auto& a = capture.plotSourceAudit;
        if (!plot.originalSourcesMatched || resources.state != ResourceOriginState::OriginsBound
            || !a || !a->root || !a->root->input || !a->root->input->model
            || a->dictionary != state.plotOwner || a->defaultTarget != state.plotTarget
            || a->plotTargets.size() != 1u || !a->plotTargets.count(state.plotTarget)) return false;
        const auto& layer = cData->layers.front();
        const auto layerAudit = capture.resourceOriginAudits.find(layer.handle);
        if (layerAudit == capture.resourceOriginAudits.end() || !layerAudit->second || !layerAudit->second->input
            || !layerAudit->second->originBound || !layerAudit->second->bodyMatched || !layerAudit->second->stateComplete)
            return false;
        const auto* originalLayer = dynamic_cast<const DRW_Layer*>(layerAudit->second->input->sourceModel.get());
        if (!originalLayer || !layerSourceEqual(*originalLayer, layer, DRW::AC1027)) return false;
        std::uint32_t target=0u; const auto& text=layer.handlePlotS;
        const auto parsed=std::from_chars(text.data(), text.data()+text.size(), target, 16);
        if (parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size() || target!=state.plotTarget) return false;
        const auto dictionary = a->records.find(state.plotOwner), placeholder = a->records.find(state.plotTarget);
        if (dictionary==a->records.end() || placeholder==a->records.end() || !dictionary->second || !placeholder->second
            || !dictionary->second->input || !placeholder->second->input || !dictionary->second->input->model
            || !dictionary->second->input->raw || !placeholder->second->input->raw) return false;
        const auto& liveDict=cData->dictionaryWithDefaults.front();
        if(dictionary->second->input->raw->name!="ACDBDICTIONARYWDFLT"
            || std::any_of(dictionary->second->input->raw->groups.begin(),dictionary->second->input->raw->groups.end(),
                [](const DRW_Variant& group){return group.code()==280;}))return false;
        if (!plotSourceModelsEqual(*dictionary->second->input->model,liveDict,DRW::AC1027)
            || !retainedRawDxfObjectsEqual(*dictionary->second->input->raw,cData->rawDictionaryWithDefaults.front())
            || !retainedRawDxfObjectsEqual(*placeholder->second->input->raw,cData->rawPlaceholders.front())) return false;
        const auto* root=dynamic_cast<const DRW_Dictionary*>(a->root->input->model.get());
        if (!root || !a->root->input->raw || !repeatDictionarySource(*a->root->input->raw,*root)
            || !cData->hasNamedObjectDictionary || root->parentHandle || root->m_entries.size()!=3u
            || !mlineDictionaryKeysEqual(*root,cData->namedObjectDictionary,{},DRW::AC1027)) return false;
        std::uint32_t group=0u,materials=0u; unsigned foundPlot=0u;
        for(const auto& entry:root->m_entries) {
            if(entry.m_name=="ACAD_GROUP"&&!group)group=entry.m_handle;
            else if(entry.m_name=="ACAD_MATERIAL"&&!materials)materials=entry.m_handle;
            else if(entry.m_name=="ACAD_PLOTSTYLENAME"&&entry.m_handle==state.plotOwner)++foundPlot;
            else return false;
        }
        if(!group || !materials || foundPlot!=1u || group==materials || group==state.plotOwner || materials==state.plotOwner)return false;
        for(auto handle:{group,materials}) {
            const auto source=capture.structuralAudits.find(handle);
            if(source==capture.structuralAudits.end()||!source->second||!source->second->input
                ||!source->second->input->model||!source->second->input->raw
                ||!source->second->originBound||!source->second->bodyMatched||!source->second->stateComplete) return false;
            const auto* original=dynamic_cast<const DRW_Dictionary*>(source->second->input->model.get());
            if(!original || original->parentHandle!=root->handle || !repeatDictionarySource(*source->second->input->raw,*original)
                ||original->m_entries.size()!=(handle==group?0u:3u))return false;
            const DRW_Dictionary* live=nullptr;
            for(const auto& item:cData->dictionaries)if(item.handle==handle){if(live)return false;live=&item;}
            if(!live||!mlineDictionaryKeysEqual(*original,*live,{},DRW::AC1027))return false;
        }
        return true;
    } catch (...) { return false; }
}
