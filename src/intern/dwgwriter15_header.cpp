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

#include "dwgwriter15.h"
#include "dwgtemplate.h"
#include "dxf_hex.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <new>
#include <type_traits>
#include <typeinfo>
#include <set>

#include "../drw_base.h"
#include "../drw_datastorage.h"
#include "../drw_entities.h"
#include "../drw_objects.h"
#include "drw_dbg.h"
#include "drw_reserve.h"
#include "dwgbuffer.h"
#include "dwgbufferw.h"
#include "dwg_header_time.h"
#include "dwg_appdata.h"
#include "dwg_default_material.h"
#include "dwg_fixed_handles.h"
#include "dwgobjectframe.h"
#include "dwgreader.h"
#include "dwgsafety.h"
#include "dwgutil.h"
#include "sabheader.h"

bool drwHasEncodableDwgVportAngles(const DRW_Vport& entity) noexcept;
bool drwHasEncodableDwgViewTwist(const DRW_View& entity) noexcept;

#include "dwgwriter15_detail.h"

using drw_detail::blockInsertReferenceKey;
using drw_detail::kMaxDwgBlockRecordPreviewBytes;
using drw_detail::makeHardOwner;
using drw_detail::makeOwnHandle;
using drw_detail::makeSoftOwner;
using drw_detail::makeSoftPointer;
namespace reservedHandle = drw_detail::reservedHandle;

namespace drw_detail {

std::uint64_t blockInsertReferenceKey(std::uint32_t ownerHandle,
                                      std::uint32_t entityHandle) {
    return (static_cast<std::uint64_t>(ownerHandle) << 32u) | entityHandle;
}

/// Build a soft-pointer (code 4) handle with the minimum-width ref.
dwgHandle makeSoftPointer(std::uint32_t ref) {
    dwgHandle h;
    h.code = 4;
    h.ref  = ref;
    h.size = 0;
    if (ref != 0) {
        std::uint32_t t = ref;
        while (t != 0) { t >>= 8; ++h.size; }
    }
    return h;
}

/// Build a soft-ownership (code 2) handle with the minimum-width ref.
dwgHandle makeSoftOwner(std::uint32_t ref) {
    dwgHandle h;
    h.code = 2;
    h.ref  = ref;
    h.size = 0;
    if (ref != 0) {
        std::uint32_t t = ref;
        while (t != 0) { t >>= 8; ++h.size; }
    }
    return h;
}

/// Build an own-handle entry (code 0) — the form used for an object's own handle.
dwgHandle makeOwnHandle(std::uint32_t ref) {
    dwgHandle h;
    h.code = 0;
    h.ref  = ref;
    h.size = 0;
    if (ref != 0) {
        std::uint32_t t = ref;
        while (t != 0) { t >>= 8; ++h.size; }
    }
    return h;
}

/// Build a hard-ownership (code 3) handle — the form used for an
/// xdictionary and for objects that are required by their owner.
dwgHandle makeHardOwner(std::uint32_t ref) {
    dwgHandle h;
    h.code = 3;
    h.ref  = ref;
    h.size = 0;
    if (ref != 0) {
        std::uint32_t t = ref;
        while (t != 0) { t >>= 8; ++h.size; }
    }
    return h;
}

/// Normalize string to upper-case for writing-context map lookups.
std::string toUpperCase(const std::string& s) {
    std::string r(s);
    for (auto& c : r)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return r;
}

} // namespace drw_detail

namespace {

constexpr int kDwgBlockRecordFlagsMask = 0x7Fu;

template <class Range>
bool selectedAc1024LtypeControl(DRW::Version version, std::uint16_t type,
                                std::uint32_t handle, std::uint32_t count,
                                const Range& children) noexcept {
    const std::array<std::uint32_t, 3> expected{{
        DRW::DwgLtypeContinuousHandle, DRW::DwgLtypeByLayerHandle,
        DRW::DwgLtypeByBlockHandle}};
    return version == DRW::AC1024 && type == DRW::DwgLTypeControlObjectType &&
        handle == DRW::DwgLtypeControlHandle && count == 1u &&
        children.size() == expected.size() &&
        std::equal(children.begin(), children.end(), expected.begin());
}

bool validAc1018TableBlockRecordReference(const dwgHandle& handle) {
    const bool normalized = handle.code == DRW::DwgNullReference
        && handle.size == 0u && handle.rawCode == 0u && handle.ref64 == 0u;
    if (normalized)
        return true;
    if (handle.code != DRW::DwgHardPointer
        || handle.rawCode != DRW::DwgHardPointer || handle.ref == 0u
        || handle.ref64 != handle.ref || handle.size == 0u
        || handle.size > sizeof(handle.ref))
        return false;

    std::uint32_t remaining = handle.ref;
    std::uint8_t minimalSize = 1u;
    while (remaining > 0xFFu) {
        remaining >>= 8u;
        ++minimalSize;
    }
    return handle.size == minimalSize;
}

bool controlEntryCountUsesBitShort(std::uint16_t objectType) {
    switch (objectType) {
    case DRW::DwgLTypeControlObjectType:
    case DRW::DwgUcsControlObjectType:
    case DRW::DwgVPortControlObjectType:
    case DRW::DwgDimStyleControlObjectType:
        return true;
    default:
        return false;
    }
}

bool hasR2007DetachedControlHandles(std::uint16_t type) noexcept {
    switch (type) {
    case DRW::DwgLayerControlObjectType:
    case DRW::DwgStyleControlObjectType:
    case DRW::DwgLTypeControlObjectType:
    case DRW::DwgViewControlObjectType:
    case DRW::DwgUcsControlObjectType:
    case DRW::DwgVPortControlObjectType:
    case DRW::DwgAppIdControlObjectType:
    case DRW::DwgDimStyleControlObjectType:
        return true;
    default:
        return false;
    }
}

bool writeControlEntryCount(dwgBufferW& body, std::uint16_t objectType,
                            std::uint32_t count, DRW::Version version) {
    // ODA v5.4.1 §§20.4.57 and 20.4.61 specify BL for LTYPE_CONTROL and UCS_CONTROL.
    if ((version == DRW::AC1015 || version == DRW::AC1018
         || version == DRW::AC1021 || version == DRW::AC1024 || version == DRW::AC1027
         || version == DRW::AC1032)
        && (objectType == DRW::DwgLTypeControlObjectType
            || objectType == DRW::DwgUcsControlObjectType)) {
        if (count > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max()))
            return false;
        body.putBitLong(static_cast<std::int32_t>(count));
        return body.isGood();
    }
    if (controlEntryCountUsesBitShort(objectType)) {
        if (count > std::numeric_limits<std::uint16_t>::max())
            return false;
        body.putBitShort(static_cast<std::uint16_t>(count));
    } else {
        if (count > static_cast<std::uint32_t>(
                         std::numeric_limits<std::int32_t>::max()))
            return false;
        body.putBitLong(static_cast<std::int32_t>(count));
    }
    return body.isGood();
}

} // namespace

