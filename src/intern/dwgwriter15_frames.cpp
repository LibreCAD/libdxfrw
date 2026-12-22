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
#line 53
#include "dwgwriter_helpers.h"

using drw_detail::isReplayableCustomRawEntity;
using drw_detail::isReplayableFixedModelerBodyRawEntity;
using drw_detail::rawBlockOwnerHandle;
namespace reservedHandle = drw_detail::reservedHandle;

namespace {

// ODA 24.2.2.7.1: AutoCAD needs the schema-search entries to find
// DataStorage-backed entities. Validate the exact modeler associations while
// keeping unrelated opaque records available for raw section replay.
bool validateModelerDataStorageSearch(
    const DRW_DataStorageSection& section, const std::uint8_t* bytes,
    std::size_t byteLength,
    const std::set<std::pair<std::uint32_t, std::uint64_t>>& required) {
    if (required.empty())
        return true;
    if (bytes == nullptr || section.searchSegmentIndex < 0
        || static_cast<std::size_t>(section.searchSegmentIndex)
               >= section.segments.size())
        return false;
    const auto& segment = section.segments[section.searchSegmentIndex];
    if (segment.kind != DRW_DataStorageSegmentKind::Search
        || segment.payloadOffset > byteLength
        || segment.payloadByteLength > byteLength - segment.payloadOffset)
        return false;
    std::size_t cursor = static_cast<std::size_t>(segment.payloadOffset);
    const std::size_t end = cursor + segment.payloadByteLength;
    const auto read = [&](unsigned length, std::uint64_t& value) {
        if (length > end - cursor)
            return false;
        value = 0;
        for (unsigned n = 0; n < length; ++n)
            value |= static_cast<std::uint64_t>(bytes[cursor++]) << (8u * n);
        return true;
    };
    try {
        // ODA's sequential sorted-index profile is interpreted in data-index
        // order, per schema. Bind each row through its exact segment/local
        // offset rather than relying on record-vector order.
        using Location = std::pair<std::uint32_t, std::uint32_t>;
        using Expected = std::map<std::uint64_t, std::uint64_t>;
        std::map<std::uint32_t, Expected> expected;
        for (const auto& pair : required)
            expected.emplace(pair.first, Expected{});
        std::map<Location, const DRW_DataStorageRecord*> byLocation;
        for (const auto& record : section.records) {
            if (expected.count(record.schemaIndex) != 0
                && !byLocation.emplace(Location{record.segmentIndex, record.localOffset},
                                       &record).second)
                return false;
        }
        std::set<Location> usedLocations;
        for (const auto& entry : section.dataIndexEntries) {
            auto schema = expected.find(entry.schemaIndex);
            if (schema == expected.end() || entry.segmentIndex == 0u)
                continue;
            const Location location{entry.segmentIndex, entry.localOffset};
            const auto record = byLocation.find(location);
            if (record == byLocation.end() || !usedLocations.insert(location).second
                || record->second->schemaIndex != entry.schemaIndex
                || !schema->second.emplace(record->second->handle,
                                           schema->second.size()).second)
                return false;
        }
        if (usedLocations.size() != byLocation.size())
            return false;
        for (const auto& pair : required) {
            const auto schema = expected.find(pair.first);
            if (schema == expected.end() || schema->second.count(pair.second) != 1u)
                return false;
        }

        std::uint64_t schemaCount = 0;
        if (!read(4, schemaCount) || schemaCount > (end - cursor) / 16u)
            return false;
        std::set<std::uint32_t> seenSchemas;
        std::set<std::pair<std::uint32_t, std::uint64_t>> found;
        for (std::uint64_t schema = 0; schema < schemaCount; ++schema) {
            std::uint64_t name = 0, sortedCount = 0;
            if (!read(4, name) || !read(8, sortedCount)
                || sortedCount > (end - cursor) / 8u)
                return false;
            const auto schemaName = static_cast<std::uint32_t>(name);
            const auto wanted = expected.find(schemaName);
            if (wanted != expected.end()
                && (!seenSchemas.insert(schemaName).second
                    || sortedCount != wanted->second.size()))
                return false;
            for (std::uint64_t i = 0, index = 0; i < sortedCount; ++i) {
                if (!read(8, index) || (wanted != expected.end() && index != i))
                    return false;
            }
            std::uint64_t groups = 0;
            if (!read(4, groups) || groups > (end - cursor) / 4u)
                return false;
            if (groups != 0) {
                std::uint64_t unknown = 0;
                if (!read(4, unknown)) return false;
            }
            for (std::uint64_t group = 0; group < groups; ++group) {
                std::uint64_t entries = 0;
                if (!read(4, entries) || entries > (end - cursor) / 16u)
                    return false;
                for (std::uint64_t entry = 0; entry < entries; ++entry) {
                    std::uint64_t handle = 0, indexCount = 0;
                    if (!read(8, handle) || !read(8, indexCount)
                        || indexCount > (end - cursor) / 8u)
                        return false;
                    Expected::const_iterator record;
                    if (wanted != expected.end()) {
                        record = wanted->second.find(handle);
                        if (record == wanted->second.end() || indexCount != 1u
                            || !found.emplace(schemaName, handle).second)
                            return false;
                    }
                    for (std::uint64_t i = 0, index = 0; i < indexCount; ++i) {
                        if (!read(8, index)
                            || (wanted != expected.end() && index != record->second))
                            return false;
                    }
                }
            }
        }
        if (seenSchemas.size() != expected.size())
            return false;
        std::size_t expectedCount = 0;
        for (const auto& schema : expected)
            expectedCount += schema.second.size();
        return found.size() == expectedCount;
    } catch (...) {
        return false;
    }
}

struct DataStoragePayloadInspection {
    bool hasAcisMarker = false;
    std::uint32_t acisMarkerOffset = 0;
};

bool inspectDataStorageRecordPayload(
    const std::uint8_t* sectionBytes, std::size_t sectionByteLength,
    const DRW_DataStorageSection& section,
    const DRW_DataStorageRecord& record,
    const std::vector<std::uint8_t>* expectedPayload,
    DataStoragePayloadInspection& inspection) {
    static constexpr char marker[] = "ACIS BinaryFile";
    constexpr std::size_t markerLength = sizeof(marker) - 1u;
    constexpr std::uint64_t segmentHeaderSize =
        DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
    constexpr std::uint64_t blobPageHeaderSize =
        DRW_DataStorageConst::DATA_BLOB_PAGE_HEADER_SIZE;

    const std::uint64_t expectedLength = record.isBlobReference
        ? record.blobTotalByteLength : record.dataByteLength;
    if (sectionBytes == nullptr || expectedLength
            > DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
        || (expectedPayload != nullptr
            && expectedPayload->size() != expectedLength))
        return false;

    std::array<std::size_t, markerLength> prefix{};
    for (std::size_t index = 1u, matched = 0u; index < markerLength; ++index) {
        while (matched != 0u && marker[index] != marker[matched])
            matched = prefix[matched - 1u];
        if (marker[index] == marker[matched])
            ++matched;
        prefix[index] = matched;
    }

    std::uint64_t payloadOffset = 0;
    std::size_t expectedOffset = 0;
    std::size_t matchedMarkerBytes = 0;
    const auto consumeSpan = [&](std::uint64_t sourceOffset,
                                 std::uint64_t byteLength) {
        if (sourceOffset > sectionByteLength
            || byteLength > sectionByteLength - sourceOffset
            || payloadOffset > expectedLength
            || byteLength > expectedLength - payloadOffset
            || (expectedPayload != nullptr
                && (expectedOffset > expectedPayload->size()
                    || byteLength > expectedPayload->size() - expectedOffset)))
            return false;

        const std::uint8_t* source = sectionBytes
            + static_cast<std::size_t>(sourceOffset);
        if (expectedPayload != nullptr && byteLength != 0u
            && std::memcmp(source, expectedPayload->data() + expectedOffset,
                           static_cast<std::size_t>(byteLength)) != 0)
            return false;

        for (std::uint64_t index = 0; index < byteLength; ++index) {
            const char value = static_cast<char>(source[index]);
            while (matchedMarkerBytes != 0u
                   && value != marker[matchedMarkerBytes])
                matchedMarkerBytes = prefix[matchedMarkerBytes - 1u];
            if (value == marker[matchedMarkerBytes])
                ++matchedMarkerBytes;
            if (matchedMarkerBytes == markerLength) {
                if (!inspection.hasAcisMarker) {
                    const std::uint64_t markerStart = payloadOffset + index
                        + 1u - markerLength;
                    if (markerStart > UINT32_MAX)
                        return false;
                    inspection.hasAcisMarker = true;
                    inspection.acisMarkerOffset =
                        static_cast<std::uint32_t>(markerStart);
                }
                matchedMarkerBytes = prefix[matchedMarkerBytes - 1u];
            }
        }
        payloadOffset += byteLength;
        if (expectedPayload != nullptr)
            expectedOffset += static_cast<std::size_t>(byteLength);
        return true;
    };

    if (!record.isBlobReference) {
        if (static_cast<std::size_t>(record.segmentIndex)
                >= section.segments.size())
            return false;
        const DRW_DataStorageSegment& segment =
            section.segments[record.segmentIndex];
        if (segment.kind != DRW_DataStorageSegmentKind::Data
            || segment.offset > sectionByteLength
            || segment.size > sectionByteLength - segment.offset)
            return false;
        const std::uint64_t segmentEnd = segment.offset + segment.size;
        if (segment.offset > UINT64_MAX - segmentHeaderSize)
            return false;
        const std::uint64_t segmentPayloadStart =
            segment.offset + segmentHeaderSize;
        if (record.dataOffset < segmentPayloadStart
            || record.dataOffset > segmentEnd
            || record.dataByteLength > segmentEnd - record.dataOffset
            || !consumeSpan(record.dataOffset, record.dataByteLength))
            return false;
    } else {
        if (record.blobPageCount == 0u
            || record.blobPageCount != record.blobPages.size())
            return false;
        for (const DRW_DataStorageBlobPage& page : record.blobPages) {
            if (static_cast<std::size_t>(page.segmentIndex)
                    >= section.segments.size())
                return false;
            const DRW_DataStorageSegment& segment =
                section.segments[page.segmentIndex];
            if (segment.kind != DRW_DataStorageSegmentKind::Blob
                || segment.offset > sectionByteLength
                || segment.size > sectionByteLength - segment.offset
                || segment.offset
                       > UINT64_MAX - segmentHeaderSize - blobPageHeaderSize)
                return false;
            const std::uint64_t segmentEnd = segment.offset + segment.size;
            const std::uint64_t pageDataOffset = segment.offset
                + segmentHeaderSize + blobPageHeaderSize;
            if (pageDataOffset > segmentEnd
                || page.byteLength > segmentEnd - pageDataOffset
                || !consumeSpan(pageDataOffset, page.byteLength))
                return false;
        }
    }

    return payloadOffset == expectedLength
        && (expectedPayload == nullptr
            || expectedOffset == expectedPayload->size());
}

/// File-header CRC seed-XOR adjustment (matches reader at
/// dwgreader15.cpp:94-106). Indexed by `num_sections`.
std::uint16_t seedXorForCount(std::uint8_t numSections) {
    switch (numSections) {
        case 3: return 0xA598;
        case 4: return 0x8101;
        case 5: return 0x3CC4;
        case 6: return 0x8461;
        default: return 0;
    }
}

bool isReplayableFixedModelerRawEntity(const DRW_UnsupportedObject& object) {
    return object.m_isEntity && !object.m_isCustomClass
        && (object.m_objectType == 34   // VIEWPORT (paper-space; no typed RS entity)
            || object.m_objectType == 37 || object.m_objectType == 38
            || object.m_objectType == 39);
}

bool isReplayableFixedEntityShellRawEntity(
    const DRW_UnsupportedObject& object) {
    return object.m_isEntity && !object.m_isCustomClass
        && DRW_UnsupportedObject::isFixedEntityShellType(object.m_objectType);
}

bool isReplayableSurfaceRawEntity(const DRW_UnsupportedObject& object) {
    if (!object.m_isEntity || !object.m_isCustomClass)
        return false;
    return object.m_recordName == "PLANESURFACE"
        || object.m_recordName == "EXTRUDEDSURFACE"
        || object.m_recordName == "REVOLVEDSURFACE"
        || object.m_recordName == "SWEPTSURFACE"
        || object.m_recordName == "LOFTEDSURFACE"
        || object.m_recordName == "NURBSURFACE";
}

void putAuxRL(std::vector<std::uint8_t>& v, std::uint32_t x) {
    v.push_back(static_cast<std::uint8_t>(x));
    v.push_back(static_cast<std::uint8_t>(x >> 8));
    v.push_back(static_cast<std::uint8_t>(x >> 16));
    v.push_back(static_cast<std::uint8_t>(x >> 24));
}

void putAuxRS(std::vector<std::uint8_t>& v, std::uint16_t x) {
    v.push_back(static_cast<std::uint8_t>(x));
    v.push_back(static_cast<std::uint8_t>(x >> 8));
}

std::vector<std::uint8_t> buildR2000AuxHeaderContent(const DRW_Header *header) {
    constexpr std::uint16_t rawVersion = 23;  // AC1015
    std::vector<std::uint8_t> v;
    v.reserve(111);
    v.push_back(0xff);
    v.push_back(0x77);
    v.push_back(0x01);
    putAuxRS(v, rawVersion);
    putAuxRS(v, 0);                     // maintenance version
    putAuxRL(v, 1);                     // number of saves
    putAuxRL(v, static_cast<std::uint32_t>(-1));
    putAuxRS(v, 1);                     // saves part 1
    putAuxRS(v, 0);                     // saves part 2
    putAuxRL(v, 0);
    putAuxRS(v, rawVersion);
    putAuxRS(v, 0);
    putAuxRS(v, rawVersion);
    putAuxRS(v, 0);
    putAuxRS(v, 0x0005);
    putAuxRS(v, 0x0893);
    putAuxRS(v, 0x0005);
    putAuxRS(v, 0x0893);
    putAuxRS(v, 0);
    putAuxRS(v, 1);
    for (int i = 0; i < 5; ++i)
        putAuxRL(v, 0);

    if (!drw_detail::putAuxDate(
            v, drw_detail::headerDoubleVar(header, "TDCREATE"), putAuxRL)
        || !drw_detail::putAuxDate(
            v, drw_detail::headerDoubleVar(header, "TDUPDATE"), putAuxRL))
        return {};

    const std::uint32_t handSeed = header ? header->getHandSeed() : 0;
    putAuxRL(v, handSeed <= 0x7fffffffu ? handSeed : static_cast<std::uint32_t>(-1));
    putAuxRL(v, 0);                     // educational plot stamp
    putAuxRS(v, 0);
    putAuxRS(v, 1);
    putAuxRL(v, 0);
    putAuxRL(v, 0);
    putAuxRL(v, 0);
    putAuxRL(v, 1);                     // number of saves
    putAuxRL(v, 0);
    putAuxRL(v, 0);
    putAuxRL(v, 0);
    putAuxRL(v, 0);
    return v;
}

} // namespace

