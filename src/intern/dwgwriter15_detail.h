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

#ifndef DWGWRITER15_DETAIL_H
#define DWGWRITER15_DETAIL_H

#include "dwgwriter15.h"
#include "dwgwriter_helpers.h"
#include "dwgsafety.h"

#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace drw_detail {

inline constexpr char mLeaderVersionAppId[] = "ACAD_MLEADERVER";
bool prepareMLeaderVersionEed(DRW_MLeaderStyle& style);

inline constexpr std::uint32_t kMaxDwgBlockRecordPreviewBytes = 0xA00000u;

template <std::size_t N>
static inline bool canonicalHandleTailMatches(const DRW::DwgObjectFrameReceipt& frame,
    DRW::Version version, std::uint32_t handle, std::uint16_t objectType,
    const std::array<std::pair<std::uint8_t, std::uint64_t>, N>& expected) {
    if (!frame.valid || (version != DRW::AC1021 && version != DRW::AC1024
                         && version != DRW::AC1027)
        || frame.version != version || frame.objectHandle != handle
        || frame.classNumber != objectType)
        return false;
    // R2007 LAYER handles are merged at their exact bit boundary into the
    // data segment; other selected records keep a detached handle segment.
    const bool mergedLayerHandles = version == DRW::AC1021
        && objectType == DRW::DwgLayerObjectType;
    const auto segment = mergedLayerHandles ? DRW::DwgObjectSerializedSegment::Data
                                            : DRW::DwgObjectSerializedSegment::Handles;
    const auto segmentBits = mergedLayerHandles ? frame.dataBitSize : frame.handleBitSize;
    std::size_t index = 0u;
    std::uint64_t priorEnd = 0u;
    for (const auto& occurrence : frame.occurrences) {
        if (occurrence.stream != DRW::DwgObjectHandleStream::Handles) continue;
        if (index >= expected.size() || occurrence.objectHandle != handle
            || occurrence.serializedSegment != segment
            || occurrence.token.code != expected[index].first
            || occurrence.token.reference != expected[index].second
            || occurrence.token.startBit < priorEnd
            || occurrence.token.endBit <= occurrence.token.startBit
            || occurrence.token.endBit > segmentBits) return false;
        priorEnd = occurrence.token.endBit;
        ++index;
    }
    return index == expected.size();
}

/// Canonical reserved-handle table for R2000 control objects.  Matches
/// `HandleAllocator::seedReserved` and the Phase 3 sub-plan §"Reserved
/// (fixed) handles".  0x04 is intentionally unused.
namespace reservedHandle {
    inline constexpr std::uint32_t BLOCK_CONTROL              = DRW::DwgBlockControlHandle;
    inline constexpr std::uint32_t LAYER_CONTROL              = DRW::DwgLayerControlHandle;
    inline constexpr std::uint32_t STYLE_CONTROL              = DRW::DwgStyleControlHandle;
    inline constexpr std::uint32_t LTYPE_CONTROL              = DRW::DwgLtypeControlHandle;
    inline constexpr std::uint32_t VIEW_CONTROL               = DRW::DwgViewControlHandle;
    inline constexpr std::uint32_t UCS_CONTROL                = DRW::DwgUcsControlHandle;
    inline constexpr std::uint32_t VPORT_CONTROL              =
        DRW::DwgVportControlHandle;
    inline constexpr std::uint32_t APPID_CONTROL              = DRW::DwgAppIdControlHandle;
    inline constexpr std::uint32_t DIMSTYLE_CONTROL           = DRW::DwgDimstyleControlHandle;
    inline constexpr std::uint32_t VPORT_ENTITY_HEADER_CONTROL =
        DRW::DwgViewportEntityHeaderControlHandle;
    // Reserved-block / linetype handles emitted in the HEADER section's
    // trailing 5-handle block (and as phantom entries in
    // BLOCK_CONTROL / LTYPE_CONTROL).  Phase 3e populates the records.
    inline constexpr std::uint32_t LTYPE_BYBLOCK = DRW::DwgLtypeByBlockHandle;
    inline constexpr std::uint32_t LTYPE_BYLAYER = DRW::DwgLtypeByLayerHandle;
    inline constexpr std::uint32_t LTYPE_CONTINUOUS = DRW::DwgLtypeContinuousHandle;
    inline constexpr std::uint32_t BLOCK_MODEL_SPACE = DRW::DwgModelSpaceBlockRecordHandle;
    inline constexpr std::uint32_t BLOCK_PAPER_SPACE = DRW::DwgPaperSpaceBlockRecordHandle;
    inline constexpr std::uint32_t BLOCK_MODEL_ENTITY = DRW::DwgModelSpaceBlockEntityHandle;
    inline constexpr std::uint32_t BLOCK_MODEL_END = DRW::DwgModelSpaceEndBlockEntityHandle;
    inline constexpr std::uint32_t BLOCK_PAPER_ENTITY = DRW::DwgPaperSpaceBlockEntityHandle;
    inline constexpr std::uint32_t BLOCK_PAPER_END = DRW::DwgPaperSpaceEndBlockEntityHandle;
}

std::uint64_t blockInsertReferenceKey(std::uint32_t ownerHandle,
                                      std::uint32_t entityHandle);

bool isReplayableFixedModelerBodyRawEntity(
    const DRW_UnsupportedObject& object);

bool isReplayableCustomRawEntity(const DRW_UnsupportedObject& object);

std::uint32_t rawBlockOwnerHandle(const DRW_UnsupportedObject& object);

dwgHandle makeSoftPointer(std::uint32_t ref);

dwgHandle makeSoftOwner(std::uint32_t ref);

dwgHandle makeOwnHandle(std::uint32_t ref);