bool dwgWriter15::canWriteDwgDataStorageOperation(
    DwgDataStorageWriterOperation operation) const {
    switch (operation) {
    case DwgDataStorageWriterOperation::WriteMLeaderStyle:
    case DwgDataStorageWriterOperation::WriteTableStyle:
    case DwgDataStorageWriterOperation::WriteMaterial:
    case DwgDataStorageWriterOperation::WriteLightList:
    case DwgDataStorageWriterOperation::WriteGroup:
    case DwgDataStorageWriterOperation::WriteDictionary:
    case DwgDataStorageWriterOperation::WriteXRecord:
    case DwgDataStorageWriterOperation::WriteLayout:
    case DwgDataStorageWriterOperation::WriteMLineStyle:
    case DwgDataStorageWriterOperation::WriteAcDbPlaceholder:
    case DwgDataStorageWriterOperation::WriteRasterVariables:
    case DwgDataStorageWriterOperation::WriteWipeoutVariables:
    case DwgDataStorageWriterOperation::WriteGeoData:
    case DwgDataStorageWriterOperation::WriteSpatialFilter:
    case DwgDataStorageWriterOperation::WriteScale:
    case DwgDataStorageWriterOperation::WriteIDBuffer:
    case DwgDataStorageWriterOperation::WriteLayerIndex:
    case DwgDataStorageWriterOperation::WriteSpatialIndex:
    case DwgDataStorageWriterOperation::WriteDictionaryVar:
    case DwgDataStorageWriterOperation::WriteDictionaryWithDefault:
    case DwgDataStorageWriterOperation::WriteSortEntsTable:
    case DwgDataStorageWriterOperation::WriteFieldList:
    case DwgDataStorageWriterOperation::WriteField:
    case DwgDataStorageWriterOperation::WriteUnderlayDefinition:
    case DwgDataStorageWriterOperation::WritePointCloudDef:
    case DwgDataStorageWriterOperation::WriteNavisworksModelDef:
    case DwgDataStorageWriterOperation::WritePointCloudColorMap:
    case DwgDataStorageWriterOperation::WriteDbColor:
    case DwgDataStorageWriterOperation::WriteDimensionAssociation:
    case DwgDataStorageWriterOperation::WriteEvaluationGraph:
    case DwgDataStorageWriterOperation::WriteTvDeviceProperties:
    case DwgDataStorageWriterOperation::WriteVxControl:
    case DwgDataStorageWriterOperation::WriteVxTableRecord:
        return true;
    case DwgDataStorageWriterOperation::None:
        return false;
    }
    return false;
}

bool dwgWriter15::writeFileHeaderStub() {
    std::uint16_t measurement = 0;
    if (!dwgTemplate::headerMeasurement(m_header, measurement))
        return false;
    // Bytes 0x00-0x05: version string "AC1015".
    for (int i = 0; i < 6; ++i)
        m_buf.putRawChar8(static_cast<std::uint8_t>(dwgVersionString::R2000[i]));

    // Bytes 0x06-0x0A: five zero bytes.
    for (int i = 0; i < 5; ++i)
        m_buf.putRawChar8(0);

    // Byte 0x0B: maintenance release version (R2000 = 0x0F per LibreDWG).
    m_buf.putRawChar8(0x0F);

    // Byte 0x0C: "zero_one_or_three" marker (1 for R13+ writes from scratch).
    m_buf.putRawChar8(0x01);

    // Bytes 0x0D-0x10: RL thumbnail/preview address (placeholder; back-patched
    // by finalize() once we know whether a PREVIEW section was emitted).
    m_buf.putRawLong32(0);

    // Byte 0x11: RC dwg_version (R2000 internal version = 0x17).
    m_buf.putRawChar8(0x17);

    // Byte 0x12: RC maint_version (0 by default; real files vary).
    m_buf.putRawChar8(0x00);

    // Bytes 0x13-0x14: RS codepage matching $DWGCODEPAGE.
    m_buf.putRawShort16(fileCodePageId());

    // Bytes 0x15-0x18: RL num_sections.
    m_buf.putRawLong32(m_numSections);

    // Section locator records start here. Record current offset so
    // finalize() can back-patch addresses + sizes.
    m_recordsOffset = static_cast<std::uint32_t>(m_buf.size());

    // Emit `m_numSections` stub records of (RC recno, RL address=0, RL size=0).
    // recno values are 0..(N-1) in canonical order.
    for (std::uint8_t recno = 0; recno < m_numSections; ++recno) {
        m_buf.putRawChar8(recno);
        m_buf.putRawLong32(0); // address placeholder
        m_buf.putRawLong32(0); // size placeholder
    }

    // CRC16 over bytes [0 .. end-of-records) with seed=0, then XOR'd
    // by the per-count constant.  Stored value patched in finalize()
    // after section addresses are filled in.
    m_buf.putRawShort16(0); // placeholder

    // 16-byte FILE_HEADER_END sentinel.
    m_buf.putBytes(dwgSentinels::FILE_HEADER_END, 16);

    return true;
}

size_t dwgWriter15::beginSentinelSection(const std::uint8_t (&beginSentinel)[16]) {
    // Caller must ensure cursor is byte-aligned before invoking.
    m_buf.alignToByte();
    m_buf.putBytes(beginSentinel, 16);
    // Reserve 4 bytes for RL section payload size — back-patched at end.
    size_t sizeOffset = m_buf.size();
    m_buf.putRawLong32(0);
    return sizeOffset;
}

void dwgWriter15::endSentinelSection(size_t sectionStart, size_t sizeOffset,
                                     const std::uint8_t (&endSentinel)[16],
                                     size_t unknownTailBytes) {
    // Bit-packed bodies (HEADER vars, CLASSES, etc.) typically leave the
    // cursor mid-byte.  Pad to the next byte boundary so the END sentinel
    // lands aligned and the recorded payload size is in whole bytes.
    m_buf.alignToByte();

    // Patch the payload size: bytes between (sizeOffset + 4) and current cursor.
    std::uint32_t payloadSize =
        static_cast<std::uint32_t>(m_buf.size()) - static_cast<std::uint32_t>(sizeOffset + 4);
    m_buf.patchRawLong32(sizeOffset, payloadSize);

    // CRC covers RL-size + data only — spec §9: "covers the stepper and the
    // data"; sectionStart+16 skips the 16-byte beginning sentinel.
    std::uint16_t crc = m_buf.crc16(0xC0C1, sectionStart + 16, m_buf.size());
    m_buf.putRawShort16(crc);        // CRC BEFORE end sentinel
    for (size_t i = 0; i < unknownTailBytes; ++i)
        m_buf.putRawChar8(0);
    m_buf.putBytes(endSentinel, 16); // end sentinel AFTER CRC
}

void dwgWriter15::initHeaderControlHandles() {
    if (m_header == nullptr) return;
    auto fillIfZero = [](std::uint32_t& slot, std::uint32_t value) {
        if (slot == 0) slot = value;
    };
    fillIfZero(m_header->blockCtrl,       reservedHandle::BLOCK_CONTROL);
    fillIfZero(m_header->layerCtrl,       reservedHandle::LAYER_CONTROL);
    fillIfZero(m_header->styleCtrl,       reservedHandle::STYLE_CONTROL);
    fillIfZero(m_header->linetypeCtrl,    reservedHandle::LTYPE_CONTROL);
    fillIfZero(m_header->viewCtrl,        reservedHandle::VIEW_CONTROL);
    fillIfZero(m_header->ucsCtrl,         reservedHandle::UCS_CONTROL);
    fillIfZero(m_header->vportCtrl,       reservedHandle::VPORT_CONTROL);
    fillIfZero(m_header->appidCtrl,       reservedHandle::APPID_CONTROL);
    fillIfZero(m_header->dimstyleCtrl,    reservedHandle::DIMSTYLE_CONTROL);
    if (m_version < DRW::AC1018)
        fillIfZero(m_header->vpEntHeaderCtrl,
                   reservedHandle::VPORT_ENTITY_HEADER_CONTROL);
}