namespace drw_detail {

bool isReplayableFixedModelerBodyRawEntity(
    const DRW_UnsupportedObject& object) {
    return object.m_isEntity && !object.m_isCustomClass
        && (object.m_objectType == 37 || object.m_objectType == 38
            || object.m_objectType == 39);
}

bool isReplayableCustomRawEntity(const DRW_UnsupportedObject& object) {
    const std::uint32_t blockOwnerHandle =
        object.m_blockOwnerHandle != DRW::NoHandle
            ? object.m_blockOwnerHandle : object.m_parentHandle;
    return object.m_isEntity && object.m_isCustomClass
        && (blockOwnerHandle != DRW::NoHandle
            || isReplayableSurfaceRawEntity(object))
        && (!object.m_recordName.empty() || !object.m_className.empty());
}

std::uint32_t rawBlockOwnerHandle(const DRW_UnsupportedObject& object) {
    return object.m_blockOwnerHandle != DRW::NoHandle
        ? object.m_blockOwnerHandle : object.m_parentHandle;
}

} // namespace drw_detail

bool dwgWriter15::rollbackLastEntityWrite() {
    if (!m_lastEntityWriteCheckpointValid)
        return false;
    if (m_lastEntityWriteUsesCompoundCheckpoint)
        rollbackCompoundWrite(m_lastEntityCompoundCheckpoint);
    else
        rollbackEntityFrame(m_lastEntityFrameCheckpoint, true);
    clearLastEntityWriteCheckpoint();
    return true;
}

bool dwgWriter15::writeDwgObjects() {
    if (m_dwgTableRecordsComplete)
        return true;

    const bool addMLeaderAppId = m_needMLeaderVersionAppId
        && !findAppIdHandle(drw_detail::mLeaderVersionAppId);
    struct DwgObjectsPhaseGuard final {
        dwgWriter15* writer;
        CompoundWriteCheckpoint checkpoint;
        bool committed {false};

        ~DwgObjectsPhaseGuard() {
            if (!committed)
                writer->rollbackCompoundWrite(checkpoint);
        }
    } phaseGuard{this, addMLeaderAppId ? checkpointPublicTransaction() : checkpointCompoundWrite()};

    if (addMLeaderAppId) {
        DRW_AppId app;
        app.name = drw_detail::mLeaderVersionAppId;
        if (!addAppId(app)) return false;
    }

    m_emittedDwgTableRecordHandles.clear();
    m_emittedDwgTableControlHandles.clear();
    m_dwgTableRecordsComplete = false;
    m_emittedDwgNamedObjectDictionaryEntries.clear();
    m_dwgNamedObjectDictionaryComplete = false;
    m_emittedDwgGroupDictionaryEntries.clear();
    m_emittedDwgGroupFrames.clear();
    invalidateEmittedDwgGroupEntryIndex();
    invalidateEmittedDwgGroupFrameIndex();
    m_dwgGroupDictionaryComplete = false;
    m_emittedDwgBlockRecords.clear();
    m_emittedDwgBlockEntityHandles.clear();
    m_dwgBlockStructureComplete = false;
    m_dwgGroupMemberTargetHandles.clear();
    m_dwgGroupMemberTargetIndexReady = false;
    try {
        m_emittedDwgGroupFrames.reserve(
            m_pendingDwgGroupDictionaryEntries.size());
    } catch (const std::exception&) {
        return false;
    }

    // Ensure standard reserved entries are present.  The constructor
    // pre-seeds these; insert is a no-op if a key already exists, which
    // protects user entries added via add*() before this call.
    m_writingCtx.ltypeMap.insert({"CONTINUOUS", reservedHandle::LTYPE_CONTINUOUS});
    m_writingCtx.ltypeMap.insert({"BYLAYER",    reservedHandle::LTYPE_BYLAYER});
    m_writingCtx.ltypeMap.insert({"BYBLOCK",    reservedHandle::LTYPE_BYBLOCK});
    m_writingCtx.layerMap.insert({"0",        DRW::DwgLayer0Handle});
    m_writingCtx.styleMap.insert({"STANDARD", DRW::DwgStandardTextStyleHandle});
    // Named VIEW has no required standard record.
    m_writingCtx.appidMap.insert({"ACAD",     DRW::DwgAcadAppIdHandle});
    m_writingCtx.dimstyleMap.insert({"STANDARD", DRW::DwgStandardDimstyleHandle});
    m_writingCtx.vportMap.insert({"*ACTIVE", DRW::DwgActiveVportHandle});

    // --- LTYPE section --- (emitted before LAYER so ltypeMap is populated
    // when emitLayerRecord resolves lineType→handle)
    {
        std::vector<std::uint32_t> ltypeChildren = {
            reservedHandle::LTYPE_CONTINUOUS
        };
        for (auto& p : m_pendingLTypes) ltypeChildren.push_back(p.first);
        // ODA §20.4.57 excludes BYLAYER and BYBLOCK from Numentries and
        // places their hard-owner handles last, in BYLAYER then BYBLOCK order.
        ltypeChildren.push_back(reservedHandle::LTYPE_BYLAYER);
        ltypeChildren.push_back(reservedHandle::LTYPE_BYBLOCK);
        // numEntries excludes BYBLOCK/BYLAYER phantoms (reader adds +2)
        if (!emitControlObject(
                DRW::DwgLTypeControlObjectType, reservedHandle::LTYPE_CONTROL,
                1 + static_cast<std::uint32_t>(m_pendingLTypes.size()),
                ltypeChildren))
            return false;
        DRW_LType byBlock = m_haveLtypeByBlock ? m_ltypeByBlock : DRW_LType{};
        DRW_LType byLayer = m_haveLtypeByLayer ? m_ltypeByLayer : DRW_LType{};
        DRW_LType continuous = m_haveLtypeContinuous ? m_ltypeContinuous
                                                      : DRW_LType{};
        const auto setSyntheticLtypeCommon = [this](DRW_LType& value, bool supplied) {
            if (!supplied && m_version >= DRW::AC1018) {
                value.setDwgCommonObjectState(0, 1, false);
                value.xrefBlockHandle.code = DRW::DwgHardPointer;
            }
        };
        setSyntheticLtypeCommon(byBlock, m_haveLtypeByBlock);
        setSyntheticLtypeCommon(byLayer, m_haveLtypeByLayer);
        setSyntheticLtypeCommon(continuous, m_haveLtypeContinuous);
        byBlock.name = "BYBLOCK";
        byLayer.name = "BYLAYER";
        continuous.name = "CONTINUOUS";
        if (!emitLtypeRecord(reservedHandle::LTYPE_BYBLOCK, byBlock)
            || !emitLtypeRecord(reservedHandle::LTYPE_BYLAYER, byLayer)
            || !emitLtypeRecord(reservedHandle::LTYPE_CONTINUOUS, continuous)) {
            return false;
        }
        for (auto& p : m_pendingLTypes)
            if (!emitLtypeRecord(p.first, p.second))
                return false;
    }

    // --- LAYER section ---
    {
        // The AC1032 default material graph binds the synthesized layer 0.
        if (m_version == DRW::AC1032 && defaultDwgMaterialGraphActive() && m_haveLayer0)
            return false;
        std::vector<std::uint32_t> layerChildren = {DRW::DwgLayer0Handle};
        for (auto& p : m_pendingLayers) layerChildren.push_back(p.first);
        if (!emitControlObject(
                DRW::DwgLayerControlObjectType, reservedHandle::LAYER_CONTROL,
                1 + static_cast<std::uint32_t>(m_pendingLayers.size()),
                layerChildren))
            return false;
        if (m_haveLayer0) {
            if (m_version == DRW::AC1027 && defaultDwgMaterialGraphActive()
                && m_layer0.materialHandle.ref != m_defaultMaterialHandles[3])
                return false;
            if (!emitLayerRecord(DRW::DwgLayer0Handle, m_layer0))
                return false;
        } else {
            DRW_Layer layer0;
            if (m_version >= DRW::AC1018) {
                // A synthesized layer 0 has neither extension nor xref.
                // Keep a supplied layer's common state untouched.
                layer0.setDwgCommonObjectState(0, 1, false);
                layer0.xrefBlockHandle.code = DRW::DwgHardPointer;
            }
            layer0.name = "0";
            if (defaultDwgMaterialGraphActive())
                layer0.materialHandle.ref = m_defaultMaterialHandles[3];
            if (m_defaultPlotStyleDictionaryHandle != 0)
                layer0.plotStyleHandle.ref = m_defaultPlotStylePlaceholderHandle;
            if (!emitLayerRecord(DRW::DwgLayer0Handle, layer0))
                return false;
        }
        for (auto& p : m_pendingLayers)
            if (!emitLayerRecord(p.first, p.second))
                return false;
    }

    // --- STYLE section ---
    {
        std::vector<std::uint32_t> styleChildren = {
            DRW::DwgStandardTextStyleHandle};
        for (auto& p : m_pendingStyles) styleChildren.push_back(p.first);
        if (!emitControlObject(
                DRW::DwgStyleControlObjectType, reservedHandle::STYLE_CONTROL,
                1 + static_cast<std::uint32_t>(m_pendingStyles.size()),
                styleChildren))
            return false;
        DRW_Textstyle standardStyle = m_haveStandardStyle
            ? m_standardStyle : DRW_Textstyle{};
        standardStyle.name = "STANDARD";
        if (!m_haveStandardStyle && m_version >= DRW::AC1018)
            standardStyle.setDwgCommonObjectState(0, 1, false);
        if (!emitStyleRecord(DRW::DwgStandardTextStyleHandle, standardStyle))
            return false;
        for (auto& p : m_pendingStyles)
            if (!emitStyleRecord(p.first, p.second))
                return false;
    }

    // --- VIEW section --- (named views; no required standard record)
    {
        std::vector<std::uint32_t> viewChildren;
        for (auto& p : m_pendingViews) viewChildren.push_back(p.first);
        if (!emitControlObject(
                DRW::DwgViewControlObjectType, reservedHandle::VIEW_CONTROL,
                static_cast<std::uint32_t>(m_pendingViews.size()),
                viewChildren))
            return false;
        for (auto& p : m_pendingViews)
            if (!emitViewRecord(p.first, p.second))
                return false;
    }

    // --- UCS section --- (named UCS records; no required standard record)
    {
        std::vector<std::uint32_t> ucsChildren;
        for (auto& p : m_pendingUcs) ucsChildren.push_back(p.first);
        if (!emitControlObject(
                DRW::DwgUcsControlObjectType, reservedHandle::UCS_CONTROL,
                static_cast<std::uint32_t>(m_pendingUcs.size()),
                ucsChildren))
            return false;
        for (auto& p : m_pendingUcs)
            if (!emitUcsRecord(p.first, p.second))
                return false;
    }

    // --- VPORT section ---
    {
        std::vector<std::uint32_t> vportChildren = {
            DRW_Vport::kDwgActiveHandle};
        for (auto& p : m_pendingVports) vportChildren.push_back(p.first);
        if (!emitControlObject(
                DRW::DwgVPortControlObjectType, reservedHandle::VPORT_CONTROL,
                1 + static_cast<std::uint32_t>(m_pendingVports.size()),
                vportChildren))
            return false;
        DRW_Vport activeVport = m_haveActiveVport
            ? m_activeVport : DRW_Vport{};
        activeVport.name = "*ACTIVE";
        if (!m_haveActiveVport && m_version >= DRW::AC1018)
            activeVport.setDwgCommonObjectState(0, 1, false);
        if (!emitVportRecord(DRW_Vport::kDwgActiveHandle, activeVport))
            return false;
        for (auto& p : m_pendingVports)
            if (!emitVportRecord(p.first, p.second))
                return false;
    }

    // --- APPID section ---
    {
        std::vector<std::uint32_t> appidChildren = {DRW::DwgAcadAppIdHandle};
        for (auto& p : m_pendingAppIds) appidChildren.push_back(p.first);
        if (!emitControlObject(
                DRW::DwgAppIdControlObjectType, reservedHandle::APPID_CONTROL,
                1 + static_cast<std::uint32_t>(m_pendingAppIds.size()),
                appidChildren))
            return false;
        DRW_AppId acadAppId;
        if (m_version >= DRW::AC1018)
            acadAppId.setDwgCommonObjectState(0, 1, false);
        acadAppId.name = "ACAD";
        if (!emitAppIdRecord(DRW::DwgAcadAppIdHandle, acadAppId))
            return false;
        for (auto& p : m_pendingAppIds)
            if (!emitAppIdRecord(p.first, p.second))
                return false;
    }

    // --- DIMSTYLE section ---
    {
        std::vector<std::uint32_t> dimChildren = {
            DRW::DwgStandardDimstyleHandle};
        for (auto& p : m_pendingDimstyles) dimChildren.push_back(p.first);
        if (!emitControlObject(
                DRW::DwgDimStyleControlObjectType, reservedHandle::DIMSTYLE_CONTROL,
                1 + static_cast<std::uint32_t>(m_pendingDimstyles.size()),
                dimChildren))
            return false;
        DRW_Dimstyle standardDimstyle = m_haveStandardDimstyle
            ? m_standardDimstyle : DRW_Dimstyle{};
        standardDimstyle.name = "STANDARD";
        if (!m_haveStandardDimstyle && m_version >= DRW::AC1018)
            standardDimstyle.setDwgCommonObjectState(0, 1, false);
        standardDimstyle.syncStructToVars();
        if (!emitDimstyleRecord(DRW::DwgStandardDimstyleHandle,
                                standardDimstyle))
            return false;
        for (auto& p : m_pendingDimstyles)
            if (!emitDimstyleRecord(p.first, p.second))
                return false;
    }

    // VPORT_ENTITY_HEADER_CONTROL is a R2000-era table control.  R2004 and
    // later files omit it from both HEADER and OBJECTS, but fixed type-71
    // records remain valid table entries and are emitted below.
    if (m_version < DRW::AC1018
        && !hasRawObjectOverride(
            DRW_ViewportEntityHeader::kDwgControlType,
            DRW_ViewportEntityHeader::kDwgControlHandle)) {
        std::vector<std::uint32_t> viewportHeaderChildren;
        viewportHeaderChildren.reserve(m_pendingViewportEntityHeaders.size());
        for (const auto& entry : m_pendingViewportEntityHeaders)
            viewportHeaderChildren.push_back(entry.first);
        if (!emitControlObject(
                DRW_ViewportEntityHeader::kDwgControlType,
                reservedHandle::VPORT_ENTITY_HEADER_CONTROL,
                static_cast<std::uint32_t>(viewportHeaderChildren.size()),
                viewportHeaderChildren))
            return false;
    }
    for (const auto& entry : m_pendingViewportEntityHeaders)
        if (!emitViewportEntityHeaderRecord(entry.first, entry.second))
            return false;

    // Block entities + Block_Records for *Model_Space and *Paper_Space.
    if (!emitBlockEntity(reservedHandle::BLOCK_MODEL_ENTITY, "*Model_Space",
                         /*isEnd=*/false)
        || !emitBlockEntity(reservedHandle::BLOCK_MODEL_END, std::string{},
                            /*isEnd=*/true)
        || !emitBlockEntity(reservedHandle::BLOCK_PAPER_ENTITY, "*Paper_Space",
                            /*isEnd=*/false)
        || !emitBlockEntity(reservedHandle::BLOCK_PAPER_END, std::string{},
                            /*isEnd=*/true))
        return false;

    // The corresponding BLOCK_RECORD objects are deferred until
    // emitDeferredBlockControl(), after writeEntities() has populated their
    // owned-handle lists.

    DRW_Dictionary namedObjects;
    // These are newly constructed objects with no extension dictionary.
    // R2004+ omits the handle when its missing flag is set (ODA §20.4.44).
    if (m_version >= DRW::AC1018)
        namedObjects.setDwgCommonObjectState(0, 1, false);
    namedObjects.handle = DRW::DwgNamedObjectsDictionaryHandle;
    namedObjects.cloning = 1;
    namedObjects.hardOwner = 0;
    namedObjects.m_entries.push_back(
        {"ACAD_GROUP", DRW::DwgAcadGroupDictionaryHandle});
    for (const auto& entry : m_pendingDwgNamedObjectDictionaryEntries)
        namedObjects.m_entries.push_back({entry.name, entry.childHandle});

    DRW_Dictionary acadGroup;
    if (m_version >= DRW::AC1018)
        acadGroup.setDwgCommonObjectState(0, 1, false);
    acadGroup.handle = DRW::DwgAcadGroupDictionaryHandle;
    acadGroup.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
    acadGroup.cloning = 1;
    acadGroup.hardOwner = 0;
    acadGroup.m_entries.reserve(m_pendingDwgGroupDictionaryEntries.size());
    for (const auto& entry : m_pendingDwgGroupDictionaryEntries)
        acadGroup.m_entries.push_back({entry.name, entry.childHandle});
    const std::vector<DRW_Entity::PendingHandleRef> noEedRefs;
    if (!emitDictionaryObject(namedObjects.handle, namedObjects, noEedRefs,
                              noEedRefs, true)
        || !emitDictionaryObject(acadGroup.handle, acadGroup, noEedRefs,
                                 noEedRefs, true)) {
        return false;
    }
    m_emittedDwgNamedObjectDictionaryEntries.push_back(
        {"ACAD_GROUP", DRW::DwgAcadGroupDictionaryHandle});
    m_emittedDwgNamedObjectDictionaryEntries.insert(
        m_emittedDwgNamedObjectDictionaryEntries.end(),
        m_pendingDwgNamedObjectDictionaryEntries.cbegin(),
        m_pendingDwgNamedObjectDictionaryEntries.cend());
    m_dwgNamedObjectDictionaryComplete = true;
    m_emittedDwgGroupDictionaryEntries =
        m_pendingDwgGroupDictionaryEntries;
    invalidateEmittedDwgGroupEntryIndex();
    m_dwgGroupDictionaryComplete = true;

    m_dwgTableRecordsComplete = true;
    phaseGuard.committed = true;
    return true;
}

