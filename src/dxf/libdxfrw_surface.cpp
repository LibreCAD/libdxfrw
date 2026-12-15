/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw.h"
#include "drw_dxf_capabilities.h"
#include <cerrno>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <new>
#include <set>
#include <sstream>
#include <cassert>
#include <chrono>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_set>
#include "handle_allocator.h"
#include "intern/drw_textcodec.h"
#include "intern/sabheader.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfreader.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfnumber.h"
#include "intern/dxf_hex.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/dxfmaterial.h"
#include "intern/dxf_staged_output.h"
#include "intern/dxf_raster_output.h"
#include "intern/dxf_symbol_output.h"
#include "intern/dxftransparency.h"
#include "intern/dxf_ac1027_bound_layer.h"
#include "intern/dxftablecapacity.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxfattdef.h"
#include "intern/dxfcompound.h"
#include "intern/dxftable.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfblock.h"
#include "intern/dxfblockchildren.h"
#include "intern/dxfentitiessource.h"
#include "intern/dxfwholesource.h"
#include "intern/dxfentitiesauth.h"
#include "intern/dxfmleadercolor.h"
#include "intern/dxfidentitysource.h"
#include "intern/dxfobjectphysicalsource.h"
#include "intern/dxfentitiesdelivery.h"
#include "intern/dxfblockdelivery.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_dxf_output_transaction.h"
#include "intern/dwgsafety.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"

#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"

namespace {
template <typename T>
class PointerRestoreScope final {
public:
    PointerRestoreScope(T*& target, T* value) noexcept
        : m_target(target), m_previous(target) {
        m_target = value;
    }

    ~PointerRestoreScope() { m_target = m_previous; }

    PointerRestoreScope(const PointerRestoreScope&) = delete;
    PointerRestoreScope& operator=(const PointerRestoreScope&) = delete;

private:
    T*& m_target;
    T* m_previous;
};
}

namespace {
bool appendDxfWriterBytes(dxfWriter& writer, const std::string& bytes);
}
namespace {
bool writeDxfNonnegativeGroup70Placeholder(dxfWriter& writer,
                                      std::streampos& groupOffset);
}
namespace {
bool backpatchDxfNonnegativeGroup70(dxfWriter& writer,
                               std::streampos groupOffset,
                               std::size_t count, bool binary,
                               bool r12Binary);
}
namespace {
const char *modelerGeometryDxfName(DRW::ETYPE type);
}
namespace {
bool isTextAcisPayload(const std::vector<std::uint8_t>& data);
}
namespace {
bool hasDxfTextPayloadChunks(const std::vector<std::uint8_t>& data,
                             const std::vector<DRW_ModelerPayloadChunk>& chunks);
}
namespace {
bool isDxfSatTextValueRepresentable(const std::uint8_t *data,
                                    std::size_t size,
                                    bool allowBinaryLineBreaks);
}
namespace {
bool canWriteDxfSatTextPayload(
        const std::vector<std::uint8_t>& data,
        const std::vector<DRW_ModelerPayloadChunk>& chunks,
        bool allowBinaryLineBreaks);
}
namespace {
bool hasQualifiedSatV1Payload(const DRW_ModelerGeometry& entity,
                             DRW::Version targetVersion);
}
namespace {
bool hasQualifiedAc1021InlineSab21200Payload(
    const DRW_ModelerGeometry& entity);
}
namespace {
bool hasQualifiedAc1024InlineSab700Payload(
    const DRW_ModelerGeometry& entity);
}
namespace {
bool hasSabBinaryFileSignature(const std::vector<std::uint8_t>& payload);
}
namespace {
bool isAcdsDxfVersion(DRW::Version version);
}
namespace {
bool hasQualifiedR2013PlusAcdsRecord(
    const DRW_ModelerGeometry& entity,
    const std::vector<DRW_RawDxfSection>& sections,
    DRW::Version targetVersion);
}
namespace {
void writeDxfTextChunks(dxfWriter *writer, const std::vector<std::uint8_t>& data);
}
namespace {
bool writeDxfSatTextValue(dxfWriter *writer, int groupCode,
                          const std::uint8_t *data, std::size_t size,
                          bool allowBinaryLineBreaks = false);
}
namespace {
bool writeDxfSatV1Line(dxfWriter *writer, const std::uint8_t *data,
                       std::size_t size);
}
namespace {
bool writeDxfSatV1Text(dxfWriter *writer,
                       const std::vector<std::uint8_t>& data);
}
namespace {
bool writeDxfSatTextPayloadChunks(
    dxfWriter *writer, const std::vector<std::uint8_t>& data,
    const std::vector<DRW_ModelerPayloadChunk>& chunks,
    bool allowBinaryLineBreaks);
}

namespace {
bool appendDxfWriterBytes(dxfWriter& writer, const std::string& bytes){
    std::ostream* output = writer.stream();
    if (output == nullptr || writer.hasWriteError())
        return false;
    if (!bytes.empty())
        output->write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!output->good()) {
        writer.markWriteError();
        return false;
    }
    return true;
}
}

namespace {
bool writeDxfNonnegativeGroup70Placeholder(dxfWriter& writer,
                                      std::streampos& groupOffset){
    std::ostringstream* stream =
        dynamic_cast<std::ostringstream*>(writer.stream());
    if (stream == nullptr)
        return false;
    groupOffset = stream->tellp();
    return groupOffset != std::streampos(-1)
        && writer.writeInt16(70, 0);
}
}

namespace {
bool backpatchDxfNonnegativeGroup70(dxfWriter& writer,
                               std::streampos groupOffset,
                               std::size_t count, bool binary,
                               bool r12Binary){
    if (!DRW::intern::dxfTableCapacityFitsGroup70(count))
        return false;
    std::ostringstream* stream =
        dynamic_cast<std::ostringstream*>(writer.stream());
    if (stream == nullptr || groupOffset == std::streampos(-1))
        return false;

    const std::streampos endPosition = stream->tellp();
    if (endPosition == std::streampos(-1))
        return false;
    const std::streamoff groupStart = groupOffset - std::streampos(0);
    const std::streamoff endOffset = endPosition - std::streampos(0);
#if defined(_WIN32)
    const std::streamoff asciiCodeWidth = 5; // three code digits plus CRLF
    const std::streamoff asciiValueWidth = 7; // five value digits plus CRLF
#else
    const std::streamoff asciiCodeWidth = 4; // three code digits plus LF
    const std::streamoff asciiValueWidth = 6; // five value digits plus LF
#endif
    const std::streamoff codeWidth = !binary ? asciiCodeWidth : (r12Binary ? 1 : 2);
    const std::streamoff valueWidth = binary ? 2 : asciiValueWidth;
    const std::streamoff valueOffset = groupStart + codeWidth;
    if (groupStart < 0 || valueOffset < groupStart
        || endOffset < valueOffset + valueWidth)
        return false;

    stream->seekp(valueOffset, std::ios::beg);
    if (!stream->good())
        return false;
    if (binary) {
        const std::uint16_t value = static_cast<std::uint16_t>(count);
        const char bytes[] = {
            static_cast<char>(value & 0xFFU),
            static_cast<char>((value >> 8U) & 0xFFU)
        };
        stream->write(bytes, sizeof(bytes));
    } else {
        const std::string digits = std::to_string(count);
        if (digits.size() > 5u)
            return false;
        const std::string padded(5u - digits.size(), ' ');
        stream->write(padded.data(),
                      static_cast<std::streamsize>(padded.size()));
        stream->write(digits.data(),
                      static_cast<std::streamsize>(digits.size()));
    }
    if (!stream->good())
        return false;
    stream->seekp(endPosition);
    return stream->good();
}
}

namespace {
const char *modelerGeometryDxfName(DRW::ETYPE type){
    switch (type) {
    case DRW::E3DSOLID:
        return "3DSOLID";
    case DRW::REGION:
        return "REGION";
    case DRW::BODY:
        return "BODY";
    default:
        return nullptr;
    }
}
}

namespace {
bool isTextAcisPayload(const std::vector<std::uint8_t>& data){
    return std::all_of(data.begin(), data.end(), [](std::uint8_t byte) {
        return byte == '\n' || byte == '\r' || byte == '\t' ||
               (byte >= 0x20 && byte < 0x7f);
    });
}
}

namespace {
bool hasDxfTextPayloadChunks(const std::vector<std::uint8_t>& data,
                             const std::vector<DRW_ModelerPayloadChunk>& chunks){
    if (!isTextAcisPayload(data))
        return false;
    if (chunks.empty())
        return true;

    std::size_t expectedOffset = 0;
    for (const DRW_ModelerPayloadChunk& chunk : chunks) {
        if (chunk.m_groupCode == 1 && expectedOffset != 0) {
            if (expectedOffset >= data.size() || data[expectedOffset] != '\n')
                return false;
            ++expectedOffset;
        }
        if ((chunk.m_groupCode != 1 && chunk.m_groupCode != 3)
            || chunk.m_offset != expectedOffset
            || chunk.m_offset > data.size()
            || chunk.m_length > data.size() - chunk.m_offset)
            return false;
        expectedOffset += chunk.m_length;
    }
    if (expectedOffset < data.size() && data[expectedOffset] == '\n')
        ++expectedOffset;
    return expectedOffset == data.size();
}
}

namespace {
bool isDxfSatTextValueRepresentable(const std::uint8_t *data,
                                    std::size_t size,
                                    bool allowBinaryLineBreaks){
    if (data == nullptr && size != 0u)
        return false;
    for (std::size_t i = 0; i < size; ++i) {
        const std::uint8_t value = data[i];
        if (((value == '\r' || value == '\n')
             && !allowBinaryLineBreaks)
            || value == '\0' || value > 0x7Eu)
            return false;
    }
    return true;
}
}

namespace {
bool canWriteDxfSatTextPayload(
        const std::vector<std::uint8_t>& data,
        const std::vector<DRW_ModelerPayloadChunk>& chunks,
        bool allowBinaryLineBreaks){
    if (!hasDxfTextPayloadChunks(data, chunks))
        return false;
    if (chunks.empty())
        return isDxfSatTextValueRepresentable(
            data.data(), data.size(), allowBinaryLineBreaks);
    for (const DRW_ModelerPayloadChunk& chunk : chunks) {
        const std::uint8_t *chunkData = chunk.m_length == 0u
            ? nullptr : data.data() + chunk.m_offset;
        if (!isDxfSatTextValueRepresentable(
                chunkData, chunk.m_length, allowBinaryLineBreaks))
            return false;
    }
    return true;
}
}

namespace {
bool hasQualifiedSatV1Payload(const DRW_ModelerGeometry& entity,
                             DRW::Version targetVersion){
    const bool hasOnlyRetainedDwgFrame = entity.m_rawBytes.empty()
        || (entity.m_dxfPayloadChunks.empty()
            && entity.m_rawBytes.size() == entity.m_objectSize);
    if ((targetVersion != DRW::AC1015 && targetVersion != DRW::AC1018)
        || entity.m_dwgSourceVersion != targetVersion
        || entity.m_modelerVersion != 1 || entity.m_isEmpty
        || !entity.m_hasModelerData
        || entity.m_objectSize == 0 || entity.m_dwgAcisPayload.empty()
        || entity.m_dwgAcisPayload.size() > DRW::kMaxDxfBinaryPayloadBytes
        || entity.m_payloadRanges.empty() || !hasOnlyRetainedDwgFrame
        || entity.hasDataStorageBinaryData() || entity.hasDataStorageRecord
        || !entity.dataStorageData.empty())
        return false;

    std::size_t declaredTotal = 0;
    for (const DRW_ModelerPayloadRange& range : entity.m_payloadRanges) {
        if (range.m_kind != DRW_ModelerPayloadRange::Kind::Sat
            || range.m_section != DRW_ModelerPayloadRange::Section::Body
            || range.m_consistency !=
                DRW_ModelerPayloadRange::Consistency::Exact
            || range.m_confidence !=
                DRW_ModelerPayloadRange::Confidence::DeclaredSize
            || range.m_length == 0
            || range.m_declaredByteSize != range.m_length
            || range.m_length > entity.m_dwgAcisPayload.size() - declaredTotal)
            return false;
        declaredTotal += range.m_length;
    }
    return declaredTotal == entity.m_dwgAcisPayload.size();
}
}

namespace {
bool hasQualifiedAc1021InlineSab21200Payload(
    const DRW_ModelerGeometry& entity){
    if (entity.eType != DRW::E3DSOLID
        || entity.m_dwgSourceVersion != DRW::AC1021
        || entity.m_modelerVersion != 2 || entity.m_isEmpty
        || !entity.m_hasModelerData || entity.m_objectSize == 0
        || entity.m_rawBytes.size() != entity.m_objectSize
        || entity.m_dwgAcisPayload.empty()
        || entity.m_dwgAcisPayload.size() > DRW::kMaxDxfBinaryPayloadBytes
        || entity.m_payloadRanges.size() != 1u
        || entity.hasDataStorageBinaryData() || entity.hasDataStorageRecord
        || !entity.dataStorageData.empty())
        return false;

    const DRW_ModelerPayloadRange& range = entity.m_payloadRanges.front();
    if (range.m_kind != DRW_ModelerPayloadRange::Kind::Sab
        || range.m_section != DRW_ModelerPayloadRange::Section::Body
        || range.m_consistency != DRW_ModelerPayloadRange::Consistency::Exact
        || range.m_confidence != DRW_ModelerPayloadRange::Confidence::Marker
        || range.m_length != entity.m_dwgAcisPayload.size()
        || range.m_bitOffset >= 8u)
        return false;

    try {
        DRW_SabData sab;
        return drw_parseSab(entity.m_dwgAcisPayload.data(),
                            entity.m_dwgAcisPayload.size(), sab)
            && sab.header.signature == "ACIS BinaryFile"
            && sab.header.version == 21200;
    } catch (...) {
        return false;
    }
}
}

