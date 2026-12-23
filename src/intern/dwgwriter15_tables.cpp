/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**  Copyright (C) 2026 Dongxu Li (github.com/dxli)                            **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include "dwgwriter15_preamble.h"
#include "dwgwriter15_links.h"
#include "../objects/drw_objects_detail.h"

#include <type_traits>
#line 53

using drw_detail::blockInsertReferenceKey;
using drw_detail::canonicalHandleTailMatches;
using drw_detail::emitRecordPreamble;
using drw_detail::kMaxDwgBlockRecordPreviewBytes;
using drw_detail::makeHardOwner;
using drw_detail::makeOwnHandle;
using drw_detail::makeSoftOwner;
using drw_detail::makeSoftPointer;
namespace reservedHandle = drw_detail::reservedHandle;

namespace {

/// Build a hard-pointer (code 5) handle with the minimum-width ref.
dwgHandle makeHardPointer(std::uint32_t ref) {
    dwgHandle h;
    h.code = 5;
    h.ref  = ref;
    h.size = 0;
    if (ref != 0) {
        std::uint32_t t = ref;
        while (t != 0) { t >>= 8; ++h.size; }
    }
    return h;
}

// ACAD_PLOTSTYLENAME is an ASCII-reserved NOD key. Do not change the
// collation policy for other (possibly Unicode) caller dictionary keys.
static bool isPlotStyleDictionaryKey(const std::string& name) noexcept {
    static constexpr char expected[] = "ACAD_PLOTSTYLENAME";
    if (name.size() != sizeof(expected) - 1u) return false;
    for (std::size_t i = 0; i < name.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        const unsigned char folded = c >= 'a' && c <= 'z'
            ? static_cast<unsigned char>(c - ('a' - 'A')) : c;
        if (folded != static_cast<unsigned char>(expected[i])) return false;
    }
    return true;
}

} // namespace

bool dwgWriter15::rollbackEntityFrameBatch(
    const std::vector<EntityFrameCheckpoint>& checkpoints) {
    if (checkpoints.empty())
        return false;

    const std::uint32_t ownerHandle = checkpoints.front().blockOwnerHandle;
    const std::size_t firstObjectMapSize = checkpoints.front().objectMapSize;
    const std::size_t expectedObjectMapSize =
        firstObjectMapSize + checkpoints.size();
    if (expectedObjectMapSize < firstObjectMapSize
        || m_objectMap.size() != expectedObjectMapSize
        || !m_lastEntityWriteCheckpointValid
        || m_lastEntityWriteUsesCompoundCheckpoint
        || m_lastEntityFrameCheckpoint.entityHandle
               != checkpoints.back().entityHandle)
        return false;

    std::vector<std::uint32_t>* ownerEntities = nullptr;
    if (ownerHandle == reservedHandle::BLOCK_MODEL_SPACE) {
        ownerEntities = &m_modelSpaceEntityHandles;
    } else if (ownerHandle == reservedHandle::BLOCK_PAPER_SPACE) {
        ownerEntities = &m_paperSpaceEntityHandles;
    } else {
        PendingUserBlock* owner = findUserBlock(ownerHandle);
        if (owner != nullptr)
            ownerEntities = &owner->entityHandles;
    }
    if (ownerEntities == nullptr || !checkpoints.front().blockOwnedEntityRecorded)
        return false;

    std::size_t priorBufferSize = 0;
    std::size_t recordedCount = 0;
    const EntityFrameCheckpoint* insertReference = nullptr;
    for (std::size_t index = 0; index < checkpoints.size(); ++index) {
        const EntityFrameCheckpoint& checkpoint = checkpoints[index];
        const std::size_t expectedMapIndex = firstObjectMapSize + index;
        if (checkpoint.objectMapSize != expectedMapIndex
            || checkpoint.bufferSize > m_buf.size()
            || (index != 0 && checkpoint.bufferSize <= priorBufferSize)
            || (checkpoint.blockOwnedEntityRecorded
                    ? checkpoint.blockOwnerHandle != ownerHandle
                    : index == 0 || checkpoint.compoundChildOwnerHandle
                        != checkpoints.front().entityHandle)
            || checkpoint.entityHandle == 0
            || m_objectMap[expectedMapIndex].first != checkpoint.entityHandle
            || m_emittedDwgObjectHandles.find(checkpoint.entityHandle)
                   == m_emittedDwgObjectHandles.end()
            || (checkpoint.blockOwnedEntityRecorded && m_blockOwnedEntityHandles.find(
                   std::make_pair(ownerHandle, checkpoint.entityHandle))
                   == m_blockOwnedEntityHandles.end()))
            return false;
        if (checkpoint.blockOwnedEntityRecorded)
            ++recordedCount;
        priorBufferSize = checkpoint.bufferSize;
        if (checkpoint.blockInsertReferenceRecorded) {
            if (index != 0 || insertReference != nullptr
                || checkpoint.entityHandle
                    != checkpoints.front().entityHandle
                || checkpoint.insertOwnerHandle == 0
                || checkpoint.insertOwnerHandle == DRW::NoHandle)
                return false;
            insertReference = &checkpoint;
        }
    }

    if (ownerEntities->size() < recordedCount)
        return false;
    std::size_t offset = 0;
    for (auto it = checkpoints.rbegin(); it != checkpoints.rend(); ++it) {
        if (!it->blockOwnedEntityRecorded)
            continue;
        if ((*ownerEntities)[ownerEntities->size() - 1 - offset] != it->entityHandle)
            return false;
        ++offset;
    }

    if (insertReference != nullptr) {
        std::vector<std::uint32_t>* insertHandles = nullptr;
        const std::uint32_t insertOwnerHandle =
            insertReference->insertOwnerHandle;
        if (insertOwnerHandle == reservedHandle::BLOCK_MODEL_SPACE) {
            insertHandles = &m_modelSpaceInsertHandles;
        } else if (insertOwnerHandle == reservedHandle::BLOCK_PAPER_SPACE) {
            insertHandles = &m_paperSpaceInsertHandles;
        } else {
            PendingUserBlock* insertOwner = findUserBlock(insertOwnerHandle);
            if (insertOwner != nullptr)
                insertHandles = &insertOwner->insertHandles;
        }
        if (insertHandles == nullptr || insertHandles->empty()
            || insertHandles->back() != insertReference->entityHandle
            || m_blockInsertReferenceHandles.find(blockInsertReferenceKey(
                   insertOwnerHandle, insertReference->entityHandle))
                == m_blockInsertReferenceHandles.end())
            return false;
    }

    for (auto checkpoint = checkpoints.crbegin();
         checkpoint != checkpoints.crend(); ++checkpoint)
        rollbackEntityFrame(*checkpoint, true);
    clearLastEntityWriteCheckpoint();
    return true;
}

void dwgWriter15::clearLastEntityWriteCheckpoint() noexcept {
    m_lastEntityWriteCheckpointValid = false;
    m_lastEntityWriteUsesCompoundCheckpoint = false;
    m_lastEntityCompoundCheckpoint = {};
    m_lastEntityFrameCheckpoint = {};
}

dwgWriter::CompoundWriteCheckpoint dwgWriter15::checkpointCompoundWrite() const {
    CompoundWriteCheckpoint checkpoint = dwgWriter::checkpointCompoundWrite();
    checkpoint.lastDwgObjectFrameGeneration = m_lastDwgObjectFrameValid
        ? m_lastDwgObjectFrame.generation : 0;
    checkpoint.objectMapSize = m_objectMap.size();
    checkpoint.modelSpaceEntityCount = m_modelSpaceEntityHandles.size();
    checkpoint.ac1021PolylineGroupVertexCount = m_ac1021PolylineGroupVertexLedger.size();
    checkpoint.paperSpaceEntityCount = m_paperSpaceEntityHandles.size();
    checkpoint.modelSpaceInsertCount = m_modelSpaceInsertHandles.size();
    checkpoint.paperSpaceInsertCount = m_paperSpaceInsertHandles.size();
    checkpoint.emittedLayoutAssociationCount =
        m_emittedLayoutAssociations.size();
    checkpoint.emittedLayoutDictionaryCount =
        m_emittedLayoutDictionaries.size();
    checkpoint.emittedDwgDictionaryCount = m_emittedDwgDictionaries.size();
    checkpoint.emittedEmptyExtensionDictionaryCount =
        m_emittedEmptyExtensionDictionaries.size();
    checkpoint.emittedDwgTableStyleCount = m_emittedDwgTableStyles.size();
    checkpoint.userBlockEntityCounts.reserve(m_userBlocks.size());
    checkpoint.userBlockInsertCounts.reserve(m_userBlocks.size());
    for (const PendingUserBlock& block : m_userBlocks)
        checkpoint.userBlockEntityCounts.push_back(block.entityHandles.size());
    for (const PendingUserBlock& block : m_userBlocks)
        checkpoint.userBlockInsertCounts.push_back(block.insertHandles.size());
    checkpoint.emittedDwgTableRecordHandles =
        m_emittedDwgTableRecordHandles;
    checkpoint.emittedDwgTableControlHandles =
        m_emittedDwgTableControlHandles;
    checkpoint.dwgTableRecordsComplete = m_dwgTableRecordsComplete;
    checkpoint.emittedDwgNamedObjectDictionaryEntries =
        m_emittedDwgNamedObjectDictionaryEntries;
    checkpoint.dwgNamedObjectDictionaryComplete =
        m_dwgNamedObjectDictionaryComplete;
    checkpoint.plotSettingsDictionaryHandle =
        m_plotSettingsDictionaryHandle;
    checkpoint.defaultPlotStyleDictionaryHandle = m_defaultPlotStyleDictionaryHandle;
    checkpoint.defaultPlotStylePlaceholderHandle = m_defaultPlotStylePlaceholderHandle;
    checkpoint.defaultPlotStyleGraphEmitted = m_defaultPlotStyleGraphEmitted;
    checkpoint.defaultMaterialHandles = m_defaultMaterialHandles;
    checkpoint.defaultMaterialGraphEmitted = m_defaultMaterialGraphEmitted;
    checkpoint.canonicalLayerHandles = m_canonicalLayerHandles;
    checkpoint.canonicalPlotTarget = m_canonicalPlotTarget;
    checkpoint.canonicalPlotDictionary = m_canonicalPlotDictionary;
    checkpoint.canonicalPlaceholderOwner = m_canonicalPlaceholderOwner;
    checkpoint.canonicalPlotDictionarySeen = m_canonicalPlotDictionarySeen;
    checkpoint.canonicalPlaceholderSeen = m_canonicalPlaceholderSeen;
    checkpoint.deferredPlotSettingsDictionary =
        m_deferredPlotSettingsDictionary;
    checkpoint.deferredPlotSettingsDictionaryEmitted =
        m_deferredPlotSettingsDictionaryEmitted;
    checkpoint.deferredPlotSettingsEntryCount =
        m_deferredPlotSettingsEntries.size();
    checkpoint.emittedDwgGroupDictionaryEntries =
        m_emittedDwgGroupDictionaryEntries;
    checkpoint.emittedDwgGroupFrames = m_emittedDwgGroupFrames;
    checkpoint.dwgGroupDictionaryComplete = m_dwgGroupDictionaryComplete;
    checkpoint.emittedDwgBlockRecords = m_emittedDwgBlockRecords;
    checkpoint.emittedDwgBlockEntityHandles = m_emittedDwgBlockEntityHandles;
    checkpoint.dwgBlockStructureComplete = m_dwgBlockStructureComplete;
    checkpoint.frameWriteError = m_frameWriteError;
    checkpoint.entityEedWriteFailure = m_entityEedWriteFailure;
    checkpoint.objectEedWriteFailure = m_objectEedWriteFailure;
    checkpoint.userBlockCount = m_userBlocks.size();
    checkpoint.userBlockHandles.clear();
    checkpoint.userBlockHandles.insert(m_userBlockHandles.cbegin(),
                                       m_userBlockHandles.cend());
    checkpoint.activeUserBlockRecordHandle = m_activeUserBlockRecordHandle;
    checkpoint.blockControlEmitted = m_blockControlEmitted;
    return checkpoint;
}