namespace {

/// Rebuild raw object body with a replacement OT when raw class nums remapped.
bool patchRawObjectType(const std::vector<std::uint8_t>& raw,
                        DRW::Version version,
                        std::uint16_t newType, std::vector<std::uint8_t>& out,
                        std::int64_t* bitDelta = nullptr) {
    if (raw.empty())
        return false;
    dwgBuffer reader(const_cast<std::uint8_t*>(raw.data()), raw.size());
    (void)reader.getObjType(version);
    if (!reader.isGood())
        return false;
    const std::uint64_t oldTypeBits =
        reader.getPosition() * 8u + reader.getBitPos();
    dwgBufferW typeWriter;
    typeWriter.putObjType(version, newType);
    if (!typeWriter.isGood())
        return false;
    if (bitDelta != nullptr) {
        const std::uint64_t newTypeBits = typeWriter.bitCount();
        if (newTypeBits > std::numeric_limits<std::int64_t>::max()
            || oldTypeBits > std::numeric_limits<std::int64_t>::max())
            return false;
        *bitDelta = static_cast<std::int64_t>(newTypeBits)
            - static_cast<std::int64_t>(oldTypeBits);
    }
    dwgBufferW rebuilt;
    rebuilt.putObjType(version, newType);
    // Copy remaining bits after the original OT.
    while (reader.numRemainingBytes() > 0 || reader.getBitPos() != 0) {
            // Prefer whole remaining bytes when aligned.
        if (reader.getBitPos() == 0 && reader.numRemainingBytes() > 0) {
            const size_t n = reader.numRemainingBytes();
            std::vector<std::uint8_t> tail;
            if (!DRW::resize(tail, static_cast<int>(n)))
                return false;
            if (!reader.getBytes(tail.data(), static_cast<int>(n)))
                return false;
            rebuilt.putBytes(tail.data(), n);
            break;
        }
        const std::uint8_t bit = reader.getBit();
        if (!reader.isGood())
            return false;
        rebuilt.putBit(bit);
    }
    rebuilt.alignToByte();
    out = rebuilt.data();
    return !out.empty();
}

bool readRawObjectHandle(const std::vector<std::uint8_t>& raw,
                         DRW::Version version, dwgHandle& handle) {
    if (raw.empty())
        return false;
    dwgBuffer reader(const_cast<std::uint8_t*>(raw.data()), raw.size());
    (void)reader.getObjType(version);
    if (version > DRW::AC1014 && version < DRW::AC1024)
        (void)reader.getRawLong32();
    if (!reader.isGood())
        return false;
    handle = reader.getHandle();
    return reader.isGood();
}

/// Replace the common object handle in a raw body while retaining every other
/// bit, including the padding after the meaningful R2007+ body bit count.
bool patchRawObjectHandle(const std::vector<std::uint8_t>& raw,
                          DRW::Version version, std::uint32_t newHandle,
                          std::vector<std::uint8_t>& out,
                          std::int64_t* bitDelta = nullptr) {
    if (raw.empty() || raw.size() > std::numeric_limits<std::uint64_t>::max() / 8u)
        return false;
    dwgBuffer reader(const_cast<std::uint8_t*>(raw.data()), raw.size());
    (void)reader.getObjType(version);
    if (version > DRW::AC1014 && version < DRW::AC1024)
        (void)reader.getRawLong32();
    if (!reader.isGood())
        return false;

    const std::uint64_t handleStart =
        reader.getPosition() * 8u + reader.getBitPos();
    const dwgHandle oldHandle = reader.getHandle();
    if (!reader.isGood())
        return false;
    const std::uint64_t handleEnd =
        reader.getPosition() * 8u + reader.getBitPos();
    const std::uint64_t totalBits = static_cast<std::uint64_t>(raw.size()) * 8u;
    if (handleEnd > totalBits)
        return false;

    dwgBufferW handleWriter;
    dwgHandle replacement = oldHandle;
    replacement.ref = newHandle;
    replacement.ref64 = newHandle;
    replacement.size = 0;
    handleWriter.putHandle(replacement);
    if (!handleWriter.isGood())
        return false;
    if (bitDelta != nullptr) {
        const std::uint64_t oldHandleBits = handleEnd - handleStart;
        const std::uint64_t newHandleBits = handleWriter.bitCount();
        if (newHandleBits > std::numeric_limits<std::int64_t>::max()
            || oldHandleBits > std::numeric_limits<std::int64_t>::max())
            return false;
        *bitDelta = static_cast<std::int64_t>(newHandleBits)
            - static_cast<std::int64_t>(oldHandleBits);
    }

    dwgBuffer prefixReader(const_cast<std::uint8_t*>(raw.data()), raw.size());
    dwgBufferW rebuilt;
    for (std::uint64_t i = 0; i < handleStart; ++i) {
        const std::uint8_t bit = prefixReader.getBit();
        if (!prefixReader.isGood())
            return false;
        rebuilt.putBit(bit);
    }

    rebuilt.putHandle(replacement);

    for (std::uint64_t i = handleEnd; i < totalBits; ++i) {
        const std::uint8_t bit = reader.getBit();
        if (!reader.isGood())
            return false;
        rebuilt.putBit(bit);
    }
    rebuilt.alignToByte();
    out = rebuilt.data();
    return !out.empty();
}

struct RawEntityOwnerProbe final : DRW_Entity {
    void applyExtrusion() override {}

    bool parseDwg(DRW::Version version, dwgBuffer *buffer,
                  std::uint32_t bodyBitSize = 0) override {
        return DRW_Entity::parseDwg(version, buffer, nullptr, bodyBitSize)
            && buffer != nullptr && buffer->isGood();
    }