namespace {
bool hasQualifiedAc1024InlineSab700Payload(
    const DRW_ModelerGeometry& entity){
    if (entity.eType != DRW::E3DSOLID
        || entity.m_dwgSourceVersion != DRW::AC1024
        || entity.m_modelerVersion != 2 || entity.m_isEmpty
        || !entity.m_hasModelerData || entity.m_modelerDataUnknownBit
        || entity.m_objectSize == 0
        || entity.m_rawBytes.size() != entity.m_objectSize
        || entity.m_dwgAcisPayload.empty()
        || entity.m_dwgAcisPayload.size() > DRW::kMaxDxfBinaryPayloadBytes
        || entity.m_payloadRanges.size() != 1u
        || entity.hasDataStorageBinaryData() || entity.hasDataStorageRecord
        || !entity.dataStorageData.empty())
        return false;

    const DRW_ModelerPayloadRange& range = entity.m_payloadRanges.front();
    if (range.m_kind != DRW_ModelerPayloadRange::Kind::Sab
        || range.m_section != DRW_ModelerPayloadRange::Section::Body
        || range.m_consistency != DRW_ModelerPayloadRange::Consistency::Exact
        || range.m_confidence != DRW_ModelerPayloadRange::Confidence::Marker
        || range.m_length != entity.m_dwgAcisPayload.size()
        || range.m_offset > entity.m_rawBytes.size()
        || range.m_length > entity.m_rawBytes.size() - range.m_offset
        || range.m_bitOffset >= 8u
        || range.m_markerText
            != "End-of-ACIS-data (tagged SAB marker; AC1018/AC1021/AC1024)")
        return false;

    try {
        DRW_SabData sab;
        DRW_SabParseOutcome outcome;
        if (!drw_parseSabWithOutcome(entity.m_dwgAcisPayload.data(),
                                     entity.m_dwgAcisPayload.size(), sab,
                                     outcome)
            || !outcome.complete || !outcome.terminalRecordSeen
            || outcome.consumedByteCount != entity.m_dwgAcisPayload.size()
            || outcome.trailingByteCount != 0u
            || sab.header.signature != "ACIS BinaryFile"
            || sab.header.version != 700 || sab.header.numRecords != 0
            || sab.header.numEntities != 1 || sab.header.flags != 0)
            return false;
        return std::count_if(sab.records.begin(), sab.records.end(),
            [](const DRW_SabRecord& record) {
                return record.type == "body";
            }) == 1;
    } catch (...) {
        return false;
    }
}
}

namespace {
bool hasSabBinaryFileSignature(const std::vector<std::uint8_t>& payload){
    return drw_hasSabMinimumHeader(payload);
}
}

namespace {
bool isAcdsDxfVersion(DRW::Version version){
    return version == DRW::AC1027 || version == DRW::AC1032;
}
}

namespace {
bool hasQualifiedR2013PlusAcdsRecord(
    const DRW_ModelerGeometry& entity,
    const std::vector<DRW_RawDxfSection>& sections,
    DRW::Version targetVersion){
    if ((entity.eType != DRW::E3DSOLID && entity.eType != DRW::REGION)
        || !isAcdsDxfVersion(targetVersion)
        || entity.m_dwgSourceVersion != targetVersion
        || entity.m_modelerVersion != 2 || entity.m_isEmpty
        || !entity.m_hasModelerData || !entity.hasDataStorageBinaryData()
        || !entity.hasDataStorageRecord || entity.dataStorageData.empty()
        || entity.dataStorageData.size() > DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
        || !hasSabBinaryFileSignature(entity.dataStorageData)
        || entity.dataStorageHandle != entity.handle
        || entity.dataStorageHandleKey.empty()
        || !entity.m_dwgAcisPayload.empty()
        || !entity.m_payloadRanges.empty()) {
        return false;
    }

    const DRW_RawDxfSection* acdsSection = nullptr;
    for (const DRW_RawDxfSection& section : sections) {
        if (!dxfKeywordEquals(section.m_name, "ACDSDATA"))
            continue;
        if (acdsSection != nullptr || section.m_version != targetVersion)
            return false;
        acdsSection = &section;
    }
    if (acdsSection == nullptr)
        return false;

    bool matchedEntityRecord = false;
    std::unordered_set<std::string> asmOwnerKeys;
    const std::vector<DRW_Variant>& groups = acdsSection->m_groups;
    for (std::size_t start = 0; start < groups.size();) {
        const DRW_Variant& startGroup = groups[start];
        if (startGroup.code() != 0 || startGroup.type() != DRW_Variant::STRING
            || startGroup.c_str() == nullptr) {
            ++start;
            continue;
        }
        std::size_t end = start + 1u;
        while (end < groups.size() && groups[end].code() != 0)
            ++end;
        if (!dxfKeywordEquals(startGroup.c_str(), "ACDSRECORD")) {
            start = end;
            continue;
        }

        bool inId = false;
        bool hasAsmData = false;
        std::size_t asmDataLabelCount = 0;
        bool hasSchemaIndex = false;
        std::uint32_t schemaIndex = 0;
        std::size_t ownerCount = 0;
        std::string owner;
        bool hasLength = false;
        std::uint64_t declaredLength = 0;
        std::vector<std::uint8_t> payload;
        for (std::size_t index = start + 1u; index < end; ++index) {
            const DRW_Variant& group = groups[index];
            if (!hasSchemaIndex && group.code() == 90) {
                if (group.type() != DRW_Variant::INTEGER
                    || group.i_val() < 0) {
                    return false;
                }
                schemaIndex = static_cast<std::uint32_t>(group.i_val());
                hasSchemaIndex = true;
            } else if (group.code() == 2) {
                if (group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr) {
                    inId = false;
                    continue;
                }
                inId = dxfKeywordEquals(group.c_str(), "AcDbDs::ID");
                if (dxfKeywordEquals(group.c_str(), "ASM_Data")) {
                    hasAsmData = true;
                    ++asmDataLabelCount;
                }
            } else if (inId && group.code() == 320) {
                ++ownerCount;
                if (group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr)
                    owner = group.c_str();
            } else if (hasAsmData && group.code() == 94) {
                if (hasLength || group.type() != DRW_Variant::INTEGER
                    || group.i_val() < 0)
                    return false;
                declaredLength = static_cast<std::uint64_t>(group.i_val());
                hasLength = true;
            } else if (hasAsmData && group.code() == 310) {
                if (group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr)
                    return false;
                const std::string_view hex(group.c_str());
                if ((hex.size() & 1u) != 0u)
                    return false;
                for (std::size_t offset = 0; offset < hex.size(); offset += 2u) {
                    const auto digit = [](unsigned char value) -> int {
                        if (value >= '0' && value <= '9')
                            return value - '0';
                        if (value >= 'A' && value <= 'F')
                            return value - 'A' + 10;
                        if (value >= 'a' && value <= 'f')
                            return value - 'a' + 10;
                        return -1;
                    };
                    const int high = digit(
                        static_cast<unsigned char>(hex[offset]));
                    const int low = digit(
                        static_cast<unsigned char>(hex[offset + 1u]));
                    if (high < 0 || low < 0
                        || payload.size()
                               >= DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP)
                        return false;
                    payload.push_back(static_cast<std::uint8_t>(
                        (static_cast<unsigned int>(high) << 4u)
                        | static_cast<unsigned int>(low)));
                }
            }
        }
        if (hasAsmData) {
            if (asmDataLabelCount != 1u || !hasSchemaIndex
                || schemaIndex != 1u || ownerCount != 1u
                || owner.empty() || !asmOwnerKeys.insert(owner).second
                || !hasLength
                || declaredLength != payload.size()
                || declaredLength > DRW_DataStorageConst::PAYLOAD_BLOB_SECTION_CAP
                || payload.empty() || !hasSabBinaryFileSignature(payload)) {
                return false;
            }
            if (owner == entity.dataStorageHandleKey) {
                if (matchedEntityRecord
                    || declaredLength != entity.dataStorageData.size()
                    || payload != entity.dataStorageData) {
                    return false;
                }
                matchedEntityRecord = true;
            }
        }
        start = end;
    }
    return matchedEntityRecord;
}
}

namespace {
void writeDxfTextChunks(dxfWriter *writer, const std::vector<std::uint8_t>& data){
    if (data.empty())
        return;
    const std::string_view text(
        reinterpret_cast<const char*>(data.data()), data.size());
    constexpr std::size_t kChunkSize = 255;
    for (std::size_t off = 0; off < text.size(); off += kChunkSize) {
        const std::size_t n = std::min(kChunkSize, text.size() - off);
        writer->writeString(off == 0 ? 1 : 3, text.substr(off, n));
    }
}
}

namespace {
bool writeDxfSatTextValue(dxfWriter *writer, int groupCode,
                          const std::uint8_t *data, std::size_t size,
                          bool allowBinaryLineBreaks){
    if (writer == nullptr || (groupCode != 1 && groupCode != 3)
        || (data == nullptr && size != 0))
        return false;
    constexpr std::size_t kChunkSize = 255;
    char chunk[kChunkSize];
    std::size_t chunkSize = 0;
    int nextGroupCode = groupCode;
    const auto flush = [&]() {
        if (chunkSize == 0)
            return true;
        const bool written = writer->writeString(
            nextGroupCode, std::string_view(chunk, chunkSize));
        nextGroupCode = 3;
        chunkSize = 0;
        return written;
    };
    for (std::size_t i = 0; i < size; ++i) {
        std::uint8_t value = data[i];
        if (((value == '\r' || value == '\n')
             && !allowBinaryLineBreaks)
            || value == '\0' || value > 0x7Eu)
            return false;
        if (value == '^') {
            if (chunkSize + 2u > kChunkSize && !flush())
                return false;
            chunk[chunkSize++] = '^';
            chunk[chunkSize++] = ' ';
        } else {
            if (chunkSize + 1u > kChunkSize && !flush())
                return false;
            chunk[chunkSize++] = static_cast<char>(value);
        }
    }
    return flush();
}
}

namespace {
bool writeDxfSatV1Line(dxfWriter *writer, const std::uint8_t *data,
                       std::size_t size){
    constexpr std::size_t kChunkSize = 255;
    const auto whitespace = [](std::uint8_t value) {
        return value == ' ' || value == '\t';
    };
    const auto encoded = [](std::uint8_t value) {
        return value > 0x20u ? static_cast<std::uint8_t>(0x9Fu - value)
                             : value;
    };
    int code = 1;
    for (std::size_t start = 0; start < size;) {
        std::size_t end = start, safeEnd = start, protectedUntil = start;
        std::size_t encodedSize = 0;
        while (end < size) {
            const std::uint8_t value = data[end];
            if (value == '\0' || value == '\r' || value == '\n'
                || value > 0x7Eu)
                return false;
            const bool tokenStart = end == 0 || whitespace(data[end - 1]);
            if (tokenStart && (value == '@' || (value >= '0' && value <= '9'))) {
                const bool explicitLength = value == '@';
                const bool insideCountedString = end < protectedUntil;
                std::size_t digit = end + (explicitLength ? 1u : 0u);
                const std::size_t firstDigit = digit;
                std::size_t length = 0;
                bool overflow = false;
                while (digit < size && data[digit] >= '0' && data[digit] <= '9') {
                    const std::size_t next = data[digit] - '0';
                    if (length > size / 10u
                        || (length == size / 10u && next > size % 10u))
                        overflow = true;
                    else if (!overflow)
                        length = length * 10u + next;
                    ++digit;
                }
                if (digit != firstDigit && digit < size && data[digit] == ' ') {
                    const std::size_t content = digit + 1u;
                    if (overflow || length > size - content) {
                        if (explicitLength && !insideCountedString) return false;
                    } else {
                        const std::size_t after = content + length;
                        if (after == size || whitespace(data[after]))
                            protectedUntil = std::max(protectedUntil, after);
                        else if (explicitLength && !insideCountedString)
                            return false;
                    }
                }
            }
            const std::size_t bytes = encoded(value) == '^' ? 2u : 1u;
            if (encodedSize + bytes > kChunkSize)
                break;
            encodedSize += bytes;
            ++end;
            if (whitespace(value) && end >= protectedUntil)
                safeEnd = end;
        }
        if (end < size) {
            if (safeEnd == start) return false;
            end = safeEnd;
        }
        char chunk[kChunkSize];
        std::size_t chunkSize = 0;
        for (std::size_t i = start; i < end; ++i) {
            const std::uint8_t value = encoded(data[i]);
            chunk[chunkSize++] = static_cast<char>(value);
            if (value == '^') chunk[chunkSize++] = ' ';
        }
        if (!writer->writeString(code, std::string_view(chunk, chunkSize)))
            return false;
        code = 3;
        start = end;
    }
    return true;
}
}