dwgWriter::CompoundWriteCheckpoint
dwgWriter15::checkpointPublicTransaction() const {
    CompoundWriteCheckpoint checkpoint = checkpointCompoundWrite();
    checkpoint.hasAdmissionState = true;
    checkpoint.writingContext = m_writingCtx;
    checkpoint.pendingLTypes = m_pendingLTypes;
    checkpoint.pendingLayers = m_pendingLayers;
    checkpoint.layer0 = m_layer0;
    checkpoint.haveLayer0 = m_haveLayer0;
    checkpoint.pendingStyles = m_pendingStyles;
    checkpoint.pendingUcs = m_pendingUcs;
    checkpoint.pendingViews = m_pendingViews;
    checkpoint.pendingVports = m_pendingVports;
    checkpoint.pendingViewportEntityHeaders =
        m_pendingViewportEntityHeaders;
    checkpoint.pendingDimstyles = m_pendingDimstyles;
    checkpoint.pendingAppIds = m_pendingAppIds;
    checkpoint.ltypeByBlock = m_ltypeByBlock;
    checkpoint.ltypeByLayer = m_ltypeByLayer;
    checkpoint.ltypeContinuous = m_ltypeContinuous;
    checkpoint.haveLtypeByBlock = m_haveLtypeByBlock;
    checkpoint.haveLtypeByLayer = m_haveLtypeByLayer;
    checkpoint.haveLtypeContinuous = m_haveLtypeContinuous;
    checkpoint.standardStyle = m_standardStyle;
    checkpoint.haveStandardStyle = m_haveStandardStyle;
    checkpoint.activeVport = m_activeVport;
    checkpoint.haveActiveVport = m_haveActiveVport;
    checkpoint.standardDimstyle = m_standardDimstyle;
    checkpoint.haveStandardDimstyle = m_haveStandardDimstyle;
    checkpoint.pendingDwgNamedObjectDictionaryEntries =
        m_pendingDwgNamedObjectDictionaryEntries;
    checkpoint.pendingDwgGroupDictionaryEntries =
        m_pendingDwgGroupDictionaryEntries;
    return checkpoint;
}

void dwgWriter15::rollbackCompoundWrite(
    const CompoundWriteCheckpoint& checkpoint) {
    // Rollback must remove bytes and ownership state, but an EED validation
    // failure is a file-level error and must remain visible to dwgRW::write().
    const bool entityEedFailure = m_entityEedWriteFailure;
    const bool objectEedFailure = m_objectEedWriteFailure;
    invalidatePendingViewportEntityHeaderIndex();
    invalidatePendingDwgDictionaryIndexes();
    invalidateEmittedDwgGroupEntryIndex();
    invalidateEmittedDwgGroupFrameIndex();
    m_dwgGroupMemberTargetHandles.clear();
    m_dwgGroupMemberTargetIndexReady = false;
    if (checkpoint.ac1021PolylineGroupVertexCount <= m_ac1021PolylineGroupVertexLedger.size()) {
        for (std::size_t index = checkpoint.ac1021PolylineGroupVertexCount;
             index < m_ac1021PolylineGroupVertexLedger.size(); ++index)
            m_ac1021PolylineGroupVertexIndex.erase(m_ac1021PolylineGroupVertexLedger[index]);
        m_ac1021PolylineGroupVertexLedger.resize(checkpoint.ac1021PolylineGroupVertexCount);
    }
    dwgWriter::rollbackCompoundWrite(checkpoint);
    if (checkpoint.emittedLayoutAssociationCount
        <= m_emittedLayoutAssociations.size()) {
        m_emittedLayoutAssociations.resize(
            checkpoint.emittedLayoutAssociationCount);
    }
    if (checkpoint.emittedLayoutDictionaryCount
        <= m_emittedLayoutDictionaries.size()) {
        m_emittedLayoutDictionaries.resize(
            checkpoint.emittedLayoutDictionaryCount);
    }
    if (checkpoint.emittedDwgDictionaryCount
        <= m_emittedDwgDictionaries.size()) {
        m_emittedDwgDictionaries.resize(
            checkpoint.emittedDwgDictionaryCount);
    }
    if (checkpoint.emittedEmptyExtensionDictionaryCount
        <= m_emittedEmptyExtensionDictionaries.size()) {
        m_emittedEmptyExtensionDictionaries.resize(
            checkpoint.emittedEmptyExtensionDictionaryCount);
    }
    if (checkpoint.emittedDwgTableStyleCount
        <= m_emittedDwgTableStyles.size()) {
        m_emittedDwgTableStyles.resize(
            checkpoint.emittedDwgTableStyleCount);
    }
    const auto eraseRolledBackEntityHandles =
        [this](std::uint32_t ownerHandle,
               const std::vector<std::uint32_t>& handles,
               std::size_t retainedCount) {
            for (std::size_t index = retainedCount;
                 index < handles.size(); ++index)
                m_blockOwnedEntityHandles.erase(
                    std::make_pair(ownerHandle, handles[index]));
        };
    const auto eraseRolledBackInsertReferences =
        [this](std::uint32_t ownerHandle,
               const std::vector<std::uint32_t>& handles,
               std::size_t retainedCount) {
            for (std::size_t index = retainedCount;
                 index < handles.size(); ++index)
                m_blockInsertReferenceHandles.erase(
                    blockInsertReferenceKey(ownerHandle, handles[index]));
        };
    rollbackObjectMap(checkpoint.objectMapSize);
    if (checkpoint.modelSpaceEntityCount <= m_modelSpaceEntityHandles.size()) {
        eraseRolledBackEntityHandles(
            reservedHandle::BLOCK_MODEL_SPACE, m_modelSpaceEntityHandles,
            checkpoint.modelSpaceEntityCount);
        m_modelSpaceEntityHandles.resize(checkpoint.modelSpaceEntityCount);
    }
    if (checkpoint.paperSpaceEntityCount <= m_paperSpaceEntityHandles.size()) {
        eraseRolledBackEntityHandles(
            reservedHandle::BLOCK_PAPER_SPACE, m_paperSpaceEntityHandles,
            checkpoint.paperSpaceEntityCount);
        m_paperSpaceEntityHandles.resize(checkpoint.paperSpaceEntityCount);
    }
    if (checkpoint.modelSpaceInsertCount <= m_modelSpaceInsertHandles.size()) {
        eraseRolledBackInsertReferences(
            reservedHandle::BLOCK_MODEL_SPACE, m_modelSpaceInsertHandles,
            checkpoint.modelSpaceInsertCount);
        m_modelSpaceInsertHandles.resize(checkpoint.modelSpaceInsertCount);
    }
    if (checkpoint.paperSpaceInsertCount <= m_paperSpaceInsertHandles.size()) {
        eraseRolledBackInsertReferences(
            reservedHandle::BLOCK_PAPER_SPACE, m_paperSpaceInsertHandles,
            checkpoint.paperSpaceInsertCount);
        m_paperSpaceInsertHandles.resize(checkpoint.paperSpaceInsertCount);
    }
    if (checkpoint.userBlockEntityCounts.size() == m_userBlocks.size()) {
        for (std::size_t index = 0; index < m_userBlocks.size(); ++index) {
            const std::size_t count = checkpoint.userBlockEntityCounts[index];
            if (count <= m_userBlocks[index].entityHandles.size()) {
                eraseRolledBackEntityHandles(
                    m_userBlocks[index].blockRecordHandle,
                    m_userBlocks[index].entityHandles, count);
                m_userBlocks[index].entityHandles.resize(count);
            }
        }
    }
    if (checkpoint.userBlockInsertCounts.size() == m_userBlocks.size()) {
        for (std::size_t index = 0; index < m_userBlocks.size(); ++index) {
            const std::size_t count = checkpoint.userBlockInsertCounts[index];
            if (count <= m_userBlocks[index].insertHandles.size()) {
                eraseRolledBackInsertReferences(
                    m_userBlocks[index].blockRecordHandle,
                    m_userBlocks[index].insertHandles, count);
                m_userBlocks[index].insertHandles.resize(count);
            }
        }
    }
    const std::size_t previousUserBlockCount = m_userBlocks.size();
    if (checkpoint.userBlockCount <= m_userBlocks.size()) {
        for (std::size_t index = checkpoint.userBlockCount;
             index < m_userBlocks.size(); ++index) {
            eraseRolledBackEntityHandles(
                m_userBlocks[index].blockRecordHandle,
                m_userBlocks[index].entityHandles, 0);
            eraseRolledBackInsertReferences(
                m_userBlocks[index].blockRecordHandle,
                m_userBlocks[index].insertHandles, 0);
        }
        m_userBlocks.resize(checkpoint.userBlockCount);
    }
    if (m_userBlocks.size() != previousUserBlockCount)
        invalidateUserBlockIndex();
    m_userBlockHandles.clear();
    m_userBlockHandles.insert(checkpoint.userBlockHandles.cbegin(),
                              checkpoint.userBlockHandles.cend());
    m_emittedDwgTableRecordHandles =
        checkpoint.emittedDwgTableRecordHandles;
    m_emittedDwgTableControlHandles =
        checkpoint.emittedDwgTableControlHandles;
    m_dwgTableRecordsComplete = checkpoint.dwgTableRecordsComplete;
    m_emittedDwgNamedObjectDictionaryEntries =
        checkpoint.emittedDwgNamedObjectDictionaryEntries;
    m_dwgNamedObjectDictionaryComplete =
        checkpoint.dwgNamedObjectDictionaryComplete;
    m_plotSettingsDictionaryHandle =
        checkpoint.plotSettingsDictionaryHandle;
    m_defaultPlotStyleDictionaryHandle = checkpoint.defaultPlotStyleDictionaryHandle;
    m_defaultPlotStylePlaceholderHandle = checkpoint.defaultPlotStylePlaceholderHandle;
    m_defaultPlotStyleGraphEmitted = checkpoint.defaultPlotStyleGraphEmitted;
    m_defaultMaterialHandles = checkpoint.defaultMaterialHandles;
    m_defaultMaterialGraphEmitted = checkpoint.defaultMaterialGraphEmitted;
    m_canonicalLayerHandles = checkpoint.canonicalLayerHandles;
    m_canonicalPlotTarget = checkpoint.canonicalPlotTarget;
    m_canonicalPlotDictionary = checkpoint.canonicalPlotDictionary;
    m_canonicalPlaceholderOwner = checkpoint.canonicalPlaceholderOwner;
    m_canonicalPlotDictionarySeen = checkpoint.canonicalPlotDictionarySeen;
    m_canonicalPlaceholderSeen = checkpoint.canonicalPlaceholderSeen;
    m_deferredPlotSettingsDictionary =
        checkpoint.deferredPlotSettingsDictionary;
    m_deferredPlotSettingsDictionaryEmitted =
        checkpoint.deferredPlotSettingsDictionaryEmitted;
    if (checkpoint.deferredPlotSettingsEntryCount
        <= m_deferredPlotSettingsEntries.size()) {
        m_deferredPlotSettingsEntries.resize(
            checkpoint.deferredPlotSettingsEntryCount);
    }
    m_emittedDwgGroupDictionaryEntries =
        checkpoint.emittedDwgGroupDictionaryEntries;
    m_emittedDwgGroupFrames = checkpoint.emittedDwgGroupFrames;
    m_dwgGroupDictionaryComplete = checkpoint.dwgGroupDictionaryComplete;
    m_emittedDwgBlockRecords = checkpoint.emittedDwgBlockRecords;
    m_emittedDwgBlockEntityHandles =
        checkpoint.emittedDwgBlockEntityHandles;
    m_dwgBlockStructureComplete = checkpoint.dwgBlockStructureComplete;
    m_frameWriteError = checkpoint.frameWriteError;
    m_entityEedWriteFailure = checkpoint.entityEedWriteFailure
        || entityEedFailure;
    m_objectEedWriteFailure = checkpoint.objectEedWriteFailure
        || objectEedFailure;
    m_activeUserBlockRecordHandle = checkpoint.activeUserBlockRecordHandle;
    m_blockControlEmitted = checkpoint.blockControlEmitted;
    if (checkpoint.hasAdmissionState) {
        m_writingCtx = checkpoint.writingContext;
        m_pendingLTypes = checkpoint.pendingLTypes;
        m_pendingLayers = checkpoint.pendingLayers;
        m_layer0 = checkpoint.layer0;
        m_haveLayer0 = checkpoint.haveLayer0;
        m_pendingStyles = checkpoint.pendingStyles;
        m_pendingUcs = checkpoint.pendingUcs;
        m_pendingViews = checkpoint.pendingViews;
        m_pendingVports = checkpoint.pendingVports;
        m_pendingViewportEntityHeaders =
            checkpoint.pendingViewportEntityHeaders;
        m_pendingDimstyles = checkpoint.pendingDimstyles;
        m_pendingAppIds = checkpoint.pendingAppIds;
        m_ltypeByBlock = checkpoint.ltypeByBlock;
        m_ltypeByLayer = checkpoint.ltypeByLayer;
        m_ltypeContinuous = checkpoint.ltypeContinuous;
        m_haveLtypeByBlock = checkpoint.haveLtypeByBlock;
        m_haveLtypeByLayer = checkpoint.haveLtypeByLayer;
        m_haveLtypeContinuous = checkpoint.haveLtypeContinuous;
        m_standardStyle = checkpoint.standardStyle;
        m_haveStandardStyle = checkpoint.haveStandardStyle;
        m_activeVport = checkpoint.activeVport;
        m_haveActiveVport = checkpoint.haveActiveVport;
        m_standardDimstyle = checkpoint.standardDimstyle;
        m_haveStandardDimstyle = checkpoint.haveStandardDimstyle;
        m_pendingDwgNamedObjectDictionaryEntries =
            checkpoint.pendingDwgNamedObjectDictionaryEntries;
        m_pendingDwgGroupDictionaryEntries =
            checkpoint.pendingDwgGroupDictionaryEntries;
    }
    m_objectBody.reset();
    m_objectStrings.reset();
    m_objectHandles.reset();
    m_currentHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    clearLastEntityWriteCheckpoint();
}