    bool hasOwnerHandle() const noexcept { return ownerHandle; }
    std::uint32_t objectDataBitSize() const noexcept { return objSize; }
};

std::uint64_t rawBitPosition(const dwgBuffer& buffer) {
    return buffer.getPosition() * 8u + buffer.getBitPos();
}

bool copyRawBits(const std::vector<std::uint8_t>& raw,
                 std::uint64_t begin, std::uint64_t end,
                 dwgBufferW& output) {
    if (begin > end
        || raw.size() > std::numeric_limits<std::uint64_t>::max() / 8u
        || end > static_cast<std::uint64_t>(raw.size()) * 8u)
        return false;

    dwgBuffer reader(const_cast<std::uint8_t*>(raw.data()), raw.size());
    if (!reader.setPosition(begin >> 3))
        return false;
    reader.setBitPos(static_cast<std::uint8_t>(begin & 7u));
    if (!reader.isGood())
        return false;
    for (std::uint64_t bit = begin; bit < end; ++bit) {
        output.putBit(reader.getBit());
        if (!reader.isGood())
            return false;
    }
    return output.isGood();
}

/// Keep the embedded AC1015/AC1018/AC1021 object-data boundary synchronized
/// after a prefix rewrite changes the encoded bit width of OT or own-H.
bool adjustRawObjectDataBitSize(const std::vector<std::uint8_t>& raw,
                                DRW::Version version,
                                std::int64_t bitDelta,
                                std::vector<std::uint8_t>& out) {
    if (bitDelta == 0) {
        out = raw;
        return !out.empty();
    }
    if (version <= DRW::AC1014 || version >= DRW::AC1024 || raw.empty()
        || raw.size() > std::numeric_limits<std::uint64_t>::max() / 8u)
        return false;

    dwgBuffer reader(const_cast<std::uint8_t*>(raw.data()), raw.size());
    (void)reader.getObjType(version);
    if (!reader.isGood())
        return false;
    const std::uint64_t sizeFieldBit = rawBitPosition(reader);
    if ((sizeFieldBit & 7u) != 2u)
        return false;
    const std::uint32_t currentBits = reader.getRawLong32();
    if (!reader.isGood())
        return false;
    const std::int64_t adjustedBits =
        static_cast<std::int64_t>(currentBits) + bitDelta;
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(raw.size()) * 8u;
    if (adjustedBits <= 0
        || static_cast<std::uint64_t>(adjustedBits) > totalBits
        || adjustedBits > std::numeric_limits<std::uint32_t>::max())
        return false;

    dwgBufferW rebuilt;
    if (!copyRawBits(raw, 0, totalBits, rebuilt))
        return false;
    rebuilt.patchRawLong32AtBit(
        static_cast<std::size_t>(sizeFieldBit),
        static_cast<std::uint32_t>(adjustedBits));
    rebuilt.alignToByte();
    if (!rebuilt.isGood() || rebuilt.data().empty())
        return false;
    out = rebuilt.data();
    return true;
}

/// Patch only the validated common owner handle of an AC1021+ entity.
/// R2000/R2004 do not expose a trustworthy opaque body/handle boundary, so
/// their owner remaps remain rejected by the caller.
bool patchRawEntityOwner(const std::vector<std::uint8_t>& raw,
                         DRW::Version version,
                         std::uint32_t sourceOwner,
                         std::uint32_t targetOwner,
                         std::uint32_t bodyBitSize,
                         std::vector<std::uint8_t>& out,
                         std::uint32_t& outputBodyBitSize) {
    if (version < DRW::AC1021 || sourceOwner == DRW::NoHandle
        || targetOwner == DRW::NoHandle || sourceOwner == targetOwner
        || raw.empty()
        || raw.size() > std::numeric_limits<std::uint64_t>::max() / 8u)
        return false;

    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(raw.size()) * 8u;
    RawEntityOwnerProbe probe;
    dwgBuffer common(const_cast<std::uint8_t*>(raw.data()), raw.size());
    if (!probe.parseDwg(version, &common, bodyBitSize)
        || !common.isGood() || !probe.hasOwnerHandle())
        return false;

    const std::uint64_t ownerStart = probe.objectDataBitSize();
    if (ownerStart == 0 || ownerStart >= totalBits)
        return false;

    auto seekBits = [ownerStart](dwgBuffer& reader) {
        if (!reader.setPosition(ownerStart >> 3))
            return false;
        reader.setBitPos(static_cast<std::uint8_t>(ownerStart & 7u));
        return reader.isGood();
    };

    dwgBuffer resolvedReader(const_cast<std::uint8_t*>(raw.data()), raw.size());
    if (!seekBits(resolvedReader))
        return false;
    const dwgHandle resolvedOwner =
        resolvedReader.getOffsetHandle(probe.handle);
    if (!resolvedReader.isGood() || resolvedOwner.ref64 != sourceOwner)
        return false;
    const std::uint64_t ownerEnd = rawBitPosition(resolvedReader);
    if (ownerEnd <= ownerStart || ownerEnd > totalBits)
        return false;

    dwgBufferW rebuilt;
    if (!copyRawBits(raw, 0, ownerStart, rebuilt))
        return false;
    dwgHandle replacement;
    replacement.code = 4; // absolute soft-pointer form, as emitted by entities
    replacement.ref = targetOwner;
    replacement.ref64 = targetOwner;
    rebuilt.putHandle(replacement);
    if (!rebuilt.isGood() || !copyRawBits(raw, ownerEnd, totalBits, rebuilt))
        return false;
    rebuilt.alignToByte();
    if (!rebuilt.isGood() || rebuilt.data().empty())
        return false;

    out = rebuilt.data();
    if (version > DRW::AC1021) {
        const std::uint64_t dataBits = ownerStart;
        const std::uint64_t newTotalBits =
            static_cast<std::uint64_t>(out.size()) * 8u;
        if (newTotalBits < dataBits
            || newTotalBits - dataBits
                   > std::numeric_limits<std::uint32_t>::max())
            return false;
        outputBodyBitSize = static_cast<std::uint32_t>(newTotalBits - dataBits);
    } else {
        outputBodyBitSize = 0;
    }
    return true;
}

} // namespace