dwgHandle makeHardOwner(std::uint32_t ref);

bool emitRecordPreamble(dwgBufferW& body, DRW::Version version,
                                std::uint16_t otype, std::uint32_t handle,
                                dwgBufferW& strBuf, dwgBufferW& hdlBuf,
                                dwgBufferW*& sb, dwgBufferW*& hb,
                                std::int32_t numReactors = 0,
                                std::uint8_t xDictFlag = 0,
                                bool hasDsData = false,
                                const std::vector<DRW_Variant*>* extData = nullptr,
                                const std::vector<DRW_Entity::PendingHandleRef>* appIdRefs = nullptr,
                                const std::vector<DRW_Entity::PendingHandleRef>* layerRefs = nullptr,
                                std::uint16_t codePage = 30);

} // namespace drw_detail

using drw_detail::toUpperCase;

bool hasOnlyRepresentedTableAppData(const DRW_TableEntry& entry);

template <typename Emit>
bool dwgWriter15::emitWithFrameCheckpoint(Emit&& emit) {
    CompoundWriteCheckpoint checkpoint;
    const auto previousGeneration = m_nextDwgObjectFrameGeneration;
    try {
        checkpoint = checkpointCompoundWrite();
    } catch (...) {
        markObjectWriteFailure();
        return false;
    }
    try {
        if (emit()) return true;
    } catch (...) {
        // A late allocation failure must not publish a partial frame.
    }
    try {
        rollbackCompoundWrite(checkpoint);
    } catch (...) {
        m_nextDwgObjectFrameGeneration = previousGeneration;
        markObjectWriteFailure();
        return false;
    }
    m_nextDwgObjectFrameGeneration = previousGeneration;
    markObjectWriteFailure();
    return false;
}

template <typename ExtData>
bool prepareDwgEedRefs(
    DRW::Version version, const ExtData& extData,
    const DRW_WritingContext& context,
    std::vector<DRW_Entity::PendingHandleRef>& appIdRefs,
    std::vector<DRW_Entity::PendingHandleRef>& layerRefs) {
    appIdRefs.clear();
    layerRefs.clear();
    if (extData.empty())
        return true;

    bool haveAppId = false;
    try {
        for (std::size_t index = 0; index < extData.size(); ++index) {
            const auto& value = extData[index];
            if (!value)
                return false;
            if (value->code() == 1001) {
                if (value->type() != DRW_Variant::STRING
                    || value->content.s == nullptr || value->content.s->empty()) {
                    return false;
                }
                const auto appId = context.appidMap.find(
                    toUpperCase(*value->content.s));
                if (appId == context.appidMap.end())
                    return false;
                appIdRefs.push_back({index, appId->second});
                haveAppId = true;
            } else if (value->code() == 1003) {
                if (!haveAppId || value->type() != DRW_Variant::STRING
                    || value->content.s == nullptr || value->content.s->empty()) {
                    return false;
                }
                if (value->canReplayDwgRawLayerReference(version)) {
                    layerRefs.push_back(
                        {index, 0, value->rawDwgLayerReference(), true});
                    continue;
                }
                const auto layer = context.layerMap.find(
                    toUpperCase(*value->content.s));
                if (layer == context.layerMap.end())
                    return false;
                layerRefs.push_back({index, layer->second});
            } else if (!haveAppId) {
                return false;
            }
        }
    } catch (...) {
        return false;
    }
    return haveAppId;
}

template <typename Object>
bool prepareDwgCommonObjectState(Object& object, DRW::Version version) {
    if (object.reactorHandles.size() > dwgSafety::MaxReactorCount
        || object.reactorHandles.size()
            > static_cast<std::size_t>(
                std::numeric_limits<std::int32_t>::max())
        || object.extensionDictionaryFlag() > 1)
        return false;

    const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
        ? object.extensionDictionaryFlag() : 0;
    object.setDwgCommonObjectState(
        static_cast<std::int32_t>(object.reactorHandles.size()),
        effectiveXDictFlag, object.hasDataStorageBinaryData());
    return true;
}

// Shared body of the typed OBJECT writers below.  Each differs only in the DRW
// payload type, the minimum file version it supports and which register/emit
// pair it drives; the sequence - version gate, copy, prepare common object
// state, prepare table-entry EED (recording an EED failure so a caller can
// tell it apart from a plain refusal), mint or reserve the handle, register
// the class, emit the object - is identical.
//
// Writers whose gate inspects more than the version, or that keep extra state,
// keep their own bodies.
template <typename T>
bool dwgWriter15::writeTypedObject(
    const T& source, DRW::Version minVersion,
    bool (dwgWriter::*registerClass)(std::uint32_t),
    bool (dwgWriter15::*emitObject)(
        std::uint32_t, const T&,
        const std::vector<DRW_Entity::PendingHandleRef>&,
        const std::vector<DRW_Entity::PendingHandleRef>&)) {
    if (m_version < minVersion)
        return false;

    T object = source;
    if (!prepareDwgCommonObjectState(object, m_version))
        return false;
    std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> layerRefs;
    if constexpr (std::is_same_v<T, DRW_MLeaderStyle>) {
        if (m_version == DRW::AC1021 && !drw_detail::prepareMLeaderVersionEed(object)) {
            m_objectEedWriteFailure = true;
            return false;
        }
    }
    if (!prepareTableEntryEed(object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !object.extData.empty();
        return false;
    }
    object.handle = claimObjectHandle(object.handle);
    if (!(this->*registerClass)(object.handle))
        return false;

    if (!(this->*emitObject)(object.handle, object, appIdRefs, layerRefs)) {
        m_objectEedWriteFailure = !source.extData.empty();
        return false;
    }
    return true;
}

#endif