bool dwgWriter15::stageLegacyModelChain(
    const std::vector<DRW_DwgLegacyModelChainEntry>& plan) {
    return stageLegacyModelChain(plan, {});
}

const DRW_DwgLegacyPolylineChain* dwgWriter15::legacyPolylinePlan(
    std::uint32_t parent) const noexcept {
    const auto it = m_legacyPolylineChains.find(parent);
    return it == m_legacyPolylineChains.end() ? nullptr : &it->second;
}

bool dwgWriter15::stageLegacyModelChain(
    const std::vector<DRW_DwgLegacyModelChainEntry>& plan,
    const std::vector<DRW_DwgLegacyPolylineChain>& polylines) {
    return stageLegacyModelChain(plan, polylines, {}, {});
}

const DRW_DwgLegacyInsertChain* dwgWriter15::legacyInsertPlan(
    std::uint32_t parent) const noexcept {
    const auto it = m_legacyInsertChains.find(parent);
    return it == m_legacyInsertChains.end() ? nullptr : &it->second;
}

bool dwgWriter15::stageLegacyModelChain(
    const std::vector<DRW_DwgLegacyModelChainEntry>& plan,
    const std::vector<DRW_DwgLegacyPolylineChain>& polylines,
    const DRW_DwgLegacyEmptyBlock& block,
    const std::vector<DRW_DwgLegacyInsertChain>& inserts) {
    return stageLegacyModelChain(plan, polylines, block, inserts, {});
}

bool dwgWriter15::stageLegacyModelChain(
    const std::vector<DRW_DwgLegacyModelChainEntry>& plan,
    const std::vector<DRW_DwgLegacyPolylineChain>& polylines,
    const DRW_DwgLegacyEmptyBlock& block,
    const std::vector<DRW_DwgLegacyInsertChain>& inserts,
    const std::vector<DRW_DwgLegacyModelChainEntry>& blockContent,
    const std::vector<DRW_DwgLegacyModelChainEntry>& paper) {
    if (m_version != DRW::AC1015 || m_legacyModelChainActive
        || m_dwgTableRecordsComplete || !m_buf.data().empty() || plan.empty()
        || plan.size() > dwgSafety::MaxOwnedObjectCount
        || polylines.size() > plan.size() || inserts.size() > plan.size()
        || blockContent.size() > dwgSafety::MaxOwnedObjectCount
        || paper.size() > dwgSafety::MaxOwnedObjectCount
        || (!blockContent.empty() && inserts.empty()))
        return false;
    const bool hasBlock = !inserts.empty();
    if ((!hasBlock && (!block.name.empty() || block.blockRecordHandle != 0u
                       || block.blockHandle != 0u || block.endBlockHandle != 0u))
        || (hasBlock && (block.name.empty() || block.name.size() > 255u
             || !std::all_of(block.name.begin(), block.name.end(), [](unsigned char c) {
                 return (c >= 'A' && c <= 'Z')
                     || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '$';
             }))))
        return false;
    // Bound the complete graph before allocating indexes or copying chains.
    std::size_t identityCount = plan.size();
    if (paper.size() > dwgSafety::MaxDwgReadObjectCount - identityCount) return false;
    identityCount += paper.size();
    if (blockContent.size() > dwgSafety::MaxDwgReadObjectCount - identityCount) return false;
    identityCount += blockContent.size();
    if (hasBlock) {
        if (identityCount > dwgSafety::MaxDwgReadObjectCount - 3u) return false;
        identityCount += 3u;
    }
    for (const auto& insert : inserts) {
        if (identityCount >= dwgSafety::MaxDwgReadObjectCount
            || insert.attributeHandles.size()
                > dwgSafety::MaxDwgReadObjectCount - identityCount - 1u)
            return false;
        identityCount += insert.attributeHandles.size() + 1u;
    }
    for (const auto& polyline : polylines) {
        if (identityCount >= dwgSafety::MaxDwgReadObjectCount
            || polyline.vertexHandles.size()
                > dwgSafety::MaxDwgReadObjectCount - identityCount - 1u)
            return false;
        identityCount += polyline.vertexHandles.size() + 1u;
    }
    try {
        std::set<std::uint32_t> seen;
        std::set<std::uint32_t> polylineParents;
        std::set<std::uint32_t> insertParents;
        for (const auto& entry : plan) {
            if (entry.handle < 0x30u
                || entry.handle == std::numeric_limits<std::uint32_t>::max()
                || m_handles.isUnavailable(entry.handle)
                || !seen.insert(entry.handle).second
                || (!isLegacyBasicEntityType(entry.type)
                    && entry.type != DRW::POLYLINE && entry.type != DRW::INSERT))
                return false;
            if (entry.type == DRW::POLYLINE) polylineParents.insert(entry.handle);
            if (entry.type == DRW::INSERT) insertParents.insert(entry.handle);
        }
        for (const auto& entry : paper) {
            if (entry.handle < 0x30u
                || entry.handle == std::numeric_limits<std::uint32_t>::max()
                || m_handles.isUnavailable(entry.handle)
                || !seen.insert(entry.handle).second || !isLegacyBasicEntityType(entry.type))
                return false;
        }
        for (const auto& entry : blockContent) {
            if (entry.handle < 0x30u
                || entry.handle == std::numeric_limits<std::uint32_t>::max()
                || m_handles.isUnavailable(entry.handle)
                || !seen.insert(entry.handle).second
                || !isLegacyBasicEntityType(entry.type))
                return false;
        }
        if (polylineParents.size() != polylines.size()
            || insertParents.size() != inserts.size()) return false;
        if (hasBlock) {
            for (const auto handle : {block.blockRecordHandle, block.blockHandle, block.endBlockHandle}) {
                if (handle < 0x30u || handle == std::numeric_limits<std::uint32_t>::max()
                    || m_handles.isUnavailable(handle) || !seen.insert(handle).second)
                    return false;
            }
        }
        std::map<std::uint32_t, DRW_DwgLegacyInsertChain> insertChains;
        std::map<std::uint32_t, std::pair<std::uint32_t, std::size_t>> insertChildren;
        for (const auto& insert : inserts) {
            if (insertParents.count(insert.parentHandle) == 0
                || insert.blockRecordHandle != block.blockRecordHandle
                || insert.attributeHandles.empty()
                || insert.attributeHandles.size() > dwgSafety::MaxOwnedObjectCount
                || !insertChains.emplace(insert.parentHandle, insert).second)
                return false;
            for (std::size_t i = 0; i <= insert.attributeHandles.size(); ++i) {
                const auto handle = i == insert.attributeHandles.size()
                    ? insert.seqendHandle : insert.attributeHandles[i];
                if (handle < 0x30u || handle == std::numeric_limits<std::uint32_t>::max()
                    || m_handles.isUnavailable(handle) || !seen.insert(handle).second
                    || !insertChildren.emplace(handle, std::make_pair(insert.parentHandle, i)).second)
                    return false;
            }
        }
        std::map<std::uint32_t, DRW_DwgLegacyPolylineChain> chains;
        std::map<std::uint32_t, std::pair<std::uint32_t, std::size_t>> children;
        for (const auto& polyline : polylines) {
            if (polylineParents.count(polyline.parentHandle) == 0
                || polyline.vertexHandles.size() < 2u
                || polyline.vertexHandles.size() > dwgSafety::MaxOwnedObjectCount
                || !chains.emplace(polyline.parentHandle, polyline).second)
                return false;
            for (std::size_t i = 0; i <= polyline.vertexHandles.size(); ++i) {
                const auto handle = i == polyline.vertexHandles.size()
                    ? polyline.seqendHandle : polyline.vertexHandles[i];
                if (handle < 0x30u || handle == std::numeric_limits<std::uint32_t>::max()
                    || m_handles.isUnavailable(handle) || !seen.insert(handle).second
                    || !children.emplace(handle, std::make_pair(polyline.parentHandle, i)).second)
                    return false;
            }
        }
        auto savedHandles = m_handles;
        try {
            for (const auto handle : seen) m_handles.reserveForWrite(handle);
            m_legacyModelChain = plan;
            m_legacyPaperSpaceChain = paper;
            m_legacyBlockContent = blockContent;
            m_legacyEmptyBlock = block;
            m_legacyEmptyBlockActive = hasBlock;
            m_legacyInsertChains = std::move(insertChains);
            m_legacyInsertChildOwners = std::move(insertChildren);
            m_legacyPolylineChains = std::move(chains);
            m_legacyPolylineChildOwners = std::move(children);
            m_legacyModelChainHandles = std::move(seen);
        } catch (...) {
            m_handles = std::move(savedHandles);
            return false;
        }
    } catch (...) { return false; }
    m_legacyModelChainActive = true;
    return true;
}

// Custom entities may have preserved handles outside the contiguous built-in
// run. Restrict the exception to the typed classes in the writer manifest.
static bool optionalLegacyEntity(const DwgClassDefinition* definition) {
    return definition && (definition->m_className == "AcDbRText"
        || definition->m_className == "AcDbArcAlignedText"
        || definition->m_className == "AcDbHelix"
        || definition->m_className == "AcDbCamera");
}

// Share the frame, batch and transaction rollback path. The next callback
// may reuse the same handle, even for a raw frame with different contents.
void dwgWriter15::rollbackObjectMap(std::size_t retained) {
    auto* file = dynamic_cast<dwgWriter15File*>(this);
    while (m_objectMap.size() > retained) {
        const auto handle = m_objectMap.back().first;
        if (file) file->links.erase(handle);
        m_emittedDwgObjectHandles.erase(handle);
        m_objectMap.pop_back();
    }
}

bool dwgWriter15File::encodeEntity(DRW_Entity* entity) {
    if (!entity || legacyModelChainActive()) return dwgWriter15::encodeEntity(entity);
    if (!checked) {
        hasCustom = std::any_of(m_dwgClassInstanceHandleOwners.begin(),
            m_dwgClassInstanceHandleOwners.end(), [this](const auto& item) {
                return optionalLegacyEntity(findDwgClassDefinition(item.second));
            });
        checked = true;
    }
    const auto preceding = m_objectMap.empty() ? links.end() : links.find(m_objectMap.back().first);
    const bool afterCompound = preceding != links.end() && preceding->second.owner;
    const auto* insert = dynamic_cast<const DRW_Insert*>(entity);
    const bool parent = entity->eType == DRW::POLYLINE || (insert && insert->seqendH.ref);
    const bool end = entity->eType == DRW::SEQEND;
    const bool child = entity->eType == DRW::VERTEX || entity->eType == DRW::ATTRIB || end;
    if (!child && !parent && !afterCompound && !hasCustom)
        return dwgWriter15::encodeEntity(entity);

    // Children already have a complete neighbor list. SEQEND is separate.
    // Stage empty slots only where the file may need non-adjacent links.
    const bool slots = !child || end;
    ScopedDwgLegacyEntityLinks scope(slots ? &m_objectBody : nullptr,
        slots ? &m_objectHandles : nullptr, 0, 0);
    if (!dwgWriter15::encodeEntity(entity)) return false;
    const auto& frame = m_lastDwgObjectFrame;
    const auto fail = [this]() {
        if (!rollbackLastEntityWrite()) markObjectWriteFailure();
        return false;
    };
    Link* link = nullptr;
    try {
        if (consumeWriteFailurePointForTest(kBeforeLegacyLinkAdmission)) throw std::bad_alloc();
        link = &links[frame.objectHandle];
    } catch (...) {
        fail();
        throw;
    }
    if (child) {
        link->owner = entity->parentHandle;
        return link->owner != 0 || fail();
    }
    // ODA §§20.4.1–2. The two nullable soft pointers follow XDic, after
    // the optional owner and reactors. Use actual serialized bit offsets.
    auto i = std::find_if(frame.occurrences.begin(), frame.occurrences.end(),
        [](const auto& t) { return t.stream == DRW::DwgObjectHandleStream::Handles; });
    const auto before = (entity->parentHandle != 0) + entity->reactorHandles.size();
    if (static_cast<std::size_t>(frame.occurrences.end() - i) < before + 3u)
        return fail();
    i += before;
    const auto& a = i[1].token;
    const auto& b = i[2].token;
    if (i->token.code != DRW::DwgHardOwnership || a.code != DRW::DwgSoftPointer
        || b.code != DRW::DwgSoftPointer || a.reference || b.reference
        || a.startBit != i->token.endBit || b.endBit != a.startBit + 16u)
        return fail();
    link->bit = a.startBit;
    return true;
}