bool dwgWriter15::validateHeaderMLineStyleTarget(
        const std::string& name, std::uint32_t handle) const {
    const auto ascii = [](const std::string& value) {
        return std::all_of(value.begin(), value.end(), [](unsigned char c) {
            return c > 0u && c < 0x80u;
        });
    };
    if (!ascii(name) || !m_dwgNamedObjectDictionaryComplete
        || !hasEmittedDwgObjectHandle(handle))
        return false;
    const auto root = std::find_if(m_emittedDwgNamedObjectDictionaryEntries.begin(),
                                   m_emittedDwgNamedObjectDictionaryEntries.end(),
        [](const DRW::DwgNamedObjectDictionaryEntry& entry) {
            return entry.name == "ACAD_MLINESTYLE";
        });
    if (root == m_emittedDwgNamedObjectDictionaryEntries.end()
        || root->childHandle == 0u || !hasEmittedDwgObjectHandle(root->childHandle))
        return false;
    const auto dictionary = std::find_if(m_emittedDwgDictionaries.begin(),
                                         m_emittedDwgDictionaries.end(),
        [root](const EmittedDwgDictionary& candidate) {
            return candidate.handle == root->childHandle;
        });
    if (dictionary == m_emittedDwgDictionaries.end()
        || dictionary->parentHandle != DRW::DwgNamedObjectsDictionaryHandle)
        return false;
    const auto key = toUpperCase(name);
    std::size_t named = 0u;
    std::size_t referenced = 0u;
    for (const auto& entry : dictionary->entries) {
        if (!ascii(entry.name))
            return false; // Unicode collation is not established here.
        if (toUpperCase(entry.name) == key) {
            ++named;
            if (entry.childHandle != handle)
                return false;
        }
        if (entry.childHandle == handle)
            ++referenced;
    }
    if (named != 1u || referenced != 1u)
        return false;
    const auto object = std::find_if(m_objectMap.begin(), m_objectMap.end(),
        [handle](const auto& entry) { return entry.first == handle; });
    if (object == m_objectMap.end())
        return false;
    DRW_TextCodec decoder;
    decoder.setVersion(m_version, false);
    dwgBuffer bytes(m_buf.data().data(), m_buf.data().size(), &decoder);
    DwgObjectFrame frame;
    if (!frame.readAt(bytes, m_version, object->second))
        return false;
    dwgBuffer type(frame.body().data(), frame.body().size(), &decoder);
    if (type.getObjType(m_version) != dwgObjType::MLINESTYLE || !type.isGood())
        return false;
    dwgBuffer body(frame.body().data(), frame.body().size(), &decoder);
    DRW_MLineStyle style;
    return style.parseDwg(m_version, &body, frame.bodyBitSize()) && body.isGood()
        && style.handle == handle && style.parentHandle == dictionary->handle
        && ascii(style.name) && toUpperCase(style.name) == key;
}

bool dwgWriter15::planHeaderCurrentReferences(
        std::array<std::uint32_t, 19>& references) const {
    if (m_header == nullptr || !m_dwgTableRecordsComplete)
        return false;
    struct RequestedReference {
        const char* name;
        const char* defaultName;
        int group;
        const std::map<std::string, std::uint32_t>* table;
    };
    const std::array<RequestedReference, 19> requests{{
        {"CLAYER", "0", 8, &m_writingCtx.layerMap},
        {"TEXTSTYLE", "STANDARD", 7, &m_writingCtx.styleMap},
        {"CELTYPE", "BYLAYER", 6, &m_writingCtx.ltypeMap},
        {"DIMSTYLE", "STANDARD", 2, &m_writingCtx.dimstyleMap},
        {"DIMTXSTY", "", 7, &m_writingCtx.styleMap},
        {"DIMLDRBLK", "", 1, nullptr},
        {"DIMBLK", "", 1, nullptr},
        {"DIMBLK1", "", 1, nullptr},
        {"DIMBLK2", "", 1, nullptr},
        {"DIMLTYPE", "", 6, &m_writingCtx.ltypeMap},
        {"DIMLTEX1", "", 6, &m_writingCtx.ltypeMap},
        {"DIMLTEX2", "", 6, &m_writingCtx.ltypeMap},
        {"PUCSNAME", "", 2, &m_writingCtx.ucsMap},
        {"PUCSORTHOREF", "", 2, &m_writingCtx.ucsMap},
        {"PUCSBASE", "", 2, &m_writingCtx.ucsMap},
        {"UCSNAME", "", 2, &m_writingCtx.ucsMap},
        {"UCSORTHOREF", "", 2, &m_writingCtx.ucsMap},
        {"UCSBASE", "", 2, &m_writingCtx.ucsMap},
        {"CMLSTYLE", "", 2, &m_writingCtx.mlineStyleMap}}};
    std::array<std::uint32_t, 19> result{};
    for (std::size_t i = 0; i < requests.size(); ++i) {
        const auto& request = requests[i];
        const std::string canonicalBare(request.name);
        const std::string canonicalDollar = std::string("$") + request.name;
        for (const auto& candidate : m_header->vars) {
            const std::string& key = candidate.first;
            const std::string normalized = !key.empty() && key.front() == '$'
                ? toUpperCase(key.substr(1)) : toUpperCase(key);
            if (normalized == canonicalBare && key != canonicalBare
                && key != canonicalDollar)
                return false;
        }
        const auto bare = m_header->vars.find(canonicalBare);
        const auto dollar = m_header->vars.find(canonicalDollar);
        if (bare != m_header->vars.end() && dollar != m_header->vars.end())
            return false;
        const auto found = dollar != m_header->vars.end() ? dollar : bare;
        std::string name(request.defaultName);
        if (found != m_header->vars.end()) {
            const DRW_Variant* value = found->second;
            if (value == nullptr || value->type() != DRW_Variant::STRING
                || value->code() != request.group || value->content.s == nullptr)
                return false;
            name = *value->content.s;
            if ((name.empty() && i < 4u) || name.find('\0') != std::string::npos)
                return false;
        }
        if (name.empty() && i >= 4u)
            continue;
        if (i >= 9u && i < 12u && m_version <= DRW::AC1018)
            return false;
        if (request.table != nullptr) {
            const auto target = request.table->find(toUpperCase(name));
            if (target == request.table->end() || target->second == 0u)
                return false;
            if (i == 18u) {
                if (!validateHeaderMLineStyleTarget(name, target->second))
                    return false;
            } else if (m_emittedDwgTableRecordHandles.find(target->second)
                       == m_emittedDwgTableRecordHandles.end()) {
                return false;
            }
            if ((i == 1u || i == 4u)
                && styleTargetKind(target->second) == StyleTargetKind::Shape)
                return false;
            result[i] = target->second;
        } else {
            const auto target = m_userBlockHandles.find(toUpperCase(name));
            if (!m_blockControlEmitted || target == m_userBlockHandles.end()
                || target->second == 0u
                || std::count_if(m_emittedDwgBlockRecords.begin(),
                                 m_emittedDwgBlockRecords.end(),
                                 [target](const DRW::DwgBlockWriteRecord& block) {
                                     return block.blockRecordHandle == target->second;
                                 }) != 1)
                return false;
            result[i] = target->second;
        }
    }
    references = result;
    return true;
}

bool dwgWriter15::writeDwgHeader() {
    size_t sectionStart = m_buf.size();
    m_sectionOffsets[recno::HEADER] = static_cast<std::uint32_t>(sectionStart);

    size_t sizeOffset = beginSentinelSection(dwgSentinels::HEADER_BEGIN);

    // Phase 3d: populate the control-handle members on m_header so the
    // encoder's control-handle block (parseDwg:2162-2199) references the
    // canonical reserved handles.
    initHeaderControlHandles();

    // Phase 3a: full 282-var bit-packed emission via DRW_Header::encodeDwg.
    // For R2000 the handle stream is inline with the data stream — pass
    // the same accumulator for both buf and hBbuf.
    if (m_header != nullptr) {
        const std::uint64_t dataStartBit = m_buf.bitCount();
        std::array<std::uint64_t, 19> currentReferenceBits{};
        currentReferenceBits.fill((std::numeric_limits<std::uint64_t>::max)());
        // Propagate encode failure: writeDwgHeader reports success as a bool.
        if (!m_header->encodeDwgForWriter(
                m_version, &m_buf, &m_buf, nullptr,
                DRW::DwgNamedObjectsDictionaryHandle,
                m_plotSettingsDictionaryHandle, &currentReferenceBits,
                DRW::DwgAcadGroupDictionaryHandle,
                m_defaultPlotStyleDictionaryHandle))
            return false;
        if (!recordHeaderHandseedOffset(dataStartBit)
            || !recordHeaderCurrentReferenceOffsets(0u, currentReferenceBits))
            return false;
    }

    endSentinelSection(sectionStart, sizeOffset, dwgSentinels::HEADER_END);

    m_sectionSizes[recno::HEADER] =
        static_cast<std::uint32_t>(m_buf.size() - sectionStart);
    return true;
}

bool dwgWriter15::writeDwgClasses() {
    if (hasDwgClassConflict() || !validateDwgClassManifest())
        return false;

    size_t sectionStart = m_buf.size();
    m_sectionOffsets[recno::CLASSES] = static_cast<std::uint32_t>(sectionStart);

    size_t sizeOffset = beginSentinelSection(dwgSentinels::CLASSES_BEGIN);

    // R2000 CLASSES is just the packed class entries between sentinels.
    // Field layout mirrors DRW_Class::parseDwg and ODA class section records.
    if (!emitDwgClassDefinitions(
            [this](const DwgClassDefinition& definition) {
                return writeDwgClassDefinition(definition, &m_buf, nullptr);
            }))
        return false;

    endSentinelSection(sectionStart, sizeOffset, dwgSentinels::CLASSES_END);

    m_sectionSizes[recno::CLASSES] =
        static_cast<std::uint32_t>(m_buf.size() - sectionStart);
    return true;
}