bool dwgWriter15::replayRawObject(
    const DRW_UnsupportedObject& object,
    const DRW_ModelerGeometry* typedModeler) {
    if (m_legacyModelChainActive) { m_legacyModelChainConflict = true; return false; }
    if (defaultDwgMaterialGraphActive()) { m_defaultMaterialConflict = true; return false; }
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_currentDwgObjectFrameProvenance =
        m_pendingDwgObjectFrameProvenance;
    m_pendingDwgObjectFrameProvenance = {};
    const bool replayableFixedModelerBody =
        isReplayableFixedModelerBodyRawEntity(object);
    const bool storageBackedModeler = object.m_hasDataStorage
        || (typedModeler != nullptr
            && (typedModeler->hasDataStorageBinaryData()
                || typedModeler->hasDataStorageRecord));
    if ((blockControlEmitted() && object.m_isEntity)
        || object.m_version != m_version
        || (typedModeler != nullptr && !replayableFixedModelerBody)
        || (object.m_isEntity && !isReplayableFixedModelerRawEntity(object)
            && !isReplayableFixedEntityShellRawEntity(object)
            && !isReplayableSurfaceRawEntity(object)
            && !isReplayableCustomRawEntity(object))
        || object.m_handle == 0 || object.m_rawBytes.empty()) {
        return false;
    }
    if (m_version > DRW::AC1021) {
        if (object.m_rawBytes.size()
            > std::numeric_limits<std::uint64_t>::max() / 8u
            || static_cast<std::uint64_t>(object.m_bodyBitSize)
                > static_cast<std::uint64_t>(object.m_rawBytes.size()) * 8u) {
            return false;
        }
    }
    if (object.m_objectSize != 0
        && static_cast<std::uint64_t>(object.m_objectSize)
            != static_cast<std::uint64_t>(object.m_rawBytes.size())) {
        return false;
    }
    if (hasEmittedDwgObjectHandle(object.m_handle)) {
        return false;
    }

    const bool replayableCustomEntity = isReplayableCustomRawEntity(object);
    const bool replayableBlockOwnedEntity = replayableCustomEntity
        || replayableFixedModelerBody;

    // Modeler frames are opaque to the writer. Require an explicit typed
    // peer, reparse the original frame as the baseline, and refuse the raw
    // replay if any observable typed state has changed. A storage-backed
    // frame is admitted only when its exact bounded SAB record is staged for
    // section-level handle/payload closure during AC1027+ finalization.
    if (replayableFixedModelerBody) {
        DRW_DwgCommonLinkEvidence typedLinkEvidence =
            DRW_DwgCommonLinkEvidence::Unknown;
        if (typedModeler != nullptr
            && typedModeler->hasDwgCommonLinkTail()) {
            const bool hasTypedLinks =
                typedModeler->parentHandle != DRW::NoHandle
                || !typedModeler->reactorHandles.empty()
                || typedModeler->dwgReactorCount() != 0
                || typedModeler->xDictHandle != DRW::NoHandle;
            typedLinkEvidence = hasTypedLinks
                ? DRW_DwgCommonLinkEvidence::Validated
                : DRW_DwgCommonLinkEvidence::ValidatedAbsent;
        }
        const std::uint32_t typedBlockOwner =
            typedModeler == nullptr
                ? static_cast<std::uint32_t>(DRW::NoHandle)
            : typedModeler->parentHandle != DRW::NoHandle
                ? typedModeler->parentHandle
                : typedModeler->space == DRW::PaperSpace
                    ? DRW::DwgPaperSpaceBlockRecordHandle
                    : DRW::DwgModelSpaceBlockRecordHandle;
        const bool isSupportedAcdsModeler = typedModeler != nullptr
            && (typedModeler->eType == DRW::REGION
                || typedModeler->eType == DRW::E3DSOLID);
        static constexpr char sabMarker[] = "ACIS BinaryFile";
        const std::size_t sabMarkerLength = sizeof(sabMarker) - 1u;
        char expectedStorageHandleKey[32] = {};
        if (typedModeler != nullptr) {
            std::snprintf(expectedStorageHandleKey,
                          sizeof(expectedStorageHandleKey), "%llX",
                          static_cast<unsigned long long>(
                              typedModeler->dataStorageHandle));
        }
        const bool hasExactStorageMarker = typedModeler != nullptr
            && drw_hasSabMinimumHeader(typedModeler->dataStorageData)
            && typedModeler->hasDataStoragePayloadMarker
            && typedModeler->dataStoragePayloadMarkerSection == "datastore"
            && typedModeler->dataStoragePayloadMarkerLength == sabMarkerLength
            // ODA 24.2.2.3 prefixes the SAB stream with this marker.
            && typedModeler->dataStoragePayloadMarkerOffset == 0u
            && typedModeler->dataStoragePayloadMarkerOffset
                   <= typedModeler->dataStorageData.size()
            && sabMarkerLength
                   <= typedModeler->dataStorageData.size()
                       - typedModeler->dataStoragePayloadMarkerOffset
            && std::equal(sabMarker, sabMarker + sabMarkerLength,
                typedModeler->dataStorageData.begin()
                    + typedModeler->dataStoragePayloadMarkerOffset);
        const bool storageBindingValid = storageBackedModeler
            && m_version >= DRW::AC1027
            && object.m_hasDataStorage
            && typedModeler != nullptr
            && typedModeler->hasDataStorageBinaryData()
            && typedModeler->hasDataStorageRecord
            && isSupportedAcdsModeler
            && typedModeler->dataStorageHandle != DRW::NoHandle
            // The retained DWG frame carries the presence bit, not an
            // alternate AcDs record identity. On reread the record is
            // looked up by this entity's handle.
            && typedModeler->dataStorageHandle == object.m_handle
            && typedModeler->dataStorageHandleKey
                   == expectedStorageHandleKey
            && !typedModeler->dataStorageData.empty()
            && typedModeler->dataStorageData.size()
                   <= DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
            && hasExactStorageMarker
            && typedModeler->m_dwgAcisPayload.empty()
            && typedModeler->m_dwgSourceVersion == m_version
            && typedModeler->m_modelerVersion == 2
            && !typedModeler->m_isEmpty
            && typedModeler->m_hasModelerData;
        if (typedModeler == nullptr || object.m_isCustomClass
            || object.m_hasDataStorage
                   != typedModeler->hasDataStorageBinaryData()
            || (storageBackedModeler && !storageBindingValid)
            || (!storageBackedModeler
                && (typedModeler->hasDataStorageRecord
                    || !typedModeler->dataStorageData.empty()
                    || typedModeler->hasDataStoragePayloadMarker))
            || object.m_commonLinkEvidence ==
                   DRW_DwgCommonLinkEvidence::Unknown
            || object.m_commonLinkEvidence != typedLinkEvidence
            || typedModeler->m_historyHandle != 0
            || object.m_handle != typedModeler->handle
            || rawBlockOwnerHandle(object) != typedBlockOwner
            || object.m_parentHandle != typedModeler->parentHandle
            || object.m_reactorHandles != typedModeler->reactorHandles
            || object.m_xDictHandle != typedModeler->xDictHandle
            || object.m_numReactors != typedModeler->dwgReactorCount()
            || object.m_xDictFlag != typedModeler->dwgXDictionaryFlag()
            || !drwDwgCommonLinkEvidenceValidated(
                object.m_commonLinkEvidence)
            || object.m_rawBytes != typedModeler->m_rawBytes
            || object.m_bodyBitSize != typedModeler->m_bodyBitSize
            || object.m_objectSize != typedModeler->m_objectSize
            || (typedModeler->m_dwgSourceVersion != DRW::UNKNOWNV
                && typedModeler->m_dwgSourceVersion != m_version)) {
            return false;
        }
        const std::uint16_t expectedObjectType =
            typedModeler->eType == DRW::REGION ? 37u
            : typedModeler->eType == DRW::E3DSOLID ? 38u
            : typedModeler->eType == DRW::BODY ? 39u
            : 0u;
        if (expectedObjectType == 0u
            || object.m_objectType != expectedObjectType)
            return false;

        // object owns this immutable frame for the duration of the parse.
        dwgBuffer sourceFrame(object.m_rawBytes.data(),
                              object.m_rawBytes.size());
        DRW_ModelerGeometry parsedPeer(typedModeler->eType);
        if (!parsedPeer.parseDwg(m_version, &sourceFrame,
                                 object.m_bodyBitSize)
            || !sourceFrame.isGood())
            return false;
        // The retained raw frame was equality-checked before parsing. This
        // peer validates decoded state; copying the input frame into it would
        // only repeat that comparison after an extra full-frame allocation.
        parsedPeer.m_bodyBitSize = object.m_bodyBitSize;
        parsedPeer.m_objectSize = object.m_objectSize;
        if (storageBackedModeler) {
            // These fields are supplied by the exactly-linked AcDs record,
            // not encoded in the entity frame. Validate their admitted
            // profile above, then compare the remaining typed state against
            // the raw-frame parse as usual.
            parsedPeer.hasDataStorageRecord =
                typedModeler->hasDataStorageRecord;
            parsedPeer.dataStorageHandle = typedModeler->dataStorageHandle;
            parsedPeer.dataStorageHandleKey =
                typedModeler->dataStorageHandleKey;
            // AcDs bytes are not encoded in the entity frame. Avoid making a
            // temporary payload copy; finalization compares the pending owned
            // payload snapshot with the linked section record.
            parsedPeer.dataStorageSegmentIndex =
                typedModeler->dataStorageSegmentIndex;
            parsedPeer.dataStorageSchemaIndex =
                typedModeler->dataStorageSchemaIndex;
            parsedPeer.hasDataStoragePayloadMarker =
                typedModeler->hasDataStoragePayloadMarker;
            parsedPeer.dataStoragePayloadMarkerOffset =
                typedModeler->dataStoragePayloadMarkerOffset;
            parsedPeer.dataStoragePayloadMarkerLength =
                typedModeler->dataStoragePayloadMarkerLength;
            parsedPeer.dataStoragePayloadMarkerSection =
                typedModeler->dataStoragePayloadMarkerSection;
            parsedPeer.m_modelerVersion = typedModeler->m_modelerVersion;
            parsedPeer.m_dwgSourceVersion = typedModeler->m_dwgSourceVersion;
        }

        const auto sameCoord = [](const DRW_Coord& lhs,
                                  const DRW_Coord& rhs) {
            return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
        };
        const auto sameVariant = [this, &sameCoord](
            const DRW_Variant& lhs, const DRW_Variant& rhs) {
            if (lhs.type() != rhs.type() || lhs.code() != rhs.code()
                || lhs.isLayerRef() != rhs.isLayerRef()
                || lhs.canReplayDwgRawLayerReference(m_version)
                    != rhs.canReplayDwgRawLayerReference(m_version))
                return false;
            if (lhs.canReplayDwgRawLayerReference(m_version)
                && lhs.rawDwgLayerReference()
                    != rhs.rawDwgLayerReference())
                return false;
            switch (lhs.type()) {
            case DRW_Variant::STRING:
                return std::strcmp(lhs.c_str(), rhs.c_str()) == 0;
            case DRW_Variant::INTEGER:
                return lhs.i_val() == rhs.i_val();
            case DRW_Variant::INTEGER64:
                return lhs.i64_val() == rhs.i64_val();
            case DRW_Variant::DOUBLE:
                return lhs.d_val() == rhs.d_val();
            case DRW_Variant::COORD: {
                const DRW_Coord* lhsCoord = lhs.coord();
                const DRW_Coord* rhsCoord = rhs.coord();
                return lhsCoord != nullptr && rhsCoord != nullptr
                    && sameCoord(*lhsCoord, *rhsCoord);
            }
            case DRW_Variant::BINARY: {
                const auto* lhsBytes = lhs.binary();
                const auto* rhsBytes = rhs.binary();
                return lhsBytes != nullptr && rhsBytes != nullptr
                    && *lhsBytes == *rhsBytes;
            }
            case DRW_Variant::INVALID:
                return true;
            }
            return false;
        };
        const auto sameExtData = [&sameVariant](
            const std::vector<std::shared_ptr<DRW_Variant>>& lhs,
            const std::vector<std::shared_ptr<DRW_Variant>>& rhs) {
            if (lhs.size() != rhs.size())
                return false;
            for (std::size_t i = 0; i < lhs.size(); ++i) {
                if (static_cast<bool>(lhs[i]) != static_cast<bool>(rhs[i])
                    || (lhs[i] && !sameVariant(*lhs[i], *rhs[i])))
                    return false;
            }
            return true;
        };
        const auto sameAppData = [&sameVariant](
            const std::list<std::list<DRW_Variant>>& lhs,
            const std::list<std::list<DRW_Variant>>& rhs) {
            if (lhs.size() != rhs.size())
                return false;
            auto lhsGroup = lhs.cbegin();
            auto rhsGroup = rhs.cbegin();
            for (; lhsGroup != lhs.cend(); ++lhsGroup, ++rhsGroup) {
                if (lhsGroup->size() != rhsGroup->size())
                    return false;
                auto lhsValue = lhsGroup->cbegin();
                auto rhsValue = rhsGroup->cbegin();
                for (; lhsValue != lhsGroup->cend(); ++lhsValue, ++rhsValue) {
                    if (!sameVariant(*lhsValue, *rhsValue))
                        return false;
                }
            }
            return true;
        };
        const auto samePendingRefs = [](
            const std::vector<DRW_Entity::PendingHandleRef>& lhs,
            const std::vector<DRW_Entity::PendingHandleRef>& rhs) {
            if (lhs.size() != rhs.size())
                return false;
            for (std::size_t i = 0; i < lhs.size(); ++i) {
                if (lhs[i].indexInExtData != rhs[i].indexInExtData
                    || lhs[i].handleRef != rhs[i].handleRef
                    || lhs[i].rawHandleRef != rhs[i].rawHandleRef
                    || lhs[i].useRawHandleRef != rhs[i].useRawHandleRef)
                    return false;
            }
            return true;
        };
        const auto sameDwHandle = [](const dwgHandle& lhs,
                                     const dwgHandle& rhs) {
            return lhs.code == rhs.code && lhs.size == rhs.size
                && lhs.ref == rhs.ref && lhs.ref64 == rhs.ref64;
        };
        const auto sameCommonState = [&](const DRW_ModelerGeometry& lhs,
                                         const DRW_ModelerGeometry& rhs) {
            return lhs.eType == rhs.eType && lhs.handle == rhs.handle
                && lhs.parentHandle == rhs.parentHandle
                && lhs.space == rhs.space && lhs.layer == rhs.layer
                && lhs.lineType == rhs.lineType && lhs.material == rhs.material
                && lhs.color == rhs.color && lhs.lWeight == rhs.lWeight
                && lhs.ltypeScale == rhs.ltypeScale
                && lhs.visible == rhs.visible
                && lhs.numProxyGraph == rhs.numProxyGraph
                && lhs.proxyGraphics == rhs.proxyGraphics
                && lhs.color24 == rhs.color24 && lhs.colorName == rhs.colorName
                && lhs.transparency == rhs.transparency
                && lhs.plotStyle == rhs.plotStyle && lhs.shadow == rhs.shadow
                && lhs.shadowHandle == rhs.shadowHandle
                && lhs.fullVisualStyleHandle == rhs.fullVisualStyleHandle
                && lhs.faceVisualStyleHandle == rhs.faceVisualStyleHandle
                && lhs.edgeVisualStyleHandle == rhs.edgeVisualStyleHandle
                && lhs.reactorHandles == rhs.reactorHandles
                && lhs.xDictHandle == rhs.xDictHandle
                && lhs.hasDataStorageRecord == rhs.hasDataStorageRecord
                && lhs.dataStorageHandle == rhs.dataStorageHandle
                && lhs.dataStorageHandleKey == rhs.dataStorageHandleKey
                && lhs.dataStorageSegmentIndex == rhs.dataStorageSegmentIndex
                && lhs.dataStorageSchemaIndex == rhs.dataStorageSchemaIndex
                && lhs.hasDataStoragePayloadMarker
                    == rhs.hasDataStoragePayloadMarker
                && lhs.dataStoragePayloadMarkerOffset
                    == rhs.dataStoragePayloadMarkerOffset
                && lhs.dataStoragePayloadMarkerLength
                    == rhs.dataStoragePayloadMarkerLength
                && lhs.dataStoragePayloadMarkerSection
                    == rhs.dataStoragePayloadMarkerSection
                && lhs.hasDataStorageBinaryData()
                    == rhs.hasDataStorageBinaryData()
                && lhs.haveExtrusion == rhs.haveExtrusion
                && sameExtData(lhs.extData, rhs.extData)
                && sameAppData(lhs.appData, rhs.appData)
                && samePendingRefs(lhs.pendingAppIdResolutions,
                                   rhs.pendingAppIdResolutions)
                && samePendingRefs(lhs.pendingLayerRefResolutions,
                                   rhs.pendingLayerRefResolutions)
                && lhs.haveNextLinks == rhs.haveNextLinks
                && lhs.hasDsData == rhs.hasDsData
                && lhs.plotFlags == rhs.plotFlags && lhs.ltFlags == rhs.ltFlags
                && lhs.materialFlag == rhs.materialFlag
                && lhs.shadowFlag == rhs.shadowFlag
                && lhs.hasFullVisualStyle == rhs.hasFullVisualStyle
                && lhs.hasFaceVisualStyle == rhs.hasFaceVisualStyle
                && lhs.hasEdgeVisualStyle == rhs.hasEdgeVisualStyle
                && lhs.hasAcDbColorH == rhs.hasAcDbColorH
                && lhs.acDbColorHandle == rhs.acDbColorHandle
                && sameDwHandle(lhs.lTypeH, rhs.lTypeH)
                && sameDwHandle(lhs.layerH, rhs.layerH)
                && lhs.nextEntLink == rhs.nextEntLink
                && lhs.prevEntLink == rhs.prevEntLink
                && lhs.ownerHandle == rhs.ownerHandle
                && lhs.xDictFlag == rhs.xDictFlag
                && lhs.numReactors == rhs.numReactors
                && lhs.commonLinkTailValidated
                    == rhs.commonLinkTailValidated
                && lhs.objSize == rhs.objSize
                && lhs.dwgDataEndBit == rhs.dwgDataEndBit
                && lhs.oType == rhs.oType
                && samePendingRefs(lhs.dwgEedAppIdWriteRefs,
                                   rhs.dwgEedAppIdWriteRefs)
                && samePendingRefs(lhs.dwgEedLayerWriteRefs,
                                   rhs.dwgEedLayerWriteRefs)
                && lhs.dwgEedCodePage == rhs.dwgEedCodePage
                && sameCoord(lhs.extAxisX, rhs.extAxisX)
                && sameCoord(lhs.extAxisY, rhs.extAxisY);
        };
        const auto samePayloadChunks = [](
            const std::vector<DRW_ModelerPayloadChunk>& lhs,
            const std::vector<DRW_ModelerPayloadChunk>& rhs) {
            if (lhs.size() != rhs.size())
                return false;
            for (std::size_t i = 0; i < lhs.size(); ++i) {
                if (lhs[i].m_groupCode != rhs[i].m_groupCode
                    || lhs[i].m_offset != rhs[i].m_offset
                    || lhs[i].m_length != rhs[i].m_length)
                    return false;
            }
            return true;
        };
        const auto samePayloadRanges = [](
            const std::vector<DRW_ModelerPayloadRange>& lhs,
            const std::vector<DRW_ModelerPayloadRange>& rhs) {
            if (lhs.size() != rhs.size())
                return false;
            for (std::size_t i = 0; i < lhs.size(); ++i) {
                if (lhs[i].m_kind != rhs[i].m_kind
                    || lhs[i].m_section != rhs[i].m_section
                    || lhs[i].m_offset != rhs[i].m_offset
                    || lhs[i].m_bitOffset != rhs[i].m_bitOffset
                    || lhs[i].m_length != rhs[i].m_length
                    || lhs[i].m_declaredByteSize
                        != rhs[i].m_declaredByteSize
                    || lhs[i].m_consistency != rhs[i].m_consistency
                    || lhs[i].m_confidence != rhs[i].m_confidence
                    || lhs[i].m_markerText != rhs[i].m_markerText)
                    return false;
            }
            return true;
        };
        if (!sameCommonState(*typedModeler, parsedPeer)
            || typedModeler->m_modelerVersion
                != parsedPeer.m_modelerVersion
            || typedModeler->m_hasDxfModelerFlag
                != parsedPeer.m_hasDxfModelerFlag
            || typedModeler->m_dxfModelerFlag
                != parsedPeer.m_dxfModelerFlag
            || typedModeler->m_hasDxfModelerUid
                != parsedPeer.m_hasDxfModelerUid
            || typedModeler->m_dxfModelerUid
                != parsedPeer.m_dxfModelerUid
            || typedModeler->m_dwgSourceVersion
                != parsedPeer.m_dwgSourceVersion
            || typedModeler->m_bodyBitSize != parsedPeer.m_bodyBitSize
            || typedModeler->m_objectSize != parsedPeer.m_objectSize
            || typedModeler->m_isEmpty != parsedPeer.m_isEmpty
            || typedModeler->m_hasModelerData
                != parsedPeer.m_hasModelerData
            || typedModeler->m_modelerDataUnknownBit
                != parsedPeer.m_modelerDataUnknownBit
            || typedModeler->m_hasWireframe != parsedPeer.m_hasWireframe
            || typedModeler->m_historyHandle != parsedPeer.m_historyHandle
            || typedModeler->m_dwgAcisPayload
                != parsedPeer.m_dwgAcisPayload
            || !samePayloadChunks(typedModeler->m_dxfPayloadChunks,
                                  parsedPeer.m_dxfPayloadChunks)
            || !samePayloadRanges(typedModeler->m_payloadRanges,
                                  parsedPeer.m_payloadRanges))
            return false;
    } else if (typedModeler != nullptr) {
        return false;
    }
    if (replayableBlockOwnedEntity
        && object.m_blockOwnerHandle != DRW::NoHandle
        && object.m_parentHandle == DRW::NoHandle
        && object.m_blockOwnerHandle != reservedHandle::BLOCK_MODEL_SPACE
        && object.m_blockOwnerHandle != reservedHandle::BLOCK_PAPER_SPACE)
        return false;
    if (replayableBlockOwnedEntity && !canRecordRawBlockOwnedEntity(object))
        return false;

    // Fixed modeler frames contain opaque body/handle data, including a
    // history-object reference that this raw carrier cannot safely remap.
    // Require the encoded entity handle to remain identical before reserving
    // any target handle or mutating writer state. A typed modeler rewrite is
    // required for handle remapping.
    if (replayableFixedModelerBody) {
        dwgHandle sourceEntityHandle;
        if (!readRawObjectHandle(object.m_rawBytes, m_version,
                                 sourceEntityHandle)
            || sourceEntityHandle.ref64 != object.m_handle)
            return false;
    }

    m_handles.reserve(object.m_handle);
    const std::vector<DwgClassDefinition> classDefinitionsBefore =
        m_dwgClassDefinitions;
    const auto rawClassInstanceHandlesBefore = m_rawClassInstanceHandles;
    const auto classInstanceHandleOwnersBefore =
        m_dwgClassInstanceHandleOwners;
    const auto classInstanceEmittedHandlesBefore =
        m_dwgClassInstanceEmittedHandles;
    const auto classInstanceEmissionCountsBefore =
        m_dwgClassInstanceEmissionCounts;
    const auto rawClassNumRemapBefore = m_rawClassNumRemap;
    const auto rawObjectOverridesBefore = m_rawObjectOverrides;
    const bool classConflictBefore = m_hasDwgClassConflict;
    const std::size_t outputStart = m_buf.size();
    const std::size_t objectMapStart = m_objectMap.size();
    const std::size_t pendingStorageStart =
        m_pendingModelerDataStorageReplay.size();
    const std::size_t pendingStorageBytesStart =
        m_pendingModelerDataStoragePayloadBytes;
    bool committed = false;
    const auto rollback = [&]() {
        if (committed)
            return;
        m_dwgClassDefinitions = classDefinitionsBefore;
        m_rawClassInstanceHandles = rawClassInstanceHandlesBefore;
        m_dwgClassInstanceHandleOwners = classInstanceHandleOwnersBefore;
        m_dwgClassInstanceEmittedHandles =
            classInstanceEmittedHandlesBefore;
        m_dwgClassInstanceEmissionCounts = classInstanceEmissionCountsBefore;
        m_rawClassNumRemap = rawClassNumRemapBefore;
        m_rawObjectOverrides = rawObjectOverridesBefore;
        m_hasDwgClassConflict = classConflictBefore;
        m_buf.truncate(outputStart);
        if (objectMapStart <= m_objectMap.size()) {
            for (std::size_t index = objectMapStart;
                 index < m_objectMap.size(); ++index)
                m_emittedDwgObjectHandles.erase(m_objectMap[index].first);
            m_objectMap.resize(objectMapStart);
        }
        if (pendingStorageStart <= m_pendingModelerDataStorageReplay.size())
            m_pendingModelerDataStorageReplay.resize(pendingStorageStart);
        m_pendingModelerDataStoragePayloadBytes = pendingStorageBytesStart;
    };
    const auto fail = [&]() {
        m_currentDwgObjectFrameProvenance = {};
        rollback();
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        return false;
    };

    PendingModelerDataStorageReplay pendingStorage;
    if (storageBackedModeler) {
        const std::size_t payloadSize = typedModeler->dataStorageData.size();
        if (payloadSize > DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
            || m_pendingModelerDataStoragePayloadBytes
                   > DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
                       - payloadSize)
            return fail();
        try {
            pendingStorage.modelerHandle = object.m_handle;
            pendingStorage.recordHandle = typedModeler->dataStorageHandle;
            pendingStorage.recordHandleKey =
                typedModeler->dataStorageHandleKey;
            pendingStorage.ownerHandle = rawBlockOwnerHandle(object);
            pendingStorage.segmentIndex =
                typedModeler->dataStorageSegmentIndex;
            pendingStorage.schemaIndex =
                typedModeler->dataStorageSchemaIndex;
            pendingStorage.payload = typedModeler->dataStorageData;
            pendingStorage.hasPayloadMarker =
                typedModeler->hasDataStoragePayloadMarker;
            pendingStorage.payloadMarkerOffset =
                typedModeler->dataStoragePayloadMarkerOffset;
            pendingStorage.payloadMarkerLength =
                typedModeler->dataStoragePayloadMarkerLength;
            pendingStorage.payloadMarkerSection =
                typedModeler->dataStoragePayloadMarkerSection;
            m_pendingModelerDataStorageReplay.reserve(
                m_pendingModelerDataStorageReplay.size() + 1u);
        } catch (...) {
            return fail();
        }
    }
    const std::uint32_t sourceOwner = object.m_parentHandle;
    const std::uint32_t targetOwner = rawBlockOwnerHandle(object);
    // A fixed modeler body is replayed as an opaque same-version frame. Its
    // owner relationship is part of that frame's provenance; moving it would
    // require a typed modeler rewrite rather than an unqualified raw replay.
    if (replayableFixedModelerBody && sourceOwner != DRW::NoHandle
        && targetOwner != sourceOwner)
        return fail();
    if (!registerRawObjectClass(object))
        return fail();

    const std::uint16_t sourceType =
        static_cast<std::uint16_t>(object.m_objectType);
    const std::uint16_t writerType = remappedRawClassNum(object);
    if (m_currentDwgObjectFrameProvenance.classNumber != 0
        && m_currentDwgObjectFrameProvenance.classNumber != writerType)
        return fail();
    const std::vector<std::uint8_t>* bodyBytes = &object.m_rawBytes;
    std::vector<std::uint8_t> patched;
    std::vector<std::uint8_t> patchedHandle;
    std::vector<std::uint8_t> patchedDataSize;
    std::vector<std::uint8_t> patchedOwner;
    std::uint32_t bodyBitSize = object.m_bodyBitSize;
    std::int64_t objectDataBitDelta = 0;
    if (object.m_isCustomClass && sourceType >= 500 && writerType != sourceType) {
        std::int64_t bitDelta = 0;
        if (!patchRawObjectType(object.m_rawBytes, m_version, writerType,
                                patched, &bitDelta))
            return fail();
        bodyBytes = &patched;
        objectDataBitDelta += bitDelta;
    }
    dwgHandle encodedHandle;
    if (!readRawObjectHandle(*bodyBytes, m_version, encodedHandle))
        return fail();
    if (encodedHandle.ref64 != object.m_handle) {
        std::int64_t bitDelta = 0;
        if (!patchRawObjectHandle(*bodyBytes, m_version, object.m_handle,
                                  patchedHandle, &bitDelta))
            return fail();
        bodyBytes = &patchedHandle;
        objectDataBitDelta += bitDelta;
    }
    if (m_version < DRW::AC1024 && objectDataBitDelta != 0) {
        if (!adjustRawObjectDataBitSize(*bodyBytes, m_version,
                                        objectDataBitDelta, patchedDataSize))
            return fail();
        bodyBytes = &patchedDataSize;
    }
    if (replayableCustomEntity && sourceOwner != DRW::NoHandle
        && targetOwner != sourceOwner) {
        if (!patchRawEntityOwner(*bodyBytes, m_version, sourceOwner,
                                 targetOwner, bodyBitSize, patchedOwner,
                                 bodyBitSize))
            return fail();
        bodyBytes = &patchedOwner;
    }
    if (bodyBytes->empty())
        return fail();
    dwgBuffer typeReader(
        const_cast<std::uint8_t*>(bodyBytes->data()), bodyBytes->size());
    const std::uint16_t actualType = typeReader.getObjType(m_version);
    if (!typeReader.isGood() || actualType != writerType)
        return fail();
    if (bodyBytes->size() > DwgObjectFrame::MaxBodySize
        || bodyBytes->size() > static_cast<std::size_t>(
            std::numeric_limits<std::int32_t>::max())) {
        return fail();
    }
    if (m_buf.size() > std::numeric_limits<std::uint32_t>::max()) {
        return fail();
    }

    const std::uint32_t frameStart = static_cast<std::uint32_t>(m_buf.size());
    m_buf.putModularShort(static_cast<std::int32_t>(bodyBytes->size()));
    if (!m_buf.isGood()) {
        return fail();
    }
    if (m_version > DRW::AC1021)
        m_buf.putUModularChar(bodyBitSize);
    if (!m_buf.isGood()) {
        return fail();
    }
    const size_t bodyStart = m_buf.size();
    m_buf.putBytes(bodyBytes->data(), bodyBytes->size());

    const std::uint16_t crc = m_buf.crc16(0xC0C1, static_cast<size_t>(frameStart),
                                    bodyStart + bodyBytes->size());
    m_buf.putRawShort16(crc);
    if (!m_buf.isGood()
        || m_buf.size() > std::numeric_limits<std::uint32_t>::max()) {
        return fail();
    }
    if (!publishDwgObjectMapEntry(object.m_handle, frameStart))
        return fail();
    if (storageBackedModeler) {
        m_pendingModelerDataStoragePayloadBytes +=
            pendingStorage.payload.size();
        m_pendingModelerDataStorageReplay.push_back(
            std::move(pendingStorage));
    }
    if (replayableBlockOwnedEntity
        && !recordRawBlockOwnedEntity(object)) {
        return fail();
    }
    markDwgClassInstanceEmitted(object.m_handle);
    if (m_nextDwgObjectFrameGeneration == 0
        || m_nextDwgObjectFrameGeneration
               == std::numeric_limits<std::uint64_t>::max()) {
        return fail();
    }
    m_lastDwgObjectFrame.valid = true;
    m_lastDwgObjectFrame.generation = m_nextDwgObjectFrameGeneration++;
    m_lastDwgObjectFrame.objectHandle = object.m_handle;
    m_lastDwgObjectFrame.version = m_version;
    m_lastDwgObjectFrame.dataBitSize = m_version > DRW::AC1021
        ? bodyBitSize : static_cast<std::uint64_t>(bodyBytes->size()) * 8u;
    m_lastDwgObjectFrame.handleBitSize = 0;
    m_lastDwgObjectFrame.classNumber = actualType;
    m_lastDwgObjectFrame.writerOperation =
        m_currentDwgObjectFrameProvenance.writerOperation;
    m_lastDwgObjectFrame.admissionToken =
        m_currentDwgObjectFrameProvenance.admissionToken;
    committed = true;
    m_lastDwgObjectFrameValid = true;
    m_currentDwgObjectFrameProvenance = {};
    return true;
}