bool dwgWriter15File::orderMembers(std::vector<std::uint32_t>& handles) {
    for (auto h : handles) {
        const auto it = links.find(h);
        if (it != links.end() && it->second.owner
            && !std::binary_search(handles.begin(), handles.end(), it->second.owner)) return false;
    }
    handles.erase(std::remove_if(handles.begin(), handles.end(), [this](auto h) {
        auto it = links.find(h);
        return it != links.end() && it->second.owner;
    }), handles.end());
    for (std::size_t i = 0; i < handles.size(); ++i) {
        const auto h = handles[i];
        const auto previous = i ? handles[i - 1] : 0u;
        const auto next = i + 1 < handles.size() ? handles[i + 1] : 0u;
        auto it = links.find(h);
        if (it == links.end()) {
            if ((previous && previous != h - 1u) || (next && next != h + 1u))
                return false;
            continue;
        }
        auto& link = it->second;
        if (!link.bit || (link.frozen && (previous || next))) return false;
        link.previous = previous;
        link.next = next;
    }
    return true;
}

bool dwgWriter15File::writeDwgHandles() {
    const auto count = std::count_if(links.begin(), links.end(), [](const auto& entry) {
        return entry.second.previous || entry.second.next;
    });
    if (!count) return dwgWriter15::writeDwgHandles();
    // Expand just the two soft pointers. The data/handle boundary stays
    // fixed. Rebuild frame lengths, CRCs and map offsets in one forward pass.
    dwgBufferW output, pair;
    const auto& source = m_buf.data();
    // Each link can add four bytes and the modular length can widen by two.
    output.reserve(source.size() + 10u * static_cast<std::size_t>(count));
    std::size_t cursor = 0;
    for (auto& row : m_objectMap) {
        const auto offset = row.second;
        if (offset < cursor || offset >= source.size()) return false;
        output.putBytes(source.data() + cursor, offset - cursor);
        cursor = offset;
        if (output.size() > std::numeric_limits<std::uint32_t>::max()) return false;
        row.second = static_cast<std::uint32_t>(output.size());
        const auto it = links.find(row.first);
        if (it == links.end() || (!it->second.previous && !it->second.next)) continue;
        const auto& link = it->second;
        if (link.frozen) return false;
        dwgBuffer frame(m_buf.data().data() + offset, source.size() - offset);
        const auto length = frame.getModularShort();
        const auto body = offset + frame.getPosition();
        if (!frame.isGood() || length <= 0 || length > std::numeric_limits<int>::max() - 8
            || body + length + 2 > source.size() || link.bit + 16u > 8ull * length)
            return false;
        pair.reset();
        pair.putHandle(makeSoftPointer(link.previous));
        pair.putHandle(makeSoftPointer(link.next));
        const auto growth = pair.size() - 2u;
        const auto start = output.size();
        output.putModularShort(static_cast<int>(length + growth));
        const auto bit = output.size() * 8u + link.bit;
        const auto split = link.bit / 8u + 1u;
        output.putBytes(source.data() + body, split);
        output.putBytes(pair.data().data(), growth);
        output.putBytes(source.data() + body + split, length - split);
        if (!output.patchRawBytesAtBit(bit, pair.data().data(), pair.size())) return false;
        output.putRawShort16(output.crc16(0xC0C1, start, output.size()));
        cursor = body + length + 2;
    }
    output.putBytes(source.data() + cursor, source.size() - cursor);
    if (!output.isGood()) return false;
    m_buf.data().swap(output.data());
    return dwgWriter15::writeDwgHandles();
}

bool dwgWriter15::emitDeferredBlockControl() {
    if (m_legacyModelChainActive
        && (m_legacyModelChainConflict
            || m_modelSpaceEntityHandles.size() != m_legacyModelChain.size()
            || m_paperSpaceEntityHandles.size() != m_legacyPaperSpaceChain.size()
            || m_userBlocks.size() != (m_legacyEmptyBlockActive ? 1u : 0u)
            || (m_legacyEmptyBlockActive
                && (m_userBlocks.front().blockRecordHandle != m_legacyEmptyBlock.blockRecordHandle
                    || m_userBlocks.front().entityHandles.size() != m_legacyBlockContent.size()))))
        return false;
    if (m_legacyModelChainActive) {
        for (std::size_t i = 0; i < m_legacyPaperSpaceChain.size(); ++i)
            if (m_paperSpaceEntityHandles[i] != m_legacyPaperSpaceChain[i].handle) return false;
        if (m_legacyEmptyBlockActive) {
            const auto& block = m_userBlocks.front();
            if (block.name != m_legacyEmptyBlock.name
                || block.blockHandle != m_legacyEmptyBlock.blockHandle
                || block.endBlockHandle != m_legacyEmptyBlock.endBlockHandle)
                return false;
            for (std::size_t i = 0; i < m_legacyBlockContent.size(); ++i)
                if (block.entityHandles[i] != m_legacyBlockContent[i].handle) return false;
            std::size_t referenceIndex = 0;
            for (const auto& entry : m_legacyModelChain) {
                if (entry.type != DRW::INSERT) continue;
                if (referenceIndex >= block.insertHandles.size()
                    || block.insertHandles[referenceIndex++] != entry.handle)
                    return false;
            }
            if (referenceIndex != block.insertHandles.size()) return false;
        }
        for (const auto& entry : m_legacyPolylineChains)
            if (!hasEmittedDwgObjectHandle(entry.second.seqendHandle)) return false;
        for (const auto& entry : m_legacyInsertChains)
            if (!hasEmittedDwgObjectHandle(entry.second.seqendHandle)) return false;
    }
    if (m_blockControlEmitted)
        return true;
    if (m_activeUserBlockRecordHandle != 0)
        return false;

    const CompoundWriteCheckpoint checkpoint = checkpointCompoundWrite();
    m_dwgBlockStructureComplete = false;
    m_emittedDwgBlockRecords.clear();

    const auto fail = [this, &checkpoint]() {
        rollbackCompoundWrite(checkpoint);
        return false;
    };

    std::uint32_t modelLayoutHandle = 0;
    std::uint32_t paperLayoutHandle = 0;
    if (!validateDwgLayoutBlockAssociations(
            modelLayoutHandle, paperLayoutHandle))
        return fail();

    // Reuse one bounded handle buffer for legacy ordering and membership
    // validation. Modern BLOCK_RECORD lists keep source order and need no
    // ownership copy during emission.
    std::vector<std::uint32_t> entityHandleScratch;
    const auto copyEntityHandlesToScratch =
        [&entityHandleScratch](const std::vector<std::uint32_t>& handles) {
            if (handles.size() > dwgSafety::MaxOwnedObjectCount)
                return false;
            try {
                entityHandleScratch.assign(handles.cbegin(), handles.cend());
            } catch (...) {
                return false;
            }
            return true;
        };

    const bool implicitLinks = m_version <= DRW::AC1015 && !m_legacyModelChainActive;
    const auto* linkedFileWriter = dynamic_cast<dwgWriter15File*>(this);
    const auto seed = highWaterHandle();
    bool advanceSeed = false;
    const auto isLegacyOptionalCustomEntity = [this](std::uint32_t handle) {
        const auto owner = m_dwgClassInstanceHandleOwners.find(handle);
        return owner != m_dwgClassInstanceHandleOwners.end()
            && optionalLegacyEntity(findDwgClassDefinition(owner->second));
    };

    // Sort once per list for uniqueness, frame membership and legacy links.
    // INSERT references are reverse lookups, not an owned entity chain.
    const auto validateEntityList = [&](const std::vector<std::uint32_t>& handles,
                                        bool owned) {
        if (!copyEntityHandlesToScratch(handles))
            return false;
        std::sort(entityHandleScratch.begin(), entityHandleScratch.end());
        std::uint32_t previous = 0, previousBuiltin = 0;
        for (const auto handle : entityHandleScratch) {
            if (handle == previous || !hasEmittedDwgObjectHandle(handle))
                return false;
            previous = handle;
            if (implicitLinks && !linkedFileWriter && owned
                && !isLegacyOptionalCustomEntity(handle)) {
                if (previousBuiltin != 0 && handle != previousBuiltin + 1u)
                    return false;
                previousBuiltin = handle;
            }
        }
        return true;
    };
    for (const PendingUserBlock& block : m_userBlocks) {
        if (!validateEntityList(block.entityHandles, true)
            || !validateEntityList(block.insertHandles, false))
            return fail();
        if (block.hasExpectedInsertHandles
            && block.insertHandles != block.expectedInsertHandles)
            return fail();
        if (block.hasWriteMetadata
            && (block.writeMetadata.flags & (4 | 8)) != 0) {
            if (!block.entityHandles.empty())
                return fail();
        }
    }
    if (!validateEntityList(m_modelSpaceEntityHandles, true)
        || !validateEntityList(m_paperSpaceEntityHandles, true)
        || !validateEntityList(m_modelSpaceInsertHandles, false)
        || !validateEntityList(m_paperSpaceInsertHandles, false))
        return fail();

    const auto orderedEntities = [&](const std::vector<std::uint32_t>& handles)
        -> const std::vector<std::uint32_t>* {
        if (!implicitLinks)
            return &handles;
        if (!copyEntityHandlesToScratch(handles))
            return nullptr;
        std::sort(entityHandleScratch.begin(), entityHandleScratch.end());
        if (m_version == DRW::AC1015 && !entityHandleScratch.empty()) {
            // Children are removed from BLOCK_RECORD but still occupy
            // handles. Inspect the final root and its compound tail.
            const auto root = linkedFileWriter
                ? linkedFileWriter->lastRoot(entityHandleScratch)
                : entityHandleScratch.back();
            if (!root) return nullptr;
            const auto last = linkedFileWriter
                ? linkedFileWriter->compoundTail(root) : root;
            if (last >= std::numeric_limits<std::uint32_t>::max() - 1u)
                return nullptr;
            const bool occupied = hasEmittedDwgObjectHandle(last + 1u);
            // A staged compound has explicit links on its parent and
            // SEQEND. Its following handle need not be reserved for an
            // implicit successor. Unstaged frames still require that slot.
            if (occupied && (!linkedFileWriter
                || !linkedFileWriter->hasExplicitLinkSlots(root))) return nullptr;
            advanceSeed |= !occupied && last + 1u == seed;
            auto* file = dynamic_cast<dwgWriter15File*>(this);
            if (file && !file->orderMembers(entityHandleScratch)) return nullptr;
        }
        return &entityHandleScratch;
    };
    for (const PendingUserBlock& block : m_userBlocks) {
        const auto* entityHandles = orderedEntities(block.entityHandles);
        if (!entityHandles)
            return fail();
        struct PlannedBlockRecordScope {
            bool& flag; bool old;
            PlannedBlockRecordScope(bool& value, bool active) : flag(value), old(value) { if (active) flag = true; }
            ~PlannedBlockRecordScope() { flag = old; }
        } plannedRecord(m_legacyPlannedFrameWriting, m_legacyEmptyBlockActive
                        && block.blockRecordHandle == m_legacyEmptyBlock.blockRecordHandle);
        if (!emitBlockRecord(block.blockRecordHandle, block.name,
                             block.basePoint, block.blockHandle,
                             block.endBlockHandle, *entityHandles,
                             block.insertHandles,
                             block.insUnits,
                             block.hasWriteMetadata
                                 ? &block.writeMetadata : nullptr,
                             block.layoutHandle))
            return fail();
        if (m_emittedDwgBlockRecords.size() == 1
            && consumeWriteFailurePointForTest(kAfterFirstBlockRecord))
            return fail();
    }

    // Modelspace and paperspace records are emitted only after the entity
    // callback has supplied every member of their owned-handle lists. Their
    // entities use ownerless entmode 2/1; the BLOCK_RECORD list is the
    // authoritative reachability graph.
    const DRW_Coord origin{0.0, 0.0, 0.0};
    const auto* model = orderedEntities(m_modelSpaceEntityHandles);
    if (!model || !emitBlockRecord(
            reservedHandle::BLOCK_MODEL_SPACE, "*Model_Space", origin,
            reservedHandle::BLOCK_MODEL_ENTITY, reservedHandle::BLOCK_MODEL_END,
            *model, m_modelSpaceInsertHandles, 0, nullptr, modelLayoutHandle))
        return fail();
    const auto* paper = orderedEntities(m_paperSpaceEntityHandles);
    if (!paper || !emitBlockRecord(
            reservedHandle::BLOCK_PAPER_SPACE, "*Paper_Space", origin,
            reservedHandle::BLOCK_PAPER_ENTITY, reservedHandle::BLOCK_PAPER_END,
            *paper, m_paperSpaceInsertHandles, 0, nullptr, paperLayoutHandle))
        return fail();

    // BLOCK_CONTROL: numEntries = user blocks count; +2 phantoms for
    // MODEL_SPACE + PAPER_SPACE are appended to the child handle list.
    std::vector<std::uint32_t> children;
    children.reserve(m_userBlocks.size() + 2);
    for (const PendingUserBlock& block : m_userBlocks)
        children.push_back(block.blockRecordHandle);
    children.push_back(reservedHandle::BLOCK_MODEL_SPACE);
    children.push_back(reservedHandle::BLOCK_PAPER_SPACE);

    dwgBufferW& body = beginObject(reservedHandle::BLOCK_CONTROL);
    body.putObjType(m_version, DRW::DwgBlockControlObjectType);
    if (m_version > DRW::AC1014 && m_version < DRW::AC1024) {
        body.putRawLong32(0);  // objSize stub (R2000/R2004 only)
    }
    body.putHandle(makeOwnHandle(reservedHandle::BLOCK_CONTROL));  // own handle: code 0 (plan 3.6)
    body.putBitShort(0);  // extDataSize
    body.putBitLong(0);   // numReactors
    if (m_version > DRW::AC1015) {
        body.putBit(0);   // xDictFlag=0 (R2004+)
    }
    if (m_version > DRW::AC1024) {
        body.putBit(0);   // Have binary data (AC1027+)
    }
    body.putBitLong(static_cast<std::int32_t>(m_userBlocks.size()));
    if (m_version > DRW::AC1018) {
        body.putBit(0);   // stringBit = 0 (R2007+)
    }
    dwgBufferW *hdlBuf = &body;
    // R2000-R2007 store a handle-start bit offset in the object header;
    // R2010+ uses a separate handle stream size. Stage these handles so each
    // version's finishObject assembles and records its boundary correctly.
    if (m_version > DRW::AC1014) {
        m_objectHandles.reset();
        hdlBuf = &m_objectHandles;
    }
    hdlBuf->putHandle(makeSoftPointer(0)); // NullH (typed soft pointer)
    hdlBuf->putHandle(makeHardOwner(0));  // XDic null
    for (std::size_t index = 0; index < children.size(); ++index) {
        const std::uint32_t handle = children[index];
        const bool isModelOrPaperSpace = index >= m_userBlocks.size();
        hdlBuf->putHandle(isModelOrPaperSpace
                              ? makeHardOwner(handle)
                              : makeSoftOwner(handle));
    }
    finishObject();
    if (objectWriteFailed())
        return fail();
    if (advanceSeed) {
        try {
            m_handles.reserveForWrite(seed);
        } catch (...) {
            return fail();
        }
    }
    m_blockControlEmitted = true;
    m_dwgBlockStructureComplete = true;
    return true;
}