namespace {
bool writeDxfSatV1Text(dxfWriter *writer,
                       const std::vector<std::uint8_t>& data){
    if (data.empty())
        return false;
    // Product metadata occupies one physical SAT header line for versions
    // 200+. ODA 27.10 does not preserve that line when it spans DXF values.
    const char *first = reinterpret_cast<const char *>(data.data());
    const char *last = first + data.size();
    const char *headerEnd = std::find(first, last, '\n');
    const char *cursor = first;
    std::int64_t satVersion = 0;
    bool hasProductLine = true;
    for (int field = 0; field < 4; ++field) {
        while (cursor < headerEnd && (*cursor == ' ' || *cursor == '\t')) ++cursor;
        std::int64_t number = 0;
        const char* next = DxfNumeric::parseSignedDecimalPrefix(cursor, headerEnd, number);
        if (next == nullptr
            || (next < headerEnd && *next != ' ' && *next != '\t' && *next != '\r')) {
            hasProductLine = false;
            break;
        }
        if (field == 0) satVersion = number;
        cursor = next;
    }
    while (cursor < headerEnd && (*cursor == ' ' || *cursor == '\t' || *cursor == '\r')) ++cursor;
    hasProductLine = hasProductLine && cursor == headerEnd && satVersion >= 200;
    std::size_t lineStart = 0;
    std::size_t lineIndex = 0;
    bool wroteLine = false;
    while (lineStart < data.size()) {
        std::size_t lineEnd = lineStart;
        while (lineEnd < data.size() && data[lineEnd] != '\n')
            ++lineEnd;
        std::size_t contentEnd = lineEnd;
        if (contentEnd > lineStart && data[contentEnd - 1] == '\r')
            --contentEnd;
        if (contentEnd > lineStart) {
            if (hasProductLine && lineIndex == 1u) {
                std::size_t encodedSize = 0;
                for (std::size_t i = lineStart; i < contentEnd; ++i) {
                    const auto value = data[i] > 0x20u
                        ? static_cast<std::uint8_t>(0x9Fu - data[i]) : data[i];
                    encodedSize += value == '^' ? 2u : 1u;
                    if (encodedSize > 255u) return false;
                }
            }
            if (!writeDxfSatV1Line(writer, data.data() + lineStart,
                                   contentEnd - lineStart))
                return false;
            wroteLine = true;
        }
        if (lineEnd == data.size())
            break;
        lineStart = lineEnd + 1;
        ++lineIndex;
    }
    return wroteLine;
}
}

namespace {
bool writeDxfSatTextPayloadChunks(
    dxfWriter *writer, const std::vector<std::uint8_t>& data,
    const std::vector<DRW_ModelerPayloadChunk>& chunks,
    bool allowBinaryLineBreaks){
    if (!canWriteDxfSatTextPayload(data, chunks, allowBinaryLineBreaks))
        return false;
    if (chunks.empty()) {
        return writeDxfSatTextValue(writer, 1, data.data(), data.size(),
                                    allowBinaryLineBreaks);
    }
    for (const DRW_ModelerPayloadChunk& chunk : chunks) {
        const std::uint8_t *chunkData = chunk.m_length == 0
            ? nullptr : data.data() + chunk.m_offset;
        if (!writeDxfSatTextValue(writer, chunk.m_groupCode,
                                  chunkData, chunk.m_length,
                                  allowBinaryLineBreaks))
            return false;
    }
    return true;
}
}

bool dxfRW::writeSurface(DRW_Surface *ent){
    if (ent == nullptr) {
        m_writeError = true;
        return false;
    }
    const auto fail = [this]() {
        m_writeError = true;
        return false;
    };
    if (version <= DRW::AC1018)
        return rejectUnsupportedDxfWrite("SURFACE");
    if (!preflightEntity(ent)
        || ent->modelerFormatVersion < 0
        || ent->modelerFormatVersion > std::numeric_limits<std::int16_t>::max()
        || ent->uIsolines < 0
        || ent->uIsolines > std::numeric_limits<std::int16_t>::max()
        || ent->vIsolines < 0
        || ent->vIsolines > std::numeric_limits<std::int16_t>::max())
        return false;
    const bool runtimeTypeMatches = [&]() {
        switch (ent->eType) {
        case DRW::PLANESURFACE:
            // Preserve the two historical built-in plane representations, but
            // never slice a user-derived surface with additional payload.
            return typeid(*ent) == typeid(DRW_PlaneSurface)
                || typeid(*ent) == typeid(DRW_Surface);
        case DRW::EXTRUDEDSURFACE:
            return typeid(*ent) == typeid(DRW_ExtrudedSurface);
        case DRW::REVOLVEDSURFACE:
            return typeid(*ent) == typeid(DRW_RevolvedSurface);
        case DRW::SWEPTSURFACE:
            return typeid(*ent) == typeid(DRW_SweptSurface);
        case DRW::LOFTEDSURFACE:
            return typeid(*ent) == typeid(DRW_LoftedSurface);
        case DRW::NURBSURFACE:
            return typeid(*ent) == typeid(DRW_NurbsSurface);
        default:
            return false;
        }
    }();
    if (!runtimeTypeMatches)
        return fail();
    if (ent->hasRawDwgBody || ent->rawDwgBodyBitSize != 0
        || ent->dwgPayloadDecoded || ent->dwgClassNum != 0
        || ent->hasDataStorageBinaryData() || ent->hasDataStorageRecord
        || !ent->dataStorageData.empty()
        || (!ent->rawAcisData.empty()
            && (version > DRW::AC1024
                || !hasDxfTextPayloadChunks(ent->rawAcisData,
                                            ent->dxfPayloadChunks))))
        return fail();
    std::string entType;
    const char *subclassType = nullptr;
    switch (ent->eType) {
    case DRW::PLANESURFACE: entType = "PLANESURFACE"; break;
    case DRW::EXTRUDEDSURFACE:
        entType = "EXTRUDEDSURFACE";
        subclassType = "AcDbExtrudedSurface";
        break;
    case DRW::REVOLVEDSURFACE:
        entType = "REVOLVEDSURFACE";
        subclassType = "AcDbRevolvedSurface";
        break;
    case DRW::SWEPTSURFACE:
        entType = "SWEPTSURFACE";
        subclassType = "AcDbSweptSurface";
        break;
    case DRW::LOFTEDSURFACE:
        entType = "LOFTEDSURFACE";
        subclassType = "AcDbLoftedSurface";
        break;
    case DRW::NURBSURFACE:
        entType = "NURBSSURFACE";
        subclassType = "AcDbNurbSurface";
        break;
    default: return fail();
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, entType);
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbEntity");
    writer->writeString(100, "AcDbModelerGeometry");
    if (!ent->rawAcisData.empty())
        writeDxfTextChunks(writer.get(), ent->rawAcisData);
    writer->writeInt16(70, ent->modelerFormatVersion);
    writer->writeString(100, "AcDbSurface");
    writer->writeInt16(71, ent->uIsolines);
    writer->writeInt16(72, ent->vIsolines);
    if (subclassType != nullptr)
        writer->writeString(100, subclassType);
    if (ent->eType == DRW::REVOLVEDSURFACE) {
        const auto *revolved = dynamic_cast<const DRW_RevolvedSurface *>(ent);
        if (revolved == nullptr
            || revolved->id >
                   static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())
            || revolved->dxfBinaryData.size() >
                   DRW::kMaxDxfBinaryPayloadBytes
            || !std::isfinite(revolved->axisPoint.x)
            || !std::isfinite(revolved->axisPoint.y)
            || !std::isfinite(revolved->axisPoint.z)
            || !std::isfinite(revolved->axisVector.x)
            || !std::isfinite(revolved->axisVector.y)
            || !std::isfinite(revolved->axisVector.z)
            || !std::isfinite(revolved->revolveAngle)
            || !std::isfinite(revolved->startAngle)
            || !std::isfinite(revolved->draftAngle)
            || !std::isfinite(revolved->draftStartDistance)
            || !std::isfinite(revolved->draftEndDistance)
            || !std::isfinite(revolved->twistAngle)
            || !std::all_of(revolved->transform.begin(), revolved->transform.end(),
                            [](double value) { return std::isfinite(value); })) {
            return fail();
        }
        writer->writeInt32(90, static_cast<std::int32_t>(revolved->id));
        writer->writeInt32(90,
                           static_cast<std::int32_t>(revolved->dxfBinaryData.size()));
        if (!revolved->dxfBinaryData.empty())
            writeDxfBinaryChunks(writer.get(), revolved->dxfBinaryData);
        writer->writeDouble(10, revolved->axisPoint.x);
        writer->writeDouble(20, revolved->axisPoint.y);
        writer->writeDouble(30, revolved->axisPoint.z);
        writer->writeDouble(11, revolved->axisVector.x);
        writer->writeDouble(21, revolved->axisVector.y);
        writer->writeDouble(31, revolved->axisVector.z);
        writer->writeDouble(40, revolved->revolveAngle);
        writer->writeDouble(41, revolved->startAngle);
        for (double value : revolved->transform)
            writer->writeDouble(42, value);
        writer->writeDouble(43, revolved->draftAngle);
        writer->writeDouble(44, revolved->draftStartDistance);
        writer->writeDouble(45, revolved->draftEndDistance);
        writer->writeDouble(46, revolved->twistAngle);
        writer->writeBool(290, revolved->solid);
        writer->writeBool(291, revolved->closeToAxis);
    } else if (ent->eType == DRW::EXTRUDEDSURFACE) {
        const auto *extruded = dynamic_cast<const DRW_ExtrudedSurface *>(ent);
        const auto finiteCoord = [](const DRW_Coord& value) {
            return std::isfinite(value.x) && std::isfinite(value.y)
                && std::isfinite(value.z);
        };
        const auto validPathFlags = [](std::int32_t value) {
            return value >= 0 && value <=
                static_cast<std::int32_t>(std::numeric_limits<std::int16_t>::max());
        };
        if (extruded == nullptr
            || extruded->classId >
                   static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())
            || extruded->dxfBinaryData.size() >
                   DRW::kMaxDxfBinaryPayloadBytes
            || !finiteCoord(extruded->sweepVector)
            || !finiteCoord(extruded->referenceVector)
            || extruded->sweepAlignmentFlags < 0
            || extruded->sweepAlignmentFlags > 3
            || !validPathFlags(extruded->pathFlags)
            || !std::all_of(extruded->extrudedTransform.begin(),
                            extruded->extrudedTransform.end(),
                            [](double value) { return std::isfinite(value); })
            || !std::all_of(extruded->sweepEntityTransform.begin(),
                            extruded->sweepEntityTransform.end(),
                            [](double value) { return std::isfinite(value); })
            || !std::all_of(extruded->pathEntityTransform.begin(),
                            extruded->pathEntityTransform.end(),
                            [](double value) { return std::isfinite(value); })
            || !std::isfinite(extruded->draftAngle)
            || !std::isfinite(extruded->draftStartDistance)
            || !std::isfinite(extruded->draftEndDistance)
            || !std::isfinite(extruded->twistAngle)
            || !std::isfinite(extruded->scaleFactor)
            || !std::isfinite(extruded->alignAngle)) {
            return fail();
        }
        writer->writeInt32(90, static_cast<std::int32_t>(extruded->classId));
        writer->writeInt32(90,
                           static_cast<std::int32_t>(extruded->dxfBinaryData.size()));
        if (!extruded->dxfBinaryData.empty())
            writeDxfBinaryChunks(writer.get(), extruded->dxfBinaryData);
        writer->writeDouble(10, extruded->sweepVector.x);
        writer->writeDouble(20, extruded->sweepVector.y);
        writer->writeDouble(30, extruded->sweepVector.z);
        for (double value : extruded->extrudedTransform)
            writer->writeDouble(40, value);
        writer->writeDouble(42, extruded->draftAngle);
        writer->writeDouble(43, extruded->draftStartDistance);
        writer->writeDouble(44, extruded->draftEndDistance);
        writer->writeDouble(45, extruded->twistAngle);
        writer->writeDouble(48, extruded->scaleFactor);
        writer->writeDouble(49, extruded->alignAngle);
        for (double value : extruded->sweepEntityTransform)
            writer->writeDouble(46, value);
        for (double value : extruded->pathEntityTransform)
            writer->writeDouble(47, value);
        writer->writeBool(290, extruded->solid);
        writer->writeInt16(70, extruded->sweepAlignmentFlags);
        writer->writeInt16(71, extruded->pathFlags);
        writer->writeBool(292, extruded->alignStart);
        writer->writeBool(293, extruded->bank);
        writer->writeBool(294, extruded->basePointSet);
        writer->writeBool(295, extruded->sweepEntityTransformComputed);
        writer->writeBool(296, extruded->pathEntityTransformComputed);
        writer->writeDouble(11, extruded->referenceVector.x);
        writer->writeDouble(21, extruded->referenceVector.y);
        writer->writeDouble(31, extruded->referenceVector.z);
    } else if (ent->eType == DRW::SWEPTSURFACE) {
        const auto *swept = dynamic_cast<const DRW_SweptSurface *>(ent);
        const auto finiteCoord = [](const DRW_Coord& value) {
            return std::isfinite(value.x) && std::isfinite(value.y)
                && std::isfinite(value.z);
        };
        const auto validPathFlags = [](std::int32_t value) {
            return value >= 0 && value <=
                static_cast<std::int32_t>(std::numeric_limits<std::int16_t>::max());
        };
        const auto finiteMatrix = [](const auto& matrix) {
            return std::all_of(matrix.begin(), matrix.end(),
                               [](double value) { return std::isfinite(value); });
        };
        if (swept == nullptr
            || swept->sweepEntityId >
                   static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())
            || swept->pathEntityId >
                   static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())
            || swept->sweepData.size() > DRW::kMaxDxfBinaryPayloadBytes
            || swept->pathData.size() > DRW::kMaxDxfBinaryPayloadBytes
            || !finiteCoord(swept->referenceVector)
            || swept->sweepAlignmentFlags < 0
            || swept->sweepAlignmentFlags > 3
            || !validPathFlags(swept->pathFlags)
            || !finiteMatrix(swept->sweepEntityTransformed)
            || !finiteMatrix(swept->pathEntityTransformed)
            || !finiteMatrix(swept->sweepEntityTransform)
            || !finiteMatrix(swept->pathEntityTransform)
            || !std::isfinite(swept->draftAngle)
            || !std::isfinite(swept->draftStartDistance)
            || !std::isfinite(swept->draftEndDistance)
            || !std::isfinite(swept->twistAngle)
            || !std::isfinite(swept->scaleFactor)
            || !std::isfinite(swept->alignAngle)) {
            return fail();
        }
        writer->writeInt32(90, static_cast<std::int32_t>(swept->sweepEntityId));
        writer->writeInt32(90,
                           static_cast<std::int32_t>(swept->sweepData.size()));
        if (!swept->sweepData.empty())
            writeDxfBinaryChunks(writer.get(), swept->sweepData);
        writer->writeInt32(90, static_cast<std::int32_t>(swept->pathEntityId));
        writer->writeInt32(90,
                           static_cast<std::int32_t>(swept->pathData.size()));
        if (!swept->pathData.empty())
            writeDxfBinaryChunks(writer.get(), swept->pathData);
        for (double value : swept->sweepEntityTransformed)
            writer->writeDouble(40, value);
        for (double value : swept->pathEntityTransformed)
            writer->writeDouble(41, value);
        writer->writeDouble(42, swept->draftAngle);
        writer->writeDouble(43, swept->draftStartDistance);
        writer->writeDouble(44, swept->draftEndDistance);
        writer->writeDouble(45, swept->twistAngle);
        writer->writeDouble(48, swept->scaleFactor);
        writer->writeDouble(49, swept->alignAngle);
        for (double value : swept->sweepEntityTransform)
            writer->writeDouble(46, value);
        for (double value : swept->pathEntityTransform)
            writer->writeDouble(47, value);
        writer->writeBool(290, swept->solid);
        writer->writeInt16(70, swept->sweepAlignmentFlags);
        writer->writeInt16(71, swept->pathFlags);
        writer->writeBool(292, swept->alignStart);
        writer->writeBool(293, swept->bank);
        writer->writeBool(294, swept->basePointSet);
        writer->writeBool(295, swept->sweepEntityTransformComputed);
        writer->writeBool(296, swept->pathEntityTransformComputed);
        writer->writeDouble(11, swept->referenceVector.x);
        writer->writeDouble(21, swept->referenceVector.y);
        writer->writeDouble(31, swept->referenceVector.z);
    } else if (ent->eType == DRW::LOFTEDSURFACE) {
        const auto *lofted = dynamic_cast<const DRW_LoftedSurface *>(ent);
        const auto finiteMatrix = [](const auto& matrix) {
            return std::all_of(matrix.begin(), matrix.end(),
                               [](double value) { return std::isfinite(value); });
        };
        if (lofted == nullptr
            || lofted->numCrossSections < 0
            || lofted->numGuideCurves < 0
            || lofted->numCrossSections >
                   static_cast<std::int32_t>(DRW_LoftedSurface::kMaxReferenceTokenCount)
            || lofted->numGuideCurves >
                   static_cast<std::int32_t>(DRW_LoftedSurface::kMaxReferenceTokenCount)
            // These are DWG handle-stream dependencies. The DXF model retains
            // only the original group-90/group-310 token sequence, so emitting
            // this surface without a verified handle-to-token projection
            // would silently drop or mis-map its source references.
            || lofted->numCrossSections != 0
            || lofted->numGuideCurves != 0
            || !lofted->crossSectionHandles.empty()
            || !lofted->guideCurveHandles.empty()
            || lofted->planeNormalLoftingType < 0
            || lofted->planeNormalLoftingType >
                   std::numeric_limits<std::int16_t>::max()
            || lofted->dxfReferenceData.size() >
                   DRW_LoftedSurface::kMaxReferenceTokenCount
            || lofted->pathCurveHandle != 0u
            || !finiteMatrix(lofted->loftEntityTransform)
            || !std::isfinite(lofted->startDraftAngle)
            || !std::isfinite(lofted->endDraftAngle)
            || !std::isfinite(lofted->startDraftMagnitude)
            || !std::isfinite(lofted->endDraftMagnitude)) {
            return fail();
        }
        std::size_t referenceDataSize = 0;
        for (const DRW_Variant& value : lofted->dxfReferenceData) {
            if (value.code() == 90 && value.type() == DRW_Variant::INTEGER) {
                if (value.i_val() < 0
                    || value.i_val() > static_cast<std::int32_t>(
                           DRW_LoftedSurface::kMaxReferenceTokenCount)) {
                    return fail();
                }
            } else if (value.code() == 310
                       && value.type() == DRW_Variant::BINARY) {
                const auto *bytes = value.binary();
                if (bytes == nullptr
                    || bytes->size() > DRW_LoftedSurface::kMaxReferenceDataSize
                    || referenceDataSize >
                           DRW_LoftedSurface::kMaxReferenceDataSize - bytes->size()) {
                    return fail();
                }
                referenceDataSize += bytes->size();
            } else {
                return fail();
            }
        }
        for (double value : lofted->loftEntityTransform)
            writer->writeDouble(40, value);
        for (const DRW_Variant& value : lofted->dxfReferenceData) {
            if (value.code() == 90)
                writer->writeInt32(90, value.i_val());
            else
                writeDxfBinaryChunks(writer.get(), *value.binary());
        }
        writer->writeInt16(70, lofted->planeNormalLoftingType);
        writer->writeDouble(41, lofted->startDraftAngle);
        writer->writeDouble(42, lofted->endDraftAngle);
        writer->writeDouble(43, lofted->startDraftMagnitude);
        writer->writeDouble(44, lofted->endDraftMagnitude);
        writer->writeBool(290, lofted->arcLengthParameterization);
        writer->writeBool(291, lofted->noTwist);
        writer->writeBool(292, lofted->alignDirection);
        writer->writeBool(293, lofted->simpleSurfaces);
        writer->writeBool(294, lofted->closedSurfaces);
        writer->writeBool(295, lofted->solid);
        writer->writeBool(296, lofted->ruledSurface);
        writer->writeBool(297, lofted->virtualGuide);
    } else if (ent->eType == DRW::NURBSURFACE) {
        const auto *nurbs = dynamic_cast<const DRW_NurbsSurface *>(ent);
        const auto finiteCoord = [](const DRW_Coord& value) {
            return std::isfinite(value.x) && std::isfinite(value.y)
                && std::isfinite(value.z);
        };
        if (nurbs == nullptr
            || nurbs->short170 >
                   static_cast<std::uint16_t>(std::numeric_limits<std::int16_t>::max())
            || !finiteCoord(nurbs->uvec1) || !finiteCoord(nurbs->vvec1)
            || !finiteCoord(nurbs->uvec2) || !finiteCoord(nurbs->vvec2)) {
            return fail();
        }
        if (version >= DRW::AC1027) {
            writer->writeInt16(170, nurbs->short170);
            writer->writeBool(290, nurbs->cvHullDisplay);
            writer->writeDouble(10, nurbs->uvec1.x);
            writer->writeDouble(20, nurbs->uvec1.y);
            writer->writeDouble(30, nurbs->uvec1.z);
            writer->writeDouble(11, nurbs->vvec1.x);
            writer->writeDouble(21, nurbs->vvec1.y);
            writer->writeDouble(31, nurbs->vvec1.z);
            writer->writeDouble(12, nurbs->uvec2.x);
            writer->writeDouble(22, nurbs->uvec2.y);
            writer->writeDouble(32, nurbs->uvec2.z);
            writer->writeDouble(13, nurbs->vvec2.x);
            writer->writeDouble(23, nurbs->vvec2.y);
            writer->writeDouble(33, nurbs->vvec2.z);
        }
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return fail();
    return !writer->hasWriteError();
}