bool dwgWriter15::emitControlObject(
    std::uint16_t typeCode, std::uint32_t handle, std::uint32_t numEntries,
    std::initializer_list<std::uint32_t> childHandles)
{
    if (numEntries > static_cast<std::uint32_t>(
                         std::numeric_limits<std::int32_t>::max()))
        return false;

    const bool scopedEmptyControl = m_version == DRW::AC1027 && numEntries == 0u
        && childHandles.size() == 0u
        && ((handle == DRW::DwgViewControlHandle && typeCode == DRW::DwgViewControlObjectType)
            || (handle == DRW::DwgUcsControlHandle && typeCode == DRW::DwgUcsControlObjectType));
    const auto emit = [&]() -> bool {
    if (typeCode == DRW::DwgLTypeControlObjectType
        && (numEntries > childHandles.size()
            || childHandles.size() - numEntries != 2u))
        return false;
    dwgBufferW& body = beginObject(handle);

    // Common preamble (mirrors DRW_TableEntry::parseDwg):
    //   OT  oType  — R2010+ uses 2-bit code + RC/RS; R2000/R2004 uses BS
    //   RL  objSize — R2000/R2004 only; R2010+ computes it from buf.size()-bs
    //   H   handle  (the object's own handle)
    //   BS  extDataSize = 0
    //   BL  numReactors = 0
    //   B   xDictFlag = 0  (R2004+)
    body.putObjType(m_version, typeCode);
    if (m_version > DRW::AC1014 && m_version < DRW::AC1024) {
        body.putRawLong32(0);  // objSize placeholder (back-patched by finishObject)
    }
    body.putHandle(makeOwnHandle(handle));
    body.putBitShort(0);  // extDataSize
    body.putBitLong(0);   // numReactors
    if (m_version > DRW::AC1015) {
        body.putBit(0);   // xDictFlag=0 (R2004+)
    }
    if (m_version > DRW::AC1024) {
        body.putBit(0);   // Have binary data (AC1027+)
    }

    // DRW_ObjControl body (mirrors dwgreader.cpp DRW_ObjControl::parseDwg):
    //   BS/BL numEntries (the DWG type determines the field width)
    //   RC  unkData (DIMSTYLE only, R2000+)
    //   B   stringBit = 0  (R2007+: control objects never have strings)
    //   H   null handle
    //   H   XDic handle  (xDictFlag=0 → reader reads one)
    //   H   child offset handles × numEntries (+2 for BLOCK/LTYPE controls)
    if (!writeControlEntryCount(body, typeCode, numEntries, m_version))
        return false;
    if (typeCode == DRW::DwgDimStyleControlObjectType) {
        body.putRawChar8(0);
    }
    if (m_version > DRW::AC1018) {
        body.putBit(0);   // stringBit = 0: no strings in control objects (R2007+)
    }
    dwgBufferW *hdlBuf = &body;
    const bool useControlHandleScratch =
        (m_version > DRW::AC1014 && m_version < DRW::AC1021) ||
        (m_version == DRW::AC1021 && hasR2007DetachedControlHandles(typeCode)) ||
        m_version > DRW::AC1021;
    if (useControlHandleScratch) {
        m_objectHandles.reset();
        hdlBuf = &m_objectHandles;
    }
    hdlBuf->putHandle(makeSoftPointer(0));
    hdlBuf->putHandle(makeHardOwner(0));  // XDic null
    std::size_t childIndex = 0;
    for (std::uint32_t child : childHandles) {
        const bool ltypePhantom =
            typeCode == DRW::DwgLTypeControlObjectType
            && childIndex >= numEntries;
        hdlBuf->putHandle(ltypePhantom ? makeHardOwner(child)
                                       : makeSoftOwner(child));
        ++childIndex;
    }

    finishObject();
    if (objectWriteFailed())
        return false;
    m_emittedDwgTableControlHandles.insert(handle);
    return true;
    };
    if (!scopedEmptyControl && !selectedAc1024LtypeControl(
            m_version, typeCode, handle, numEntries, childHandles))
        return emit();
    return emitWithFrameCheckpoint(emit);
}

bool dwgWriter15::emitControlObject(
    std::uint16_t typeCode, std::uint32_t handle, std::uint32_t numEntries,
    const std::vector<std::uint32_t>& childHandles)
{
    if (numEntries > static_cast<std::uint32_t>(
                         std::numeric_limits<std::int32_t>::max()))
        return false;

    const bool scopedEmptyControl = m_version == DRW::AC1027 && numEntries == 0u
        && childHandles.size() == 0u
        && ((handle == DRW::DwgViewControlHandle && typeCode == DRW::DwgViewControlObjectType)
            || (handle == DRW::DwgUcsControlHandle && typeCode == DRW::DwgUcsControlObjectType));
    const auto emit = [&]() -> bool {
    if (typeCode == DRW::DwgLTypeControlObjectType
        && (numEntries > childHandles.size()
            || childHandles.size() - numEntries != 2u))
        return false;
    dwgBufferW& body = beginObject(handle);
    body.putObjType(m_version, typeCode);
    if (m_version > DRW::AC1014 && m_version < DRW::AC1024)
        body.putRawLong32(0);
    body.putHandle(makeOwnHandle(handle));
    body.putBitShort(0);   // extDataSize
    body.putBitLong(0);    // numReactors
    if (m_version > DRW::AC1015)
        body.putBit(0);    // xDictFlag
    if (m_version > DRW::AC1024)
        body.putBit(0);    // Have binary data (AC1027+)
    if (!writeControlEntryCount(body, typeCode, numEntries, m_version))
        return false;
    if (typeCode == DRW::DwgDimStyleControlObjectType)
        body.putRawChar8(0);
    if (m_version > DRW::AC1018)
        body.putBit(0);
    dwgBufferW *hdlBuf = &body;
    const bool useControlHandleScratch =
        (m_version > DRW::AC1014 && m_version < DRW::AC1021) ||
        (m_version == DRW::AC1021 && hasR2007DetachedControlHandles(typeCode)) ||
        m_version > DRW::AC1021;
    if (useControlHandleScratch) {
        m_objectHandles.reset();
        hdlBuf = &m_objectHandles;
    }
    hdlBuf->putHandle(makeSoftPointer(0));
    hdlBuf->putHandle(makeHardOwner(0));
    std::size_t childIndex = 0;
    for (std::uint32_t child : childHandles) {
        const bool ltypePhantom =
            typeCode == DRW::DwgLTypeControlObjectType
            && childIndex >= numEntries;
        hdlBuf->putHandle(ltypePhantom ? makeHardOwner(child)
                                       : makeSoftOwner(child));
        ++childIndex;
    }
    finishObject();
    if (objectWriteFailed())
        return false;
    m_emittedDwgTableControlHandles.insert(handle);
    return true;
    };
    if (!scopedEmptyControl && !selectedAc1024LtypeControl(
            m_version, typeCode, handle, numEntries, childHandles))
        return emit();
    return emitWithFrameCheckpoint(emit);
}

std::uint32_t dwgWriter15::defineBlock(const std::string& name,
                                 const DRW_Coord& basePoint,
                                 int insUnits) {
    if (m_legacyModelChainActive) {
        if (!m_legacyEmptyBlockActive || name != m_legacyEmptyBlock.name
            || basePoint.x != 0.0 || basePoint.y != 0.0 || basePoint.z != 0.0
            || insUnits != 0 || !m_userBlocks.empty()) {
            m_legacyModelChainConflict = true;
            return 0;
        }
        struct PlannedBlockScope {
            bool& flag; bool old;
            explicit PlannedBlockScope(bool& value) : flag(value), old(value) { flag = true; }
            ~PlannedBlockScope() { flag = old; }
        } scope(m_legacyPlannedFrameWriting);
        const auto handle = defineBlockImpl(name, basePoint, insUnits, nullptr);
        if (handle == 0u) m_legacyModelChainConflict = true;
        return handle;
    }
    return defineBlockImpl(name, basePoint, insUnits, nullptr);
}