bool dwgWriter15::emitBlockEntity(std::uint32_t handle,
                                  const std::string& name, bool isEnd) {
    DRW_Block bk;
    bk.handle = handle;
    // These built-in paper-space boundary entities have no explicit owner;
    // their common entity mode therefore identifies their paper-space owner.
    if (handle == reservedHandle::BLOCK_PAPER_ENTITY
        || handle == reservedHandle::BLOCK_PAPER_END)
        bk.space = DRW::PaperSpace;
    bk.layerH.ref = DRW::DwgLayer0Handle;
    bk.color = 256;  // BYLAYER
    bk.name = name;
    bk.setIsEnd(isEnd);
    dwgBufferW& body = beginObject(handle);
    if (m_version > DRW::AC1018) {
        m_objectStrings.reset();
        m_objectHandles.reset();
        if (!bk.encodeDwg(m_version, &body, 0, &m_objectStrings,
                          &m_objectHandles)) {
            m_frameWriteError = true;
            return false;
        }
    } else if (m_version > DRW::AC1014) {
        m_objectHandles.reset();
        ScopedDwgLegacyEntityLinks links(
            m_legacyModelChainActive ? &body : nullptr,
            m_legacyModelChainActive ? &m_objectHandles : nullptr, 0, 0);
        if (!bk.encodeDwg(m_version, &body, 0, nullptr, &m_objectHandles)) {
            m_frameWriteError = true;
            return false;
        }
    } else {
        if (!bk.encodeDwg(m_version, &body, 0)) {
            m_frameWriteError = true;
            return false;
        }
    }
    finishObject();
    if (objectWriteFailed())
        return false;
    m_emittedDwgBlockEntityHandles.insert(handle);
    return true;
}

bool dwgWriter15::emitBlockRecord(std::uint32_t handle,
                                  const std::string& name,
                                  const DRW_Coord& basePoint,
                                  std::uint32_t blockHandle,
                                  std::uint32_t endBlockHandle,
                                  const std::vector<std::uint32_t>& entityHandles,
                                  const std::vector<std::uint32_t>& insertHandles,
                                  int insUnits,
                                  const DwgBlockRecordWriteMetadata* metadata,
                                  std::uint32_t layoutHandle) {
    // Match every metadata spelling that can serialize the selected scalar
    // and string bits. R2007+ does not encode xrefIndex or flag bits 32/64.
    const bool selectedMetadata = metadata == nullptr ||
        ((metadata->flags & 31) == 0 && !metadata->xrefUnloaded &&
         metadata->xrefPath.empty() && metadata->description.empty() &&
         metadata->previewData.empty() && !metadata->canExplode && metadata->blockScaling == 0u);
    const bool scopedSelectedRecord = m_version == DRW::AC1024 && selectedMetadata &&
        insUnits == 0 && layoutHandle == 0u && insertHandles.empty() &&
        basePoint.x == 0.0 && basePoint.y == 0.0 && basePoint.z == 0.0 &&
        ((handle == DRW::DwgModelSpaceBlockRecordHandle && name == "*Model_Space" &&
          blockHandle == 0x1bu && endBlockHandle == 0x1cu &&
          entityHandles.size() == 1u && entityHandles.front() == 0x36u) ||
         (handle == DRW::DwgPaperSpaceBlockRecordHandle && name == "*Paper_Space" &&
          blockHandle == 0x1du && endBlockHandle == 0x1eu && entityHandles.empty()));
    const auto emit = [&]() -> bool {
    if (entityHandles.size() > dwgSafety::MaxOwnedObjectCount
        || insertHandles.size() > dwgSafety::MaxOwnedObjectCount)
        return false;
    const int flags = metadata == nullptr ? 0 : metadata->flags;
    const bool blockIsXref = (flags & 4) != 0;
    const bool xrefOverlaid = (flags & 8) != 0;
    if ((blockIsXref || xrefOverlaid) && !entityHandles.empty())
        return false;
    if (metadata != nullptr && metadata->xrefUnloaded && !blockIsXref)
        return false;
    if (metadata != nullptr
        && metadata->previewData.size() > kMaxDwgBlockRecordPreviewBytes)
        return false;
    dwgBufferW& body = beginObject(handle);

    // Common table-entry preamble.
    body.putObjType(m_version, DRW::DwgBlockRecordObjectType);
    if (m_version > DRW::AC1014 && m_version < DRW::AC1024) {
        body.putRawLong32(0);              // objSize stub (R2000/R2004 only)
    }
    body.putHandle(makeOwnHandle(handle));  // own handle: code 0 (plan 3.6)
    body.putBitShort(0);                   // extDataSize
    body.putBitLong(0);                    // numReactors
    if (m_version > DRW::AC1015) {
        body.putBit(0);                    // xDictFlag=0 (R2004+)
    }
    if (m_version > DRW::AC1024) {
        body.putBit(0);                    // Have binary data (AC1027+)
    }

    // Block_Record body — mirrors DRW_Block_Record::parseDwg. AC1015/AC1018
    // keep strings inline but use objSize for the trailing handle stream.
    dwgBufferW *strBuf = (m_version > DRW::AC1018) ? &m_objectStrings : &body;
    dwgBufferW *hdlBuf = (m_version > DRW::AC1014) ? &m_objectHandles : &body;
    if (m_version > DRW::AC1018) {
        m_objectStrings.reset();
    }
    if (m_version > DRW::AC1014) {
        m_objectHandles.reset();
    }

    strBuf->putVariableText(m_version, name);
    if (m_version > DRW::AC1018) {
        // R2007 derives is_xref_ref from the table-record form and stores
        // only the BS resolved-state value. The dependent bit is derived
        // only when that value is 256; it is not emitted separately.
        body.putBitShort((flags & 16) != 0 ? 256u : 0u);
    } else {
        body.putBit((flags & 64) != 0);    // XREF reference state
        const std::uint16_t xrefIndexPlusOne = metadata != nullptr
            && metadata->xrefIndex >= 0
            ? static_cast<std::uint16_t>(metadata->xrefIndex + 1) : 0u;
        body.putBitShort(xrefIndexPlusOne);
        body.putBit((flags & 16) != 0);    // XREF dependent state
    }
    body.putBit((flags & 1) != 0);         // anonymous (*U)
    body.putBit((flags & 2) != 0);         // has attribute definitions
    body.putBit(blockIsXref);
    body.putBit(xrefOverlaid);
    if (m_version > DRW::AC1014) {
        // ODA §20.4.52 stores zero for a loaded XREF. This is the separate
        // BLOCK group-71 unload state, not DXF group-70 bit 32 (resolved).
        const bool xrefUnloaded = blockIsXref && metadata != nullptr
            && metadata->xrefUnloaded;
        body.putBit(xrefUnloaded);
    }
    if (m_version > DRW::AC1015 && !blockIsXref && !xrefOverlaid) {
        body.putBitLong(static_cast<std::int32_t>(entityHandles.size()));
    }
    body.put3BitDouble(basePoint);         // basePoint 3BD
    strBuf->putVariableText(m_version,
                            metadata == nullptr ? std::string{}
                                                : metadata->xrefPath);
    for (std::size_t index = 0; index < insertHandles.size(); ++index) {
        body.putRawChar8(1);               // one RC marker per INSERT
    }
    body.putRawChar8(0);                   // insertCount terminator (R2000+)
    strBuf->putVariableText(m_version,
                            metadata == nullptr ? std::string{}
                                                : metadata->description);
    const std::size_t previewSize = metadata == nullptr
        ? 0u : metadata->previewData.size();
    body.putBitLong(static_cast<std::int32_t>(previewSize));
    if (previewSize != 0u)
        body.putBytes(metadata->previewData.data(), previewSize);
    if (m_version > DRW::AC1018) {
        body.putBitShort(static_cast<std::uint16_t>(insUnits));
        body.putBit(metadata != nullptr && metadata->canExplode);
        body.putRawChar8(metadata == nullptr ? 0u
                                              : metadata->blockScaling);
    }

    // Handle stream.
    hdlBuf->putHandle(makeSoftPointer(reservedHandle::BLOCK_CONTROL)); // parent
    hdlBuf->putHandle(makeHardOwner(0));                              // XDic null
    hdlBuf->putHandle(makeHardPointer(0)); // ODA specifies NULL here.
    hdlBuf->putHandle(makeHardOwner(blockHandle));                    // BLOCK entity
    if (m_version <= DRW::AC1015 && !blockIsXref && !xrefOverlaid) {
        const std::uint32_t first = entityHandles.empty() ? 0 : entityHandles.front();
        const std::uint32_t last = entityHandles.empty() ? 0 : entityHandles.back();
        hdlBuf->putHandle(makeSoftPointer(first));
        hdlBuf->putHandle(makeSoftPointer(last));
    } else if (!blockIsXref && !xrefOverlaid) {
        for (std::uint32_t entityHandle : entityHandles)
            hdlBuf->putHandle(makeHardOwner(entityHandle));
    }
    hdlBuf->putHandle(makeHardOwner(endBlockHandle)); // ENDBLK entity
    for (std::uint32_t insertHandle : insertHandles)
        hdlBuf->putHandle(makeSoftPointer(insertHandle));
    hdlBuf->putHandle(makeHardPointer(layoutHandle)); // associated LAYOUT

    finishObject();
    if (objectWriteFailed())
        return false;
    DRW::DwgBlockWriteRecord result;
    result.blockRecordHandle = handle;
    result.blockHandle = blockHandle;
    result.endBlockHandle = endBlockHandle;
    result.entityHandles = entityHandles;
    result.insertHandles = insertHandles;
    m_emittedDwgBlockRecords.push_back(std::move(result));
    return true;
    };
    if (!scopedSelectedRecord) return emit();
    return emitWithFrameCheckpoint(emit);
}