bool dxfRW::writeModelerGeometry(DRW_ModelerGeometry *ent) {
    if (version <= DRW::AC1009) {
        recordOperationDiagnostic(writingBlock ? DRW::OperationPhase::Blocks
                                               : DRW::OperationPhase::Entities,
            DRW::OperationCause::UnsupportedVersion, "unsupported-modeler-target",
            "3DSOLID/REGION/BODY is unavailable in this DXF target", 0, false,
            ent != nullptr ? ent->handle : 0,
            ent != nullptr && ent->handle != DRW::NoHandle);
        return rejectUnsupportedDxfWrite("3DSOLID/REGION/BODY");
    }
    if (!preflightEntity(ent))
        return false;
    if (typeid(*ent) != typeid(DRW_ModelerGeometry)
        || modelerGeometryDxfName(ent->eType) == nullptr)
        return rejectDxfWriteWithReason(
            "3DSOLID/REGION/BODY",
            "runtime type or public entity tag is not exact");
    if ((ent->eType == DRW::REGION || ent->eType == DRW::BODY)
        && !ent->m_hasDwgHistoryHandleField
        && !ent->m_dwgHistoryHandleFieldSpan.m_parseComplete
        && ent->m_dwgHistoryHandleFieldSpan.m_bitSize != 0u)
        return rejectDxfWriteWithReason(
            "3DSOLID/REGION/BODY",
            "unclassified DWG modeler handle tail has no qualified DXF mapping");
    // The DWG modeler frame may carry a separate display wireframe and
    // viewport silhouettes after its ACIS payload. DXF has no qualified
    // mapping for those fields; emitting only SAT/SAB would silently discard
    // source data. Keep this explicit until a source-backed mapping exists.
    if (ent->m_hasWireframe)
        return rejectDxfWriteWithReason(
            "3DSOLID/REGION/BODY",
            "DWG modeler wireframe/silhouette data "
            "has no qualified DXF mapping");
    const bool writeAc1027Shell = version >= DRW::AC1027;
    if (!writeAc1027Shell
        && (ent->m_hasDxfModelerFlag || ent->m_hasDxfModelerUid))
        return rejectUnsupportedDxfWrite("3DSOLID/REGION/BODY");
    if (ent->m_hasDxfModelerUid
        && !isSafeDxfRecordText(ent->m_dxfModelerUid)) {
        m_writeError = true;
        return false;
    }
    const bool writeSatV1 = hasQualifiedSatV1Payload(*ent, version);
    const bool writeAc1021InlineSab21200 =
        (version == DRW::AC1021 || version == DRW::AC1024)
        && hasQualifiedAc1021InlineSab21200Payload(*ent);
    const bool writeAc1024InlineSab700 =
        version == DRW::AC1024
        && hasQualifiedAc1024InlineSab700Payload(*ent);
    const bool writeInlineSabSatV1 = writeAc1021InlineSab21200
        || writeAc1024InlineSab700;
    const bool writeR2013PlusSab = isAcdsDxfVersion(version)
        && hasQualifiedR2013PlusAcdsRecord(
            *ent, m_rawDxfSections, version);
    std::vector<std::uint8_t> convertedInlineSabSat;
    if (writeInlineSabSatV1) {
        try {
            if (!drw_convertSabToSatV1(ent->m_dwgAcisPayload.data(),
                                       ent->m_dwgAcisPayload.size(), version,
                                       convertedInlineSabSat))
                return rejectUnsupportedDxfWrite("3DSOLID/REGION/BODY");
        } catch (...) {
            return rejectUnsupportedDxfWrite("3DSOLID/REGION/BODY");
        }
    }
    // A DWG-associated modeler currently does not decode the R2013+ DXF
    // shell's flag and revision identifier from its source frame.
    // Omitting them can cause consumers to synthesize different values even
    // when the linked SAB bytes are exact. Require an explicit caller-provided
    // shell until that source mapping is qualified.
    if (writeR2013PlusSab
        && (!ent->m_hasDxfModelerFlag || !ent->m_hasDxfModelerUid
            || ent->m_dxfModelerUid.empty()))
        return rejectDxfWriteWithReason(
            "3DSOLID/REGION/BODY", "DWG modeler shell fields are not available");
    DRW_DBG("dxfRW::writeModelerGeometry R2013+ ACDSDATA SAB qualified: ");
    DRW_DBG(writeR2013PlusSab);
    DRW_DBG("\n");
    DRW_DBG("dxfRW::writeModelerGeometry same-version SAT v1 qualified: ");
    DRW_DBG(writeSatV1);
    DRW_DBG("\n");
    DRW_DBG("dxfRW::writeModelerGeometry AC1021 inline SAB 21200 qualified: ");
    DRW_DBG(writeAc1021InlineSab21200);
    DRW_DBG("\n");
    DRW_DBG("dxfRW::writeModelerGeometry AC1024 inline SAB 700 qualified: ");
    DRW_DBG(writeAc1024InlineSab700);
    DRW_DBG(" payload bytes: ");
    DRW_DBG(ent->m_dwgAcisPayload.size());
    DRW_DBG(" modeler version: ");
    DRW_DBG(ent->m_modelerVersion);
    DRW_DBG(" empty: ");
    DRW_DBG(ent->m_isEmpty);
    DRW_DBG(" has modeler data: ");
    DRW_DBG(ent->m_hasModelerData);
    DRW_DBG(" source version: ");
    DRW_DBG(static_cast<int>(ent->m_dwgSourceVersion));
    DRW_DBG(" object size: ");
    DRW_DBG(ent->m_objectSize);
    DRW_DBG(" retained raw frame bytes: ");
    DRW_DBG(ent->m_rawBytes.size());
    DRW_DBG(" ranges: ");
    DRW_DBG(ent->m_payloadRanges.size());
    DRW_DBG(" raw bytes: ");
    DRW_DBG(ent->m_rawBytes.size());
    DRW_DBG(" dxf chunks: ");
    DRW_DBG(ent->m_dxfPayloadChunks.size());
    DRW_DBG(" data-storage record: ");
    DRW_DBG(ent->hasDataStorageRecord);
    DRW_DBG(" unknown bit: ");
    DRW_DBG(ent->m_modelerDataUnknownBit);
    DRW_DBG("\n");
    const bool hasUnqualifiedDwgPayload = !writeSatV1
        && !writeInlineSabSatV1
        && !writeR2013PlusSab
        && (ent->m_bodyBitSize != 0
        || ent->m_objectSize != 0 || ent->m_hasModelerData
        || ent->m_modelerDataUnknownBit || !ent->m_payloadRanges.empty()
        || !ent->m_dwgAcisPayload.empty()
        || ent->hasDataStorageBinaryData() || ent->hasDataStorageRecord
        || !ent->dataStorageData.empty());
    if (hasUnqualifiedDwgPayload
        || (!writeSatV1 && !writeInlineSabSatV1
            && !writeR2013PlusSab
            && !ent->m_rawBytes.empty()
            && (version > DRW::AC1024
                || !hasDxfTextPayloadChunks(ent->m_rawBytes,
                                            ent->m_dxfPayloadChunks)))) {
        recordOperationDiagnostic(writingBlock ? DRW::OperationPhase::Blocks
                                               : DRW::OperationPhase::Entities,
            DRW::OperationCause::ValidationFailure, "unrepresentable-modeler-carrier",
            "modeler payload has no supported representation for this DXF target",
            0, false, ent->handle, ent->handle != DRW::NoHandle);
        return rejectUnsupportedDxfWrite();
    }

    const char *recordName = modelerGeometryDxfName(ent->eType);
    if (recordName == nullptr)
        return rejectUnsupportedDxfWrite();
    const bool writeSolidHistory = ent->eType == DRW::E3DSOLID
        && version >= DRW::AC1021;
    if (ent->m_historyHandle != 0 && !writeSolidHistory)
        return rejectUnsupportedDxfWrite();

    EntityRecordScope scope(*this, ent);
    writer->writeString(0, recordName);
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbModelerGeometry");
    if (writeAc1027Shell) {
        if (ent->m_hasDxfModelerFlag)
            writer->writeBool(290, ent->m_dxfModelerFlag);
        if (ent->m_hasDxfModelerUid)
            writer->writeUtf8String(2, ent->m_dxfModelerUid);
    } else {
        // The inline SAB v2 source is converted to the SAT v1 text carrier;
        // DXF group 70 identifies the emitted carrier version.
        writer->writeInt16(70, writeInlineSabSatV1
            ? 1 : ent->m_modelerVersion);
    }
    if (writeSatV1) {
        if (!writeDxfSatV1Text(writer.get(), ent->m_dwgAcisPayload))
            return failDxfWrite();
    } else if (writeInlineSabSatV1) {
        if (!writeDxfSatV1Text(writer.get(), convertedInlineSabSat))
            return failDxfWrite();
    } else if (!writeR2013PlusSab && !ent->m_rawBytes.empty()) {
        if (!writeDxfSatTextPayloadChunks(writer.get(), ent->m_rawBytes,
                                          ent->m_dxfPayloadChunks, binFile))
            return failDxfWrite();
    }
    // SAT belongs to AcDbModelerGeometry. Only R2007+ 3DSOLID has the
    // following subclass/history pair; REGION and BODY have no such subclass.
    if (writeSolidHistory) {
        writer->writeString(100, "AcDb3dSolid");
        const std::uint32_t sourceHistoryHandle = ent->m_historyHandle;
        const std::uint32_t historyHandle = sourceHistoryHandle == 0u
            ? 0u : (m_referenceResolver
                ? resolveReference(sourceHistoryHandle)
                : remapObjectHandle(sourceHistoryHandle));
        if (sourceHistoryHandle != 0u
            && (historyHandle == 0u || historyHandle == DRW::NoHandle))
            return failDxfWrite();
        writer->writeString(350, toHexStr(historyHandle));
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeBlockRecord(std::string name, int insUnits) {
    return writeBlockRecord(std::move(name), insUnits, {});
}

bool dxfRW::writeBlockRecord(
    std::string name, int insUnits,
    const std::vector<std::uint8_t>& previewData) {
    return writeBlockRecord(std::move(name), insUnits, previewData, {});
}

bool dxfRW::writeBlockRecord(
    std::string name, int insUnits,
    const std::vector<std::uint8_t>& previewData,
    const std::vector<std::uint32_t>& insertHandles) {
    return writeBlockRecord(std::move(name), insUnits, previewData,
                            insertHandles, {});
}

bool dxfRW::writeBlockRecord(
    std::string name, int insUnits,
    const std::vector<std::uint8_t>& previewData,
    const std::vector<std::uint32_t>& insertHandles,
    const std::vector<DRW_Variant*>& extData) {
    if (!preflightDxfWrite())
        return false;
    if (m_dxfFixedPaperContentActive)
        return failDxfWrite();
    if (version <= DRW::AC1009 && !extData.empty()) {
        m_writeError = true;
        return false;
    }
    if (version > DRW::AC1009
        && previewData.size() > DRW::kMaxDxfBinaryPayloadBytes) {
        m_writeError = true;
        return false;
    }
    if (version <= DRW::AC1014 && !insertHandles.empty()) {
        m_writeError = true;
        return false;
    }
    if (insertHandles.size() > DRW::kMaxDxfBlockRecordInsertHandles) {
        m_writeError = true;
        return false;
    }
    std::set<std::uint32_t> uniqueInsertHandles;
    for (const std::uint32_t insertHandle : insertHandles) {
        if (insertHandle == DRW::NoHandle
            || !uniqueInsertHandles.insert(insertHandle).second) {
            m_writeError = true;
            return false;
        }
    }
    if (!preflightDxfXdataAppIds(extData))
        return false;
    if (version > DRW::AC1009) {
        const std::string key = dxfSymbolNameKey(name);
        if (writer == nullptr || key.empty() || blockMap.count(key) != 0) {
            m_writeError = true;
            return false;
        }
        RecordStateScope state(*this);
        PendingDxfBlockRecord record;
        record.name = std::move(name);
        record.insUnits = insUnits;
        record.previewData = previewData;
        try {
            if (!DRW::reserve(record.insertHandles,
                              static_cast<int>(insertHandles.size())))
                return failDxfWrite();
            for (const std::uint32_t sourceHandle : insertHandles) {
                if (sourceHandle == 0u) {
                    record.insertHandles.push_back(0u);
                    continue;
                }
                const std::uint32_t emittedHandle =
                    preallocateEntityHandle(sourceHandle);
                if (emittedHandle == 0u
                    || emittedHandle == DRW::NoHandle
                    || isDxfFixedOutputHandle(emittedHandle))
                    return failDxfWrite();
                record.insertHandles.push_back(emittedHandle);
            }
            record.extData.reserve(extData.size());
            for (const DRW_Variant* value : extData) {
                if (value == nullptr) {
                    m_writeError = true;
                    return false;
                }
                record.extData.push_back(
                    std::make_shared<DRW_Variant>(*value));
            }
        } catch (...) {
            m_writeError = true;
            return false;
        }
        try {
            std::uint32_t blockHandle = 0;
            std::uint32_t endBlockHandle = 0;
            do {
                if (!allocateDxfHandle(record.handle))
                    return false;
                if (!checkedDxfHandleOffset(record.handle, 1, blockHandle)
                    || !checkedDxfHandleOffset(record.handle, 2,
                                                endBlockHandle)) {
                    throw std::overflow_error("DXF block handle range exhausted");
                }
            } while (m_handleAllocator->isUnavailable(blockHandle)
                     || m_handleAllocator->isUnavailable(endBlockHandle));
            // These structural identities belong only to this write attempt.
            // Persisting them as caller reservations makes an allocation
            // failure advance the next same-codec retry's minted-handle set.
            m_handleAllocator->reserveForWrite(blockHandle);  // BLOCK
            m_handleAllocator->reserveForWrite(endBlockHandle);  // ENDBLK
        } catch (...) {
            m_writeError = true;
            return false;
        }

        if (m_collectingBlockRecords) {
            const std::uint32_t recordHandle = record.handle;
            const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
            try {
                if (m_recordStateScopeDepth != 0) {
                    m_dxfWriteMutations.push_back({
                        DxfWriteMutationKind::BlockMapInsert, key, 0, 0,
                        false});
                }
                const auto inserted = blockMap.emplace(key, record.handle);
                if (!inserted.second) {
                    m_dxfWriteMutations.resize(mutationCheckpoint);
                    m_writeError = true;
                    return false;
                }
                m_pendingBlockRecords.push_back(std::move(record));
            } catch (...) {
                blockMap.erase(key);
                if (m_pendingBlockRecords.size() > 0
                    && m_pendingBlockRecords.back().handle == recordHandle)
                    m_pendingBlockRecords.pop_back();
                m_dxfWriteMutations.resize(mutationCheckpoint);
                m_writeError = true;
                return false;
            }
            state.commit();
            return true;
        }
        DxfWriterRecordScope bytes(*writer);
        const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
        try {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::BlockMapInsert, key, 0, 0, false});
            const auto inserted = blockMap.emplace(key, record.handle);
            if (!inserted.second) {
                m_dxfWriteMutations.resize(mutationCheckpoint);
                m_writeError = true;
                return false;
            }
        } catch (...) {
            m_writeError = true;
            return false;
        }
        if (!emitBlockRecord(record) || writer->hasWriteError())
            return false;
        if (!preflightDxfWrite() || !bytes.commit()) {
            m_writeError = true;
            return false;
        }
        state.commit();
        return true;
    }
    return true;
}