std::uint32_t dwgWriter15::defineBlock(
    const DRW_Block_Record& record) {
    if (m_legacyModelChainActive) { m_legacyModelChainConflict = true; return 0; }
    if (record.flags < 0 || (record.flags & ~kDwgBlockRecordFlagsMask) != 0
        || record.xrefIndex < -1 || record.xrefIndex > 65534
        || (m_version > DRW::AC1018 && record.xrefIndex != -1)
        || (m_version <= DRW::AC1018 && record.insUnits != 0)
        || (m_version <= DRW::AC1018
            && (!record.canExplode || record.blockScaling != 0))
        || record.previewData.size() > kMaxDwgBlockRecordPreviewBytes
        || record.previewData.size()
               > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())
        || !record.extData.empty() || !record.appData.empty()
        || !record.reactorHandles.empty() || record.xDictHandle != 0
        || record.insertHandles.size() > dwgSafety::MaxOwnedObjectCount) {
        return 0;
    }
    {
        std::set<std::uint32_t> uniqueInsertHandles;
        for (const std::uint32_t handle : record.insertHandles) {
            if (handle == 0u || handle == DRW::NoHandle
                || !uniqueInsertHandles.insert(handle).second)
                return 0;
        }
    }

    // ODA §20.4.52 specifies this common hard-pointer slot as NULL. Preserve
    // the parsed value in the model, but do not emit a non-null value whose
    // meaning is not part of the specified BLOCK_RECORD wire form.
    if (record.xrefBlockHandle.ref != DRW::NoHandle
        || record.xrefBlockHandle.ref64 != DRW::NoHandle) {
        return 0;
    }

    DwgBlockRecordWriteMetadata metadata;
    try {
        metadata.flags = record.flags;
        metadata.xrefUnloaded = record.xrefUnloaded;
        metadata.xrefIndex = record.xrefIndex;
        metadata.xrefPath = record.xrefPath;
        metadata.description = record.description;
        metadata.previewData = record.previewData;
        metadata.canExplode = record.canExplode;
        metadata.blockScaling = record.blockScaling;
    } catch (...) {
        return 0;
    }

    const bool isXref = (metadata.flags & 4) != 0;
    const bool isOverlay = (metadata.flags & 8) != 0;
    if (isOverlay && !isXref)
        return 0;
    // A null layout reference is the ordinary/XREF block profile. Only a
    // paper-layout block carries a nonnull association; XREFs cannot own it.
    if (isXref && record.layoutHandle != 0)
        return 0;
    const bool carriesXrefState = (metadata.flags & (16 | 32 | 64)) != 0
        || metadata.xrefUnloaded || metadata.xrefIndex >= 0
        || !metadata.xrefPath.empty();
    if (carriesXrefState && !isXref) {
        return 0;
    }
    if (isXref && !record.entMap.empty()) {
        return 0;
    }

    return defineBlockImpl(record.name, record.basePoint, record.insUnits,
                           &metadata, record.layoutHandle,
                           &record.insertHandles);
}

bool dwgWriter15::ensureUserBlockIndex() const {
    if (m_userBlockIndexReady)
        return true;

    std::vector<std::pair<std::uint32_t, std::size_t>> index;
    try {
        index.reserve(m_userBlocks.size());
        for (std::size_t position = 0; position < m_userBlocks.size();
             ++position) {
            index.emplace_back(m_userBlocks[position].blockRecordHandle,
                               position);
        }
        std::sort(index.begin(), index.end(),
                  [](const std::pair<std::uint32_t, std::size_t>& left,
                     const std::pair<std::uint32_t, std::size_t>& right) {
                      return left.first < right.first;
                  });
    } catch (...) {
        m_userBlockIndex.clear();
        return false;
    }

    for (std::size_t position = 1; position < index.size(); ++position) {
        if (index[position - 1].first == index[position].first) {
            m_userBlockIndex.clear();
            return false;
        }
    }
    m_userBlockIndex.swap(index);
    m_userBlockIndexReady = true;
    return true;
}

dwgWriter15::PendingUserBlock* dwgWriter15::findUserBlock(
    std::uint32_t blockRecordHandle) {
    const dwgWriter15* constWriter = this;
    return const_cast<PendingUserBlock*>(
        constWriter->findUserBlock(blockRecordHandle));
}

const dwgWriter15::PendingUserBlock* dwgWriter15::findUserBlock(
    std::uint32_t blockRecordHandle) const {
    if (ensureUserBlockIndex()) {
        const auto position = std::lower_bound(
            m_userBlockIndex.cbegin(), m_userBlockIndex.cend(),
            blockRecordHandle,
            [](const std::pair<std::uint32_t, std::size_t>& entry,
               std::uint32_t handle) { return entry.first < handle; });
        if (position == m_userBlockIndex.cend()
            || position->first != blockRecordHandle)
            return nullptr;
        return &m_userBlocks[position->second];
    }

    const auto block = std::find_if(
        m_userBlocks.cbegin(), m_userBlocks.cend(),
        [blockRecordHandle](const PendingUserBlock& candidate) {
            return candidate.blockRecordHandle == blockRecordHandle;
        });
    return block == m_userBlocks.cend() ? nullptr : &*block;
}

void dwgWriter15::invalidateUserBlockIndex() noexcept {
    m_userBlockIndex.clear();
    m_userBlockIndexReady = false;
}