// --- Shared preamble helper for full table-record emitters -----------------
// Writes OT + objSize stub (R2000/R2004) + own-handle + extDataSize +
// numReactors + xDictFlag.  Sets up strBuf/hdlBuf for AC1024 three-stream;
// caller passes back the strBuf/hdlBuf pointers via the out-params so the
// subsequent encodeDwg call lands its strings/handles in the right buffer.
bool drw_detail::emitRecordPreamble(dwgBufferW& body, DRW::Version version,
                                std::uint16_t otype, std::uint32_t handle,
                                dwgBufferW& strBuf, dwgBufferW& hdlBuf,
                                dwgBufferW*& sb, dwgBufferW*& hb,
                                std::int32_t numReactors,
                                std::uint8_t xDictFlag,
                                bool hasDsData,
                                const std::vector<DRW_Variant*>* extData,
                                const std::vector<DRW_Entity::PendingHandleRef>* appIdRefs,
                                const std::vector<DRW_Entity::PendingHandleRef>* layerRefs,
                                std::uint16_t codePage) {
    body.putObjType(version, otype);
    if (version > DRW::AC1014 && version < DRW::AC1024)
        body.putRawLong32(0);
    // The object's OWN handle at the start of the object data must use code 0
    // (handle-holder), not a code-4 reference: a code-4 here desyncs the whole
    // object on read ("Invalid object handle ... @7.2"). The control objects via
    // emitControlObject already use makeOwnHandle; the table records did not.
    // (write-review / plan 3.6)
    body.putHandle(makeOwnHandle(handle));
    if (extData == nullptr) {
        body.putBitShort(0);
    } else if (appIdRefs == nullptr || layerRefs == nullptr
               || !DRW_Entity::encodeDwgEed(version, *extData, *appIdRefs,
                                             *layerRefs, codePage, body)) {
        return false;
    }
    body.putBitLong(numReactors);
    if (version > DRW::AC1015)
        body.putBit(xDictFlag);   // xDictFlag
    if (version > DRW::AC1024)
        body.putBit(hasDsData ? 1 : 0);   // Have binary data (AC1027+)
    if (version > DRW::AC1018) {
        strBuf.reset();
        sb = &strBuf;
    } else {
        sb = &body;
    }
    if (version > DRW::AC1014) {
        hdlBuf.reset();
        hb = &hdlBuf;
    } else {
        hb = &body;
    }
    return body.isGood();
}

// Historically these functions have external linkage even though they are
// not installed API. Keep their symbols and the handle helper's from_chars
// failure behavior until the same-major ABI baseline is settled.
bool readDwgRepresentableTableAppDataHandle(const DRW_Variant& value,
                                            int expectedCode,
                                            std::uint32_t& handle) {
    if (value.code() != expectedCode || value.type() != DRW_Variant::STRING
        || value.content.s == nullptr || value.content.s->empty())
        return false;
    const std::string& text = *value.content.s;
    const char* const end = text.data() + text.size();
    return DxfHex::parsePrefix(text.data(), end, handle) == end;
}

bool hasOnlyRepresentedTableAppData(const DRW_TableEntry& entry) {
    return dwgAppData::isRepresented(entry.appData, entry.reactorHandles,
                                     entry.xDictHandle,
                                     &readDwgRepresentableTableAppDataHandle);
}

bool dwgWriter15::finishTableRecord(std::uint32_t handle) {
    finishObject();
    if (objectWriteFailed())
        return false;
    m_emittedDwgTableRecordHandles.insert(handle);
    if (m_emittedDwgTableRecordHandles.size() == 1
        && consumeWriteFailurePointForTest(kAfterFirstDeferredTableRecord))
        return false;
    return true;
}

bool dwgWriter15::getEmittedDwgTableRecordHandles(
    std::vector<std::uint32_t>& handles) const {
    handles.clear();
    if (!m_dwgTableRecordsComplete)
        return false;
    handles.assign(m_emittedDwgTableRecordHandles.cbegin(),
                   m_emittedDwgTableRecordHandles.cend());
    return true;
}

bool dwgWriter15::getEmittedDwgTableControlHandles(
    std::vector<std::uint32_t>& handles) const {
    handles.clear();
    if (!m_dwgTableRecordsComplete)
        return false;
    handles.assign(m_emittedDwgTableControlHandles.cbegin(),
                   m_emittedDwgTableControlHandles.cend());
    return true;
}

bool dwgWriter15::ensurePendingDwgDictionaryIndexes() const {
    if (m_pendingDwgDictionaryIndexesReady)
        return true;

    std::unordered_set<std::string> namedObjectNames;
    std::unordered_set<std::uint32_t> namedObjectChildHandles;
    std::unordered_set<std::string> groupNames;
    std::unordered_set<std::uint32_t> groupHandles;
    try {
        namedObjectNames.reserve(
            m_pendingDwgNamedObjectDictionaryEntries.size());
        namedObjectChildHandles.reserve(
            m_pendingDwgNamedObjectDictionaryEntries.size());
        groupNames.reserve(m_pendingDwgGroupDictionaryEntries.size());
        groupHandles.reserve(m_pendingDwgGroupDictionaryEntries.size());
        std::uint32_t plotStyleHandle = 0;
        for (const auto& entry : m_pendingDwgNamedObjectDictionaryEntries) {
            const bool isPlotStyle = isPlotStyleDictionaryKey(entry.name);
            if (entry.name.empty() || entry.childHandle == 0
                || !namedObjectNames.insert(entry.name).second
                || (isPlotStyle && (entry.childHandle == DRW::NoHandle
                                    || plotStyleHandle != 0
                                    || namedObjectChildHandles.count(entry.childHandle) != 0))
                || (!isPlotStyle && plotStyleHandle != 0
                    && entry.childHandle == plotStyleHandle))
                return false;
            namedObjectChildHandles.insert(entry.childHandle);
            if (isPlotStyle) plotStyleHandle = entry.childHandle;
        }
        for (const auto& entry : m_pendingDwgGroupDictionaryEntries) {
            const std::string key = toUpperCase(entry.name);
            if (key.empty() || entry.childHandle == 0
                || entry.childHandle == DRW::NoHandle
                || !groupNames.insert(key).second
                || !groupHandles.insert(entry.childHandle).second)
                return false;
        }
    } catch (const std::exception&) {
        return false;
    }

    m_pendingDwgNamedObjectDictionaryNames.swap(namedObjectNames);
    m_pendingDwgNamedObjectDictionaryChildHandles.swap(
        namedObjectChildHandles);
    m_pendingDwgGroupNames.swap(groupNames);
    m_pendingDwgGroupHandles.swap(groupHandles);
    m_pendingDwgDictionaryIndexesReady = true;
    return true;
}

void dwgWriter15::invalidatePendingDwgDictionaryIndexes() noexcept {
    m_pendingDwgNamedObjectDictionaryNames.clear();
    m_pendingDwgNamedObjectDictionaryChildHandles.clear();
    m_pendingDwgGroupNames.clear();
    m_pendingDwgGroupHandles.clear();
    m_pendingDwgDictionaryIndexesReady = false;
}

bool dwgWriter15::ensurePendingViewportEntityHeaderIndex() const {
    if (m_pendingViewportEntityHeaderIndexReady)
        return true;

    std::unordered_set<std::uint32_t> handles;
    try {
        handles.reserve(m_pendingViewportEntityHeaders.size());
        for (const auto& entry : m_pendingViewportEntityHeaders)
            handles.insert(entry.first);
    } catch (const std::exception&) {
        return false;
    }

    m_pendingViewportEntityHeaderHandles.swap(handles);
    m_pendingViewportEntityHeaderIndexReady = true;
    return true;
}

void dwgWriter15::invalidatePendingViewportEntityHeaderIndex() noexcept {
    m_pendingViewportEntityHeaderHandles.clear();
    m_pendingViewportEntityHeaderIndexReady = false;
}

bool dwgWriter15::ensureEmittedDwgGroupEntryIndex() const {
    if (m_emittedDwgGroupEntryIndexReady)
        return true;

    std::unordered_map<std::uint32_t, std::size_t> indexes;
    try {
        indexes.reserve(m_emittedDwgGroupDictionaryEntries.size());
        for (std::size_t index = 0;
             index < m_emittedDwgGroupDictionaryEntries.size(); ++index) {
            if (!indexes.emplace(
                    m_emittedDwgGroupDictionaryEntries[index].childHandle,
                    index).second)
                return false;
        }
    } catch (const std::exception&) {
        return false;
    }

    m_emittedDwgGroupEntryIndexes.swap(indexes);
    m_emittedDwgGroupEntryIndexReady = true;
    return true;
}

void dwgWriter15::invalidateEmittedDwgGroupEntryIndex() noexcept {
    m_emittedDwgGroupEntryIndexes.clear();
    m_emittedDwgGroupEntryIndexReady = false;
}

bool dwgWriter15::ensureEmittedDwgGroupFrameIndex() const {
    if (m_emittedDwgGroupFrameIndexReady)
        return true;

    std::unordered_set<std::uint32_t> handles;
    try {
        handles.reserve(m_emittedDwgGroupFrames.size());
        for (const auto& entry : m_emittedDwgGroupFrames) {
            if (!handles.insert(entry.childHandle).second)
                return false;
        }
    } catch (const std::exception&) {
        return false;
    }

    m_emittedDwgGroupFrameHandles.swap(handles);
    m_emittedDwgGroupFrameIndexReady = true;
    return true;
}

void dwgWriter15::invalidateEmittedDwgGroupFrameIndex() noexcept {
    m_emittedDwgGroupFrameHandles.clear();
    m_emittedDwgGroupFrameIndexReady = false;
}

bool dwgWriter15::registerDwgNamedObjectDictionaryEntry(
    const std::string& name, std::uint32_t childHandle) {
    if (isLegacyModelChainHandle(childHandle)) {
        m_legacyModelChainConflict = true;
        return false;
    }
    std::string normalizedName;
    try {
        normalizedName = toUpperCase(name);
    } catch (const std::exception&) {
        return false;
    }
    const bool plotSettingsEntry = normalizedName == "ACAD_PLOTSETTINGS";
    const bool plotStyleEntry = isPlotStyleDictionaryKey(name);
    const bool materialEntry = normalizedName == "ACAD_MATERIAL";
    if (defaultDwgMaterialGraphActive()
        && (materialEntry || std::find(m_defaultMaterialHandles.begin(),
              m_defaultMaterialHandles.end(), childHandle) != m_defaultMaterialHandles.end())) {
        m_defaultMaterialConflict = true;
        return false;
    }

    if (m_dwgTableRecordsComplete || name.empty() || childHandle == 0
        || (m_defaultPlotStylePlaceholderHandle != 0
            && childHandle == m_defaultPlotStylePlaceholderHandle)
        || (plotStyleEntry && childHandle == DRW::NoHandle)
        || childHandle == DRW::DwgNamedObjectsDictionaryHandle
        || childHandle == DRW::DwgAcadGroupDictionaryHandle
        || normalizedName == "ACAD_GROUP"
        || (plotSettingsEntry && m_plotSettingsDictionaryHandle != 0)
        || !ensurePendingDwgDictionaryIndexes()
        || m_pendingDwgGroupHandles.find(childHandle)
            != m_pendingDwgGroupHandles.end()
        || m_pendingDwgNamedObjectDictionaryNames.find(name)
            != m_pendingDwgNamedObjectDictionaryNames.end()) {
        return false;
    }
    // Only this reserved root key is case-folded here. A plotstyle dictionary
    // must have one unambiguous NOD key and cannot alias another root child.
    // Preserve every unrelated key's existing admission behavior.
    if (plotStyleEntry
        || m_pendingDwgNamedObjectDictionaryChildHandles.count(childHandle) != 0) {
        for (const auto& entry : m_pendingDwgNamedObjectDictionaryEntries) {
            const bool existingPlotStyle = isPlotStyleDictionaryKey(entry.name);
            if ((plotStyleEntry && existingPlotStyle)
                || ((plotStyleEntry || existingPlotStyle)
                    && entry.childHandle == childHandle))
                return false;
        }
    }
    try {
        m_handles.reserve(childHandle);
        const auto nameResult = m_pendingDwgNamedObjectDictionaryNames.insert(
            name);
        if (!nameResult.second)
            return false;
        const auto handleResult =
            m_pendingDwgNamedObjectDictionaryChildHandles.insert(childHandle);
        try {
            m_pendingDwgNamedObjectDictionaryEntries.push_back(
                {name, childHandle});
            if (plotSettingsEntry)
                m_plotSettingsDictionaryHandle = childHandle;
        } catch (...) {
            m_pendingDwgNamedObjectDictionaryNames.erase(nameResult.first);
            if (handleResult.second)
                m_pendingDwgNamedObjectDictionaryChildHandles.erase(
                    handleResult.first);
            return false;
        }
    } catch (const std::exception&) {
        return false;
    }
    return true;
}