bool dwgWriter15::validatePendingModelerDataStorageReplay(
    const DRW_DataStorageSection* section,
    const std::uint8_t* sectionBytes,
    std::size_t sectionByteLength) const {
    if (section == nullptr)
        return m_pendingModelerDataStorageReplay.empty();
    if (section->m_name != "AcDb:AcDsPrototype_1b"
        || section->m_version != m_version || section->parseFailed
        || !section->structurallyValid || !section->replayAllowed)
        return false;
    if (sectionBytes == nullptr
        || sectionByteLength != section->sectionByteLength)
        return false;

    bool allPayloadsRetainable =
        sectionByteLength <= DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP;
    std::size_t retainedPayloadBytes = 0;
    for (const DRW_DataStorageRecord& record : section->records) {
        const std::uint64_t payloadLength = record.isBlobReference
            ? record.blobTotalByteLength : record.dataByteLength;
        if (!allPayloadsRetainable
            || payloadLength
                   > DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
                       - retainedPayloadBytes) {
            allPayloadsRetainable = false;
            continue;
        }
        retainedPayloadBytes += static_cast<std::size_t>(payloadLength);
    }
    if (!m_pendingModelerDataStorageReplay.empty()
        && (m_version < DRW::AC1027 || !allPayloadsRetainable))
        return false;

    std::set<std::uint32_t> modelerHandles;
    std::set<std::uint64_t> recordHandles;
    std::set<std::string> recordHandleKeys;
    std::set<const DRW_DataStorageRecord*> boundRecords;
    static constexpr char sabMarker[] = "ACIS BinaryFile";
    constexpr std::size_t sabMarkerLength = sizeof(sabMarker) - 1u;

    for (const PendingModelerDataStorageReplay& pending :
         m_pendingModelerDataStorageReplay) {
        if (pending.modelerHandle == 0 || pending.recordHandle == 0
            || pending.recordHandle != pending.modelerHandle
            || pending.recordHandleKey.empty() || pending.payload.empty()
            || pending.payload.size()
                   > DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
            || !drw_hasSabMinimumHeader(pending.payload)
            || !pending.hasPayloadMarker
            || pending.payloadMarkerSection != "datastore"
            || pending.payloadMarkerLength != sabMarkerLength
            || pending.payloadMarkerOffset != 0u
            || pending.payloadMarkerOffset > pending.payload.size()
            || sabMarkerLength
                   > pending.payload.size() - pending.payloadMarkerOffset
            || !std::equal(sabMarker, sabMarker + sabMarkerLength,
                pending.payload.begin() + pending.payloadMarkerOffset)
            || !modelerHandles.insert(pending.modelerHandle).second
            || !recordHandles.insert(pending.recordHandle).second
            || !recordHandleKeys.insert(pending.recordHandleKey).second)
            return false;

        const DRW_DataStorageRecord* byHandle =
            section->findRecordByHandle(pending.recordHandle);
        const DRW_DataStorageRecord* byKey =
            section->findRecordByHandleKey(pending.recordHandleKey);
        DataStoragePayloadInspection payloadInspection;
        if (byHandle == nullptr || byKey == nullptr || byHandle != byKey
            || byHandle->handle != pending.recordHandle
            || byHandle->handleKey != pending.recordHandleKey
            || !byHandle->isHandleSafe
            || byHandle->segmentIndex != pending.segmentIndex
            || byHandle->schemaIndex != pending.schemaIndex
            || !inspectDataStorageRecordPayload(
                sectionBytes, sectionByteLength, *section, *byHandle,
                &pending.payload, payloadInspection)
            || payloadInspection.hasAcisMarker != pending.hasPayloadMarker
            || (payloadInspection.hasAcisMarker
                && payloadInspection.acisMarkerOffset
                       != pending.payloadMarkerOffset)
            || (payloadInspection.hasAcisMarker
                ? (pending.payloadMarkerLength != sabMarkerLength
                    || pending.payloadMarkerSection != "datastore")
                : (pending.payloadMarkerLength != 0u
                    || !pending.payloadMarkerSection.empty()))
            || (byHandle->isBlobReference
                ? byHandle->blobTotalByteLength != pending.payload.size()
                : byHandle->dataByteLength != pending.payload.size()))
            return false;

        const std::size_t recordIndex = static_cast<std::size_t>(
            byHandle - section->records.data());
        const auto handleIndexes =
            section->recordIndexesByHandle.find(pending.recordHandle);
        const auto keyIndexes =
            section->recordIndexesByHandleKey.find(pending.recordHandleKey);
        if (recordIndex >= section->records.size()
            || handleIndexes == section->recordIndexesByHandle.end()
            || keyIndexes == section->recordIndexesByHandleKey.end()
            || handleIndexes->second.size() != 1u
            || keyIndexes->second.size() != 1u
            || handleIndexes->second.front() != recordIndex
            || keyIndexes->second.front() != recordIndex
            || !boundRecords.insert(byHandle).second)
            return false;

        // Frame publication rejects duplicate handles, so presence in the
        // synchronized emitted-handle ledger means exactly one object frame.
        if (!hasEmittedDwgObjectHandle(pending.modelerHandle))
            return false;

        std::uint32_t membershipOwner = pending.ownerHandle;
        if (pending.ownerHandle == DRW::NoHandle
            || pending.ownerHandle == reservedHandle::BLOCK_MODEL_SPACE) {
            membershipOwner = reservedHandle::BLOCK_MODEL_SPACE;
        } else if (pending.ownerHandle
                   == reservedHandle::BLOCK_PAPER_SPACE) {
            membershipOwner = reservedHandle::BLOCK_PAPER_SPACE;
        }
        if (m_blockOwnedEntityHandles.count(
                std::make_pair(membershipOwner, pending.modelerHandle)) == 0u)
            return false;
    }

    try {
        std::set<std::pair<std::uint32_t, std::uint64_t>> requiredSearch;
        for (const PendingModelerDataStorageReplay& pending :
             m_pendingModelerDataStorageReplay)
            requiredSearch.emplace(pending.schemaIndex, pending.recordHandle);
        if (!validateModelerDataStorageSearch(
                *section, sectionBytes, sectionByteLength, requiredSearch))
            return false;
    } catch (...) {
        return false;
    }

    // A marker-bearing payload that the old retaining parse would have copied
    // must have exactly one typed modeler peer; otherwise the writer would
    // silently reproduce an orphan solid or attach it by encounter order.
    std::size_t eligiblePayloadBytes = 0;
    const bool sectionFitsRetentionCap = sectionByteLength
        <= DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP;
    for (const DRW_DataStorageRecord& record : section->records) {
        const std::uint64_t payloadLength = record.isBlobReference
            ? record.blobTotalByteLength : record.dataByteLength;
        const bool payloadWouldHaveBeenRetained = sectionFitsRetentionCap
            && payloadLength
                   <= DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
                       - eligiblePayloadBytes;
        if (!payloadWouldHaveBeenRetained)
            continue;
        eligiblePayloadBytes += static_cast<std::size_t>(payloadLength);
        DataStoragePayloadInspection payloadInspection;
        if (!inspectDataStorageRecordPayload(
                sectionBytes, sectionByteLength, *section, record, nullptr,
                payloadInspection))
            return false;
        if (payloadInspection.hasAcisMarker
            && boundRecords.count(&record) == 0u)
            return false;
    }
    return true;
}