bool dxfRW::preflightDxfXdataAppIds(
        const std::vector<DRW_Variant*>& extData) {
    if (!preflightDxfWrite())
        return false;
    if (extData.empty())
        return true;

    try {
        std::vector<std::string> appIds;
        if (!validateDxfXdataGroups(
                extData, [](DRW_Variant* value) { return value; }, &appIds)) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "xdata-group-structure",
                "XDATA must have unique APPID groups and balanced controls");
            m_writeError = true;
            return false;
        }
        if (!insertDxfXdataAppIdsAtomically(m_requiredDxfXdataAppIds, appIds)) {
            m_writeError = true;
            return false;
        }
    } catch (...) {
        m_writeError = true;
        return false;
    }
    return true;
}

bool dxfRW::validateDxfXdataAppIdRegistrations() {
    for (const std::string& appId : m_requiredDxfXdataAppIds) {
        if (m_registeredDxfXdataAppIds.count(appId) != 0)
            continue;
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "xdata-appid-unregistered",
            "XDATA references an APPID not emitted in the APPID table");
        m_writeError = true;
        return false;
    }
    return true;
}

bool dxfRW::emitBlockRecord(const PendingDxfBlockRecord& record) {
    if (!preflightDxfWrite() || version <= DRW::AC1009 || record.handle == 0
        || record.name.empty()) {
        m_writeError = true;
        return false;
    }
    writer->writeString(0, "BLOCK_RECORD");
    writer->writeString(5, toHexStr(record.handle));
    if (!writeSourceBlockRecordExtensionDictionary(record.handle))
        return false;
    if (version > DRW::AC1014)
        writer->writeString(330, "1");
    writer->writeString(100, "AcDbSymbolTableRecord");
    writer->writeString(100, "AcDbBlockTableRecord");
    writer->writeUtf8String(2, record.name);
    if (version >= DRW::AC1015
        && !writeSourceBlockRecordLayoutLink(record.handle))
        return false;
    if (version > DRW::AC1018) {
        writer->writeInt16(70, record.insUnits);
        writer->writeInt16(280, 1);
        writer->writeInt16(281, 0);
    }
    if (!record.previewData.empty())
        writeDxfBinaryChunks(writer.get(), record.previewData);
    if (version > DRW::AC1014 && !record.insertHandles.empty()) {
        writer->writeString(102, "{BLKREFS");
        for (const std::uint32_t insertHandle : record.insertHandles)
            writer->writeString(331, toHexStr(insertHandle));
        writer->writeString(102, "}");
    }
    if (!record.extData.empty() && !writeExtData(record.extData))
        return false;
    const std::string key = dxfSymbolNameKey(record.name);
    std::uint32_t sourceHandle = 0u;
    for (const auto& source : m_sourceBlockRecordNamesByHandle) {
        if (source.second != key)
            continue;
        if (sourceHandle != 0u && sourceHandle != source.first)
            return failDxfWrite();
        sourceHandle = source.first;
    }
    if (sourceHandle != 0u) {
        const auto planned = m_sourceBlockRecordHandles.find(sourceHandle);
        if (planned == m_sourceBlockRecordHandles.end()
            || planned->second != record.handle
            || !bindDxfWriteSourceTableHandle(
                sourceHandle, record.handle))
            return failDxfWrite();
    }
    return !writer->hasWriteError();
}