std::uint32_t dwgWriter15::defineBlockImpl(
    const std::string& name, const DRW_Coord& basePoint, int insUnits,
    DwgBlockRecordWriteMetadata* metadata, std::uint32_t layoutHandle,
    const std::vector<std::uint32_t>* expectedInsertHandles) {
    if (m_blockControlEmitted || m_activeUserBlockRecordHandle != 0) {
        return 0;
    }
    const std::string key = toUpperCase(name);
    if (key.empty()) {
        return 0;
    }
    if (insUnits < 0
        || static_cast<std::uint64_t>(insUnits)
               > std::numeric_limits<std::uint16_t>::max()) {
        return 0;
    }
    const auto existing = m_userBlockHandles.find(key);
    if (existing != m_userBlockHandles.end()) {
        PendingUserBlock* pending = findUserBlock(existing->second);
        if (pending == nullptr || pending->name != name
            || pending->layoutHandle != layoutHandle
            || pending->insUnits != insUnits
            || pending->basePoint.x != basePoint.x
            || pending->basePoint.y != basePoint.y
            || pending->basePoint.z != basePoint.z)
            return 0;
        if (expectedInsertHandles != nullptr
            && pending->hasExpectedInsertHandles
            && pending->expectedInsertHandles != *expectedInsertHandles)
            return 0;
        if (metadata == nullptr) {
            if (expectedInsertHandles != nullptr
                && !pending->hasExpectedInsertHandles) {
                std::vector<std::uint32_t> stagedExpected;
                try {
                    stagedExpected = *expectedInsertHandles;
                } catch (...) {
                    return 0;
                }
                pending->expectedInsertHandles = std::move(stagedExpected);
                pending->hasExpectedInsertHandles = true;
            }
            return existing->second;
        }
        if (pending->hasWriteMetadata) {
            const DwgBlockRecordWriteMetadata& prior =
                pending->writeMetadata;
            const bool same = prior.flags == metadata->flags
                && prior.xrefUnloaded == metadata->xrefUnloaded
                && prior.xrefIndex == metadata->xrefIndex
                && prior.xrefPath == metadata->xrefPath
                && prior.description == metadata->description
                && prior.previewData == metadata->previewData
                && prior.canExplode == metadata->canExplode
                && prior.blockScaling == metadata->blockScaling;
            if (!same)
                return 0;
            if (expectedInsertHandles != nullptr
                && !pending->hasExpectedInsertHandles) {
                std::vector<std::uint32_t> stagedExpected;
                try {
                    stagedExpected = *expectedInsertHandles;
                } catch (...) {
                    return 0;
                }
                pending->expectedInsertHandles = std::move(stagedExpected);
                pending->hasExpectedInsertHandles = true;
            }
            return existing->second;
        }
        std::vector<std::uint32_t> stagedExpected;
        try {
            if (expectedInsertHandles != nullptr
                && !pending->hasExpectedInsertHandles)
                stagedExpected = *expectedInsertHandles;
            pending->writeMetadata = std::move(*metadata);
        } catch (...) {
            return 0;
        }
        if (expectedInsertHandles != nullptr
            && !pending->hasExpectedInsertHandles) {
            pending->expectedInsertHandles = std::move(stagedExpected);
            pending->hasExpectedInsertHandles = true;
        }
        pending->hasWriteMetadata = true;
        return existing->second;
    }

    const EntityFrameCheckpoint checkpoint = checkpointEntityFrame();
    CompoundWriteCheckpoint classCheckpoint;
    bool hasClassCheckpoint = false;
    bool frameStarted = false;
    const auto fail = [this, &checkpoint, &classCheckpoint,
                       &hasClassCheckpoint, &frameStarted]() {
        if (hasClassCheckpoint)
            rollbackCompoundWrite(classCheckpoint);
        else
            rollbackEntityFrame(checkpoint, frameStarted);
        return std::uint32_t{0};
    };

    // An opt-in block uses identities reserved with the complete graph;
    // ordinary writers retain the existing allocator route.
    std::uint32_t blockRecH = m_legacyModelChainActive
        ? m_legacyEmptyBlock.blockRecordHandle : m_handles.next();
    std::uint32_t blockH = m_legacyModelChainActive
        ? m_legacyEmptyBlock.blockHandle : m_handles.next();
    std::uint32_t endBlockH = m_legacyModelChainActive
        ? m_legacyEmptyBlock.endBlockHandle : m_handles.next();
    if (m_dwgClassInstanceHandleOwners.find(blockH)
            != m_dwgClassInstanceHandleOwners.end()
        || m_dwgClassInstanceHandleOwners.find(endBlockH)
            != m_dwgClassInstanceHandleOwners.end()) {
        classCheckpoint = checkpointCompoundWrite();
        hasClassCheckpoint = true;
    }

    // Block entity for the start of the block body.
    DRW_Block bk;
    bk.handle = blockH;
    bk.layerH.ref = DRW::DwgLayer0Handle;
    bk.color = 256;  // BYLAYER
    bk.name = name;
    bk.parentHandle = blockRecH;
    bk.setIsEnd(false);
    {
        frameStarted = true;
        dwgBufferW& body = beginObject(blockH);
        if (m_version > DRW::AC1018) {
            m_objectStrings.reset();
            m_objectHandles.reset();
            if (!bk.encodeDwg(m_version, &body, /*bs=*/0,
                              &m_objectStrings, &m_objectHandles)) {
                return fail();
            }
        } else if (m_version > DRW::AC1014) {
            m_objectHandles.reset();
            ScopedDwgLegacyEntityLinks links(
                m_legacyModelChainActive ? &body : nullptr,
                m_legacyModelChainActive ? &m_objectHandles : nullptr, 0, 0);
            if (!bk.encodeDwg(m_version, &body, /*bs=*/0,
                              nullptr, &m_objectHandles)) {
                return fail();
            }
        } else if (!bk.encodeDwg(m_version, &body, /*bs=*/0)) {
            return fail();
        }

        finishObject();
        if (objectWriteFailed())
            return fail();
    }

    if (consumeWriteFailurePointForTest(kBeforeEndBlockFrame))
        return fail();

    // ENDBLK entity.
    DRW_Block endBlk;
    endBlk.handle = endBlockH;
    endBlk.layerH.ref = DRW::DwgLayer0Handle;
    endBlk.color = 256;
    endBlk.parentHandle = blockRecH;
    endBlk.setIsEnd(true);
    {
        dwgBufferW& body = beginObject(endBlockH);
        if (m_version > DRW::AC1018) {
            m_objectStrings.reset();
            m_objectHandles.reset();
            if (!endBlk.encodeDwg(m_version, &body, /*bs=*/0,
                                  &m_objectStrings, &m_objectHandles)) {
                return fail();
            }
        } else if (m_version > DRW::AC1014) {
            m_objectHandles.reset();
            ScopedDwgLegacyEntityLinks links(
                m_legacyModelChainActive ? &body : nullptr,
                m_legacyModelChainActive ? &m_objectHandles : nullptr, 0, 0);
            if (!endBlk.encodeDwg(m_version, &body, /*bs=*/0,
                                  nullptr, &m_objectHandles)) {
                return fail();
            }
        } else if (!endBlk.encodeDwg(m_version, &body, /*bs=*/0)) {
            return fail();
        }

        finishObject();
        if (objectWriteFailed())
            return fail();
    }

    if (consumeWriteFailurePointForTest(kAfterEndBlockFrame))
        return fail();

    m_emittedDwgBlockEntityHandles.insert(blockH);
    m_emittedDwgBlockEntityHandles.insert(endBlockH);

    PendingUserBlock block;
    block.blockRecordHandle = blockRecH;
    block.layoutHandle = layoutHandle;
    block.ownerKind = layoutHandle == 0
        ? BlockOwnerKind::OrdinaryBlock : BlockOwnerKind::PaperLayout;
    block.blockHandle = blockH;
    block.endBlockHandle = endBlockH;
    block.name = name;
    block.basePoint = basePoint;
    block.insUnits = insUnits;
    if (metadata != nullptr) {
        block.hasWriteMetadata = true;
        block.writeMetadata = std::move(*metadata);
    }
    if (expectedInsertHandles != nullptr) {
        try {
            block.expectedInsertHandles = *expectedInsertHandles;
        } catch (...) {
            return fail();
        }
        block.hasExpectedInsertHandles = true;
    }
    m_userBlocks.push_back(block);
    invalidateUserBlockIndex();
    m_userBlockHandles.emplace(key, blockRecH);
    return blockRecH;
}

bool dwgWriter15::beginBlockContent(std::uint32_t blockRecordHandle) {
    if (m_legacyModelChainActive) {
        const PendingUserBlock* block = findUserBlock(blockRecordHandle);
        if (m_legacyModelChainConflict || m_blockControlEmitted
            || m_activeUserBlockRecordHandle != 0 || !m_legacyEmptyBlockActive
            || m_legacyBlockContent.empty() || !m_modelSpaceEntityHandles.empty()
            || blockRecordHandle != m_legacyEmptyBlock.blockRecordHandle
            || block == nullptr || !block->entityHandles.empty()) {
            m_legacyModelChainConflict = true;
            return false;
        }
        m_activeUserBlockRecordHandle = blockRecordHandle;
        return true;
    }
    if (m_blockControlEmitted || m_activeUserBlockRecordHandle != 0)
        return false;
    const PendingUserBlock* block = findUserBlock(blockRecordHandle);
    if (block == nullptr
        || (block->hasWriteMetadata
            && (block->writeMetadata.flags & (4 | 8)) != 0))
        return false;
    m_activeUserBlockRecordHandle = blockRecordHandle;
    return true;
}

bool dwgWriter15::endBlockContent() {
    if (m_legacyModelChainActive) {
        const PendingUserBlock* block = findUserBlock(m_activeUserBlockRecordHandle);
        if (m_legacyModelChainConflict || m_blockControlEmitted
            || m_activeUserBlockRecordHandle != m_legacyEmptyBlock.blockRecordHandle
            || block == nullptr || block->entityHandles.size() != m_legacyBlockContent.size()) {
            m_legacyModelChainConflict = true;
            return false;
        }
        m_activeUserBlockRecordHandle = 0;
        return true;
    }
    if (m_blockControlEmitted || m_activeUserBlockRecordHandle == 0)
        return false;
    m_activeUserBlockRecordHandle = 0;
    return true;
}