bool dwgWriter15::stageDefaultDwgMaterialGraph() {
    static_assert(std::is_nothrow_move_assignable<HandleAllocator>::value,
                  "failed material admission must restore allocator state");
    if ((m_version != DRW::AC1021 && m_version != DRW::AC1024
         && m_version != DRW::AC1027 && m_version != DRW::AC1032)
        || ((m_version == DRW::AC1027 || m_version == DRW::AC1032)
            && m_defaultPlotStylePlaceholderHandle == 0)
        || m_dwgClassesFrozen || m_dwgClassManifestPrepared
        || m_sectionOffsets.count(recno::HEADER) || m_sectionOffsets.count(recno::CLASSES)
        || m_dwgTableRecordsComplete || defaultDwgMaterialGraphActive()
        || hasRawDwgSections() || !m_rawClassNumRemap.empty() || !m_rawObjectOverrides.empty())
        return false;
    for (const auto& definition : m_dwgClassDefinitions)
        if (definition.m_className == "AcDbMaterial"
            || definition.m_recordName == "MATERIAL") return false;
    try {
        for (const auto& entry : m_pendingDwgNamedObjectDictionaryEntries)
            if (toUpperCase(entry.name) == "ACAD_MATERIAL") return false;

        CompoundWriteCheckpoint checkpoint = checkpointPublicTransaction();
        HandleAllocator allocator = m_handles;
        const auto fail = [this, &checkpoint, &allocator] {
            m_handles = std::move(allocator);
            try { rollbackCompoundWrite(checkpoint); }
            catch (...) { m_frameWriteError = true; }
            return false;
        };
        try {
            std::array<std::uint32_t, 4> handles{};
            for (auto& handle : handles) {
                handle = m_handles.next();
                if (handle == 0 || handle == DRW::NoHandle) return fail();
            }
            if (!registerDwgNamedObjectDictionaryEntry("ACAD_MATERIAL", handles[0]))
                return fail();
            DwgClassDefinition definition;
            definition.m_classNum = nextFreeCustomClassNum();
            definition.m_proxyFlag = 0x481;
            definition.m_appName = "ObjectDBX Classes";
            definition.m_className = "AcDbMaterial";
            definition.m_recordName = "MATERIAL";
            definition.m_entityFlagRaw = 0x1f3;
            definition.m_dwgVersion = 23;
            definition.m_maintenanceVersion = 14;
            for (std::size_t i = 1; i < handles.size(); ++i)
                if (!registerTypedObjectClass(definition, handles[i])) return fail();
            m_defaultMaterialHandles = handles;
            return true;
        } catch (...) { return fail(); }
    } catch (...) { return false; }
}

bool dwgWriter15::stageDefaultDwgPlotStyleGraph() {
    static_assert(std::is_nothrow_move_assignable<HandleAllocator>::value,
                  "failed graph admission must restore allocator state");
    if (m_version < DRW::AC1015 || m_version > DRW::AC1032
        || m_dwgClassesFrozen || m_dwgClassManifestPrepared
        || m_sectionOffsets.find(recno::HEADER) != m_sectionOffsets.end()
        || m_sectionOffsets.find(recno::CLASSES) != m_sectionOffsets.end()
        || m_dwgTableRecordsComplete || m_defaultPlotStyleDictionaryHandle != 0)
        return false;
    // Unlike ordinary write rollback, failed admission must not retain these
    // private identities: no caller has received the planning callback yet.
    try {
        CompoundWriteCheckpoint checkpoint = checkpointPublicTransaction();
        HandleAllocator allocator = m_handles;
        const auto fail = [this, &checkpoint, &allocator] {
            m_handles = std::move(allocator);
            try {
                rollbackCompoundWrite(checkpoint);
            } catch (...) {
                m_frameWriteError = true;
            }
            return false;
        };
        try {
            const std::uint32_t dictionaryHandle = m_handles.next();
            const std::uint32_t placeholderHandle = m_handles.next();
            if (dictionaryHandle == 0 || dictionaryHandle == DRW::NoHandle
                || placeholderHandle == 0 || placeholderHandle == DRW::NoHandle
                || dictionaryHandle == placeholderHandle
                || !registerDwgNamedObjectDictionaryEntry("ACAD_PLOTSTYLENAME", dictionaryHandle)
                || !registerDictionaryWithDefaultObjectClass(dictionaryHandle))
                return fail();
            m_defaultPlotStyleDictionaryHandle = dictionaryHandle;
            m_defaultPlotStylePlaceholderHandle = placeholderHandle;
            return true;
        } catch (...) {
            return fail();
        }
    } catch (...) {
        // Copying the checkpoint or allocator happens before any mutation.
        return false;
    }
}

bool dwgWriter15::registerPlotSettingsObjectClass(std::uint32_t handle) {
    if (m_deferredPlotSettingsDictionary) {
        if (handle == 0)
            return dwgWriter::registerPlotSettingsObjectClass(0);
        return dwgWriter::registerPlotSettingsObjectClass(handle);
    }

    // A caller-supplied PLOTSETTINGS dictionary is already part of the
    // source graph. Keep its records and key associations on that path.
    if (m_plotSettingsDictionaryHandle != 0) {
        if (handle == 0)
            return false;
        return dwgWriter::registerPlotSettingsObjectClass(handle);
    }

    if (m_dwgTableRecordsComplete || m_dwgClassesFrozen)
        return false;

    const CompoundWriteCheckpoint checkpoint = checkpointPublicTransaction();
    // Reserve an explicit object identity before allocating the dictionary
    // handle, so the generated owner cannot collide with a selected record.
    if (handle != 0
        && !dwgWriter::registerPlotSettingsObjectClass(handle)) {
        rollbackCompoundWrite(checkpoint);
        return false;
    }
    const std::uint32_t dictionaryHandle = m_handles.next();
    if (dictionaryHandle == 0
        || !registerDwgNamedObjectDictionaryEntry(
            "ACAD_PLOTSETTINGS", dictionaryHandle)) {
        rollbackCompoundWrite(checkpoint);
        return false;
    }
    m_deferredPlotSettingsDictionary = true;
    if (handle == 0
        && !dwgWriter::registerPlotSettingsObjectClass(0)) {
        rollbackCompoundWrite(checkpoint);
        return false;
    }
    return true;
}

bool dwgWriter15::registerDwgGroupDictionaryEntry(
    const std::string& name, std::uint32_t groupHandle) {
    if (isLegacyModelChainHandle(groupHandle)) {
        m_legacyModelChainConflict = true;
        return false;
    }
    if (defaultDwgMaterialGraphActive()
        && std::find(m_defaultMaterialHandles.begin(), m_defaultMaterialHandles.end(),
                     groupHandle) != m_defaultMaterialHandles.end()) {
        m_defaultMaterialConflict = true;
        return false;
    }

    if (m_dwgTableRecordsComplete || name.empty() || groupHandle == 0
        || (m_defaultPlotStylePlaceholderHandle != 0
            && groupHandle == m_defaultPlotStylePlaceholderHandle)
        || groupHandle == DRW::NoHandle
        || groupHandle == DRW::DwgNamedObjectsDictionaryHandle
        || groupHandle == DRW::DwgAcadGroupDictionaryHandle
        || m_pendingDwgGroupDictionaryEntries.size()
            >= DRW_Dictionary::kMaxEntries
        || !ensurePendingDwgDictionaryIndexes()) {
        return false;
    }

    std::string key;
    try {
        key = toUpperCase(name);
    } catch (const std::exception&) {
        return false;
    }
    if (key.empty()
        || m_pendingDwgGroupNames.find(key) != m_pendingDwgGroupNames.end()
        || m_pendingDwgGroupHandles.find(groupHandle)
            != m_pendingDwgGroupHandles.end()
        || m_pendingDwgNamedObjectDictionaryChildHandles.find(groupHandle)
            != m_pendingDwgNamedObjectDictionaryChildHandles.end()) {
        return false;
    }

    try {
        m_handles.reserve(groupHandle);
        const auto nameResult = m_pendingDwgGroupNames.insert(key);
        if (!nameResult.second)
            return false;
        const auto handleResult =
            m_pendingDwgGroupHandles.insert(groupHandle);
        try {
            m_pendingDwgGroupDictionaryEntries.push_back({name, groupHandle});
        } catch (...) {
            m_pendingDwgGroupNames.erase(nameResult.first);
            if (handleResult.second)
                m_pendingDwgGroupHandles.erase(handleResult.first);
            return false;
        }
    } catch (const std::exception&) {
        return false;
    }
    return true;
}

bool dwgWriter15::getEmittedDwgNamedObjectDictionaryEntries(
    std::vector<DRW::DwgNamedObjectDictionaryEntry>& entries) const {
    entries.clear();
    if (!m_dwgNamedObjectDictionaryComplete)
        return false;
    entries = m_emittedDwgNamedObjectDictionaryEntries;
    return true;
}

bool dwgWriter15::validateDwgNamedObjectDictionaryEntries() const {
    if (!m_dwgNamedObjectDictionaryComplete
        || !m_dwgGroupDictionaryComplete
        || (m_deferredPlotSettingsDictionary
            && !m_deferredPlotSettingsDictionaryEmitted)
        || m_defaultMaterialConflict
        || (defaultDwgMaterialGraphActive() && !m_defaultMaterialGraphEmitted)
        || (m_defaultPlotStyleDictionaryHandle != 0
            && (!m_defaultPlotStyleGraphEmitted
                || m_defaultPlotStylePlaceholderHandle == 0))
        || m_emittedDwgNamedObjectDictionaryEntries.empty()) {
        return false;
    }
    const auto hasSingleFrame = [this](std::uint32_t handle) {
        return hasEmittedDwgObjectHandle(handle);
    };
    if (!hasSingleFrame(DRW::DwgNamedObjectsDictionaryHandle)
        || !hasSingleFrame(DRW::DwgAcadGroupDictionaryHandle)) {
        return false;
    }
    if (m_defaultPlotStyleDictionaryHandle != 0
        && (!hasSingleFrame(m_defaultPlotStyleDictionaryHandle)
            || !hasSingleFrame(m_defaultPlotStylePlaceholderHandle)
            || std::count_if(m_emittedDwgNamedObjectDictionaryEntries.cbegin(),
                m_emittedDwgNamedObjectDictionaryEntries.cend(), [this](const auto& entry) {
                    return isPlotStyleDictionaryKey(entry.name)
                        && entry.childHandle == m_defaultPlotStyleDictionaryHandle;
                }) != 1))
        return false;

    if (defaultDwgMaterialGraphActive()) {
        for (const auto handle : m_defaultMaterialHandles)
            if (!hasSingleFrame(handle)) return false;
        if (std::count_if(m_emittedDwgNamedObjectDictionaryEntries.begin(),
              m_emittedDwgNamedObjectDictionaryEntries.end(), [this](const auto& entry) {
                  return toUpperCase(entry.name) == "ACAD_MATERIAL"
                      && entry.childHandle == m_defaultMaterialHandles[0];
              }) != 1) return false;
    }

    if (!m_canonicalLayerHandles.empty()) {
        // Other layers may otherwise collide with selected names after CAD
        // case folding or trimming, even when their byte spellings differ.
        if ((m_haveLayer0 && !canonicalLayerNameValid(m_layer0.name))
            || std::any_of(m_pendingLayers.begin(), m_pendingLayers.end(),
                [this](const auto& layer) { return !canonicalLayerNameValid(layer.second.name); }))
            return false;
        if ((m_version != DRW::AC1021 && m_version != DRW::AC1024
             && m_version != DRW::AC1027)
            || m_canonicalLayerHandles.size() > dwgSafety::MaxOwnedObjectCount
            || !m_canonicalPlotDictionarySeen || !m_canonicalPlaceholderSeen
            || m_canonicalPlotTarget == 0u || m_canonicalPlotDictionary == 0u
            || m_canonicalPlaceholderOwner != m_canonicalPlotDictionary
            || !hasSingleFrame(m_canonicalPlotTarget)
            || !hasSingleFrame(m_canonicalPlotDictionary)
            || std::count_if(m_emittedDwgNamedObjectDictionaryEntries.cbegin(),
                m_emittedDwgNamedObjectDictionaryEntries.cend(), [this](const auto& entry) {
                    return isPlotStyleDictionaryKey(entry.name)
                        && entry.childHandle == m_canonicalPlotDictionary;
                }) != 1) return false;
        for (const auto layer : m_canonicalLayerHandles)
            if (m_emittedDwgTableRecordHandles.count(layer) != 1u) return false;
    }

    std::set<std::string> names;
    for (const auto& entry : m_emittedDwgNamedObjectDictionaryEntries) {
        if (entry.name.empty() || entry.childHandle == 0
            || !names.insert(entry.name).second
            || !hasSingleFrame(entry.childHandle)) {
            return false;
        }
    }
    const auto group = m_emittedDwgNamedObjectDictionaryEntries.cbegin();
    if (group->name != "ACAD_GROUP"
        || group->childHandle != DRW::DwgAcadGroupDictionaryHandle
        || m_emittedDwgGroupDictionaryEntries
            != m_pendingDwgGroupDictionaryEntries
        || m_emittedDwgGroupFrames != m_pendingDwgGroupDictionaryEntries) {
        return false;
    }

    if (m_deferredPlotSettingsDictionary) {
        const auto plotSettingsEntry = std::find_if(
            m_emittedDwgNamedObjectDictionaryEntries.cbegin(),
            m_emittedDwgNamedObjectDictionaryEntries.cend(),
            [this](const DRW::DwgNamedObjectDictionaryEntry& entry) {
                return entry.name == "ACAD_PLOTSETTINGS"
                    && entry.childHandle
                        == m_plotSettingsDictionaryHandle;
            });
        if (m_plotSettingsDictionaryHandle == 0
            || plotSettingsEntry
                == m_emittedDwgNamedObjectDictionaryEntries.cend()
            || m_deferredPlotSettingsEntries.empty())
            return false;
    }

    std::set<std::string> groupNames;
    std::set<std::uint32_t> groupHandles;
    for (const auto& entry : m_pendingDwgGroupDictionaryEntries) {
        if (entry.name.empty() || entry.childHandle == 0
            || entry.childHandle == DRW::NoHandle
            || !groupNames.insert(toUpperCase(entry.name)).second
            || !groupHandles.insert(entry.childHandle).second
            || !hasSingleFrame(entry.childHandle)) {
            return false;
        }
    }
    return true;
}