bool dxfRW::completeCurrentDxfBlockBody() {
    if (m_currentDxfBlockName.empty()) {
        m_writeError = true;
        return false;
    }
    const std::string key = dxfSymbolNameKey(m_currentDxfBlockName);
    const std::string name = m_currentDxfBlockName;
    m_currentDxfBlockName.clear();
    if (!m_requireResolvedBlockOwners || version <= DRW::AC1009
        || !m_dxfBlockSectionActive)
        return true;
    if (key.empty() || blockMap.count(key) == 0) {
        m_writeError = true;
        return false;
    }
    return recordEmittedDxfBlockBody(name);
}

bool dxfRW::writeBlockEnd(const DRW_Block *footer) {
    if (m_dxfFixedPaperContentActive)
        return failDxfWrite();
    return writeBlockEndWithHandle(footer, 0);
}

bool dxfRW::writeBlockEndCommonFields(const DRW_Block& end) {
    const auto resolveReference = [this](std::uint32_t source,
                                         std::uint32_t& emitted) {
        emitted = m_referenceResolver
            ? this->resolveReference(source) : remapObjectHandle(source);
        return emitted != 0u && emitted != DRW::NoHandle;
    };
    std::uint32_t emittedMaterial = 0u;
    std::uint32_t emittedVisualStyle = 0u;
    std::uint32_t emittedPlotStyle = 0u;
    if (version > DRW::AC1018
        && end.material != DRW::MaterialByLayer
        && !resolveReference(end.material, emittedMaterial))
        return false;
    if (version > DRW::AC1018 && end.fullVisualStyleHandle != 0u
        && !resolveReference(end.fullVisualStyleHandle, emittedVisualStyle))
        return false;
    if (version > DRW::AC1018 && end.plotStyle != DRW::DefaultPlotStyle
        && !resolveReference(static_cast<std::uint32_t>(end.plotStyle),
                             emittedPlotStyle))
        return false;

    if (version > DRW::AC1009) {
        if (!writeEntityReferenceGroups(&end))
            return false;
        if (version >= DRW::AC1014 && !writeAppData(end.appData))
            return false;
        writer->writeString(100, "AcDbEntity");
    }
    if (end.space == DRW::PaperSpace)
        writer->writeInt16(67, DRW::PaperSpace);
    if (version > DRW::AC1009)
        writer->writeUtf8String(8, end.layer);
    else
        writer->writeUtf8Caps(8, end.layer);
    if (version > DRW::AC1009)
        writer->writeUtf8String(6, end.lineType);
    else
        writer->writeUtf8Caps(6, end.lineType);
    writer->writeInt16(62, end.color);
    if (version > DRW::AC1015 && end.color24 >= 0)
        writer->writeInt32(420, end.color24);
    if (version > DRW::AC1015 && !end.colorName.empty())
        writer->writeUtf8String(430, end.colorName);
    if (version > DRW::AC1009 && end.ltypeScale != 1.0)
        writer->writeDouble(48, end.ltypeScale);
    if (version > DRW::AC1009 && !end.visible)
        writer->writeInt16(60, 1);
    if (version > DRW::AC1018
        && end.shadow != DRW::CastAndReceieveShadows) {
        writer->writeInt16(284, static_cast<int>(end.shadow));
    }
    if (version > DRW::AC1018 && end.material != DRW::MaterialByLayer) {
        writer->writeUtf8String(347, toHexStr(emittedMaterial));
    }
    if (version > DRW::AC1018 && end.fullVisualStyleHandle != 0) {
        writer->writeUtf8String(348, toHexStr(emittedVisualStyle));
    }
    if (version > DRW::AC1014)
        writer->writeInt16(370, DRW_LW_Conv::lineWidth2dxfInt(end.lWeight));
    if (version > DRW::AC1018 && end.plotStyle != DRW::DefaultPlotStyle) {
        writer->writeUtf8String(390, toHexStr(emittedPlotStyle));
    }
    if (version > DRW::AC1015 && end.transparency != DRW::Opaque) {
        std::uint32_t dxfTransparency = 0;
        if (!DRW_Transparency::toDxfGroup440(end.transparency,
                                              dxfTransparency))
            return failDxfWrite();
        if (dxfTransparency != 0u)
            writer->writeInt32(440, static_cast<std::int32_t>(dxfTransparency));
    }
    if (version > DRW::AC1009)
        writer->writeString(100, "AcDbBlockEnd");
    if (!end.extData.empty() && !writeExtData(end.extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeBlockEndWithHandle(const DRW_Block *footer,
                                    std::uint32_t emittedHandle) {
    if (!preflightDxfWrite() || !writingBlock
        || (footer != nullptr
            && (!footer->getIsEnd() || !preflightEntity(footer)))) {
        m_writeError = true;
        return false;
    }

    RecordStateScope state(*this);
    DxfWriterRecordScope record(*writer);
    DRW_Block defaultFooter;
    defaultFooter.setIsEnd(true);
    const DRW_Block& end = footer != nullptr ? *footer : defaultFooter;

    if (version > DRW::AC1009) {
        if (emittedHandle == 0
            && !checkedDxfHandleOffset(currHandle, 2, emittedHandle)) {
            m_writeError = true;
            return false;
        }
        if (emittedHandle == 0) {
            m_writeError = true;
            return false;
        }
    }
    if (version > DRW::AC1009
        && !bindSourceBlockEndHandle(footer, emittedHandle))
        return false;
    if (!validateSourceBlockEndOwner(footer, currHandle))
        return false;

    writer->writeString(0, "ENDBLK");
    if (version > DRW::AC1009) {
        writer->writeString(5, toHexStr(emittedHandle));
        if (version > DRW::AC1014)
            writer->writeString(330, toHexStr(currHandle));
    }
    if (!writeBlockEndCommonFields(end)) {
        m_writeError = true;
        return false;
    }

    if (writer->hasWriteError() || !completeCurrentDxfBlockBody()) {
        m_writeError = true;
        return false;
    }
    writingBlock = false;
    if (!record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeBlock(DRW_Block *bk){
    if (!preflightEntity(bk) || m_collectingBlockRecords || m_dxfFixedPaperContentActive) {
        m_writeError = true;
        return false;
    }
    if (bk->xrefUnloaded
        && (version <= DRW::AC1014 || (bk->flags & 4) == 0)) {
        m_writeError = true;
        return false;
    }

    const auto emittedBlockReference = [this](std::uint32_t source) {
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    std::uint32_t emittedMaterial = 0u;
    std::uint32_t emittedVisualStyle = 0u;
    if (version > DRW::AC1018 && bk->material != DRW::MaterialByLayer) {
        emittedMaterial = emittedBlockReference(bk->material);
        if (emittedMaterial == 0u || emittedMaterial == DRW::NoHandle)
            return failDxfWrite();
    }
    if (version > DRW::AC1018 && bk->fullVisualStyleHandle != 0u) {
        emittedVisualStyle = emittedBlockReference(
            bk->fullVisualStyleHandle);
        if (emittedVisualStyle == 0u
            || emittedVisualStyle == DRW::NoHandle)
            return failDxfWrite();
    }

    if (writingBlock && !writeBlockEnd(nullptr))
        return false;
    const bool wasWritingBlock = writingBlock;
    const std::uint32_t previousHandle = currHandle;

    std::uint32_t blockRecordHandle = 0;
    std::uint32_t blockHandle = 0;
    if (version > DRW::AC1009) {
        const auto blockRecord = blockMap.find(dxfSymbolNameKey(bk->name));
        if (blockRecord == blockMap.end()) {
            m_writeError = true;
            return false;
        }
        blockRecordHandle = static_cast<std::uint32_t>(blockRecord->second);
        if (!checkedDxfHandleOffset(blockRecordHandle, 1, blockHandle)) {
            m_writeError = true;
            return false;
        }
    }
    RecordStateScope state(*this, bk);
    DxfWriterRecordScope record(*writer);
    if (version > DRW::AC1009
        && !bindSourceBlockBeginHandle(bk, blockHandle)) {
        return false;
    }
    writingBlock = true;
    writer->writeString(0, "BLOCK");
    if (version > DRW::AC1009) {
        currHandle = blockRecordHandle;
        writer->writeString(5, toHexStr(blockHandle));
        if (version > DRW::AC1014) {
            writer->writeString(330, toHexStr(currHandle));
        }
        if (!writeEntityReferenceGroups(bk)) {
            writingBlock = wasWritingBlock;
            currHandle = previousHandle;
            return false;
        }
        if (version >= DRW::AC1014 && !writeAppData(bk->appData)) {
            writingBlock = wasWritingBlock;
            currHandle = previousHandle;
            return false;
        }
        writer->writeString(100, "AcDbEntity");
    }
    if (version > DRW::AC1009)
        writer->writeUtf8String(8, bk->layer);
    else
        writer->writeUtf8Caps(8, bk->layer);
    if (version > DRW::AC1009)
        writer->writeUtf8String(6, bk->lineType);
    else
        writer->writeUtf8Caps(6, bk->lineType);
    writer->writeInt16(62, bk->color);
    if (version > DRW::AC1015 && bk->color24 >= 0) {
        writer->writeInt32(420, bk->color24);
    }
    if (version > DRW::AC1015 && !bk->colorName.empty())
        writer->writeUtf8String(430, bk->colorName);
    if (version > DRW::AC1009 && bk->ltypeScale != 1.0)
        writer->writeDouble(48, bk->ltypeScale);
    if (version > DRW::AC1009 && !bk->visible)
        writer->writeInt16(60, 1);
    if (version > DRW::AC1018
        && bk->shadow != DRW::CastAndReceieveShadows) {
        writer->writeInt16(284, static_cast<int>(bk->shadow));
    }
    if (version > DRW::AC1018 && bk->material != DRW::MaterialByLayer)
        writer->writeUtf8String(347, toHexStr(emittedMaterial));
    if (version > DRW::AC1018 && bk->fullVisualStyleHandle != 0)
        writer->writeUtf8String(348, toHexStr(emittedVisualStyle));
    if (version > DRW::AC1014)
        writer->writeInt16(370,
                           DRW_LW_Conv::lineWidth2dxfInt(bk->lWeight));
    if (version > DRW::AC1015 && bk->transparency != DRW::Opaque) {
        std::uint32_t dxfTransparency = 0;
        if (!DRW_Transparency::toDxfGroup440(bk->transparency,
                                              dxfTransparency))
            return failDxfWrite();
        if (dxfTransparency != 0u)
            writer->writeInt32(440, static_cast<std::int32_t>(dxfTransparency));
    }
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbBlockBegin");
        writer->writeUtf8String(2, bk->name);
    } else
        writer->writeUtf8Caps(2, bk->name);
    writer->writeInt16(70, bk->flags);
    if (version > DRW::AC1014 && bk->xrefUnloaded)
        writer->writeInt16(71, 1);
    writer->writeDouble(10, bk->basePoint.x);
    writer->writeDouble(20, bk->basePoint.y);
    if (bk->basePoint.z != 0.0) {
        writer->writeDouble(30, bk->basePoint.z);
    }
    if (version > DRW::AC1009)
        writer->writeUtf8String(3, bk->name);
    else
        writer->writeUtf8Caps(3, bk->name);
    writer->writeUtf8String(1, bk->xrefPath);
    if (bk->hasDescription || !bk->description.empty()) {
        if (version > DRW::AC1009)
            writer->writeUtf8String(4, bk->description);
        else
            writer->writeUtf8Caps(4, bk->description);
    }
    if (!bk->extData.empty() && !writeExtData(bk->extData)) {
        writingBlock = wasWritingBlock;
        currHandle = previousHandle;
        return false;
    }

    if (writer->hasWriteError()) {
        writingBlock = wasWritingBlock;
        currHandle = previousHandle;
        m_writeError = true;
        return false;
    }
    m_currentDxfBlockName = bk->name;
    if (!record.commit()) {
        writingBlock = wasWritingBlock;
        currHandle = previousHandle;
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeTables() {
    return writeTables(nullptr);
}

bool dxfRW::writeTables(const char** outputStage) {
    const auto setOutputStage = [outputStage](const char* stage) {
        if (outputStage != nullptr)
            *outputStage = stage;
    };
    setOutputStage("TABLES preflight");
    if (!preflightDxfWrite()) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this);
    DxfWriterRecordScope record(*writer);
    DxfTableRowCounterScope tableRows(m_dxfTableRowCount,
                                      m_dxfTableRowCountActive);
    const auto hasWriteFailure = [this]() {
        return m_writeError || writer == nullptr || writer->hasWriteError();
    };
    const auto writeCapacityPlaceholder = [this](std::streampos& offset) {
        if (writer == nullptr
            || !writeDxfNonnegativeGroup70Placeholder(*writer, offset)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    const auto patchCapacity = [this, &tableRows](std::streampos offset) {
        if (writer == nullptr
            || !backpatchDxfNonnegativeGroup70(
                *writer, offset, tableRows.value(), binFile,
                binFile && version <= DRW::AC1009)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    const auto writeEndTable = [&]() {
        writer->writeString(0, "ENDTAB");
        return !hasWriteFailure();
    };

    setOutputStage("VPORT table");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "VPORT");
    if (version > DRW::AC1009) {
        writer->writeString(5, "8");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
    }
    std::streampos vportCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(vportCountOffset))
        return false;
/*** VPORT ***/
    if (hasWriteFailure())
        return false;
    dimstyleStd =false;
    iface->writeVports();
    if (hasWriteFailure())
        return false;
    if (!dimstyleStd) {
        DRW_Vport portact;
        portact.name = "*ACTIVE";
        if (!writeVport(&portact))
            return false;
    }
    if (hasWriteFailure() || !patchCapacity(vportCountOffset))
        return false;
    if (!writeEndTable())
        return false;
/*** LTYPE ***/
    setOutputStage("LTYPE table");
    std::map<std::string, const DRW_LType*> mandatoryLinetypes;
    const auto mandatoryHandle = [](const std::string& name) {
        const std::string key = dxfSymbolNameKey(name);
        if (key == "BYBLOCK")
            return 0x14u;
        if (key == "BYLAYER")
            return 0x15u;
        if (key == "CONTINUOUS")
            return 0x16u;
        return 0u;
    };
    for (const DRW_LType& lineType : m_canonicalLineTypeMetadata) {
        const std::uint32_t fixedHandle = mandatoryHandle(lineType.name);
        if (fixedHandle == 0)
            continue;
        if (lineType.flags < 0 || (lineType.flags & ~0x70) != 0
            || ((lineType.flags & 0x20) != 0 && (lineType.flags & 0x10) == 0))
            return failDxfWrite();
        if (lineType.size != 0 || lineType.length != 0.0 || lineType.alignment != 'A'
            || !lineType.path.empty() || !lineType.segments.empty() || !lineType.shapeHandles.empty())
            return failDxfWrite();
        const std::string key = dxfSymbolNameKey(lineType.name);
        if (!mandatoryLinetypes.emplace(key, &lineType).second
            || (lineType.handle != 0
                && !bindSourceEntityHandle(lineType.handle, fixedHandle))) {
            m_writeError = true;
            return false;
        }
    }
    const auto writeMandatoryMetadata = [this, &mandatoryLinetypes](
        const char* name) {
        const auto found = mandatoryLinetypes.find(name);
        if (found == mandatoryLinetypes.end())
            return true;
        return writeTableEntryAppData(*found->second);
    };
    const auto writeMandatoryExtData = [this, &mandatoryLinetypes](
        const char* name) {
        const auto found = mandatoryLinetypes.find(name);
        return found == mandatoryLinetypes.end()
            || found->second->extData.empty()
            || writeExtData(found->second->extData);
    };
    const auto mandatoryFlags = [&mandatoryLinetypes](const char* name) {
        const auto found = mandatoryLinetypes.find(name);
        return found == mandatoryLinetypes.end()
            ? 0 : found->second->flags & ~0x40;
    };
    const auto writeMandatoryDescription = [this, &mandatoryLinetypes](
        const char* name, const char* fallback) {
        const auto found = mandatoryLinetypes.find(name);
        return writer->writeUtf8String(3,
            found != mandatoryLinetypes.end()
                ? std::string_view(found->second->desc) : std::string_view(fallback));
    };
    writer->writeString(0, "TABLE");
    writer->writeString(2, "LTYPE");
    if (version > DRW::AC1009) {
        writer->writeString(5, "5");
        if (version >= DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
    }
    std::streampos lineTypeCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(lineTypeCountOffset))
        return false;
//Mandatory linetypes
    writer->writeString(0, "LTYPE");
    if (version > DRW::AC1009) {
        writer->writeString(5, "14");
    }
    if (!writeMandatoryMetadata("BYBLOCK"))
        return false;
    if (version > DRW::AC1009) {
        if (version >= DRW::AC1014) {
            writer->writeString(330, "5");
        }
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbLinetypeTableRecord");
        writer->writeString(2, "ByBlock");
    } else
        writer->writeString(2, "BYBLOCK");
    writer->writeInt16(70, mandatoryFlags("BYBLOCK"));
    if (!writeMandatoryDescription("BYBLOCK", "")) return false;
    writer->writeInt16(72, 65);
    writer->writeInt16(73, 0);
    writer->writeDouble(40, 0.0);
    if (!writeMandatoryExtData("BYBLOCK"))
        return false;
    if (!recordDxfTableRow())
        return false;

    writer->writeString(0, "LTYPE");
    if (version > DRW::AC1009) {
        writer->writeString(5, "15");
    }
    if (!writeMandatoryMetadata("BYLAYER"))
        return false;
    if (version > DRW::AC1009) {
        if (version >= DRW::AC1014) {
            writer->writeString(330, "5");
}
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbLinetypeTableRecord");
        writer->writeString(2, "ByLayer");
    } else
        writer->writeString(2, "BYLAYER");
    writer->writeInt16(70, mandatoryFlags("BYLAYER"));
    if (!writeMandatoryDescription("BYLAYER", "")) return false;
    writer->writeInt16(72, 65);
    writer->writeInt16(73, 0);
    writer->writeDouble(40, 0.0);
    if (!writeMandatoryExtData("BYLAYER"))
        return false;
    if (!recordDxfTableRow())
        return false;

    writer->writeString(0, "LTYPE");
    if (version > DRW::AC1009) {
        writer->writeString(5, "16");
    }
    if (!writeMandatoryMetadata("CONTINUOUS"))
        return false;
    if (version > DRW::AC1009) {
        if (version >= DRW::AC1014) {
            writer->writeString(330, "5");
        }
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbLinetypeTableRecord");
        writer->writeString(2, "Continuous");
    } else {
        writer->writeString(2, "CONTINUOUS");
    }
    writer->writeInt16(70, mandatoryFlags("CONTINUOUS"));
    if (!writeMandatoryDescription("CONTINUOUS", "Solid line")) return false;
    writer->writeInt16(72, 65);
    writer->writeInt16(73, 0);
    writer->writeDouble(40, 0.0);
    if (!writeMandatoryExtData("CONTINUOUS"))
        return false;
    if (!recordDxfTableRow())
        return false;
//Application linetypes
    if (hasWriteFailure())
        return false;
    iface->writeLTypes();
    if (hasWriteFailure() || !patchCapacity(lineTypeCountOffset))
        return false;
    if (!writeEndTable())
        return false;
/*** LAYER ***/
    setOutputStage("LAYER table");
    std::uint32_t sourceLayerControlHandle = 0u;
    std::uint32_t sourceLayerControlDictionary = 0u;
    auto* layerControlHandler =
        dynamic_cast<DRW_DxfLayerTableControlHandler*>(iface);
    const bool writeLayerControlExtension = layerControlHandler != nullptr
        && layerControlHandler->wantsDxfLayerTableControl();
    if (writeLayerControlExtension) {
        if (!layerControlHandler->getDxfLayerTableControl(
                sourceLayerControlHandle, sourceLayerControlDictionary)
            || sourceLayerControlHandle == 0u
            || sourceLayerControlHandle == DRW::NoHandle
            || sourceLayerControlDictionary == 0u
            || sourceLayerControlDictionary == DRW::NoHandle
            || version <= DRW::AC1009
            || !bindSourceEntityHandle(sourceLayerControlHandle, 2u)) {
            m_writeError = true;
            return false;
        }
    }
    writer->writeString(0, "TABLE");
    writer->writeString(2, "LAYER");
    if (version > DRW::AC1009) {
        writer->writeString(5, "2");
        if (writeLayerControlExtension) {
            const std::uint32_t emittedDictionary = m_referenceResolver
                ? resolveReference(sourceLayerControlDictionary)
                : remapObjectHandle(sourceLayerControlDictionary);
            if (emittedDictionary == 0u
                || emittedDictionary == DRW::NoHandle) {
                m_writeError = true;
                return false;
            }
            writer->writeString(102, "{ACAD_XDICTIONARY");
            writer->writeString(360, toHexStr(emittedDictionary));
            writer->writeString(102, "}");
        }
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
    }
    std::streampos layerCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(layerCountOffset))
        return false;
    if (hasWriteFailure())
        return false;
    wlayer0 = false;
    iface->writeLayers();
    if (hasWriteFailure())
        return false;
    if (!wlayer0) {
        DRW_Layer lay0;
        lay0.name = "0";
        if (!writeLayer(&lay0))
            return false;
    }
    if (hasWriteFailure() || !patchCapacity(layerCountOffset))
        return false;
    if (!writeEndTable())
        return false;
/*** STYLE ***/
    setOutputStage("STYLE table");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "STYLE");
    if (version > DRW::AC1009) {
        writer->writeString(5, "3");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
}
        writer->writeString(100, "AcDbSymbolTable");
}
    std::streampos styleCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(styleCountOffset))
        return false;
    if (hasWriteFailure())
        return false;
    dimstyleStd =false;
    iface->writeTextstyles();
    if (hasWriteFailure())
        return false;
    if (!dimstyleStd) {
        DRW_Textstyle tsty;
        tsty.name = "Standard";
        if (!writeTextstyle(&tsty))
            return false;
    }
    if (hasWriteFailure() || !patchCapacity(styleCountOffset))
        return false;
    if (!writeEndTable())
        return false;
    for (const auto& reference : m_pendingLTypeStyleReferences) {
        const auto actual = m_writtenDxfSourceTableHandles.find(reference.first);
        if (m_sourceTextStyleNamesByHandle.count(reference.first) != 1u
            || actual == m_writtenDxfSourceTableHandles.end()
            || actual->second != reference.second
            || m_writtenDxfTableSourceHandles.count(reference.second) != 1u
            || m_writtenDxfTableSourceHandles.at(reference.second) != reference.first)
            return failDxfWrite();
    }

    setOutputStage("VIEW table");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "VIEW");
    if (version > DRW::AC1009) {
        writer->writeString(5, "6");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
}
        writer->writeString(100, "AcDbSymbolTable");
    }
    std::streampos viewCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(viewCountOffset))
        return false;
    if (hasWriteFailure())
        return false;
    iface->writeViews();
    if (hasWriteFailure() || !patchCapacity(viewCountOffset))
        return false;
    if (!writeEndTable())
        return false;

    setOutputStage("UCS table");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "UCS");
    if (version > DRW::AC1009) {
        writer->writeString(5, "7");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
    }
    std::streampos ucsCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(ucsCountOffset))
        return false;
    if (hasWriteFailure())
        return false;
    iface->writeUCSs();
    if (hasWriteFailure() || !patchCapacity(ucsCountOffset))
        return false;
    if (!writeEndTable())
        return false;

    setOutputStage("APPID table");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "APPID");
    if (version > DRW::AC1009) {
        writer->writeString(5, "9");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
        }
    std::streampos appIdCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(appIdCountOffset))
        return false;
    writer->writeString(0, "APPID");
    if (version > DRW::AC1009) {
        writer->writeString(5, "12");
        if (version > DRW::AC1014) {
            writer->writeString(330, "9");
    }
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbRegAppTableRecord");
    }
    writer->writeString(2, "ACAD");
    std::streampos canonicalAppIdFlagOffset;
    if (!writeDxfNonnegativeGroup70Placeholder(*writer, canonicalAppIdFlagOffset))
        return failDxfWrite();
    if (!recordDxfTableRow())
        return false;
    m_registeredDxfXdataAppIds.insert("ACAD");
    if (hasWriteFailure())
        return false;
    DxfCanonicalAppIdFlagSink canonicalAppIdFlags{this, false, 0};
    {
        PointerRestoreScope<DxfCanonicalAppIdFlagSink> scope(
            activeDxfCanonicalAppIdFlagSink, &canonicalAppIdFlags);
        iface->writeAppId();
    }
    if (!hasWriteFailure()
        && !backpatchDxfNonnegativeGroup70(*writer, canonicalAppIdFlagOffset,
            static_cast<std::size_t>(canonicalAppIdFlags.flags), binFile,
            binFile && version <= DRW::AC1009))
        return failDxfWrite();
    if (hasWriteFailure() || !validateDxfXdataAppIdRegistrations()
        || !patchCapacity(appIdCountOffset))
        return false;
    if (!writeEndTable())
        return false;

    setOutputStage("DIMSTYLE table");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "DIMSTYLE");
    if (version > DRW::AC1009) {
        writer->writeString(5, "A");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
        }
    std::streampos dimStyleCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(dimStyleCountOffset))
        return false;
    if (version > DRW::AC1014) {
        writer->writeString(100, "AcDbDimStyleTable");
        if (version != DRW::AC1024)
            writer->writeInt16(71, 1); // legacy table-definition marker
        }
    if (hasWriteFailure())
        return false;
    dimstyleStd =false;
    if (version == DRW::AC1024) {
        std::vector<std::uint32_t> dimstyleHandles;
        std::string stagedDimstyleRows;
        {
            DxfWriterStreamCaptureScope rowCapture(*writer);
            if (!rowCapture.valid()) {
                m_writeError = true;
                return false;
            }
            DxfDimstyleHeaderHandleSink sink{
                this, &dimstyleHandles, activeDxfDimstyleHeaderHandleSink};
            PointerRestoreScope<DxfDimstyleHeaderHandleSink> handleSink(
                activeDxfDimstyleHeaderHandleSink, &sink);
            iface->writeDimstyles();
            if (hasWriteFailure())
                return false;
            if (!dimstyleStd) {
                DRW_Dimstyle dsty;
                dsty.name = "Standard";
                if (!writeDimstyle(&dsty))
                    return false;
            }
            if (hasWriteFailure()
                || dimstyleHandles.size() != tableRows.value()
                || dimstyleHandles.size()
                    > static_cast<std::size_t>(
                        std::numeric_limits<std::int16_t>::max())) {
                m_writeError = true;
                return false;
            }
            stagedDimstyleRows = rowCapture.bytes();
        }
        writer->writeInt16(71, static_cast<int>(dimstyleHandles.size()));
        for (std::uint32_t handle : dimstyleHandles)
            writer->writeString(340, toHexStr(handle));
        if (hasWriteFailure()
            || !appendDxfWriterBytes(*writer, stagedDimstyleRows)) {
            m_writeError = true;
            return false;
        }
    } else {
        iface->writeDimstyles();
        if (hasWriteFailure())
            return false;
        if (!dimstyleStd) {
            DRW_Dimstyle dsty;
            dsty.name = "Standard";
            if (!writeDimstyle(&dsty))
                return false;
        }
    }
    if (hasWriteFailure() || !patchCapacity(dimStyleCountOffset))
        return false;
    if (!writeEndTable())
        return false;

    setOutputStage("BLOCK_RECORD table");
    if (version > DRW::AC1009) {
        writer->writeString(0, "TABLE");
        writer->writeString(2, "BLOCK_RECORD");
        writer->writeString(5, "1");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
        writer->writeInt16(
            70, static_cast<int>(2 + m_pendingBlockRecords.size()));
        writer->writeString(0, "BLOCK_RECORD");
        writer->writeString(5, "1F");
        if (!writeSourceBlockRecordExtensionDictionary(
                DRW::DxfModelSpaceBlockRecordHandle))
            return false;
        if (version > DRW::AC1014) {
            writer->writeString(330, "1");
        }
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbBlockTableRecord");
        writer->writeString(2, "*Model_Space");
        if (version >= DRW::AC1015
            && !writeSourceBlockRecordLayoutLink(
                DRW::DxfModelSpaceBlockRecordHandle))
            return false;
        if (version > DRW::AC1018) {
            //    writer->writeInt16(340, 22);
            writer->writeInt16(70, 0);
            writer->writeInt16(280, 1);
            writer->writeInt16(281, 0);
        }
        writer->writeString(0, "BLOCK_RECORD");
        writer->writeString(5, "1E");
        if (!writeSourceBlockRecordExtensionDictionary(
                DRW::DxfPaperSpaceBlockRecordHandle))
            return false;
        if (version > DRW::AC1014) {
            writer->writeString(330, "1");
        }
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbBlockTableRecord");
        writer->writeString(2, "*Paper_Space");
        if (version >= DRW::AC1015
            && !writeSourceBlockRecordLayoutLink(
                DRW::DxfPaperSpaceBlockRecordHandle))
            return false;
        if (version > DRW::AC1018) {
            //    writer->writeInt16(340, 22);
            writer->writeInt16(70, 0);
            writer->writeInt16(280, 1);
            writer->writeInt16(281, 0);
        }
    }
    if (hasWriteFailure())
        return false;
    for (const PendingDxfBlockRecord& record : m_pendingBlockRecords) {
        if (!emitBlockRecord(record))
            return false;
    }
    if (version > DRW::AC1009) {
        writer->writeString(0, "ENDTAB");
    } else {
        // R12 has no BLOCK_RECORD table or record handles. Preserve the
        // historical callback order without unnecessary pre-collection.
        iface->writeBlockRecords();
        if (hasWriteFailure())
            return false;
    }
    if (hasWriteFailure() || !commitDxfWriteSection(record, [this](std::string_view bytes) {
            return inspectDxfWriteSection(m_dxfTablesWriteInspector, bytes);
        })) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeBlocks() {
    if (!preflightDxfWrite())
        return false;
    RecordStateScope state(*this);
    DxfWriterRecordScope record(*writer);
    const bool trackPictureBodies = m_requireResolvedBlockOwners
        && version > DRW::AC1009;
    if (trackPictureBodies
        && (m_dxfBlockSectionActive || m_dxfBlockSectionComplete
            || !m_currentDxfBlockName.empty()
            || !m_emittedDxfBlockBodyNames.empty()
            || !m_pendingDxfDimensionPictureBlocks.empty()
            || !m_pendingDxfInsertBodyTargets.empty())) {
        m_writeError = true;
        return false;
    }
    m_dxfBlockSectionActive = trackPictureBodies;
    m_dxfBlockSectionComplete = false;
    writer->writeString(0, "BLOCK");
    if (version > DRW::AC1009) {
        if (m_fixedModelSpaceBlockBegin != nullptr
            && !bindSourceBlockBeginHandle(
                m_fixedModelSpaceBlockBegin.get(),
                DRW::DxfModelSpaceBlockRecordHandle + 1u))
            return false;
        writer->writeString(5, "20");
        if (version > DRW::AC1014) {
            writer->writeString(330, "1F");
        }
        if (m_fixedModelSpaceBlockBegin != nullptr
            && (!writeEntityReferenceGroups(
                    m_fixedModelSpaceBlockBegin.get())
                || (version >= DRW::AC1014
                    && !writeAppData(
                        m_fixedModelSpaceBlockBegin->appData)))) {
            m_writeError = true;
            return false;
        }
        writer->writeString(100, "AcDbEntity");
    }
    writer->writeString(8, "0");
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbBlockBegin");
        writer->writeString(2, "*Model_Space");
    } else
        writer->writeString(2, "$MODEL_SPACE");
    writer->writeInt16(70, 0);
    writer->writeDouble(10, 0.0);
    writer->writeDouble(20, 0.0);
    writer->writeDouble(30, 0.0);
    if (version > DRW::AC1009)
        writer->writeString(3, "*Model_Space");
    else
        writer->writeString(3, "$MODEL_SPACE");
    writer->writeString(1, "");
    if (m_fixedModelSpaceBlockEnd != nullptr) {
        if (version > DRW::AC1009
            && !bindSourceBlockEndHandle(
                m_fixedModelSpaceBlockEnd.get(),
                DRW::DxfModelSpaceBlockRecordHandle + 2u))
            return false;
        if (!validateSourceBlockEndOwner(
                m_fixedModelSpaceBlockEnd.get(),
                DRW::DxfModelSpaceBlockRecordHandle))
            return false;
        writer->writeString(0, "ENDBLK");
        if (version > DRW::AC1009) {
            writer->writeString(5, "21");
            if (version > DRW::AC1014)
                writer->writeString(330, "1F");
        }
        if (!writeBlockEndCommonFields(*m_fixedModelSpaceBlockEnd)) {
            m_writeError = true;
            return false;
        }
    } else {
        writer->writeString(0, "ENDBLK");
        if (version > DRW::AC1009) {
            writer->writeString(5, "21");
            if (version > DRW::AC1014) {
                writer->writeString(330, "1F");
            }
            writer->writeString(100, "AcDbEntity");
        }
        writer->writeString(8, "0");
        if (version > DRW::AC1009)
            writer->writeString(100, "AcDbBlockEnd");
    }

    writer->writeString(0, "BLOCK");
    if (version > DRW::AC1009) {
        if (m_fixedPaperSpaceBlockBegin != nullptr
            && !bindSourceBlockBeginHandle(
                m_fixedPaperSpaceBlockBegin.get(),
                DRW::DxfPaperSpaceBlockRecordHandle - 2u))
            return false;
        writer->writeString(5, "1C");
        if (version > DRW::AC1014) {
            // Paper_Space BLOCK (handle 1C) is owned by the Paper_Space
            // BLOCK_RECORD (1E, reserved above), not the nonexistent handle 1B.
            writer->writeString(330, "1E");
        }
        if (m_fixedPaperSpaceBlockBegin != nullptr
            && (!writeEntityReferenceGroups(
                    m_fixedPaperSpaceBlockBegin.get())
                || (version >= DRW::AC1014
                    && !writeAppData(
                        m_fixedPaperSpaceBlockBegin->appData)))) {
            m_writeError = true;
            return false;
        }
        writer->writeString(100, "AcDbEntity");
    }
    writer->writeString(8, "0");
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbBlockBegin");
        writer->writeString(2, "*Paper_Space");
    } else
        writer->writeString(2, "$PAPER_SPACE");
    writer->writeInt16(70, 0);
    writer->writeDouble(10, 0.0);
    writer->writeDouble(20, 0.0);
    writer->writeDouble(30, 0.0);
    if (version > DRW::AC1009)
        writer->writeString(3, "*Paper_Space");
    else
        writer->writeString(3, "$PAPER_SPACE");
    writer->writeString(1, "");
    if (auto* paperWriter = dynamic_cast<DRW_DxfFixedPaperSpaceWriter*>(iface)) {
        struct PaperContentScope {
            dxfRW& owner;
            const bool previousWriting;
            const std::uint32_t previousHandle;
            std::string previousName;
            explicit PaperContentScope(dxfRW& o)
                : owner(o), previousWriting(o.writingBlock), previousHandle(o.currHandle),
                  previousName(o.m_currentDxfBlockName) {
                owner.m_currentDxfBlockName = "*PAPER_SPACE";
                owner.m_dxfFixedPaperContentActive = true;
                owner.writingBlock = true;
                owner.currHandle = DRW::DxfPaperSpaceBlockRecordHandle;
            }
            ~PaperContentScope() {
                owner.m_dxfFixedPaperContentActive = false;
                owner.writingBlock = previousWriting;
                owner.currHandle = previousHandle;
                owner.m_currentDxfBlockName.swap(previousName);
            }
        } scope(*this);
        if (!paperWriter->writeDxfFixedPaperSpaceContents()
            || m_writeError || writer->hasWriteError()) return failDxfWrite();
    }
    if (m_fixedPaperSpaceBlockEnd != nullptr) {
        if (version > DRW::AC1009
            && !bindSourceBlockEndHandle(
                m_fixedPaperSpaceBlockEnd.get(),
                DRW::DxfPaperSpaceBlockRecordHandle - 1u))
            return false;
        if (!validateSourceBlockEndOwner(
                m_fixedPaperSpaceBlockEnd.get(),
                DRW::DxfPaperSpaceBlockRecordHandle))
            return false;
        writer->writeString(0, "ENDBLK");
        if (version > DRW::AC1009) {
            writer->writeString(5, "1D");
            if (version > DRW::AC1014) {
                // Paper_Space ENDBLK belongs to BLOCK_RECORD 1E.
                writer->writeString(330, "1E");
            }
        }
        if (!writeBlockEndCommonFields(*m_fixedPaperSpaceBlockEnd)) {
            m_writeError = true;
            return false;
        }
    } else {
        writer->writeString(0, "ENDBLK");
        if (version > DRW::AC1009) {
            writer->writeString(5, "1D");
            if (version > DRW::AC1014) {
                // Paper_Space ENDBLK (handle 1D) is owned by the Paper_Space
                // BLOCK_RECORD (1E), not the Model_Space BLOCK_RECORD (1F).
                writer->writeString(330, "1E");
            }
            writer->writeString(100, "AcDbEntity");
        }
        writer->writeString(8, "0");
        if (version > DRW::AC1009)
            writer->writeString(100, "AcDbBlockEnd");
    }

    if (m_writeError || writer->hasWriteError()) {
        m_writeError = true;
        return false;
    }
    if (trackPictureBodies
        && (!recordEmittedDxfBlockBody("*Model_Space")
            || !recordEmittedDxfBlockBody("*Paper_Space"))) {
        m_writeError = true;
        return false;
    }
    writingBlock = false;
    {
        struct BlockRemapPhaseScope final {
            explicit BlockRemapPhaseScope(bool& phase) noexcept
                : active(phase), previous(phase) {
                active = true;
            }
            ~BlockRemapPhaseScope() noexcept { active = previous; }
            bool& active;
            bool previous;
        } remapPhase(m_dxfWriteBlockRemapPhase);
        iface->writeBlocks();
    }
    if (m_writeError || writer->hasWriteError())
        return false;
    if (writingBlock && !writeBlockEnd(nullptr))
        return false;
    if (trackPictureBodies) {
        for (const auto& pending : m_pendingDxfDimensionPictureBlocks) {
            if (m_emittedDxfBlockBodyNames.count(pending.first) != 0)
                continue;
            recordOperationDiagnostic(DRW::OperationPhase::Blocks,
                DRW::OperationCause::ValidationFailure,
                "incomplete-dimension-picture-block",
                "DIMENSION picture BLOCK_RECORD has no emitted BLOCK body",
                0, false, pending.second,
                pending.second != DRW::NoHandle);
            m_writeError = true;
            return false;
        }
        for (const auto& pending : m_pendingDxfInsertBodyTargets) {
            if (m_emittedDxfBlockBodyNames.count(pending.first) != 0)
                continue;
            recordOperationDiagnostic(DRW::OperationPhase::Blocks,
                DRW::OperationCause::ValidationFailure,
                "incomplete-insert-target-block",
                "nested INSERT BLOCK_RECORD has no emitted BLOCK body",
                0, false, pending.second,
                pending.second != DRW::NoHandle);
            m_writeError = true;
            return false;
        }
        for (const auto& pending : m_pendingDxfDimstyleBlockResources) {
            if (m_emittedDxfBlockBodyNames.count(pending.first) != 0)
                continue;
            recordOperationDiagnostic(DRW::OperationPhase::Blocks,
                DRW::OperationCause::ValidationFailure,
                "incomplete-dimstyle-arrow-block",
                "DIMSTYLE arrow BLOCK_RECORD has no emitted BLOCK body",
                0, false, pending.second,
                pending.second != DRW::NoHandle);
            m_writeError = true;
            return false;
        }
    }
    m_dxfBlockSectionActive = false;
    m_dxfBlockSectionComplete = trackPictureBodies;
    const auto inspect = [this](std::string_view bytes) {
        if (!m_dxfEntitySectionsWriteInspector) return true;
        return inspectDxfWriteSection([this](const auto& view) {
            return m_dxfEntitySectionsWriteInspector(view, "BLOCKS");
        }, bytes);
    };
    if (m_writeError || writer->hasWriteError()
        || !commitDxfWriteSection(record, inspect)) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}