bool dwgWriter15::hasEmittedDwgObjectHandle(std::uint32_t handle) const {
    return m_emittedDwgObjectHandles.find(handle)
        != m_emittedDwgObjectHandles.end();
}

bool dwgWriter15::publishDwgObjectMapEntry(
    std::uint32_t handle, std::uint32_t frameOffset) {
    const auto inserted = m_emittedDwgObjectHandles.insert(handle);
    if (!inserted.second)
        return false;
    try {
        m_objectMap.emplace_back(handle, frameOffset);
    } catch (...) {
        m_emittedDwgObjectHandles.erase(inserted.first);
        throw;
    }
    return true;
}

dwgBufferW& dwgWriter15::beginObject(std::uint32_t handle) {
    m_currentHandle = handle;
    m_currentDwgObjectFrameProvenance =
        m_pendingDwgObjectFrameProvenance;
    m_pendingDwgObjectFrameProvenance = {};
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_objectBody.reset();
    m_objectBody.setEedLayerByteOrder(m_eedLayerByteOrder);
    m_objectStrings.reset();
    m_objectHandles.reset();
    return m_objectBody;
}

bool dwgWriter15::captureLastDwgObjectHandleOccurrences(
    std::uint64_t mergedStringBaseBit, std::uint64_t mergedHandleBaseBit,
    bool stringsMergedIntoData, bool handlesMergedIntoData) {
    DRW::DwgObjectFrameReceipt frame;
    frame.objectHandle = m_currentHandle;
    frame.version = m_version;
    frame.dataBitSize = m_objectBody.bitCount();
    frame.handleBitSize = handlesMergedIntoData
        ? 0 : m_objectHandles.bitCount();

    if (m_objectBody.data().empty()) {
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_currentDwgObjectFrameProvenance = {};
        return false;
    }
    dwgBuffer typeReader(
        const_cast<std::uint8_t*>(m_objectBody.data().data()),
        m_objectBody.data().size());
    frame.classNumber = typeReader.getObjType(m_version);
    if (!typeReader.isGood()
        || (m_currentDwgObjectFrameProvenance.classNumber != 0
            && frame.classNumber
                   != m_currentDwgObjectFrameProvenance.classNumber)) {
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_currentDwgObjectFrameProvenance = {};
        return false;
    }
    frame.writerOperation =
        m_currentDwgObjectFrameProvenance.writerOperation;
    frame.admissionToken =
        m_currentDwgObjectFrameProvenance.admissionToken;

    std::uint32_t dataOrdinal = 0;
    std::uint32_t handleOrdinal = 0;
    bool valid = true;
    const auto append = [&frame, &valid](
            const dwgBufferW& buffer, DRW::DwgObjectHandleStream stream,
            DRW::DwgObjectSerializedSegment segment, std::uint64_t baseBit,
            std::uint32_t& segmentOrdinal) {
        for (const DRW::DwgHandleWriteOccurrence& token
             : buffer.handleOccurrences()) {
            if (token.endBit < token.startBit
                || baseBit > std::numeric_limits<std::uint64_t>::max()
                                  - token.endBit
                || segmentOrdinal == std::numeric_limits<std::uint32_t>::max()) {
                valid = false;
                return;
            }
            DRW::DwgHandleWriteOccurrence rebased = token;
            rebased.startBit += baseBit;
            rebased.endBit += baseBit;
            frame.occurrences.push_back(
                {frame.objectHandle, stream, segment, segmentOrdinal++, rebased});
        }
    };

    append(m_objectBody, DRW::DwgObjectHandleStream::Data,
           DRW::DwgObjectSerializedSegment::Data, 0, dataOrdinal);
    if (stringsMergedIntoData) {
        append(m_objectStrings, DRW::DwgObjectHandleStream::Strings,
               DRW::DwgObjectSerializedSegment::Data, mergedStringBaseBit,
               dataOrdinal);
    } else if (!m_objectStrings.handleOccurrences().empty()) {
        valid = false;
    }
    append(m_objectHandles, DRW::DwgObjectHandleStream::Handles,
           handlesMergedIntoData ? DRW::DwgObjectSerializedSegment::Data
                                  : DRW::DwgObjectSerializedSegment::Handles,
           handlesMergedIntoData ? mergedHandleBaseBit : 0,
           handlesMergedIntoData ? dataOrdinal : handleOrdinal);

    if (!valid || frame.objectHandle == 0 || frame.version == DRW::UNKNOWNV
        || m_nextDwgObjectFrameGeneration == 0) {
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        return false;
    }
    frame.generation = m_nextDwgObjectFrameGeneration++;
    frame.valid = true;
    m_lastDwgObjectFrame = std::move(frame);
    m_lastDwgObjectFrameValid = true;
    m_currentDwgObjectFrameProvenance = {};
    return true;
}

bool dwgWriter15::getLastDwgObjectHandleOccurrences(
    std::vector<DRW::DwgObjectHandleOccurrence>& occurrences) const {
    occurrences.clear();
    if (!m_lastDwgObjectFrameValid)
        return false;
    occurrences = m_lastDwgObjectFrame.occurrences;
    return true;
}

bool dwgWriter15::getLastDwgObjectFrame(
    DRW::DwgObjectFrameReceipt& frame) const {
    frame = {};
    if (!m_lastDwgObjectFrameValid)
        return false;
    frame = m_lastDwgObjectFrame;
    return true;
}

void dwgWriter15::configureTextCodec() {
    m_textCodec.setVersion(m_version, false);
    const char* codePage = dwgCodePageName(fileCodePageId());
    m_textCodec.setByteCodePage(codePage == nullptr ? "ANSI_1252" : codePage);
    m_buf.setDecoder(&m_textCodec);
    m_objectBody.setDecoder(&m_textCodec);
    m_objectStrings.setDecoder(&m_textCodec);
    m_objectHandles.setDecoder(&m_textCodec);
}

std::uint16_t dwgWriter15::fileCodePageId() const {
    if (m_header != nullptr) {
        const auto it = m_header->vars.find("$DWGCODEPAGE");
        if (it != m_header->vars.end() && it->second != nullptr
            && it->second->type() == DRW_Variant::STRING
            && it->second->content.s != nullptr
            && !it->second->content.s->empty()) {
            return dwgCodePageId(it->second->content.s->c_str());
        }
    }
    return dwgCodePageId(nullptr);
}

void dwgWriter15::finishObject() {
    if (m_legacyModelChainActive && isLegacyModelChainHandle(m_currentHandle)
        && !m_legacyPlannedFrameWriting) {
        m_legacyModelChainConflict = true;
        m_frameWriteError = true;
        return;
    }
    // For AC1015 non-entity objects the first handle-stream token is the
    // common owner (§20.1); some object codecs use hard ownership there.
    // A planned model-space entity cannot also own an unrelated object in
    // this bounded profile. Inspect only this owner role:
    // later GROUP member and other pointer roles remain valid.
    if (m_legacyModelChainActive && !isLegacyModelChainHandle(m_currentHandle)
        && !m_objectHandles.handleOccurrences().empty()) {
        const auto& owner = m_objectHandles.handleOccurrences().front();
        if ((owner.code == DRW::DwgSoftPointer
             || owner.code == DRW::DwgHardOwnership)
            && owner.reference <= std::numeric_limits<std::uint32_t>::max()
            && isLegacyModelChainHandle(static_cast<std::uint32_t>(owner.reference))) {
            m_legacyModelChainConflict = true;
            m_frameWriteError = true;
            return;
        }
    }
    // Reject a duplicate before writing another frame. The final HANDLES pass
    // retains its independent uniqueness validation as a defense-in-depth
    // check on the serialized object map.
    if (hasEmittedDwgObjectHandle(m_currentHandle)) {
        recordRejectedDwgHandle(m_currentHandle);
        m_frameWriteError = true;
        return;
    }

    const bool splitLegacyHandles =
        m_version > DRW::AC1014 && m_version < DRW::AC1021;
    const bool stagedLegacyHandles =
        splitLegacyHandles && !m_objectHandles.data().empty();

    if (!m_buf.isGood() || !m_objectBody.isGood() || !m_objectStrings.isGood()
        || !m_objectHandles.isGood()) {
        m_frameWriteError = true;
        return;
    }

    // The legacy object-size field is a signed modular short and the
    // patched RL is a 32-bit bit count. Reject an unrepresentable frame
    // before any narrowing conversion or frame publication.
    if (m_objectBody.size() > std::numeric_limits<std::uint32_t>::max() / 8u
        || m_objectHandles.size() > std::numeric_limits<std::uint32_t>::max()
        || m_buf.size() > std::numeric_limits<std::uint32_t>::max()) {
        m_frameWriteError = true;
        return;
    }
    const std::uint64_t dataBitCount64 = m_objectBody.bitCount();
    if (dataBitCount64 > std::numeric_limits<std::uint32_t>::max()) {
        m_frameWriteError = true;
        return;
    }
    const std::uint32_t dataBitCount =
        static_cast<std::uint32_t>(dataBitCount64);

    std::uint64_t mergedHandleBaseBit = 0;
    if (stagedLegacyHandles) {
        // AC1015/AC1018 use one on-disk stream, but objSize still marks the
        // start of its trailing handle stream. Keep the handle bytes in a
        // scratch buffer until that boundary has been patched.
        mergedHandleBaseBit = m_objectBody.bitCount();
        if (!m_objectBody.data().empty()) {
            const std::uint8_t bsCode = (m_objectBody.data()[0] >> 6) & 0x03;
            const size_t rlBitOffset =
                (bsCode == 0x01) ? 10 : (bsCode == 0x00) ? 18 : 2;
            m_objectBody.patchRawLong32AtBit(rlBitOffset, dataBitCount);
        }
        if (m_objectHandles.size()
            > std::numeric_limits<std::uint32_t>::max() - m_objectBody.size()) {
            m_frameWriteError = true;
            m_objectHandles.reset();
            return;
        }
        m_objectBody.putBytes(m_objectHandles.data().data(),
                              m_objectHandles.data().size());
    }

    // Back-patch the RL objSize ("size of object in bits, not including CRC")
    // at the correct stream-bit offset.  The offset equals the BS width for
    // the oType, which we detect from the first 2 bits of the body:
    //   code "01" → RC payload → 10-bit BS → RL at bit 10
    //   code "00" → RS payload → 18-bit BS → RL at bit 18
    //   code "10" or "11" → no payload → 2-bit BS → RL at bit 2
    std::uint32_t bitCount = 0;
    if (!stagedLegacyHandles) {
        if (m_objectBody.size() > std::numeric_limits<std::uint32_t>::max() / 8u) {
            m_frameWriteError = true;
            return;
        }
        bitCount = static_cast<std::uint32_t>(m_objectBody.size()) * 8;
        if (m_objectBody.bitPos() != 0)
            bitCount -= static_cast<std::uint32_t>(8 - m_objectBody.bitPos());
    }
    if (!stagedLegacyHandles && !m_objectBody.data().empty()) {
        std::uint8_t bsCode = (m_objectBody.data()[0] >> 6) & 0x03;
        size_t rlBitOffset = (bsCode == 0x01) ? 10 : (bsCode == 0x00) ? 18 : 2;
        m_objectBody.patchRawLong32AtBit(rlBitOffset, bitCount);
    }

    // Byte-align the body — the trailing CRC must start aligned and
    // the per-object frame size must be in whole bytes.
    m_objectBody.alignToByte();
    if (m_objectBody.size() > std::numeric_limits<std::uint32_t>::max()
        || m_objectBody.size()
               > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())
        || m_buf.size() > std::numeric_limits<std::uint32_t>::max()) {
        m_frameWriteError = true;
        return;
    }
    std::uint32_t bodyBytes = static_cast<std::uint32_t>(m_objectBody.size());

    std::uint32_t frameStart = static_cast<std::uint32_t>(m_buf.size());

    // MS objectSize = byte count of body (no CRC).  Per the master plan
    // interpretation (b): CRC follows immediately after the slurped body
    // and is not included in `size`.
    m_buf.putModularShort(static_cast<std::int32_t>(bodyBytes));
    if (!m_buf.isGood()) {
        m_frameWriteError = true;
        return;
    }
    size_t bodyStartOffset = m_buf.size();
    m_buf.putBytes(m_objectBody.data().data(), bodyBytes);

    // CRC covers MS prefix + body — spec §20.2: "The CRC includes the size
    // bytes."  frameStart was recorded before putModularShort.
    std::uint16_t crc = m_buf.crc16(0xC0C1, static_cast<size_t>(frameStart),
                              bodyStartOffset + bodyBytes);
    m_buf.putRawShort16(crc);

    if (m_buf.size() > std::numeric_limits<std::uint32_t>::max()) {
        m_frameWriteError = true;
        return;
    }

    if (!captureLastDwgObjectHandleOccurrences(
            0, mergedHandleBaseBit, false, stagedLegacyHandles)) {
        m_buf.truncate(frameStart);
        m_frameWriteError = true;
        m_currentHandle = 0;
        m_objectStrings.reset();
        m_objectHandles.reset();
        return;
    }
    if (!publishDwgObjectMapEntry(m_currentHandle, frameStart)) {
        m_buf.truncate(frameStart);
        m_frameWriteError = true;
        m_currentHandle = 0;
        m_objectStrings.reset();
        m_objectHandles.reset();
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_currentDwgObjectFrameProvenance = {};
        return;
    }
    markDwgClassInstanceEmitted(m_currentHandle);
    m_currentHandle = 0;
    m_objectStrings.reset();
    m_objectHandles.reset();
}