bool dwgWriter15::hasClosedAc1018TableBlockGraph(
    const DRW_Table& table) const {
    if (m_version != DRW::AC1018 || m_activeUserBlockRecordHandle != 0
        || table.eType != DRW::TABLE || table.handle == 0u
        || table.handle == DRW::NoHandle
        || table.blockRecH.ref == 0u || table.blockRecH.ref == DRW::NoHandle
        || !validAc1018TableBlockRecordReference(table.blockRecH)
        || table.m_tableStyleHandle == 0u
        || table.m_tableStyleHandle == DRW::NoHandle
        || table.m_content.m_tableStyleHandle != table.m_tableStyleHandle
        || !hasEmittedDwgObjectHandle(table.m_tableStyleHandle)
        || table.name.size() < 3u || table.name[0] != '*'
        || std::toupper(static_cast<unsigned char>(table.name[1])) != 'T')
        return false;

    if (table.xDictHandle != 0u) {
        if (table.xDictHandle == DRW::NoHandle
            || table.xDictHandle == table.handle
            || table.xDictHandle == table.blockRecH.ref
            || table.xDictHandle == table.m_tableStyleHandle
            || !hasEmittedDwgObjectHandle(table.xDictHandle))
            return false;
        if (m_rejectedDwgHandleOverflow
            || std::find(m_rejectedDwgObjectHandles.cbegin(),
                         m_rejectedDwgObjectHandles.cend(), table.xDictHandle)
                != m_rejectedDwgObjectHandles.cend())
            return false;
        const auto matches = std::count_if(
            m_emittedEmptyExtensionDictionaries.cbegin(),
            m_emittedEmptyExtensionDictionaries.cend(),
            [&table](const EmittedEmptyExtensionDictionary& entry) {
                return entry.handle == table.xDictHandle
                    && entry.parentHandle == table.handle;
            });
        const auto sameHandle = std::count_if(
            m_emittedEmptyExtensionDictionaries.cbegin(),
            m_emittedEmptyExtensionDictionaries.cend(),
            [&table](const EmittedEmptyExtensionDictionary& entry) {
                return entry.handle == table.xDictHandle;
            });
        if (matches != 1 || sameHandle != 1)
            return false;
    }

    const auto layer = m_writingCtx.layerMap.find(toUpperCase(table.layer));
    if (table.layer.empty() || layer == m_writingCtx.layerMap.cend()
        || layer->second != table.dwgLayerHandle()
        || (m_dwgTableRecordsComplete
            && m_emittedDwgTableRecordHandles.count(layer->second) != 1u))
        return false;
    if (table.dwgLinetypeHandle() != 0u) {
        const auto linetype = m_writingCtx.ltypeMap.find(
            toUpperCase(table.lineType));
        if (linetype == m_writingCtx.ltypeMap.cend()
            || linetype->second != table.dwgLinetypeHandle()
            || (m_dwgTableRecordsComplete
                && m_emittedDwgTableRecordHandles.count(linetype->second)
                    != 1u))
            return false;
    }

    if (table.plotStyle != DRW::DefaultPlotStyle) {
        if (table.plotStyle <= 0
            || static_cast<std::uint32_t>(table.plotStyle)
                != m_defaultPlotStylePlaceholderHandle
            || !m_defaultPlotStyleGraphEmitted
            || !hasEmittedDwgObjectHandle(
                m_defaultPlotStylePlaceholderHandle))
            return false;
    }
    if (table.hasAcDbColorH != (table.acDbColorHandle != 0u))
        return false;
    if (table.hasAcDbColorH) {
        if (!hasEmittedDwgObjectHandle(table.acDbColorHandle))
            return false;
        std::uint16_t colorClassNumber = 0u;
        if (!getDwgClassInstanceClass(table.acDbColorHandle,
                                     colorClassNumber))
            return false;
        const auto colorClass = std::find_if(
            m_dwgClassDefinitions.cbegin(), m_dwgClassDefinitions.cend(),
            [colorClassNumber](const DwgClassDefinition& definition) {
                return definition.m_classNum == colorClassNumber
                    && definition.m_className == "AcDbColor"
                    && definition.m_recordName == "DBCOLOR";
            });
        if (colorClass == m_dwgClassDefinitions.cend())
            return false;
    }

    std::uint16_t styleClassNumber = 0u;
    if (!getDwgClassInstanceClass(table.m_tableStyleHandle,
                                 styleClassNumber))
        return false;
    const auto styleClass = std::find_if(
        m_dwgClassDefinitions.cbegin(), m_dwgClassDefinitions.cend(),
        [styleClassNumber](const DwgClassDefinition& definition) {
            return definition.m_classNum == styleClassNumber
                && definition.m_className == "AcDbTableStyle"
                && definition.m_recordName == "TABLESTYLE";
        });
    if (styleClass == m_dwgClassDefinitions.cend())
        return false;

    constexpr std::array<std::uint32_t, 3> rowTextStyleFlags{{
        0x00020000u, 0x00040000u, 0x00080000u
    }};
    for (std::size_t index = 0u; index < rowTextStyleFlags.size(); ++index) {
        const bool selected =
            (table.m_tableOverrideFlags & rowTextStyleFlags[index]) != 0u;
        const std::uint32_t target =
            table.m_tableRowTextStyleHandles[index];
        if (!selected) {
            if (target != 0u)
                return false;
            continue;
        }
        if (target == 0u || target == DRW::NoHandle
            || target == table.handle || target == table.m_tableStyleHandle
            || !hasEmittedDwgObjectHandle(target)
            || styleTargetKind(target) == StyleTargetKind::Shape)
            return false;
        const std::size_t styleNameMatches = static_cast<std::size_t>(
            std::count_if(m_writingCtx.styleMap.cbegin(),
                m_writingCtx.styleMap.cend(), [target](const auto& entry) {
                    return entry.second == target;
                }));
        const std::size_t emittedStyleRecords = static_cast<std::size_t>(
            std::count(m_emittedDwgTableRecordHandles.cbegin(),
                       m_emittedDwgTableRecordHandles.cend(), target));
        if (styleNameMatches != 1u
            || (m_dwgTableRecordsComplete && emittedStyleRecords != 1u))
            return false;
        if (!table.m_tableRowTextStyleNames[index].empty()) {
            const auto namedStyle = m_writingCtx.styleMap.find(
                toUpperCase(table.m_tableRowTextStyleNames[index]));
            if (namedStyle == m_writingCtx.styleMap.cend()
                || namedStyle->second != target)
                return false;
        }
    }
    for (const DRW_TableRow& row : table.m_content.m_rows) {
        for (const DRW_TableCell& cell : row.m_cells) {
            if ((cell.m_overrideFlags & 0x10u) != 0u
                && styleTargetKind(cell.m_textStyleOverrideHandle)
                    == StyleTargetKind::Shape)
                return false;
        }
    }

    const auto equalsAsciiNoCase = [](const std::string& value,
                                     const std::string& expected) {
        const std::size_t length = expected.size();
        if (value.size() != length)
            return false;
        for (std::size_t index = 0u; index < length; ++index) {
            const auto foldAscii = [](unsigned char character) {
                return character >= 'a' && character <= 'z'
                    ? static_cast<unsigned char>(character - 'a' + 'A')
                    : character;
            };
            if (foldAscii(static_cast<unsigned char>(value[index]))
                != foldAscii(static_cast<unsigned char>(expected[index])))
                return false;
        }
        return true;
    };
    std::uint32_t styleDictionaryHandle = 0u;
    std::size_t styleDictionaryRootCount = 0u;
    for (const DRW::DwgNamedObjectDictionaryEntry& entry :
         m_pendingDwgNamedObjectDictionaryEntries) {
        if (equalsAsciiNoCase(entry.name, "ACAD_TABLESTYLE")
            && entry.childHandle != 0u) {
            styleDictionaryHandle = entry.childHandle;
            ++styleDictionaryRootCount;
        }
    }
    if (styleDictionaryRootCount != 1u
        || styleDictionaryHandle == DRW::NoHandle)
        return false;
    const std::size_t styleDictionaryFrameCount =
        static_cast<std::size_t>(std::count_if(
            m_emittedDwgDictionaries.cbegin(), m_emittedDwgDictionaries.cend(),
            [styleDictionaryHandle](const EmittedDwgDictionary& dictionary) {
                return dictionary.handle == styleDictionaryHandle;
            }));
    if (styleDictionaryFrameCount != 1u)
        return false;
    const auto styleDictionary = std::find_if(
        m_emittedDwgDictionaries.cbegin(), m_emittedDwgDictionaries.cend(),
        [styleDictionaryHandle](const EmittedDwgDictionary& dictionary) {
            return dictionary.handle == styleDictionaryHandle
                && dictionary.parentHandle
                    == DRW::DwgNamedObjectsDictionaryHandle
                && dictionary.hardOwner == 1;
        });
    if (styleDictionary == m_emittedDwgDictionaries.cend())
        return false;
    const std::size_t emittedTableStyleCount =
        static_cast<std::size_t>(std::count_if(
            m_emittedDwgTableStyles.cbegin(), m_emittedDwgTableStyles.cend(),
            [&table](const EmittedDwgTableStyle& emitted) {
                return emitted.handle == table.m_tableStyleHandle;
            }));
    if (emittedTableStyleCount != 1u)
        return false;
    const auto emittedTableStyle = std::find_if(
        m_emittedDwgTableStyles.cbegin(), m_emittedDwgTableStyles.cend(),
        [&table](const EmittedDwgTableStyle& emitted) {
            return emitted.handle == table.m_tableStyleHandle;
        });
    if (emittedTableStyle == m_emittedDwgTableStyles.cend())
        return false;
    if (emittedTableStyle->parentHandle != styleDictionaryHandle)
        return false;
    const std::size_t styleDictionaryMemberCount =
        static_cast<std::size_t>(std::count_if(
            styleDictionary->entries.cbegin(), styleDictionary->entries.cend(),
            [&table](const DRW::DwgNamedObjectDictionaryEntry& entry) {
                return entry.childHandle == table.m_tableStyleHandle;
            }));
    const std::size_t styleDictionaryNameMatchCount =
        static_cast<std::size_t>(std::count_if(
            styleDictionary->entries.cbegin(), styleDictionary->entries.cend(),
            [&table, &emittedTableStyle, &equalsAsciiNoCase](
                const DRW::DwgNamedObjectDictionaryEntry& entry) {
                return entry.childHandle == table.m_tableStyleHandle
                    && equalsAsciiNoCase(entry.name,
                                         emittedTableStyle->name);
            }));
    if (styleDictionaryMemberCount != 1u
        || styleDictionaryNameMatchCount != 1u)
        return false;

    const PendingUserBlock* block = findUserBlock(table.blockRecH.ref);
    if (block == nullptr || block->ownerKind != BlockOwnerKind::OrdinaryBlock
        || toUpperCase(block->name) != toUpperCase(table.name)
        || block->entityHandles.empty() || block->insertHandles.size() != 1u
        || block->insertHandles.front() != table.handle
        || std::count(block->insertHandles.cbegin(),
                      block->insertHandles.cend(), table.handle) != 1
        || m_blockInsertReferenceHandles.count(
               blockInsertReferenceKey(block->blockRecordHandle,
                                       table.handle)) != 1u)
        return false;

    // The table's BLOCK_RECORD must actually own every emitted child and the
    // per-writer ownership index must agree. This is graph closure evidence,
    // not a claim that those children reproduce the table's displayed cells.
    for (const std::uint32_t entityHandle : block->entityHandles) {
        const auto owner = m_blockOwnedEntityHandles.find(
            std::make_pair(block->blockRecordHandle, entityHandle));
        if (entityHandle == 0u || entityHandle == DRW::NoHandle
            || owner == m_blockOwnedEntityHandles.end())
            return false;
    }
    return true;
}