bool dwgWriter15::getEmittedDwgBlockWriteResult(
    DRW::DwgBlockWriteResult& result) const {
    result = {};
    if (!m_dwgBlockStructureComplete)
        return false;
    result.blockControlHandle = DRW::DwgBlockControlHandle;
    result.blockEntityHandles.assign(m_emittedDwgBlockEntityHandles.cbegin(),
                                     m_emittedDwgBlockEntityHandles.cend());
    result.blockRecords = m_emittedDwgBlockRecords;
    return true;
}

// Shared body of the per-type table-record emitters below.  Each of them
// differs only in the DRW type it copies and the DWG object-type code it
// stamps into the preamble, so the sequence - copy, prepare common object
// state, prepare table-entry EED, open the object, write the standard
// preamble, encode the payload, finish the record - lives here once.
template <typename T>
bool dwgWriter15::emitTableRecord(std::uint32_t handle, const T& source,
                                  std::uint16_t objectType) {
    T object = source;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs))
        return false;
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(body, m_version, objectType, handle,
                            m_objectStrings, m_objectHandles, sb, hb,
                            object.reactorCount(), object.extensionDictionaryFlag(),
                            object.hasDataStorageBinaryData(), &object.extData,
                            &appIdRefs, &layerRefs, fileCodePageId()))
        return false;
    if constexpr (std::is_same_v<T, DRW_Dimstyle> || std::is_same_v<T, DRW_UCS>
                  || std::is_same_v<T, DRW_View>
                  || std::is_same_v<T, DRW_Vport> || std::is_same_v<T, DRW_Textstyle>
                  || std::is_same_v<T, DRW_AppId>) {
        if (!object.encodeDwgForWriter(m_version, &body, sb, hb, true))
            return false;
    } else if (!object.encodeDwg(m_version, &body, sb, hb)) {
        return false;
    }
    return finishTableRecord(handle);
}

bool dwgWriter15::emitLtypeRecord(std::uint32_t handle, const DRW_LType& lt) {
    const bool syntheticLegacy = m_version == DRW::AC1015
        && ((handle == reservedHandle::LTYPE_BYBLOCK && !m_haveLtypeByBlock)
            || (handle == reservedHandle::LTYPE_BYLAYER && !m_haveLtypeByLayer)
            || (handle == reservedHandle::LTYPE_CONTINUOUS && !m_haveLtypeContinuous));
    const std::string name = toUpperCase(lt.name);
    const bool custom = name != "BYBLOCK" && name != "BYLAYER"
        && name != "CONTINUOUS";
    if (!syntheticLegacy && !custom)
        return emitTableRecord(handle, lt, DRW::DwgLTypeObjectType);
    DRW_LType object = lt;
    if (custom) {
        // An absent extension dictionary has no handle slot in R2004+.
        // ODA expects typed null hard pointers for the remaining LTYPE slots.
        if (m_version >= DRW::AC1018 && object.xDictHandle == 0
            && object.extensionDictionaryFlag() == 0)
            object.setDwgCommonObjectState(object.reactorCount(), 1,
                                          object.hasDataStorageBinaryData());
        if (object.xrefBlockHandle.ref == 0)
            object.xrefBlockHandle.code = DRW::DwgHardPointer;
    }
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs))
        return false;
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb = nullptr, *hb = nullptr;
    if (!emitRecordPreamble(body, m_version, DRW::DwgLTypeObjectType, handle,
                            m_objectStrings, m_objectHandles, sb, hb,
                            object.reactorCount(), object.extensionDictionaryFlag(),
                            object.hasDataStorageBinaryData(), &object.extData,
                            &appIdRefs, &layerRefs, fileCodePageId())
        || !object.encodeDwgForWriter(m_version, &body, sb, hb, true))
        return false;
    return finishTableRecord(handle);
}

bool dwgWriter15::emitLayerRecord(std::uint32_t handle, const DRW_Layer& lay) {
    // Resolve linetype name to a handle before encoding.
    DRW_Layer layerCopy = lay;
    std::string ltUpper = toUpperCase(lay.lineType);
    auto ltIt = m_writingCtx.ltypeMap.find(ltUpper);
    if (ltIt != m_writingCtx.ltypeMap.end()) {
        layerCopy.lTypeH = makeHardPointer(ltIt->second);
    } else {
        layerCopy.lTypeH = makeHardPointer(reservedHandle::LTYPE_CONTINUOUS);
    }
    if (!prepareDwgCommonObjectState(layerCopy, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(layerCopy, appIdRefs, layerRefs))
        return false;

    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(body, m_version, DRW::DwgLayerObjectType, handle,
                            m_objectStrings, m_objectHandles, sb, hb,
                            layerCopy.reactorCount(),
                            layerCopy.extensionDictionaryFlag(),
                            layerCopy.hasDataStorageBinaryData(),
                            &layerCopy.extData, &appIdRefs, &layerRefs,
                            fileCodePageId()))
        return false;
    // ODA §20.4.54 requires role-bearing null handles for layer fields,
    // including caller-supplied layers in the paged formats.
    if (!layerCopy.encodeDwgForWriter(m_version, &body, sb, hb, true))
        return false;

    if (!finishTableRecord(handle)) return false;
    if (std::binary_search(m_canonicalLayerHandles.begin(),
                           m_canonicalLayerHandles.end(), handle)) {
        const std::array<std::pair<std::uint8_t, std::uint64_t>, 5> expected{{
            {DRW::DwgSoftPointer, DRW::DwgLayerControlHandle},
            {DRW::DwgHardPointer, 0u}, {DRW::DwgHardPointer, m_canonicalPlotTarget},
            {DRW::DwgHardPointer, m_defaultMaterialHandles[3]},
            {DRW::DwgHardPointer, layerCopy.lTypeH.ref}}};
        if (m_version == DRW::AC1027) {
            const std::array<std::pair<std::uint8_t, std::uint64_t>, 6> expectedR2013{{
                expected[0], expected[1], expected[2], expected[3], expected[4],
                {DRW::DwgHardPointer, 0u}}};
            if (!canonicalHandleTailMatches(m_lastDwgObjectFrame, m_version, handle,
                                            DRW::DwgLayerObjectType, expectedR2013))
                return false;
        } else if (!canonicalHandleTailMatches(m_lastDwgObjectFrame, m_version, handle,
                                               DRW::DwgLayerObjectType, expected)) {
            return false;
        }
    }
    return true;
}

bool dwgWriter15::emitStyleRecord(std::uint32_t handle, const DRW_Textstyle& ts) {
    return emitTableRecord(handle, ts, DRW::DwgStyleObjectType);
}

bool dwgWriter15::emitUcsRecord(std::uint32_t handle, const DRW_UCS& ucs) {
    return emitTableRecord(handle, ucs, DRW::DwgUcsObjectType);
}

bool dwgWriter15::emitViewRecord(std::uint32_t handle, const DRW_View& view) {
    return emitTableRecord(handle, view, DRW::DwgViewObjectType);
}

bool dwgWriter15::emitVportRecord(std::uint32_t handle, const DRW_Vport& vp) {
    return emitTableRecord(handle, vp, DRW::DwgVPortObjectType);
}

bool dwgWriter15::emitViewportEntityHeaderRecord(
    std::uint32_t handle, const DRW_ViewportEntityHeader& source) {
    // No typed DataStorage section is emitted for this table-side phase.
    // Do not serialize a presence bit that cannot be accounted for by the
    // OBJECTS replay ledger.
    if (m_version > DRW::AC1024 && source.hasDataStorageBinaryData())
        return false;
    DRW_ViewportEntityHeader header = source;
    const std::uint8_t effectiveXDictFlag = m_version > DRW::AC1015
        ? header.extensionDictionaryFlag() : 0;
    header.setDwgCommonObjectState(
        static_cast<std::int32_t>(header.reactorHandles.size()),
        effectiveXDictFlag, header.hasDataStorageBinaryData());
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(header, appIdRefs, layerRefs))
        return false;

    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb = nullptr;
    dwgBufferW *hb = nullptr;
    if (!emitRecordPreamble(
            body, m_version, DRW_ViewportEntityHeader::kDwgType, handle,
            m_objectStrings, m_objectHandles, sb, hb,
            static_cast<std::int32_t>(header.reactorHandles.size()),
            effectiveXDictFlag, header.hasDataStorageBinaryData(),
            &header.extData, &appIdRefs, &layerRefs, fileCodePageId()))
        return false;
    if (!drw_detail::encodeViewportHeader(header, m_version, &body, sb, hb, true))
        return false;
    return finishTableRecord(handle);
}

bool dwgWriter15::emitAppIdRecord(std::uint32_t handle, const DRW_AppId& ai) {
    return emitTableRecord(handle, ai, DRW::DwgAppIdObjectType);
}

bool dwgWriter15::emitDimstyleRecord(std::uint32_t handle, const DRW_Dimstyle& ds) {
    // DIMSTYLE's external-reference block handle is modeled but not yet
    // resolved into the writer's target block-record graph. Do not publish a
    // stale source handle into a newly assembled DWG.
    if (ds.xrefBlockHandle.ref != 0u
        && ds.xrefBlockHandle.ref != DRW::NoHandle)
        return false;
    const bool synthetic = handle == DRW::DwgStandardDimstyleHandle
        && !m_haveStandardDimstyle && m_version >= DRW::AC1015;
    if (!synthetic)
        return emitTableRecord(handle, ds, DRW::DwgDimStyleObjectType);
    DRW_Dimstyle object = ds;
    if (m_version == DRW::AC1015)
        object.dimtxstyH.ref = DRW::DwgStandardTextStyleHandle;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs))
        return false;
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb = nullptr, *hb = nullptr;
    if (!emitRecordPreamble(body, m_version, DRW::DwgDimStyleObjectType, handle,
                            m_objectStrings, m_objectHandles, sb, hb,
                            object.reactorCount(), object.extensionDictionaryFlag(),
                            object.hasDataStorageBinaryData(), &object.extData,
                            &appIdRefs, &layerRefs, fileCodePageId())
        || !object.encodeDwgForWriter(m_version, &body, sb, hb, true))
        return false;
    return finishTableRecord(handle);
}

bool dwgWriter15::emitAcDbPlaceholderObject(
    std::uint32_t handle, const DRW_AcDbPlaceholder& placeholder,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb, *hb;
    if (!emitRecordPreamble(
            body, m_version, dwgObjType::ACDBPLACEHOLDER, handle,
            m_objectStrings, m_objectHandles,
            sb, hb, placeholder.reactorCount(),
            placeholder.extensionDictionaryFlag(),
            placeholder.hasDataStorageBinaryData(), &placeholder.extData,
            &appIdRefs, &layerRefs, fileCodePageId())) {
        return false;
    }
    DRW_UNUSED(sb);
    const bool syntheticLegacy = m_version == DRW::AC1015
        && m_writingDefaultPlotStyleGraph
        && handle == m_defaultPlotStylePlaceholderHandle;
    if (!placeholder.encodeDwgForWriter(m_version, &body, hb, syntheticLegacy))
        return false;

    finishObject();
    return !objectWriteFailed();
}

bool dwgWriter15::emitVbaProjectObject(
    std::uint32_t handle, const DRW_VbaProject& project,
    const std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    const std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    dwgBufferW& body = beginObject(handle);
    dwgBufferW *sb;
    dwgBufferW *hb;
    if (!emitRecordPreamble(
            body, m_version, DRW_VbaProject::kDwgType, handle,
            m_objectStrings, m_objectHandles, sb, hb, project.reactorCount(),
            project.extensionDictionaryFlag(),
            project.hasDataStorageBinaryData(), &project.extData, &appIdRefs,
            &layerRefs, fileCodePageId())) {
        return false;
    }
    if (!project.encodeDwg(m_version, &body, sb, hb))
        return false;
    finishObject();
    return !objectWriteFailed();
}