bool dwgWriter15::writeDwgHandles() {
    if (m_legacyModelChainActive
        && (m_legacyModelChainConflict || !m_blockControlEmitted
            || m_modelSpaceEntityHandles.size() != m_legacyModelChain.size()))
        return false;
    if (!m_buf.isGood())
        return false;

    std::uint32_t maxHandle = 0;
    if (!validateEmittedHandleMap(maxHandle))
        return false;

    std::uint32_t base = 0;
    if (!objectBaseOffset(base))
        return false;

    size_t sectionStart = m_buf.size();
    dwgBufferW handles;

    if (m_objectMap.empty()) {
        // Empty object map: single terminator page of `RS_BE(2) + CRC16_BE`.
        // size_BE = 2 means "this page contains 2 bytes including the size word".
        std::uint16_t pageSize = 2;
        handles.putBERawShort16(pageSize);
        std::uint16_t crc = handles.crc16(0xC0C1, 0, handles.size());
        handles.putBERawShort16(crc);
    } else {
        // Sort by handle for monotonic UMC deltas.  Per the master plan
        // (LibreDWG insertion-sort at encode.c:2394-2406): in practice the
        // map is already monotonic because objects are emitted in handle
        // order, but the sort defends against future out-of-order emit.
        std::sort(m_objectMap.begin(), m_objectMap.end());
        for (size_t i = 1; i < m_objectMap.size(); ++i) {
            if (m_objectMap[i - 1].first == m_objectMap[i].first) {
                // Two objects were emitted with the same handle, so the
                // object map is ambiguous and the file would be unreadable.
                DRW_DBG("dwgWriter15::writeDwgHandles: duplicate handle ");
                DRW_DBGH(m_objectMap[i].first);
                DRW_DBG("\n");
                return false;
            }
        }

        // HANDLES stores section-relative offsets. Validate the subtraction
        // before emitting a page so an invalid writer state cannot wrap an
        // unsigned delta and leave a partial HANDLES section behind.
        if (std::any_of(m_objectMap.cbegin(), m_objectMap.cend(),
                        [base](const auto& entry) {
                            return entry.second < base;
                        })) {
            return false;
        }

        // Page-emit walk. Each page is bounded at <=2030 bytes of (size
        // field + entries) to leave 2 bytes for the trailing CRC under the
        // 2032-byte ODA spec limit.
        constexpr size_t kMaxPagePayloadBytes = 2030;

        size_t entryStart = 0;
        while (entryStart < m_objectMap.size()) {
            size_t pageStart = handles.size();
            // Reserve the size field; we know its width is 2 bytes (RS BE)
            // so we know the payload budget is kMaxPagePayloadBytes - 2.
            handles.putBERawShort16(0);  // patched after entries

            std::uint32_t prevHandle = 0;
            std::uint32_t prevOffset = 0;
            size_t entryEnd = entryStart;
            while (entryEnd < m_objectMap.size()) {
                std::uint32_t h = m_objectMap[entryEnd].first;
                std::uint32_t off = m_objectMap[entryEnd].second - base;

                // UMC + MC are each at most five bytes. If adding that
                // upper bound would exceed the page, close it now.
                if ((handles.size() - pageStart) + 10 > kMaxPagePayloadBytes)
                    break;

                handles.putUModularChar(h - prevHandle);
                const std::int64_t locationDelta =
                    static_cast<std::int64_t>(off)
                    - static_cast<std::int64_t>(prevOffset);
                handles.putModularChar(locationDelta);
                if (!handles.isGood())
                    return false;
                prevHandle = h;
                prevOffset = off;
                ++entryEnd;
            }

            // A valid entry must fit in an otherwise empty page. This guard
            // prevents an empty page loop if the encoding bound changes.
            if (entryEnd == entryStart)
                return false;

            // Patch the page size (BE) at pageStart. patchRawShort16 emits
            // LE, so write the BE bytes directly here.
            std::uint16_t pageSize = static_cast<std::uint16_t>(
                handles.size() - pageStart);
            handles.data()[pageStart] =
                static_cast<std::uint8_t>((pageSize >> 8) & 0xFF);
            handles.data()[pageStart + 1] =
                static_cast<std::uint8_t>(pageSize & 0xFF);

            // CRC16 BE over (size + entries).
            std::uint16_t crc = handles.crc16(
                0xC0C1, pageStart, handles.size());
            handles.putBERawShort16(crc);

            entryStart = entryEnd;
        }

        // Terminator page (2-byte size word + CRC of just the size).
        size_t termStart = handles.size();
        std::uint16_t termSize = 2;
        handles.putBERawShort16(termSize);
        std::uint16_t termCrc = handles.crc16(
            0xC0C1, termStart, handles.size());
        handles.putBERawShort16(termCrc);
    }

    std::uint64_t finalSize = 0;
    if (!handles.isGood() || handles.bitPos() != 0
        || handles.size() > std::numeric_limits<std::uint32_t>::max()
        || sectionStart > std::numeric_limits<std::uint32_t>::max()
        || !dwgSafety::add(static_cast<std::uint64_t>(sectionStart),
                           static_cast<std::uint64_t>(handles.size()),
                           finalSize)
        || finalSize > std::numeric_limits<std::uint32_t>::max())
        return false;
    m_buf.putBytes(handles.data().data(), handles.size());
    if (!m_buf.isGood())
        return false;
    m_sectionOffsets[recno::HANDLES] =
        static_cast<std::uint32_t>(sectionStart);
    m_sectionSizes[recno::HANDLES] =
        static_cast<std::uint32_t>(handles.size());
    return true;
}

bool dwgWriter15::validateEmittedHandleMap(std::uint32_t& maxHandle) const {
    maxHandle = 0;
    if (m_emittedDwgObjectHandles.size() != m_objectMap.size())
        return false;
    for (const auto& entry : m_objectMap) {
        if (entry.first == 0 || entry.second >= m_buf.size()
            || !hasEmittedDwgObjectHandle(entry.first))
            return false;
        maxHandle = std::max(maxHandle, entry.first);
    }
    return true;
}

bool dwgWriter15::validateDwgClassInstanceFrames() const {
    if (!m_rawClassInstanceHandles.empty()
        || m_dwgClassInstanceHandleOwners.size()
               != m_dwgClassInstanceEmittedHandles.size())
        return false;

    for (std::uint32_t handle : m_dwgClassInstanceEmittedHandles) {
        const auto owner = m_dwgClassInstanceHandleOwners.find(handle);
        if (owner == m_dwgClassInstanceHandleOwners.end())
            return false;
        if (!hasEmittedDwgObjectHandle(handle))
            return false;
    }
    return true;
}

bool dwgWriter15::writeSecondHeader() {
    if (m_version == DRW::AC1015) {
        std::uint16_t measurement = 0;
        if (!dwgTemplate::headerMeasurement(m_header, measurement))
            return false;
        const auto templateData = dwgTemplate::emptyDescription(measurement);
        m_sectionOffsets[recno::TEMPLATE] =
            static_cast<std::uint32_t>(m_buf.size());
        m_buf.putBytes(templateData.data(), templateData.size());
        m_sectionSizes[recno::TEMPLATE] =
            static_cast<std::uint32_t>(templateData.size());
    }

    const std::vector<std::uint8_t> auxHeader = buildR2000AuxHeaderContent(m_header);
    if (auxHeader.empty())
        return false;
    m_sectionOffsets[recno::AUXHEADER] = static_cast<std::uint32_t>(m_buf.size());
    m_buf.putBytes(auxHeader.data(), auxHeader.size());
    m_sectionSizes[recno::AUXHEADER] = static_cast<std::uint32_t>(auxHeader.size());
    return true;
}

bool dwgWriter15::setFilePreview(std::vector<std::uint8_t> bytes) {
    if (!m_filePreview.empty() || bytes.empty()
        || (m_version >= DRW::AC1018 && bytes.size() > dwgSafety::MaxPageCap - 1023u)
        || (m_version == DRW::AC1021 && bytes.size() > dwgSafety::MaxPageCap - 2047u)
        || defaultDwgMaterialGraphActive())
        return false;
    m_filePreview = std::move(bytes);
    return true;
}

bool dwgWriter15::placeFilePreview(std::vector<std::uint8_t>& bytes,
                                     std::uint64_t address) {
    if (bytes.size() < 21u || address > UINT32_MAX || bytes.size() > UINT32_MAX - address)
        return false;
    const unsigned count = bytes[20];
    if (21u + 9u * count > bytes.size())
        return false;
    for (unsigned i = 0; i < count; ++i) {
        const std::size_t field = 22u + 9u * i;
        std::uint32_t relative = 0;
        for (unsigned j = 0; j < 4; ++j)
            relative |= std::uint32_t(bytes[field + j]) << (8u * j);
        const auto absolute = static_cast<std::uint32_t>(address + relative);
        for (unsigned j = 0; j < 4; ++j)
            bytes[field + j] = static_cast<std::uint8_t>(absolute >> (8u * j));
    }
    return true;
}

bool dwgWriter15::finalize() {
    if (m_legacyModelChainActive
        && (m_legacyModelChainConflict || !m_blockControlEmitted
            || m_modelSpaceEntityHandles.size() != m_legacyModelChain.size()))
        return false;
    if (objectWriteFailed())
        return false;

    if (!m_filePreview.empty()) {
        if (m_buf.size() > UINT32_MAX
            || m_filePreview.size() > UINT32_MAX - m_buf.size())
            return false;
        const auto start = static_cast<std::uint32_t>(m_buf.size());
        if (!placeFilePreview(m_filePreview, start))
            return false;
        m_buf.putBytes(m_filePreview.data(), m_filePreview.size());
        m_buf.patchRawLong32(13u, start);
        if (!m_buf.isGood())
            return false;
    }

    // Patch each section record in the file-header locator table.
    // Each record is 9 bytes: RC recno @ +0, RL address @ +1, RL size @ +5.
    for (std::uint8_t recno = 0; recno < m_numSections; ++recno) {
        auto offIt  = m_sectionOffsets.find(recno);
        auto sizeIt = m_sectionSizes.find(recno);
        std::uint32_t address = (offIt  != m_sectionOffsets.end()) ? offIt->second  : 0;
        std::uint32_t size    = (sizeIt != m_sectionSizes.end())   ? sizeIt->second : 0;
        size_t base = m_recordsOffset + static_cast<size_t>(recno) * 9;
        m_buf.patchRawLong32(base + 1, address);
        m_buf.patchRawLong32(base + 5, size);
    }

    // Recompute file-header CRC over bytes [0 .. m_recordsOffset + 9N)
    // with seed=0, then XOR'd by the per-count constant, then stored at
    // (m_recordsOffset + 9N).
    size_t crcOffset = m_recordsOffset + static_cast<size_t>(m_numSections) * 9;
    std::uint16_t crc = m_buf.crc16(0, 0, crcOffset);
    crc = static_cast<std::uint16_t>(crc ^ seedXorForCount(m_numSections));
    m_buf.patchRawShort16(crcOffset, crc);

    // Flush the accumulator to disk in one write().
    if (m_stream == nullptr || !m_stream->good()) return false;
    const std::vector<std::uint8_t>& bytes = m_buf.data();
    m_stream->write(reinterpret_cast<const char*>(bytes.data()),
                    static_cast<std::streamsize>(bytes.size()));
    return m_stream->good();
}