dwgWriter15::EntityFrameCheckpoint
dwgWriter15::checkpointEntityFrame() const {
    EntityFrameCheckpoint checkpoint;
    checkpoint.bufferSize = m_buf.size();
    checkpoint.lastDwgObjectFrameGeneration = m_lastDwgObjectFrameValid
        ? m_lastDwgObjectFrame.generation : 0;
    checkpoint.objectMapSize = m_objectMap.size();
    checkpoint.emittedLayoutAssociationCount =
        m_emittedLayoutAssociations.size();
    checkpoint.emittedLayoutDictionaryCount =
        m_emittedLayoutDictionaries.size();
    checkpoint.emittedEmptyExtensionDictionaryCount =
        m_emittedEmptyExtensionDictionaries.size();
    checkpoint.currentHandle = m_currentHandle;
    checkpoint.frameWriteError = m_frameWriteError;
    checkpoint.entityEedWriteFailure = m_entityEedWriteFailure;
    checkpoint.objectEedWriteFailure = m_objectEedWriteFailure;
    checkpoint.pendingFrameProvenance = m_pendingDwgObjectFrameProvenance;
    checkpoint.currentFrameProvenance = m_currentDwgObjectFrameProvenance;
    return checkpoint;
}

void dwgWriter15::rollbackEntityFrame(
    const EntityFrameCheckpoint& checkpoint, bool frameStarted) {
    // Like full transaction rollback, retain a newly-discovered EED failure
    // while discarding all other frame-local state.
    const bool entityEedFailure = m_entityEedWriteFailure;
    const bool objectEedFailure = m_objectEedWriteFailure;
    if (checkpoint.bufferSize <= m_buf.size())
        m_buf.truncate(checkpoint.bufferSize);
    if (checkpoint.objectMapSize <= m_objectMap.size()) {
        for (std::size_t index = checkpoint.objectMapSize;
             index < m_objectMap.size(); ++index)
            m_emittedDwgObjectHandles.erase(m_objectMap[index].first);
        m_objectMap.resize(checkpoint.objectMapSize);
    }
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
    if (checkpoint.emittedEmptyExtensionDictionaryCount
        <= m_emittedEmptyExtensionDictionaries.size()) {
        m_emittedEmptyExtensionDictionaries.resize(
            checkpoint.emittedEmptyExtensionDictionaryCount);
    }

    if (checkpoint.blockOwnedEntityRecorded) {
        std::vector<std::uint32_t>* handles = nullptr;
        const std::uint32_t ownerHandle = checkpoint.blockOwnerHandle;
        if (ownerHandle == reservedHandle::BLOCK_MODEL_SPACE) {
            handles = &m_modelSpaceEntityHandles;
        } else if (ownerHandle == reservedHandle::BLOCK_PAPER_SPACE) {
            handles = &m_paperSpaceEntityHandles;
        } else {
            PendingUserBlock* owner = findUserBlock(ownerHandle);
            if (owner != nullptr) {
                handles = &owner->entityHandles;
            }
        }
        if (handles != nullptr && !handles->empty()
            && handles->back() == checkpoint.entityHandle
            && m_blockOwnedEntityHandles.erase(
                   std::make_pair(ownerHandle, checkpoint.entityHandle)) != 0) {
            handles->pop_back();
            m_dwgGroupMemberTargetHandles.clear();
            m_dwgGroupMemberTargetIndexReady = false;
        }
    }

    if (checkpoint.blockInsertReferenceRecorded
        && m_version > DRW::AC1014) {
        std::vector<std::uint32_t>* handles = nullptr;
        const std::uint32_t ownerHandle = checkpoint.insertOwnerHandle;
        if (ownerHandle == reservedHandle::BLOCK_MODEL_SPACE) {
            handles = &m_modelSpaceInsertHandles;
        } else if (ownerHandle == reservedHandle::BLOCK_PAPER_SPACE) {
            handles = &m_paperSpaceInsertHandles;
        } else {
            PendingUserBlock* owner = findUserBlock(ownerHandle);
            if (owner != nullptr)
                handles = &owner->insertHandles;
        }
        if (handles != nullptr && !handles->empty()
            && handles->back() == checkpoint.entityHandle
            && m_blockInsertReferenceHandles.erase(blockInsertReferenceKey(
                   ownerHandle, checkpoint.entityHandle)) != 0)
            handles->pop_back();
    }

    m_frameWriteError = checkpoint.frameWriteError;
    m_entityEedWriteFailure = checkpoint.entityEedWriteFailure
        || entityEedFailure;
    m_objectEedWriteFailure = checkpoint.objectEedWriteFailure
        || objectEedFailure;
    m_pendingDwgObjectFrameProvenance = checkpoint.pendingFrameProvenance;
    m_currentDwgObjectFrameProvenance = checkpoint.currentFrameProvenance;
    m_currentHandle = checkpoint.currentHandle;
    m_objectBody.reset();
    m_objectStrings.reset();
    m_objectHandles.reset();
    if (frameStarted) {
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
    }
}
