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
struct RawCallerPlotStyleRecord {
    std::uint32_t self{0};
    std::uint32_t owner{0};
    std::uint32_t normal{0};
    std::uint32_t defaultEntry{0};
    std::vector<std::uint32_t> reactors;
};
}

namespace {
enum class DxfProxyPayloadSlot { Primary, Body, Unknown };
}

namespace {
struct DxfProxyCapture {
    DxfProxyPayloadSlot slot = DxfProxyPayloadSlot::Primary;
    bool inProxyRecord = false;
    // Which 100 subclass the following groups belong to.  A proxy record may
    // carry additional subclasses -- ODA writes an inline AcDbEvalGraph for
    // dynamic blocks -- whose group codes collide with the proxy payload codes
    // (92/93/96 in particular).  Only the proxy subclass's own groups may be
    // interpreted as payload; the rest are kept verbatim by the raw carrier.
    bool inProxySubclass = true;
    int applicationDepth = 0;
    std::vector<std::string> applicationGroups;
    bool hasOwner = false;
    std::uint32_t ownerHandle = 0;
    std::vector<std::uint32_t> reactorHandles;
    std::uint32_t xDictHandle = 0;
    bool hasProxyClassId = false;
    std::int32_t proxyClassId = 0;
    bool hasProxyCarrierId = false;
    std::int32_t proxyCarrierId = 0;
    bool hasProxyDrawingFormat = false;
    std::uint32_t proxyDrawingFormat = 0;
    bool hasFromDxf = false;
    bool fromDxf = false;
    bool hasPrimaryByteSize = false;
    std::uint64_t primaryByteSize = 0;
    bool hasBodyBitSize = false;
    std::uint32_t bodyBitSize = 0;
    bool proxyObjectIdSectionTerminated = false;
    bool hasUnknownByteSize = false;
    std::uint64_t unknownByteSize = 0;
    bool unknownSizeIs162 = false;
    std::vector<std::uint8_t> primary;
    std::vector<std::uint8_t> body;
    std::vector<std::uint8_t> unknown;
    std::vector<DRW_ProxyObjectIdRef> objectIdRefs;
    // The typed proxy payload vectors duplicate source groups across physical
    // records. Keep their decoded bytes charged until ownership transfers to
    // the published proxy entity/object.
    std::shared_ptr<DxfReadRetainedLease> retainedPayloadLease;
};
}

namespace {
bool appendDxfHexChunk(std::string_view text,
                       std::vector<std::uint8_t>& target);
}
namespace {
bool captureDxfTableGeometryProjection(const DRW_RawDxfObject& raw,
                                        DRW_TableGeometry& output);
}
namespace {
bool hasRawSortEntsAgreement(const std::vector<DRW_Variant>& groups,
                            const std::vector<UTF8STRING>& rawValues,
                            bool sortRecord);
}
namespace {
bool requiresDxfSelfHandle(DRW::Version sourceVersion);
}
namespace {
bool requiresDxfSelfHandle(const dxfReader& reader);
}
namespace {
bool canDecodeProxyGraphics(const dxfReader& reader);
}
namespace {
bool hasRawDxfSelfHandle(const DRW_RawDxfObject& object);
}
namespace {
bool rawCallerPlotHandle(const DRW_Variant& group, std::uint32_t& handle);
}
namespace {
bool inspectRawCallerPlotStyleRecord(
        const DRW_RawDxfObject& object, bool dictionary,
        RawCallerPlotStyleRecord& result);
}
namespace {
int dxfSignedInt32BitPattern(std::uint32_t value) noexcept;
}
namespace {
bool proxyDxfInteger(const DRW_Variant& value, std::int64_t& result);
}
namespace {
bool proxyDxfInt32(const DRW_Variant& value, std::int32_t& result);
}
namespace {
bool proxyDxfHandle(const DRW_Variant& value, std::uint64_t& result);
}
namespace {
bool appendProxyDxfBytes(
    const DRW_Variant& value, std::vector<std::uint8_t>& target,
    std::shared_ptr<DxfReadRetainedLease>& retainedLease,
    const std::shared_ptr<DxfReadRetainedBudget>& budget);
}
namespace {
bool validateProxyDxfPayloads(const DxfProxyCapture& capture);
}
namespace {
int proxyDxfHandleCode(int code);
}
namespace {
bool collectProxyDxfGroup(DxfProxyCapture& capture,
                          const DRW_Variant& value, bool entity,
                          const std::shared_ptr<DxfReadRetainedBudget>& budget);
}
namespace {
void applyProxyDxfCommon(DRW_ProxyEntity& entity,
                         const DRW_Variant& value);
}
namespace {
bool applyProxyDxfCapture(DRW_ProxyEntity& entity,
                          DxfProxyCapture&& capture);
}
namespace {
void applyProxyDxfCapture(DRW_ProxyObject& object,
                          DxfProxyCapture&& capture);
}

namespace {
bool appendDxfHexChunk(std::string_view text,
                       std::vector<std::uint8_t>& target){
    return dxfField::appendHexChunk(text,target);
}
}

namespace {
bool captureDxfTableGeometryProjection(const DRW_RawDxfObject& raw,
                                        DRW_TableGeometry& output){
    if ((!dxfKeywordEquals(raw.name, "TABLEGEOMETRY")
         && !dxfKeywordEquals(raw.name, "ACDBTABLEGEOMETRY"))
        || raw.m_version < DRW::AC1021 || raw.m_version > DRW::AC1032)
        return false;
    try {
        std::size_t index = 0u;
        const auto next = [&](int code, DRW_Variant::TYPE type)
                -> const DRW_Variant* {
            if (index == raw.groups.size() || raw.groups[index].code() != code
                || raw.groups[index].type() != type)
                return nullptr;
            return &raw.groups[index++];
        };
        const auto integer = [&](int code, std::int32_t& value) {
            const auto* group = next(code, DRW_Variant::INTEGER);
            if (group == nullptr) return false;
            value = group->i_val();
            return true;
        };
        const auto real = [&](int code, double& value) {
            const auto* group = next(code, DRW_Variant::DOUBLE);
            if (group == nullptr || !std::isfinite(group->d_val())) return false;
            value = group->d_val();
            return true;
        };
        const auto handle = [&](int code, std::uint32_t& value) {
            const auto* group = next(code, DRW_Variant::STRING);
            std::uint64_t wide = 0u;
            if (group == nullptr || group->content.s == nullptr
                || !parseRawDxfHandleLexeme(*group->content.s, wide)
                || wide > std::numeric_limits<std::uint32_t>::max()) return false;
            value = static_cast<std::uint32_t>(wide);
            return true;
        };
        DRW_TableGeometry parsed;
        if (!handle(5, parsed.handle) || parsed.handle == 0u
            || !handle(330, parsed.parentHandle)) return false;
        const auto* subclass = next(100, DRW_Variant::STRING);
        if (subclass == nullptr || subclass->content.s == nullptr
            || *subclass->content.s != "AcDbTableGeometry"
            || !integer(90, parsed.m_rowCount)
            || !integer(91, parsed.m_columnCount)
            || !integer(92, parsed.m_cellCount)
            || parsed.m_rowCount < 0 || parsed.m_rowCount > DRW_TableGeometry::kMaxRows
            || parsed.m_columnCount < 0 || parsed.m_columnCount > DRW_TableGeometry::kMaxColumns
            || parsed.m_cellCount < 0 || parsed.m_cellCount > DRW_TableGeometry::kMaxCells
            || static_cast<std::int64_t>(parsed.m_rowCount) * parsed.m_columnCount
                != parsed.m_cellCount
            || static_cast<std::size_t>(parsed.m_cellCount)
                > (raw.groups.size() - index) / 5u) return false;
        parsed.m_cells.reserve(static_cast<std::size_t>(parsed.m_cellCount));
        std::size_t totalContents = 0u;
        for (std::int32_t cellIndex = 0; cellIndex < parsed.m_cellCount; ++cellIndex) {
            DRW_TableGeometryCell cell;
            std::int32_t count = 0;
            if (!integer(93, cell.m_flags) || !real(40, cell.m_widthWithGap)
                || !real(41, cell.m_heightWithGap)
                || !handle(330, cell.m_unknownHandle) || !integer(94, count)
                || count < 0 || static_cast<std::size_t>(count)
                    > static_cast<std::size_t>(DRW_TableGeometry::kMaxContentGeometry) - totalContents
                || static_cast<std::size_t>(count)
                    > (raw.groups.size() - index) / 11u) return false;
            totalContents += static_cast<std::size_t>(count);
            cell.m_contents.reserve(static_cast<std::size_t>(count));
            for (std::int32_t contentIndex = 0; contentIndex < count; ++contentIndex) {
                DRW_TableGeometryContent content;
                if (!real(10, content.m_topLeft.x) || !real(20, content.m_topLeft.y)
                    || !real(30, content.m_topLeft.z) || !real(11, content.m_center.x)
                    || !real(21, content.m_center.y) || !real(31, content.m_center.z)
                    || !real(43, content.m_contentWidth) || !real(44, content.m_contentHeight)
                    || !real(45, content.m_width) || !real(46, content.m_height)
                    // DXF 95 is an int32 even though the ODA table labels
                    // this last DWG field BD. Do not change the DWG decoder.
                    || !integer(95, content.m_unknown)) return false;
                cell.m_contents.push_back(content);
            }
            parsed.m_cells.push_back(std::move(cell));
        }
        if (index != raw.groups.size()) return false;
        output = std::move(parsed);
        return true;
    } catch (...) {
        return false;
    }
}
}

namespace {
bool hasRawSortEntsAgreement(const std::vector<DRW_Variant>& groups,
                            const std::vector<UTF8STRING>& rawValues,
                            bool sortRecord){
    for (std::size_t index = 0; index < groups.size(); ++index) {
        const DRW_Variant& group = groups[index];
        const int code = group.code();
        if (code == 0) {
            const bool decodedSort = dxfKeywordEquals(group.c_str(), "SORTENTSTABLE");
            const bool rawSort = dxfKeywordEquals(rawValues[index], "SORTENTSTABLE");
            if ((sortRecord || decodedSort || rawSort)
                && rawValues[index] != group.c_str())
                return false;
            sortRecord = decodedSort || rawSort;
            continue;
        }
        if (!sortRecord)
            continue;
        if (code == 100 || code == 102) {
            if (rawValues[index] != group.c_str())
                return false;
        } else if (code == 5 || code == 330 || code == 331) {
            std::uint64_t decoded = 0, raw = 0;
            if (!parseRawDxfHandleLexeme(group.c_str(), decoded)
                || !parseRawDxfHandleLexeme(rawValues[index], raw)
                || decoded != raw)
                return false;
        }
    }
    return true;
}
}

namespace {
bool requiresDxfSelfHandle(DRW::Version sourceVersion){
    return sourceVersion != DRW::UNKNOWNV && sourceVersion > DRW::AC1009;
}
}

namespace {
bool requiresDxfSelfHandle(const dxfReader& reader){
    return requiresDxfSelfHandle(reader.getSourceVersion());
}
}

namespace {
bool canDecodeProxyGraphics(const dxfReader& reader){
    return reader.getSourceVersion() != DRW::UNKNOWNV;
}
}

namespace {
bool hasRawDxfSelfHandle(const DRW_RawDxfObject& object){
    const bool sortRecord = dxfKeywordEquals(object.name, "SORTENTSTABLE");
    std::size_t appDepth = 0;
    for (const DRW_Variant& group : object.groups) {
        if (group.code() == 102 && group.type() == DRW_Variant::STRING
            && group.c_str() != nullptr) {
            const std::string_view text(group.c_str());
            if (!text.empty() && text.front() == '{')
                ++appDepth;
            else if (text == "}" && appDepth != 0)
                --appDepth;
            continue;
        }
        if (appDepth != 0)
            continue;
        if (sortRecord && group.code() == 100)
            break; // A body sort key cannot supply the record's identity.
        if (group.code() != 5 || group.type() != DRW_Variant::STRING
            || group.c_str() == nullptr) {
            continue;
        }
        std::uint64_t value = 0;
        if (parseRawDxfHandleLexeme(group.c_str(), value) && value != 0)
            return true;
        if (sortRecord)
            return false;
    }
    return false;
}
}

namespace {
bool rawCallerPlotHandle(const DRW_Variant& group, std::uint32_t& handle){
    if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
        return false;
    std::uint64_t parsed = 0;
    if (!parseRawDxfHandleLexeme(group.c_str(), parsed) || parsed == 0
        || parsed > std::numeric_limits<std::uint32_t>::max())
        return false;
    handle = static_cast<std::uint32_t>(parsed);
    return true;
}
}

namespace {
bool inspectRawCallerPlotStyleRecord(
        const DRW_RawDxfObject& object, bool dictionary,
        RawCallerPlotStyleRecord& result){
    result = {};
    if ((dictionary
            ? !dxfKeywordEquals(object.name, "DICTIONARYWDFLT")
                && !dxfKeywordEquals(object.name, "ACDBDICTIONARYWDFLT")
            : !dxfKeywordEquals(object.name, "ACDBPLACEHOLDER"))
        || object.groups.empty())
        return false;

    bool inReactors = false;
    bool reactorsSeen = false;
    bool sawSelf = false;
    bool sawOwner = false;
    bool sawDictionarySubclass = false;
    bool sawDefaultSubclass = false;
    bool sawCloning = false;
    bool sawNormalName = false;
    bool needNormalHandle = false;
    bool sawNormalHandle = false;
    bool sawDefaultHandle = false;
    for (const DRW_Variant& group : object.groups) {
        if (group.code() == 102) {
            if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
                return false;
            const std::string_view marker(group.c_str());
            if (!inReactors && !reactorsSeen && sawSelf && !sawOwner
                && !sawDictionarySubclass && marker == "{ACAD_REACTORS") {
                inReactors = true;
                reactorsSeen = true;
                continue;
            }
            if (inReactors && marker == "}") {
                inReactors = false;
                continue;
            }
            return false;
        }
        if (inReactors) {
            if (group.code() != 330)
                return false;
            std::uint32_t reactor = 0;
            if (!rawCallerPlotHandle(group, reactor)
                || std::find(result.reactors.begin(), result.reactors.end(), reactor)
                    != result.reactors.end())
                return false;
            result.reactors.push_back(reactor);
            continue;
        }
        if (needNormalHandle) {
            if (group.code() != 350 || !rawCallerPlotHandle(group, result.normal))
                return false;
            needNormalHandle = false;
            sawNormalHandle = true;
            continue;
        }
        if (group.code() == 5) {
            if (sawSelf || sawOwner || sawDictionarySubclass
                || !rawCallerPlotHandle(group, result.self))
                return false;
            sawSelf = true;
            continue;
        }
        if (group.code() == 330) {
            if (!sawSelf || sawOwner || sawDictionarySubclass
                || !rawCallerPlotHandle(group, result.owner))
                return false;
            sawOwner = true;
            continue;
        }
        if (!dictionary) {
            // ACDBPLACEHOLDER's admitted common data is exactly its identity,
            // optional reactor list, and required owner.
            return false;
        }
        if (group.code() == 100) {
            if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
                return false;
            if (!sawDictionarySubclass && sawSelf && sawOwner
                && dxfKeywordEquals(group.c_str(), "AcDbDictionary")) {
                sawDictionarySubclass = true;
                continue;
            }
            if (sawDictionarySubclass && !sawDefaultSubclass
                && sawCloning && sawNormalName && sawNormalHandle
                && dxfKeywordEquals(group.c_str(), "AcDbDictionaryWithDefault")) {
                sawDefaultSubclass = true;
                continue;
            }
            return false;
        }
        if (sawDefaultSubclass) {
            if (group.code() != 340 || sawDefaultHandle
                || !rawCallerPlotHandle(group, result.defaultEntry))
                return false;
            sawDefaultHandle = true;
            continue;
        }
        if (!sawDictionarySubclass)
            return false;
        if (group.code() == 281) {
            if (sawCloning || group.type() != DRW_Variant::INTEGER
                || group.i_val() < 0 || group.i_val() > 5)
                return false;
            sawCloning = true;
        } else if (group.code() == 3) {
            if (!sawCloning || sawNormalName || group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr
                || !dxfKeywordEquals(group.c_str(), "Normal"))
                return false;
            sawNormalName = true;
            needNormalHandle = true;
        } else if (group.code() == 350) {
            // All other named entries are deliberately outside this bounded
            // raw profile; exactly one Normal edge is admitted.
            return false;
        } else {
            return false;
        }
    }
    const bool valid = !inReactors && sawSelf && sawOwner
        && (dictionary
            ? sawDictionarySubclass && sawDefaultSubclass && sawCloning
                && sawNormalName && sawNormalHandle && sawDefaultHandle
                && result.normal == result.defaultEntry
            : true);
    return valid;
}
}

namespace {
int dxfSignedInt32BitPattern(std::uint32_t value) noexcept{
    static_assert(sizeof(int) == sizeof(std::uint32_t),
                  "DXF binary writer requires 32-bit int");
    const std::uint32_t signedMax = static_cast<std::uint32_t>(
        std::numeric_limits<int>::max());
    return value <= signedMax
        ? static_cast<int>(value)
        : -1 - static_cast<int>(
            (std::numeric_limits<std::uint32_t>::max)() - value);
}
}

namespace {
bool proxyDxfInteger(const DRW_Variant& value, std::int64_t& result){
    if (value.type() == DRW_Variant::INTEGER) {
        result = value.i_val();
        return true;
    }
    if (value.type() == DRW_Variant::INTEGER64) {
        result = value.i64_val();
        return true;
    }
    return false;
}
}

namespace {
bool proxyDxfInt32(const DRW_Variant& value, std::int32_t& result){
    std::int64_t integer = 0;
    if (!proxyDxfInteger(value, integer)
        || integer < std::numeric_limits<std::int32_t>::min()
        || integer > std::numeric_limits<std::int32_t>::max()) {
        return false;
    }
    result = static_cast<std::int32_t>(integer);
    return true;
}
}

namespace {
bool proxyDxfHandle(const DRW_Variant& value, std::uint64_t& result){
    if (value.type() != DRW_Variant::STRING || value.c_str() == nullptr)
        return false;
    const std::string_view text(value.c_str());
    if (text.empty())
        return false;

    result = 0;
    for (char ch : text) {
        unsigned digit = 0;
        if (ch >= '0' && ch <= '9')
            digit = static_cast<unsigned>(ch - '0');
        else if (ch >= 'a' && ch <= 'f')
            digit = static_cast<unsigned>(ch - 'a' + 10);
        else if (ch >= 'A' && ch <= 'F')
            digit = static_cast<unsigned>(ch - 'A' + 10);
        else
            return false;
        if (result > (std::numeric_limits<std::uint64_t>::max() - digit) / 16u)
            return false;
        result = result * 16u + digit;
    }
    return true;
}
}

namespace {
bool appendProxyDxfBytes(
    const DRW_Variant& value, std::vector<std::uint8_t>& target,
    std::shared_ptr<DxfReadRetainedLease>& retainedLease,
    const std::shared_ptr<DxfReadRetainedBudget>& budget){
    if (target.size() > DRW::kMaxDxfBinaryPayloadBytes)
        return false;

    DxfReadRetainedLeaseCheckpoint retainedCheckpoint(retainedLease);
    if (value.type() == DRW_Variant::BINARY) {
        const auto* bytes = value.binary();
        if (bytes == nullptr || bytes->size() >
                                  DRW::kMaxDxfBinaryPayloadBytes - target.size())
            return false;
        const std::size_t newSize = target.size() + bytes->size();
        if (newSize > static_cast<std::size_t>(std::numeric_limits<int>::max())
            || !retainDxfReadBytes(retainedLease, budget, bytes->size())
            || !DRW::reserve(target, static_cast<int>(newSize)))
            return false;
        try {
            target.insert(target.end(), bytes->begin(), bytes->end());
        } catch (...) {
            return false;
        }
        retainedCheckpoint.commit();
        return true;
    }
    if (value.type() != DRW_Variant::STRING || value.c_str() == nullptr)
        return false;

    const char* const rawHex = value.c_str();
    const std::size_t rawHexBytes =
        std::char_traits<char>::length(rawHex);
    const std::string_view text(rawHex, rawHexBytes);
    if ((text.size() & 1u) != 0u)
        return false;
    const std::size_t decodedBytes = text.size() / 2u;
    if (decodedBytes > DRW::kMaxDxfBinaryPayloadBytes - target.size()
        || !retainDxfReadBytes(retainedLease, budget, decodedBytes)
        || !appendDxfHexChunk(text, target))
        return false;
    retainedCheckpoint.commit();
    return true;
}
}

namespace {
bool validateProxyDxfPayloads(const DxfProxyCapture& capture){
    const auto byteCountMatches = [](const std::vector<std::uint8_t>& data,
                                      bool declared,
                                      std::uint64_t expected) {
        return !declared || (expected <= DRW::kMaxDxfBinaryPayloadBytes
                             && data.size() == expected);
    };
    const auto bitCountMatches = [](const std::vector<std::uint8_t>& data,
                                    bool declared,
                                    std::uint64_t expected) {
        if (!declared)
            return true;
        if (expected > DRW::kMaxDxfBinaryPayloadBytes * 8u)
            return false;
        return (expected + 7u) / 8u == data.size();
    };

    return byteCountMatches(capture.primary, capture.hasPrimaryByteSize,
                            capture.primaryByteSize)
        && bitCountMatches(capture.body, capture.hasBodyBitSize,
                           capture.bodyBitSize)
        && (byteCountMatches(capture.unknown, capture.hasUnknownByteSize,
                             capture.unknownByteSize)
            || bitCountMatches(capture.unknown, capture.hasUnknownByteSize,
                               capture.unknownByteSize));
}
}

namespace {
int proxyDxfHandleCode(int code){
    // Inverse of the DWG typed-handle/DXF group-code mapping (ODA §2.13;
    // Autodesk DXF handle groups). DXF has absolute handles only, so code 4
    // is the canonical soft-pointer representation on readback.
    switch (code) {
    case 330: return 4;
    case 340: return 5;
    case 350: return 2;
    case 360: return 3;
    default: return 0;
    }
}
}

namespace {
bool collectProxyDxfGroup(DxfProxyCapture& capture,
                          const DRW_Variant& value, bool entity,
                          const std::shared_ptr<DxfReadRetainedBudget>& budget){
    const int code = value.code();
    if (code == 102) {
        if (value.type() != DRW_Variant::STRING || value.c_str() == nullptr)
            return false;
        const std::string_view marker(value.c_str());
        if (marker.size() > 1 && marker.front() == '{') {
            if (++capture.applicationDepth > DRW::kMaxDxfApplicationGroupNesting)
                return false;
            capture.applicationGroups.emplace_back(marker.data() + 1,
                                                    marker.size() - 1u);
        } else if (marker == "}") {
            if (capture.applicationDepth == 0
                || capture.applicationGroups.empty())
                return false;
            --capture.applicationDepth;
            capture.applicationGroups.pop_back();
        } else {
            return false;
        }
        return true;
    }

    if (code == 100) {
        if (value.type() != DRW_Variant::STRING || value.c_str() == nullptr)
            return false;
        // A 100 is a subclass marker only at record level.  Inside a 102
        // application group it is opaque application data that happens to use
        // the same code, and letting it move the subclass state would either
        // disarm the payload interpretation for the rest of the record or
        // re-arm it inside somebody else's group.  captureRawGroup has already
        // kept it verbatim either way.
        if (capture.applicationDepth != 0)
            return true;
        const std::string_view subclass(value.c_str());
        capture.inProxySubclass =
            dxfKeywordEquals(subclass, "AcDbProxyEntity")
            || dxfKeywordEquals(subclass, "AcDbProxyObject")
            || dxfKeywordEquals(subclass, "AcDbZombieEntity")
            || dxfKeywordEquals(subclass, "AcDbZombieObject");
        return true;
    }

    if (code == 330 || code == 340 || code == 350 || code == 360) {
        std::uint64_t handle = 0;
        if (!proxyDxfHandle(value, handle))
            return false;
        if (capture.applicationDepth != 0) {
            const std::string& group = capture.applicationGroups.back();
            if (capture.applicationDepth == 1
                && dxfKeywordEquals(group, "ACAD_REACTORS")
                && code == 330) {
                if (handle != 0
                    && handle <= std::numeric_limits<std::uint32_t>::max()) {
                    capture.reactorHandles.push_back(
                        static_cast<std::uint32_t>(handle));
                }
            } else if (capture.applicationDepth == 1
                       && dxfKeywordEquals(group, "ACAD_XDICTIONARY")
                       && code == 360
                       && capture.xDictHandle == 0
                       && handle != 0
                       && handle <= std::numeric_limits<std::uint32_t>::max()) {
                capture.xDictHandle = static_cast<std::uint32_t>(handle);
            }
            return true;
        }
        // Common ownership and reserved groups can precede the proxy
        // subclass. Presence, including explicit null/wide ownership, closes
        // the owner slot; body object IDs must never replace it.
        if (code == 330 && !capture.inProxyRecord && !capture.hasOwner) {
            capture.hasOwner = true;
            capture.ownerHandle = handle <= std::numeric_limits<std::uint32_t>::max()
                ? static_cast<std::uint32_t>(handle)
                : static_cast<std::uint32_t>(DRW::NoHandle);
        }
        if (!capture.inProxySubclass)
            return true;
        if (capture.inProxyRecord) {
            // Group 94 terminates the proxy object-ID list.  A later handle
            // group in this same proxy subclass is not part of that list and
            // cannot be safely exposed as a typed reference.  Other
            // subclasses and 102 application groups are kept opaque above.
            if (capture.proxyObjectIdSectionTerminated)
                return false;
            DRW_ProxyObjectIdRef ref;
            ref.m_dxfCode = code;
            ref.m_handleCode = static_cast<std::uint8_t>(proxyDxfHandleCode(code));
            ref.m_handle = handle;
            ref.m_rawHandle = handle;
            capture.objectIdRefs.push_back(ref);
        }
        return true;
    }

    // Opaque application scalars cannot change proxy class/length/payload
    // state, even when their codes match the surrounding proxy grammar.
    if (capture.applicationDepth != 0 || !capture.inProxySubclass)
        return true;

    std::int64_t integer = 0;
    std::int32_t integer32 = 0;
    switch (code) {
    case 5:
        // The self handle is consumed by the common raw carrier. No proxy
        // payload state is changed here.
        return true;
    case 90:
        if (!proxyDxfInt32(value, integer32)) return false;
        capture.inProxyRecord = true;
        capture.hasProxyCarrierId = true;
        capture.proxyCarrierId = integer32;
        return true;
    case 91:
        if (!proxyDxfInt32(value, integer32)) return false;
        capture.inProxyRecord = true;
        capture.hasProxyClassId = true;
        capture.proxyClassId = integer32;
        return true;
    case 92:
        // ACAD_PROXY_OBJECT has no graphics payload and does not use group
        // 92. Do not reinterpret an entity-only graphics length as object
        // data; retain the raw record only when its recognized grammar is
        // valid.
        if (!entity)
            return false;
        if (capture.hasPrimaryByteSize
            || !proxyDxfInteger(value, integer)
            || integer < 0
            || static_cast<std::uint64_t>(integer)
                   > DRW::kMaxDxfBinaryPayloadBytes)
            return false;
        capture.inProxyRecord = true;
        capture.hasPrimaryByteSize = true;
        capture.primaryByteSize = static_cast<std::uint64_t>(integer);
        capture.slot = DxfProxyPayloadSlot::Primary;
        return true;
    case 160:
        if (capture.hasPrimaryByteSize
            || !proxyDxfInteger(value, integer)
            || integer < 0
            || static_cast<std::uint64_t>(integer)
                   > DRW::kMaxDxfBinaryPayloadBytes)
            return false;
        capture.inProxyRecord = true;
        capture.hasPrimaryByteSize = true;
        capture.primaryByteSize = static_cast<std::uint64_t>(integer);
        capture.slot = DxfProxyPayloadSlot::Primary;
        return true;
    case 93:
    case 161:
        if (!proxyDxfInteger(value, integer) || integer < 0
            || capture.hasBodyBitSize
            || static_cast<std::uint64_t>(integer)
                   > DRW::kMaxDxfBinaryPayloadBytes * 8u)
            return false;
        capture.inProxyRecord = true;
        capture.hasBodyBitSize = true;
        capture.bodyBitSize = static_cast<std::uint32_t>(integer);
        capture.slot = DxfProxyPayloadSlot::Body;
        return true;
    case 94:
        if (!proxyDxfInteger(value, integer) || integer != 0
            || capture.proxyObjectIdSectionTerminated)
            return false;
        capture.inProxyRecord = true;
        capture.proxyObjectIdSectionTerminated = true;
        return true;
    case 95:
        if (!proxyDxfInteger(value, integer)
            || integer < 0
            || static_cast<std::uint64_t>(integer)
                   > std::numeric_limits<std::uint32_t>::max())
            return false;
        capture.inProxyRecord = true;
        capture.hasProxyDrawingFormat = true;
        capture.proxyDrawingFormat = static_cast<std::uint32_t>(integer);
        return true;
    case 96:
    case 162:
        if (capture.hasUnknownByteSize
            || !proxyDxfInteger(value, integer)
            || integer < 0
            || static_cast<std::uint64_t>(integer)
                   > DRW::kMaxDxfBinaryPayloadBytes)
            return false;
        capture.inProxyRecord = true;
        capture.hasUnknownByteSize = true;
        capture.unknownByteSize = static_cast<std::uint64_t>(integer);
        capture.unknownSizeIs162 = code == 162;
        capture.slot = DxfProxyPayloadSlot::Unknown;
        return true;
    case 70:
        if (!proxyDxfInteger(value, integer)) return false;
        capture.inProxyRecord = true;
        capture.hasFromDxf = true;
        capture.fromDxf = integer != 0;
        return true;
    case 71:
    case 97:
        capture.inProxyRecord = true;
        return true;
    case 310: {
        capture.inProxyRecord = true;
        auto* target = &capture.primary;
        if (capture.slot == DxfProxyPayloadSlot::Body)
            target = &capture.body;
        else if (capture.slot == DxfProxyPayloadSlot::Unknown)
            target = &capture.unknown;
        return appendProxyDxfBytes(value, *target,
                                   capture.retainedPayloadLease, budget);
    }
    case 311:
        capture.inProxyRecord = true;
        return appendProxyDxfBytes(value,
                                   entity || capture.unknownSizeIs162
                                       ? capture.unknown : capture.body,
                                   capture.retainedPayloadLease, budget);
    default:
        return true;
    }
}
}

namespace {
void applyProxyDxfCommon(DRW_ProxyEntity& entity,
                         const DRW_Variant& value){
    switch (value.code()) {
    case 5:
        if (value.type() == DRW_Variant::STRING) {
            std::uint64_t handle = 0;
            if (proxyDxfHandle(value, handle))
                entity.handle = handle <= std::numeric_limits<std::uint32_t>::max()
                    ? static_cast<std::uint32_t>(handle)
                    : static_cast<std::uint32_t>(DRW::NoHandle);
        }
        break;
    case 8:
        if (value.type() == DRW_Variant::STRING)
            entity.layer = value.c_str();
        break;
    case 6:
        if (value.type() == DRW_Variant::STRING)
            entity.lineType = value.c_str();
        break;
    case 62:
        if (value.type() == DRW_Variant::INTEGER)
            entity.color = value.i_val();
        break;
    case 370:
        if (value.type() == DRW_Variant::INTEGER)
            entity.lWeight = DRW_LW_Conv::dxfInt2lineWidth(value.i_val());
        break;
    case 48:
        if (value.type() == DRW_Variant::DOUBLE)
            entity.ltypeScale = value.d_val();
        break;
    case 60:
        if (value.type() == DRW_Variant::INTEGER)
            entity.visible = (value.i_val() & 1) == 0;
        break;
    case 67:
        if (value.type() == DRW_Variant::INTEGER) {
            const int rawSpace = value.i_val();
            if (rawSpace == DRW::ModelSpace || rawSpace == DRW::PaperSpace)
                entity.space = static_cast<DRW::Space>(rawSpace);
        }
        break;
    case 347:
        if (value.type() == DRW_Variant::STRING) {
            std::uint64_t handle = 0;
            if (proxyDxfHandle(value, handle))
                entity.material = handle <= std::numeric_limits<std::uint32_t>::max()
                    ? static_cast<std::uint32_t>(handle)
                    : static_cast<std::uint32_t>(DRW::NoHandle);
        }
        break;
    case 390:
        if (value.type() == DRW_Variant::STRING) {
            std::uint64_t handle = 0;
            if (proxyDxfHandle(value, handle))
                entity.plotStyle = handle <= std::numeric_limits<std::uint32_t>::max()
                    ? static_cast<std::uint32_t>(handle)
                    : static_cast<std::uint32_t>(DRW::NoHandle);
        }
        break;
    case 420:
        if (value.type() == DRW_Variant::INTEGER)
            entity.color24 = value.i_val();
        break;
    case 430:
        if (value.type() == DRW_Variant::STRING)
            entity.colorName = value.c_str();
        break;
    case 440:
        if (value.type() == DRW_Variant::INTEGER)
            entity.transparency = value.i_val();
        break;
    default:
        break;
    }
}
}

namespace {
bool applyProxyDxfCapture(DRW_ProxyEntity& entity,
                          DxfProxyCapture&& capture){
    const std::size_t primarySize = capture.primary.size();
    entity.m_hasProxyClassId = capture.hasProxyClassId;
    entity.m_proxyClassId = capture.proxyClassId;
    entity.m_hasProxyCarrierId = capture.hasProxyCarrierId;
    entity.m_proxyCarrierId = capture.proxyCarrierId;
    entity.m_hasProxyDrawingFormat = capture.hasProxyDrawingFormat;
    entity.m_proxyDrawingFormat = capture.proxyDrawingFormat;
    entity.m_proxyDwgVersion = static_cast<std::uint16_t>(
        capture.proxyDrawingFormat & 0xFFFFu);
    entity.m_proxyMaintenanceVersion = static_cast<std::uint16_t>(
        capture.proxyDrawingFormat >> 16u);
    entity.m_hasFromDxf = capture.hasFromDxf;
    entity.m_fromDxf = capture.fromDxf;
    entity.m_hasProxyGraphicsByteSize = capture.hasPrimaryByteSize;
    entity.m_proxyGraphicsByteSize = capture.primaryByteSize;
    entity.m_hasEntityDataBitSize = capture.hasBodyBitSize;
    entity.m_entityDataBitSize = capture.bodyBitSize;
    entity.m_hasUnknownDataByteSize = capture.hasUnknownByteSize;
    entity.m_unknownDataByteSize = capture.unknownByteSize;
    entity.m_entityData = std::move(capture.body);
    entity.m_unknownData = std::move(capture.unknown);
    entity.proxyGraphics.clear();
    if (!capture.primary.empty()) {
        const auto& budget = capture.retainedPayloadLease != nullptr
            ? capture.retainedPayloadLease->budget()
            : std::shared_ptr<DxfReadRetainedBudget>{};
        DxfReadRetainedReservation proxyGraphicsCopy(
            budget, capture.primary.size());
        if (budget != nullptr && !proxyGraphicsCopy.reserved())
            return false;
        if (capture.primary.size()
                > static_cast<std::size_t>(std::numeric_limits<int>::max())
            || !DRW::reserve(entity.proxyGraphics,
                             static_cast<int>(capture.primary.size())))
            return false;
        try {
            entity.proxyGraphics.assign(
                reinterpret_cast<const char*>(capture.primary.data()),
                capture.primary.size());
        } catch (...) {
            return false;
        }
        // The capture vector's charge now accounts for this published string;
        // release the temporary source allocation before the separate-copy
        // reservation expires.
        std::vector<std::uint8_t>().swap(capture.primary);
    }
    entity.numProxyGraph = primarySize >
                                   static_cast<std::size_t>(std::numeric_limits<int>::max())
        ? std::numeric_limits<int>::max()
        : static_cast<int>(primarySize);
    entity.reactorHandles = std::move(capture.reactorHandles);
    entity.xDictHandle = capture.xDictHandle;
    entity.m_objectIdRefs = std::move(capture.objectIdRefs);
    return true;
}
}

namespace {
void applyProxyDxfCapture(DRW_ProxyObject& object,
                          DxfProxyCapture&& capture){
    object.m_hasProxyClassId = capture.hasProxyClassId;
    object.m_proxyClassId = capture.proxyClassId;
    object.m_hasProxyCarrierId = capture.hasProxyCarrierId;
    object.m_proxyCarrierId = capture.proxyCarrierId;
    object.m_hasProxyDrawingFormat = capture.hasProxyDrawingFormat;
    object.m_proxyDrawingFormat = capture.proxyDrawingFormat;
    object.m_proxyDwgVersion = static_cast<std::uint16_t>(
        capture.proxyDrawingFormat & 0xFFFFu);
    object.m_proxyMaintenanceVersion = static_cast<std::uint16_t>(
        capture.proxyDrawingFormat >> 16u);
    object.m_hasFromDxf = capture.hasFromDxf;
    object.m_fromDxf = capture.fromDxf;
    object.m_hasProxyGraphicsByteSize = capture.hasPrimaryByteSize;
    object.m_proxyGraphicsByteSize = capture.primaryByteSize;
    object.m_hasObjectDataBitSize = capture.hasBodyBitSize;
    object.m_objectDataBitSize = capture.bodyBitSize;
    object.m_hasUnknownDataByteSize = capture.hasUnknownByteSize;
    object.m_unknownDataByteSize = capture.unknownByteSize;
    object.m_binaryData = std::move(capture.primary);
    object.m_objectData = std::move(capture.body);
    object.m_unknownData = std::move(capture.unknown);
    object.reactorHandles = std::move(capture.reactorHandles);
    object.xDictHandle = capture.xDictHandle;
    object.m_objectIdRefs = std::move(capture.objectIdRefs);
}
}

bool dxfRW::captureRawGroup(DRW_RawDxfObject &obj, int code,
                            bool validateHandles, bool selfHandle, bool commonIdentity) {
    if (obj.groups.size() >= DRW::kMaxDxfRawRecordGroups)
        return false;
    if (obj.m_version == DRW::UNKNOWNV)
        obj.m_version = reader->getSourceVersion();
    obj.hasRawValues = !binFile;
    const auto& retainedBudget = reader->retainedByteBudget();
    if (retainedBudget != nullptr) {
        if (!obj.m_retainedTextLease) {
            obj.m_retainedTextLease =
                std::make_shared<DxfReadRetainedLease>(retainedBudget);
            // Object names were copied from nextentity before the first data
            // pair. Attach their already-bounded token length to the carrier
            // owner before adding any further retained string destinations.
            if (!obj.m_retainedTextLease->add(obj.name.size()))
                return false;
        } else if (obj.m_retainedTextLease->budget() != retainedBudget
                   && !obj.m_retainedTextLease->bind(
                       retainedBudget, obj.m_retainedTextLease->bytes())) {
            return false;
        }
    }
    if (validateHandles && isDxfHandleReferenceCode(code)) {
        const bool validHandle = reader->allowsWideHandleLexemes()
            ? reader->isValidHandleLexeme()
            : reader->isValidHandleString();
        if (!validHandle) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "invalid-handle",
                code == DRW::dxfCode::HANDLE
                    ? "a DXF raw record contains an invalid self handle"
                    : "a DXF raw record contains an invalid handle reference");
            return false;
        }
    }
    if (code == DRW::dxfCode::HANDLE && selfHandle && commonIdentity) {
        std::uint64_t rawHandle = 0;
        if (!parseRawDxfHandleLexeme(reader->getStringView(), rawHandle)) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "invalid-handle",
                "a DXF raw record contains an invalid self handle");
            return false;
        }
        if (rawHandle != 0 && m_readRawHandles.count(rawHandle) != 0) {
            const bool hasDiagnosticHandle =
                rawHandle <= std::numeric_limits<std::uint32_t>::max();
            recordOperationDiagnostic(
                DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "duplicate-handle",
                "a DXF raw record reuses a previously seen self handle", 0,
                false, hasDiagnosticHandle
                    ? static_cast<std::uint32_t>(rawHandle)
                    : 0,
                hasDiagnosticHandle);
            return false;
        }
        if (!reader->registerSelfHandle())
            return false;
        if (rawHandle != 0)
            m_readRawHandles.insert(rawHandle);
    }
    const std::string& rawValue = reader->getRawValue();
    const RawValType valueType =
        classifyDxfCode(code, reader->classifierProfile());
    std::size_t retainedCopyBytes =
        valueType == RawValType::Str ? rawValue.size() : 0u;
    if (!binFile) {
        const std::size_t maxSize =
            (std::numeric_limits<std::size_t>::max)();
        if (rawValue.size() > maxSize - retainedCopyBytes) {
            if (retainedBudget != nullptr)
                retainedBudget->reject();
            return false;
        }
        retainedCopyBytes += rawValue.size();
    }
    const std::size_t previousRetainedBytes =
        obj.m_retainedTextLease != nullptr
            ? obj.m_retainedTextLease->bytes() : 0u;
    if (obj.m_retainedTextLease != nullptr
        && !obj.m_retainedTextLease->add(retainedCopyBytes))
        return false;
    if (!reader->chargeTypedVariantNode()) {
        if (obj.m_retainedTextLease != nullptr)
            (void)obj.m_retainedTextLease->resizeTo(previousRetainedBytes);
        return false;
    }
    try {
        switch (valueType) {
        case RawValType::Int16:
        case RawValType::Int32:
        case RawValType::Bool:
            if (dxfKeywordEquals(obj.name, "MATERIAL")
                && (code == 90 || code == 91 || code == 92)) {
                obj.groups.emplace_back(
                    code, static_cast<std::uint64_t>(reader->getUInt32()));
            } else {
                obj.groups.emplace_back(code,
                                        static_cast<std::int32_t>(
                                            reader->getInt32()));
            }
            break;
        case RawValType::Int64:
            obj.groups.emplace_back(code,
                                    static_cast<std::int64_t>(
                                        reader->getInt64()));
            break;
        case RawValType::Dbl:
            obj.groups.emplace_back(code, reader->getDouble());
            break;
        case RawValType::Str:
        default:
            // Raw carrier strings are source bytes, including XDATA text.
            // Typed parseCode gets semantic UTF-8 separately; using getString
            // here would decode only selected group codes and corrupt binary
            // or cross-encoding raw replay without a matching encode step.
            obj.groups.emplace_back(code, reader->getRawValue());
            break;
        }
        obj.rawValues.emplace_back(binFile ? std::string{}
                                            : reader->getRawValue());
    } catch (...) {
        if (obj.m_retainedTextLease != nullptr)
            (void)obj.m_retainedTextLease->resizeTo(previousRetainedBytes);
        return false;
    }
    if (5 == code && selfHandle && commonIdentity && obj.handle == 0) {
        // The raw group string remains authoritative when the handle does not
        // fit this legacy 32-bit convenience field.
        obj.handle = reader->getHandleString();
    } else if (330 == code && commonIdentity && obj.parentHandle == 0) {
        // Latch the OWNER 330 only — the one OUTSIDE any 102 {ACAD_REACTORS/
        // ACAD_XDICTIONARY} control group. Reactor 330s live at 102-group depth
        // >= 1. Presence, not a nonzero decoded value, closes the owner slot:
        // an explicit null (or wide raw owner) must not be overwritten by a
        // later body soft pointer. Stop at that first owner, avoiding a full
        // body rescan for every pointer in large null-owned cache records.
        int depth = 0;
        bool ownerSeen = false;
        for (std::size_t i = 0; i + 1 < obj.groups.size(); ++i) {
            if (obj.groups[i].code() == 102
                && obj.groups[i].type() == DRW_Variant::STRING) {
                const char *v = obj.groups[i].c_str();
                if (v && v[0] == '{' && v[1] != '\0') ++depth;
                else if (v && v[0] == '}') --depth;
            }
            if (depth == 0 && obj.groups[i].code() == 330) {
                ownerSeen = true;
                break;
            }
        }
        if (!ownerSeen && depth == 0)
            obj.parentHandle = reader->getHandleString();
    }
    return true;
}

bool dxfRW::captureRawDxfApplicationGroup(DRW_RawDxfObject &obj,
                                          std::list<std::list<DRW_Variant>> &appData,
                                          std::vector<std::uint32_t> &reactorHandles,
                                          std::uint32_t &xDictHandle,
                                          std::shared_ptr<DxfReadRetainedLease> &typedLease) {
    // Match the uncaptured typed application parser: arbitrary application
    // handle lexemes are opaque, not necessarily 32-bit native references.
    // Reserved reactor/dictionary roles are checked separately below.
    DxfRawHandleLexemeScope handleLexemes(*reader);
    DxfReadRetainedLeaseCheckpoint typedCheckpoint(typedLease);
    if (!captureRawGroup(obj, 102, /*validateHandles=*/true)
        || obj.groups.empty()
        || appData.size() >= DRW::kMaxDxfApplicationGroups) {
        return false;
    }

    const DRW_Variant &openingGroup = obj.groups.back();
    if (openingGroup.type() != DRW_Variant::STRING
        || openingGroup.content.s == nullptr) {
        return false;
    }
    const std::string& openingText = *openingGroup.content.s;
    if (openingText.size() <= 1 || openingText.front() != '{')
        return false;

    const bool isReactors = openingText == "{ACAD_REACTORS";
    const bool isXDictionary = openingText == "{ACAD_XDICTIONARY";
    std::list<DRW_Variant> applicationGroup;
    std::vector<std::uint32_t> reactors;
    std::uint32_t xDictionary = 0;
    int depth = 0;
    std::size_t pairCount = 1;

    try {
        const std::size_t openerBytes = openingText.size() - 1u;
        if (openerBytes > (std::numeric_limits<std::size_t>::max)() / 2u
            || !retainDxfReadBytes(typedLease,
                                   reader->retainedByteBudget(),
                                   openerBytes * 2u))
            return false;
        if (!reader->chargeTypedVariantNode())
            return false;
        DRW_Variant opener;
        std::string openerText = openingText.substr(1);
        opener.addString(102, std::move(openerText));
        applicationGroup.push_back(std::move(opener));
        if (typedLease != nullptr
            && !typedLease->resizeTo(typedLease->bytes() - openerBytes))
            return false;
        if (!updateRawDxfApplicationDepth(openingGroup, depth))
            return false;

        int code = 0;
        while (depth > 0 && reader->readRec(&code)) {
            if (code == 0 || pairCount >= DRW::kMaxDxfApplicationGroupPairs
                // Application payload code 5 is not the enclosing object's
                // identity. Repeated opaque values across records must not
                // reserve global self handles or trigger duplicate admission.
                || !captureRawGroup(obj, code, /*validateHandles=*/code != 5,
                                    /*selfHandle=*/false)
                || obj.groups.empty()) {
                return false;
            }
            ++pairCount;

            const DRW_Variant &group = obj.groups.back();
            const bool topLevelGroup = depth == 1;
            if (!updateRawDxfApplicationDepth(group, depth))
                return false;
            if (!reader->chargeTypedVariantNode())
                return false;
            if (group.type() == DRW_Variant::STRING && group.content.s != nullptr) {
                // Raw owns original spellings; typed appData follows the same
                // semantic text policy as parseDxfGroups/takeString. In
                // particular XDATA strings inside an application group must
                // not become undecoded merely because raw capture is enabled.
                const bool semantic=code==1000||code==1001||code==1003||code==430;
                const std::size_t size=group.content.s->size();
                const std::size_t multiplier=semantic?5u:1u;
                if(size>(std::numeric_limits<std::size_t>::max)()/multiplier)return false;
                DxfReadRetainedReservation decode(reader->retainedByteBudget(),size*multiplier);
                if(reader->retainedByteBudget()&&!decode.reserved())return false;
                std::string text=reader->getString();
                if(text.size()>size*(semantic?4u:1u))return false;
                if(!decode.resize(0u)||!retainDxfReadBytes(typedLease,reader->retainedByteBudget(),text.size()))return false;
                DRW_Variant typed;
                typed.addString(code,std::move(text));
                applicationGroup.push_back(std::move(typed));
            } else applicationGroup.push_back(group);

            const bool typedReactor = topLevelGroup && isReactors && code == 330;
            const bool typedDictionary = topLevelGroup && isXDictionary && code == 360;
            // The modeled reader validates every typed occurrence, even
            // when only the first dictionary target is retained.
            if ((typedReactor || typedDictionary) && !reader->requireTypedHandleString())
                return false;
            if (typedReactor) {
                const std::uint32_t handle = reader->getHandleString();
                if (handle != 0) {
                    if (reactors.size() >= dwgSafety::MaxReactorCount)
                        return false;
                    reactors.push_back(handle);
                }
            } else if (typedDictionary && xDictionary == 0) {
                xDictionary = reader->getHandleString();
            }
        }
    } catch (...) {
        return false;
    }

    if (depth != 0)
        return false;
    try {
        appData.push_back(std::move(applicationGroup));
        if (isReactors)
            reactorHandles = std::move(reactors);
        if (isXDictionary && xDictionary != 0)
            xDictHandle = xDictionary;
    } catch (...) {
        return false;
    }
    typedCheckpoint.commit();
    return true;
}

bool dxfRW::captureRawDxfApplicationGroup(DRW_RawDxfObject &obj,
                                          DRW_TableEntry &entry) {
    if (!captureRawDxfApplicationGroup(obj, entry.appData,
                                       entry.reactorHandles,
                                       entry.xDictHandle,
                                       entry.m_dxfRetainedStringLease))
        return false;
    auto* lightList = dynamic_cast<DRW_LightList*>(&entry);
    if (lightList == nullptr)
        return true;
    std::uint32_t ownerDictionaryHandle = 0u;
    if (!lightList->getAcLightDictionaryHandle(ownerDictionaryHandle))
        return true;
    if (!entry.reactorHandles.empty()
        && entry.reactorHandles.front() == ownerDictionaryHandle)
        entry.reactorHandles.erase(entry.reactorHandles.begin());
    return true;
}

bool dxfRW::captureRawDxfApplicationGroup(DRW_RawDxfObject &obj,
                                          DRW_Entity &entity) {
    return captureRawDxfApplicationGroup(obj, entity.appData,
                                         entity.reactorHandles,
                                         entity.xDictHandle,
                                         entity.m_dxfRetainedStringLease);
}

bool dxfRW::captureAndParseRawDxfGroup(DRW_RawDxfObject &obj, int code,
                                       DRW_TableEntry &entry) {
    if (code == 102)
        return captureRawDxfApplicationGroup(obj, entry);
    return captureRawGroup(obj, code, /*validateHandles=*/true)
        && entry.parseCode(code, reader);
}

bool dxfRW::captureAndParseRawDxfGroup(DRW_RawDxfObject &obj, int code,
                                       DRW_Entity &entity) {
    if (code == 102)
        return captureRawDxfApplicationGroup(obj, entity);
    return captureRawGroup(obj, code, /*validateHandles=*/true)
        && entity.parseCode(code, reader);
}

bool dxfRW::copyRawDxfCarrierName(DRW_RawDxfObject& obj,
                                  const std::string& name) {
    if (reader == nullptr || reader->retainedByteBudget() == nullptr) {
        obj.name = name;
        return true;
    }

    // The generic raw fallback can publish an empty record without ever
    // calling captureRawGroup(). Reserve the callback-owned name before making
    // its copy so the no-group path obeys the same retained-byte ceiling as
    // carriers whose first group initializes the lease.
    auto lease = std::make_shared<DxfReadRetainedLease>(
        reader->retainedByteBudget());
    if (!lease->add(name.size()))
        return false;
    obj.name = name;
    obj.m_retainedTextLease = std::move(lease);
    return true;
}

bool dxfRW::processRawObject(bool reportUnmodeled) {
    DRW_DBG("dxfRW::processRawObject");
    int code;
    DRW_RawDxfObject obj;
    if (!copyRawDxfCarrierName(obj, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    DxfRawHandleLexemeScope handleLexemes(*reader);
    int applicationDepth = 0;
    std::size_t pairCount = 0;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            if (boundary == DxfEntityBoundary::Error
                || boundary == DxfEntityBoundary::EndBlock
                || applicationDepth != 0)
                return setError(DRW::BAD_READ_OBJECTS);
            if (requiresDxfSelfHandle(*reader) && !hasRawDxfSelfHandle(obj))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_TableGeometry geometry;
            DRW_TableContentObject content;
            const bool contentCandidate=reportUnmodeled
                && (dxfKeywordEquals(obj.name,"TABLECONTENT") || dxfKeywordEquals(obj.name,"ACDBTABLECONTENT"))
                && obj.m_version>=DRW::AC1021 && obj.m_version<=DRW::AC1032;
            const bool contentMatched=contentCandidate && dxfTableContent::Decoder(obj,*reader).decode(content);
            if ((reader->retainedByteBudget() && reader->retainedByteBudget()->exceeded())
                || reader->typedVariantNodeBudgetExceeded())
                return setError(DRW::BAD_CODE_PARSED);
            if (reportUnmodeled && captureDxfTableGeometryProjection(obj, geometry)) {
                // Body 330s are soft pointers, not additional object owners.
                // Correct the raw convenience field even for an explicit
                // null header owner followed by a non-null body reference.
                obj.parentHandle = geometry.parentHandle;
                iface->addTableGeometry(geometry);
            } else if (contentMatched) {
                obj.parentHandle=content.parentHandle;
                iface->addTableContent(content);
            } else if (reportUnmodeled) {
                auto* handler =
                    dynamic_cast<DRW_UnmodeledDxfObjectHandler*>(iface);
                if (handler != nullptr)
                    handler->addUnmodeledDxfObject(obj);
            }
            const auto* sourceHandler=dynamic_cast<const DRW_DxfResourceSourceHandler*>(iface);
            if(!reportUnmodeled&&dxfKeywordEquals(obj.name,"ACDBPLACEHOLDER")&&sourceHandler&&sourceHandler->wantsDxfResourceSource()) {
                const DRW_RawDxfObject original(std::move(obj));DxfResourcePublication view;
                view.kind=10u;view.phase=2u;view.source=&original;
                DxfResourcePublicationScope scope(reader->resourcePublication(),view);
                iface->addRawDxfObject(original);
            } else iface->addRawDxfObject(obj);
            return true;  //found new entity or ENDSEC, terminate
        }
        if (++pairCount > DRW::kMaxDxfApplicationGroupPairs)
            return setError(DRW::BAD_CODE_PARSED);
        if (!captureRawGroup(obj, code,
                             /*validateHandles=*/applicationDepth == 0 || code != 5,
                             /*selfHandle=*/applicationDepth == 0))
            return setError(DRW::BAD_CODE_PARSED);
        if (obj.groups.empty()
            || !updateRawDxfApplicationDepth(obj.groups.back(),
                                             applicationDepth))
            return setError(DRW::BAD_CODE_PARSED);
    }

    recordInvalidRawHandleDiagnostic();
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processRawEntity() {
    DRW_DBG("dxfRW::processRawEntity");
    int code;
    DRW_RawDxfObject ent;
    if (!copyRawDxfCarrierName(ent, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    DxfRawHandleLexemeScope handleLexemes(*reader);
    // Accumulate any cached proxy graphics (codes 92/160 + 310) via the common
    // entity parser so we can decode it into render primitives — same path as
    // the DWG reader.  proxyHost is a throwaway carrier; the raw object is still
    // delivered verbatim for round-trip.
    DRW_Point proxyHost;
    int applicationDepth = 0;
    bool commonProxyScope = true; // retains legacy streams without subclass markers
    std::size_t pairCount = 0;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            if (boundary == DxfEntityBoundary::Error
                || !acceptEntityCallbackBoundary()
                || applicationDepth != 0)
                return setError(DRW::BAD_READ_ENTITIES);
            if (requiresDxfSelfHandle(*reader) && !hasRawDxfSelfHandle(ent))
                return setError(DRW::BAD_READ_ENTITIES);
            if (proxyHost.proxyGraphics.size() >= 16
                && canDecodeProxyGraphics(*reader)) {
                dxfEntitiesDelivery::Sink::ProxyScope rendering(iface);
                DRW_ProxyGraphicDecoder::decode(
                    proxyHost.proxyGraphics, reader->getSourceVersion(),
                    *iface, proxyHost);
            }
            iface->addRawDxfEntity(ent);
            return true;  //found new entity, ENDSEC or ENDBLK, terminate
        }
        if (++pairCount > DRW::kMaxDxfApplicationGroupPairs)
            return setError(DRW::BAD_CODE_PARSED);
        // Keep raw capture authoritative. Parsing every group through a typed
        // entity parser is unsafe here: code 102 recursively consumes its
        // child records, so the raw stream would lose nested groups. Only
        // parse the common fields needed by the proxy decoder's draw state.
        if (applicationDepth == 0) {
            // Class-specific counts/chunks are opaque, not another common
            // proxy cache. A later repeated AcDbEntity marker cannot reopen
            // the closed common scope; application markers never reach here.
            if (code == 101
                || (code == 100 && reader->getStringView() != "AcDbEntity"))
                commonProxyScope = false;
            switch (code) {
            case DRW::dxfCode::HANDLE:
                // Code 5 is identity metadata for the raw carrier. Do not route
                // it through the proxy host: DRW_Entity::parseCode registers the
                // handle and would reject a later raw entity before captureRawGroup
                // can provide the duplicate-handle diagnostic.
                break;
            case DRW::dxfCode::LAYER:
            case 6:
            case DRW::dxfCode::COLOR:
            case DRW::dxfCode::LINEWEIGHT:
            case 67:
                if (!proxyHost.parseCode(code, reader))
                    return setError(DRW::BAD_CODE_PARSED);
                break;
            case 92:
            case 160:
            case 310:
                if (!commonProxyScope)
                    break;
                if (!proxyHost.parseCode(code, reader))
                    return setError(DRW::BAD_CODE_PARSED);
                break;
            default:
                break;
            }
        }
        if (!captureRawGroup(ent, code,
                             /*validateHandles=*/applicationDepth == 0 || code != 5,
                             /*selfHandle=*/applicationDepth == 0))
            return setError(DRW::BAD_CODE_PARSED);
        if (ent.groups.empty()
            || !updateRawDxfApplicationDepth(ent.groups.back(),
                                             applicationDepth))
            return setError(DRW::BAD_CODE_PARSED);
    }

    recordInvalidRawHandleDiagnostic();
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processProxyEntity() {
    DRW_DBG("dxfRW::processProxyEntity\n");
    int code;
    DRW_ProxyEntity entity;
    DRW_RawDxfObject raw;
    DxfProxyCapture capture;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    // Proxy records are retained as raw carriers. Keep DWG-width code-5
    // lexemes lossless even when the typed convenience handle is uint32_t.
    DxfRawHandleLexemeScope handleLexemes(*reader);
    std::size_t pairCount = 0;

    while (reader->readRec(&code)) {
        if (code == 0) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            if (boundary == DxfEntityBoundary::Error
                || !acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (capture.applicationDepth != 0)
                return setError(DRW::BAD_CODE_PARSED);
            if (!validateProxyDxfPayloads(capture))
                return setError(DRW::BAD_CODE_PARSED);
            if (requiresDxfSelfHandle(*reader) && !hasRawDxfSelfHandle(raw))
                return setError(DRW::BAD_READ_ENTITIES);

            entity.handle = raw.handle;
            entity.parentHandle = capture.hasOwner ? capture.ownerHandle
                                                   : static_cast<std::uint32_t>(DRW::NoHandle);
            raw.parentHandle = entity.parentHandle;
            if (!applyProxyDxfCapture(entity, std::move(capture)))
                return setError(DRW::BAD_READ_ENTITIES);
            entity.m_dxfRetainedStringLease = capture.retainedPayloadLease;
            if (entity.proxyGraphics.size() >= 16
                && canDecodeProxyGraphics(*reader)) {
                dxfEntitiesDelivery::Sink::ProxyScope rendering(iface);
                DRW_ProxyGraphicDecoder::decode(
                    entity.proxyGraphics, reader->getSourceVersion(),
                    *iface, entity);
            }
            iface->addProxyEntity(entity);
            iface->addRawDxfEntity(raw);
            return true;
        }
        if (++pairCount > DRW::kMaxDxfApplicationGroupPairs)
            return setError(DRW::BAD_CODE_PARSED);

        if (!captureRawGroup(raw, code,
                             /*validateHandles=*/capture.applicationDepth == 0 || code != 5,
                             /*selfHandle=*/capture.applicationDepth == 0))
            return setError(DRW::BAD_CODE_PARSED);
        if (raw.groups.empty()
            || !collectProxyDxfGroup(
                capture, raw.groups.back(), true,
                reader->retainedByteBudget())) {
            return setError(DRW::BAD_CODE_PARSED);
        }
        if (capture.applicationDepth == 0)
            applyProxyDxfCommon(entity, raw.groups.back());
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processProxyObject() {
    DRW_DBG("dxfRW::processProxyObject\n");
    int code;
    DRW_ProxyObject object;
    DRW_RawDxfObject raw;
    DxfProxyCapture capture;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    // Proxy records are retained as raw carriers. Keep DWG-width code-5
    // lexemes lossless even when the typed convenience handle is uint32_t.
    DxfRawHandleLexemeScope handleLexemes(*reader);
    std::size_t pairCount = 0;

    while (reader->readRec(&code)) {
        if (code == 0) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            if (boundary == DxfEntityBoundary::Error
                || boundary == DxfEntityBoundary::EndBlock)
                return setError(DRW::BAD_READ_OBJECTS);
            if (capture.applicationDepth != 0)
                return setError(DRW::BAD_CODE_PARSED);
            if (!validateProxyDxfPayloads(capture))
                return setError(DRW::BAD_CODE_PARSED);
            if (requiresDxfSelfHandle(*reader) && !hasRawDxfSelfHandle(raw))
                return setError(DRW::BAD_READ_OBJECTS);

            object.handle = raw.handle;
            object.parentHandle = capture.hasOwner ? capture.ownerHandle
                                                   : static_cast<std::uint32_t>(DRW::NoHandle);
            raw.parentHandle = object.parentHandle;
            applyProxyDxfCapture(object, std::move(capture));
            object.m_dxfRetainedStringLease = capture.retainedPayloadLease;
            iface->addProxyObject(object);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (++pairCount > DRW::kMaxDxfApplicationGroupPairs)
            return setError(DRW::BAD_CODE_PARSED);

        if (!captureRawGroup(raw, code,
                             /*validateHandles=*/capture.applicationDepth == 0 || code != 5,
                             /*selfHandle=*/capture.applicationDepth == 0))
            return setError(DRW::BAD_CODE_PARSED);
        if (raw.groups.empty()
            || !collectProxyDxfGroup(
                capture, raw.groups.back(), false,
                reader->retainedByteBudget())) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::writeRawDxfGroups(
    const std::vector<DRW_Variant>& groups,
    const std::vector<UTF8STRING>& rawValues,
    bool hasRawValues,
    DRW::Version sourceVersion,
    bool remapSourceHandles,
    bool useLegacyClassifier,
    bool sortEntsTableRecord,
    const std::vector<std::pair<std::size_t, std::string>>* stringOverrides,
    bool allowMaterialUnsignedColorValues,
    const std::vector<std::pair<std::size_t, std::int32_t>>*
        int32Overrides) {
    return writeRawDxfGroupsInternal(
        groups, rawValues, hasRawValues, sourceVersion, remapSourceHandles,
        useLegacyClassifier, sortEntsTableRecord, stringOverrides,
        allowMaterialUnsignedColorValues,
        /*allowVisualStyleUnsignedColorValues=*/false, int32Overrides);
}

bool dxfRW::writeRawDxfGroupsInternal(
    const std::vector<DRW_Variant>& groups,
    const std::vector<UTF8STRING>& rawValues,
    bool hasRawValues,
    DRW::Version sourceVersion,
    bool remapSourceHandles,
    bool useLegacyClassifier,
    bool sortEntsTableRecord,
    const std::vector<std::pair<std::size_t, std::string>>* stringOverrides,
    bool allowMaterialUnsignedColorValues,
    bool allowVisualStyleUnsignedColorValues,
    const std::vector<std::pair<std::size_t, std::int32_t>>*
        int32Overrides) {
    return writeRawDxfEntityGroups(
        groups, rawValues, hasRawValues, sourceVersion, remapSourceHandles,
        useLegacyClassifier, sortEntsTableRecord, -1, DRW::NoHandle, false,
        stringOverrides, allowMaterialUnsignedColorValues, int32Overrides,
        allowVisualStyleUnsignedColorValues);
}

bool dxfRW::writeRawDxfEntityGroups(
    const std::vector<DRW_Variant> &groups,
    const std::vector<UTF8STRING> &rawValues,
    bool hasRawValues,
    DRW::Version sourceVersion,
    bool remapSourceHandles,
    bool useLegacyClassifier,
    bool sortEntsTableRecord,
    int ownerOverrideGroupIndex,
    std::uint32_t emittedOwnerOverride,
    bool remapEntityXdataHandleReferences,
    const std::vector<std::pair<std::size_t, std::string>>* stringOverrides,
    bool allowMaterialUnsignedColorValues,
    const std::vector<std::pair<std::size_t, std::int32_t>>*
        int32Overrides,
    bool allowVisualStyleUnsignedColorValues) {
    if (!preflightDxfWrite()
        || (sourceVersion != DRW::UNKNOWNV && sourceVersion != version)) {
        m_writeError = true;
        return false;
    }
    const DxfClassifierProfile profile = useLegacyClassifier
        ? DxfClassifierProfile::LibreCadMasterLegacy
        : DxfClassifierProfile::StandaloneSafe;
    if (!validateRawDxfGroups(groups, rawValues, hasRawValues, binFile,
                              /*allowRecordBoundaries=*/true, profile,
                              allowMaterialUnsignedColorValues,
                              allowVisualStyleUnsignedColorValues)) {
        m_writeError = true;
        return false;
    }
    if (!binFile && hasRawValues
        && !hasRawSortEntsAgreement(groups, rawValues, sortEntsTableRecord))
        return failDxfWrite();
    if (stringOverrides != nullptr) {
        std::size_t previousIndex = 0u;
        bool hasPreviousIndex = false;
        for (const auto& override : *stringOverrides) {
            std::uint64_t parsedHandle = 0u;
            if (override.first >= groups.size()
                || (hasPreviousIndex && override.first <= previousIndex)
                || groups[override.first].type() != DRW_Variant::STRING
                || (groups[override.first].code() == 320
                    ? !parseRawDxfHandleLexeme(override.second, parsedHandle)
                    : groups[override.first].code() != 1
                        && groups[override.first].code() != 2
                        && groups[override.first].code() != 3
                        && groups[override.first].code() != 6
                        && groups[override.first].code() != 300))
                return failDxfWrite();
            previousIndex = override.first;
            hasPreviousIndex = true;
        }
    }
    if (int32Overrides != nullptr) {
        std::size_t previousIndex = 0u;
        bool hasPreviousIndex = false;
        for (const auto& override : *int32Overrides) {
            if (override.first >= groups.size()
                || (hasPreviousIndex && override.first <= previousIndex)
                || groups[override.first].type() != DRW_Variant::INTEGER
                || classifyDxfCode(groups[override.first].code(), profile)
                    != RawValType::Int32)
                return failDxfWrite();
            previousIndex = override.first;
            hasPreviousIndex = true;
        }
    }
    const auto resolveSortReference = [this, remapSourceHandles](
        const RawSortEntsScope& scope, const DRW_Variant& group,
        std::uint64_t& resolved) {
        if (!scope.isBlockOwner() && !scope.isEntityReference())
            return true;
        std::uint64_t source = 0;
        if (!parseRawDxfHandleLexeme(group.c_str(), source))
            return false;
        resolved = source;
        if (!remapSourceHandles)
            return true; // Preserve the existing raw-section namespace policy.
        // With no active entity namespace, raw 331 values (including wide or
        // unresolved values) remain transport, not evidence of graph closure.
        if (scope.isEntityReference()
            && !m_writingContext.sourceHandleToMintedMap.empty()) {
            // Active entity identity planning is 32-bit. Raw wide keys remain
            // opaque; wide references are transport-only without this map.
            if (source > std::numeric_limits<std::uint32_t>::max())
                return false;
            std::uint32_t entity = 0;
            if (!resolveSortEntsEntityHandle(static_cast<std::uint32_t>(source), entity))
                return false;
            resolved = entity;
        } else if (scope.isBlockOwner()
                   && source <= std::numeric_limits<std::uint32_t>::max()) {
            const auto block = m_sourceBlockRecordHandles.find(
                static_cast<std::uint32_t>(source));
            resolved = block != m_sourceBlockRecordHandles.end()
                ? block->second : remapObjectHandle(static_cast<std::uint32_t>(source));
            if (resolved == 0)
                return false;
        }
        return true;
    };
    RawSortEntsScope preflightScope(sortEntsTableRecord);
    for (const DRW_Variant& group : groups) {
        std::uint64_t resolved = 0;
        if (!preflightScope.accept(group)
            || !resolveSortReference(preflightScope, group, resolved))
            return failDxfWrite();
    }
    if (!preflightScope.complete())
        return failDxfWrite();

    auto writeString = [this, sourceVersion, profile](int code,
                                                      std::string_view value) {
        const bool textKind = dxfValueKindForCode(code, profile) == DxfValueKind::Str
            || dxfValueKindForCode(code, profile) == DxfValueKind::Unknown;
        const bool knownUtf8 = sourceVersion >= DRW::AC1021 && version >= DRW::AC1021;
        if ((textKind && !isDxfHandleCode(code) && !writer->preflightOpaqueText(value, knownUtf8))
            || !writer->writeRawString(code, value)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    auto writeInt16 = [this](int code, int value) {
        if (!writer->writeInt16(code, value)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    auto writeInt32 = [this](int code, int value) {
        if (!writer->writeInt32(code, value)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    auto writeBool = [this](int code, bool value) {
        if (!writer->writeBool(code, value)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    auto writeInt64 = [this](int code, std::int64_t value) {
        if (!writer->writeInt64(code, value)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    auto writeDouble = [this](int code, double value) {
        if (!writer->writeDouble(code, value)) {
            m_writeError = true;
            return false;
        }
        return true;
    };

    RawSortEntsScope groupScope(sortEntsTableRecord);
    int rawApplicationDepth = 0;
    bool rawXrecordData = false;
    int entityApplicationDepth = 0;
    bool entityXdata = false;
    std::size_t stringOverrideIndex = 0u;
    std::size_t int32OverrideIndex = 0u;
    for (std::size_t groupIndex = 0; groupIndex < groups.size();
         ++groupIndex) {
        const DRW_Variant &v = groups[groupIndex];
        if (!groupScope.accept(v))
            return failDxfWrite();
        if ((v.code() == 0 || v.code() == 100) && rawApplicationDepth == 0)
            rawXrecordData = v.code() == 100 && v.type() == DRW_Variant::STRING
                && std::string_view(v.c_str()) == "AcDbXrecord";
        if (v.code() == 102 && !rawXrecordData
            && !updateRawDxfApplicationDepth(v, rawApplicationDepth))
            return failDxfWrite();
        if (remapEntityXdataHandleReferences) {
            if (v.code() == 102) {
                entityXdata = false;
                if (!updateRawDxfApplicationDepth(v,
                                                  entityApplicationDepth))
                    return failDxfWrite();
            } else if (entityApplicationDepth == 0) {
                if (v.code() == 1001) {
                    entityXdata = true;
                } else if (entityXdata
                           && (v.code() < 1000 || v.code() > 1071)) {
                    entityXdata = false;
                }
            }
        }
        if (ownerOverrideGroupIndex >= 0
            && groupIndex
                == static_cast<std::size_t>(ownerOverrideGroupIndex)) {
            if (v.code() != 330 || emittedOwnerOverride == 0
                || emittedOwnerOverride == DRW::NoHandle
                || !writeString(
                    330, std::string_view(toHexStr(emittedOwnerOverride))))
                return failDxfWrite();
            continue;
        }
        if (stringOverrides != nullptr
            && stringOverrideIndex < stringOverrides->size()
            && groupIndex
                == (*stringOverrides)[stringOverrideIndex].first) {
            const std::string& replacement =
                (*stringOverrides)[stringOverrideIndex].second;
            const bool written = v.code() == 1 || v.code() == 2
                || v.code() == 3 || v.code() == 6 || v.code() == 300
                ? writer->writeUtf8String(
                    v.code(), std::string_view(replacement.data(),
                                               replacement.size()))
                : writeString(v.code(),
                    std::string_view(replacement.data(), replacement.size()));
            if (!written) {
                m_writeError = true;
                return failDxfWrite();
            }
            ++stringOverrideIndex;
            continue;
        }
        if (int32Overrides != nullptr
            && int32OverrideIndex < int32Overrides->size()
            && groupIndex
                == (*int32Overrides)[int32OverrideIndex].first) {
            if (!writeInt32(v.code(),
                    (*int32Overrides)[int32OverrideIndex].second))
                return failDxfWrite();
            ++int32OverrideIndex;
            continue;
        }
        if (remapEntityXdataHandleReferences && entityApplicationDepth == 0
            && entityXdata && v.code() == 1005) {
            std::uint64_t source = 0;
            if (v.type() != DRW_Variant::STRING || v.c_str() == nullptr
                || !parseRawDxfHandleLexeme(v.c_str(), source)
                || source > std::numeric_limits<std::uint32_t>::max())
                return failDxfWrite();
            std::uint32_t emitted = static_cast<std::uint32_t>(source);
            if (source != 0) {
                emitted = m_referenceResolver
                    ? resolveReference(static_cast<std::uint32_t>(source))
                    : remapObjectHandle(static_cast<std::uint32_t>(source));
                if (emitted == 0 || emitted == DRW::NoHandle
                    || writer->recordHandleCount(emitted) != 1u)
                    return failDxfWrite();
            }
            if (source == 0 || emitted == source) {
                const std::string_view value =
                    hasRawValues && groupIndex < rawValues.size()
                        ? std::string_view(rawValues[groupIndex].data(),
                                           rawValues[groupIndex].size())
                        : std::string_view(v.c_str());
                if (!writeString(1005, value))
                    return failDxfWrite();
            } else {
                const std::string replacement = toHexStr(emitted);
                if (!writeString(1005, replacement))
                    return failDxfWrite();
            }
            continue;
        }
        if (groupScope.isBlockOwner() || groupScope.isEntityReference()) {
            std::uint64_t source = 0;
            std::uint64_t resolved = 0;
            if (!parseRawDxfHandleLexeme(v.c_str(), source)
                || !resolveSortReference(groupScope, v, resolved))
                return failDxfWrite();
            if (resolved != source) {
                if (!writeString(
                        v.code(), std::string_view(
                            DxfNumeric::formatHex(resolved))))
                    return false;
                continue;
            }
        }
        // Apply the structural-collision handle remap to handle-reference codes.
        // The value is a hex handle string; if it names a remapped handle, emit
        // the replacement so this object (and every reference to a remapped
        // object) stays internally consistent.
        // A wide self handle needs a census for the seed. The semantic
        // source-reference resolver remains 32-bit, so wide relationships
        // cannot be claimed as remapped, even when a census is active.
        const bool opaqueFive = v.code() == 5 &&
                                (rawApplicationDepth != 0 || groupScope.isSortKey());
        const bool trackedSelf = writer->recordInventoryEnabled() &&
                                 (v.code() == 5 || v.code() == 105);
        const bool transportOnlyWideSortReference =
            groupScope.isEntityReference()
            && m_writingContext.sourceHandleToMintedMap.empty();
        if (m_dxfWriteAttemptActive && !trackedSelf && !opaqueFive &&
            !transportOnlyWideSortReference &&
            v.type() == DRW_Variant::STRING && v.c_str() != nullptr &&
            isDxfTranslatedHandleCode(v.code())) {
            std::uint64_t source = 0;
            if (!parseRawDxfHandleLexeme(v.c_str(), source) ||
                source > std::numeric_limits<std::uint32_t>::max())
                return failDxfWrite();
        }
        const bool opaqueSortReference =
            (v.code() == 330 || v.code() == 331)
            && groupScope.isOpaqueHandleReference()
            && !groupScope.isBlockOwner()
            && !groupScope.isEntityReference();
        if (v.type() == DRW_Variant::STRING
            && isDxfTranslatedHandleCode(v.code()) && !groupScope.isSortKey()
            && !opaqueSortReference && !(v.code() == 5 && rawApplicationDepth != 0)) {
            const std::string_view s(v.c_str());
            std::uint32_t parsed = 0;
            if (DxfHex::parse(s.data(), s.data() + s.size(), parsed)) {
                std::uint32_t remapped = parsed;
                bool hasStructuralRemap = false;
                const auto structural = m_handleRemap.find(parsed);
                if (structural != m_handleRemap.end()) {
                    remapped = structural->second;
                    hasStructuralRemap = true;
                } else {
                    const auto sourceBlockRecord =
                        m_sourceBlockRecordHandles.find(parsed);
                    if (sourceBlockRecord != m_sourceBlockRecordHandles.end()) {
                        remapped = sourceBlockRecord->second;
                        hasStructuralRemap = true;
                    }
                }
                if (!hasStructuralRemap) {
                    const auto blockRecord =
                        m_dxfWriteHandleRemap.find(parsed);
                    if (blockRecord != m_dxfWriteHandleRemap.end()) {
                        remapped = blockRecord->second;
                        hasStructuralRemap = true;
                    }
                }
                if (!hasStructuralRemap && remapSourceHandles) {
                    // Use the same final namespace as typed references,
                    // including planned GROUPs and already-emitted objects.
                    // Raw sections with remapSourceHandles=false keep their
                    // existing structural-only transport policy.
                    remapped = remapObjectHandle(parsed);
                }
                if (remapped != parsed) {
                    if (!writeString(
                            v.code(),
                            std::string_view(toHexStr(remapped))))
                        return false;
                    continue;
                }
            }
        }
        bool written = false;
        if (!binFile && hasRawValues && groupIndex < rawValues.size()) {
            const std::string& rawValue = rawValues[groupIndex];
            written = writeString(
                v.code(), std::string_view(rawValue.data(), rawValue.size()));
        }
        if (written)
            continue;
        switch (v.type()) {
        case DRW_Variant::STRING:
            written = writeString(v.code(), std::string_view(v.c_str()));
            break;
        case DRW_Variant::INTEGER: {
            switch (classifyDxfCode(v.code(), profile)) {
            case RawValType::Int16:
                written = writeInt16(v.code(), v.i_val());
                break;
            case RawValType::Int32:
                written = writeInt32(v.code(), v.i_val());
                break;
            case RawValType::Bool:
                written = writeBool(v.code(), v.i_val() != 0);
                break;
            default:
                m_writeError = true;
                break;
            }
            break;
        }
        case DRW_Variant::INTEGER64:
            if (((allowMaterialUnsignedColorValues
                  && (v.code() == 90 || v.code() == 91 || v.code() == 92))
                 || (allowVisualStyleUnsignedColorValues
                     && v.code() >= 421 && v.code() <= 425))
                && v.i64_val() >= 0
                && static_cast<std::uint64_t>(v.i64_val())
                    <= std::numeric_limits<std::uint32_t>::max()) {
                const std::uint32_t color =
                    static_cast<std::uint32_t>(v.i64_val());
                if (binFile) {
                    written = writeInt32(
                        v.code(), dxfSignedInt32BitPattern(color));
                } else {
                    const std::string decimal = std::to_string(color);
                    written = writeString(
                        v.code(), std::string_view(decimal.data(),
                                                   decimal.size()));
                }
            } else if (classifyDxfCode(v.code(), profile)
                       == RawValType::Int64) {
                written = writeInt64(v.code(), v.i64_val());
            } else {
                m_writeError = true;
            }
            break;
        case DRW_Variant::DOUBLE:
            if (classifyDxfCode(v.code(), profile) == RawValType::Dbl)
                written = writeDouble(v.code(), v.d_val());
            else
                m_writeError = true;
            break;
        default:
            m_writeError = true;
            break;
        }
        if (!written)
            return false;
    }
    return (stringOverrides == nullptr
            || stringOverrideIndex == stringOverrides->size())
        && (int32Overrides == nullptr
            || int32OverrideIndex == int32Overrides->size());
}

bool dxfRW::writeRawDxfObject(DRW_RawDxfObject *obj) {
    return writeRawDxfObjectInternal(obj, DRW::NoHandle, nullptr);
}

bool dxfRW::writeRawDxfObject(DRW_RawDxfObject *obj,
                              std::uint32_t ownerOverride) {
    return writeRawDxfObjectInternal(obj, ownerOverride, nullptr);
}

bool dxfRW::writeRawDxfObjectWithStringOverrides(
        DRW_RawDxfObject *obj,
        const std::vector<std::pair<std::size_t, std::string>>& overrides) {
    return writeRawDxfObjectInternal(obj, DRW::NoHandle, &overrides);
}

bool dxfRW::writeRawDxfObjectWithStringAndInt32Overrides(
        DRW_RawDxfObject *obj,
        const std::vector<std::pair<std::size_t, std::string>>& stringOverrides,
        const std::vector<std::pair<std::size_t, std::int32_t>>& int32Overrides) {
    return writeRawDxfObjectInternal(obj, DRW::NoHandle, &stringOverrides,
                                     &int32Overrides);
}

bool dxfRW::writeRawDxfObjectInternal(
        DRW_RawDxfObject *obj, std::uint32_t ownerOverride,
        const std::vector<std::pair<std::size_t, std::string>>*
            stringOverrides,
        const std::vector<std::pair<std::size_t, std::int32_t>>*
            int32Overrides) {
    if (!preflightDxfWrite() || obj == nullptr
        || (obj->m_version != DRW::UNKNOWNV && obj->m_version != version)) {
        m_writeError = true;
        return false;
    }
    const DxfClassifierProfile profile = writer->classifierProfile();
    const bool allowMaterialUnsignedColorValues =
        dxfKeywordEquals(obj->name, "MATERIAL");
    const bool allowVisualStyleUnsignedColorValues =
        dxfKeywordEquals(obj->name, "VISUALSTYLE");
    if (obj->name.empty()) {
        m_writeError = true;
        return false;
    }
    const std::uint32_t emittedRawHandle = remapObjectHandle(obj->handle);
    const bool rawDictionaryName = dxfKeywordEquals(obj->name, "DICTIONARYWDFLT")
        || dxfKeywordEquals(obj->name, "ACDBDICTIONARYWDFLT");
    const bool rawPlaceholderName = dxfKeywordEquals(obj->name, "ACDBPLACEHOLDER");
    const bool selectedCallerPlotDictionary =
        m_dxfCallerPlotDictionaryTarget != 0u
        && (emittedRawHandle == m_dxfCallerPlotDictionaryTarget
            || obj->handle == m_dxfCallerPlotDictionarySource);
    const bool selectedCallerPlotPlaceholder =
        m_dxfCallerPlotPlaceholderTarget != 0u
        && (emittedRawHandle == m_dxfCallerPlotPlaceholderTarget
            || obj->handle == m_dxfCallerPlotPlaceholderSource);
    RawCallerPlotStyleRecord callerPlotRecord;
    std::vector<std::uint32_t> callerPlotReactorTargets;
    if (selectedCallerPlotDictionary || selectedCallerPlotPlaceholder) {
        const bool dictionary = selectedCallerPlotDictionary;
        const std::uint32_t expectedSource = dictionary
            ? m_dxfCallerPlotDictionarySource
            : m_dxfCallerPlotPlaceholderSource;
        const std::uint32_t expectedTarget = dictionary
            ? m_dxfCallerPlotDictionaryTarget
            : m_dxfCallerPlotPlaceholderTarget;
        if (selectedCallerPlotDictionary && selectedCallerPlotPlaceholder)
            return failDxfWrite();
        if (version <= DRW::AC1014 || obj->handle != expectedSource
            || emittedRawHandle != expectedTarget
            || !(dictionary ? rawDictionaryName : rawPlaceholderName)
            || (dictionary ? m_dxfCallerPlotDictionaryWritten
                           : m_dxfCallerPlotPlaceholderWritten)) {
            return failDxfWrite();
        }
        if (!inspectRawCallerPlotStyleRecord(*obj, dictionary, callerPlotRecord)) {
            return failDxfWrite();
        }
        if (callerPlotRecord.self != obj->handle
            || callerPlotRecord.owner != obj->parentHandle)
            return failDxfWrite();
        if (dictionary) {
            if (remapObjectHandle(callerPlotRecord.owner) != 0xCu
                || callerPlotRecord.normal
                    != m_dxfCallerPlotPlaceholderSource
                || callerPlotRecord.defaultEntry
                    != m_dxfCallerPlotPlaceholderSource
                || remapObjectHandle(callerPlotRecord.normal)
                    != m_dxfCallerPlotPlaceholderTarget
                || remapObjectHandle(callerPlotRecord.defaultEntry)
                    != m_dxfCallerPlotPlaceholderTarget)
                return failDxfWrite();
        } else if (remapObjectHandle(callerPlotRecord.owner)
                       != m_dxfCallerPlotDictionaryTarget) {
            return failDxfWrite();
        }
        try {
            callerPlotReactorTargets.reserve(callerPlotRecord.reactors.size());
            for (const std::uint32_t source : callerPlotRecord.reactors) {
                const std::uint32_t target = remapObjectHandle(source);
                if (target == 0u || target == DRW::NoHandle)
                    return failDxfWrite();
                callerPlotReactorTargets.push_back(target);
            }
        } catch (...) {
            return failDxfWrite();
        }
    }
    std::size_t failedGroupIndex = obj->groups.size();
    if (!validateRawDxfGroups(obj->groups, obj->rawValues,
                              obj->hasRawValues, binFile,
                              /*allowRecordBoundaries=*/false, profile,
                              allowMaterialUnsignedColorValues,
                              allowVisualStyleUnsignedColorValues,
                              &failedGroupIndex)) {
        std::string message =
            "captured raw object groups failed the active DXF value profile";
        if (failedGroupIndex < obj->groups.size()) {
            message += " at index " + std::to_string(failedGroupIndex)
                + " (group code "
                + std::to_string(obj->groups[failedGroupIndex].code())
                + ")";
        }
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "raw-object-group-validation",
            message.c_str(),
            0, false, obj->handle, obj->handle != 0u);
        m_writeError = true;
        return false;
    }
    if (requiresDxfSelfHandle(version) && !hasRawDxfSelfHandle(*obj)) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "raw-object-self-handle",
            "captured raw object lacks a unique valid self-handle group",
            0, false, obj->handle, obj->handle != 0u);
        m_writeError = true;
        return false;
    }
    std::size_t ownerGroupIndex = obj->groups.size();
    std::size_t ownerGroupCount = 0;
    std::uint64_t sourceOwner = 0;
    const bool isSunCarrier = dxfKeywordEquals(obj->name, "SUN")
        || dxfKeywordEquals(obj->name, "ACDBSUN");
    if (isSunCarrier && ownerOverride == DRW::NoHandle) {
        m_writeError = true;
        return false;
    }
    if (ownerOverride != DRW::NoHandle) {
        const bool sunWasResolved = std::find(
            m_resolvedSunHandles.begin(), m_resolvedSunHandles.end(),
            obj->handle) != m_resolvedSunHandles.end();
        const bool ownerWasEmitted =
            m_writingContext.sourceHandleToWrittenTableMap.count(
                ownerOverride) != 0
            || m_writingContext.sourceHandleToMintedMap.count(
                ownerOverride) != 0;
        if (!isSunCarrier || !sunWasResolved || !ownerWasEmitted) {
            m_writeError = true;
            return false;
        }
        for (std::size_t index = 0; index < obj->groups.size(); ++index) {
            const DRW_Variant& group = obj->groups[index];
            if (group.code() != 330)
                continue;
            ++ownerGroupCount;
            ownerGroupIndex = index;
            if (group.type() != DRW_Variant::STRING
                || group.c_str() == nullptr
                || !parseRawDxfHandleLexeme(group.c_str(), sourceOwner)) {
                m_writeError = true;
                return false;
            }
        }
        if (ownerOverride == 0 || ownerOverride == DRW::NoHandle
            || ownerOverride != obj->parentHandle || ownerGroupCount != 1u
            || sourceOwner != ownerOverride) {
            m_writeError = true;
            return false;
        }
    }
    auto writeString = [this](int code, std::string_view value) {
        if (!writer->writeString(code, value)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    RecordStateScope state(*this);
    DxfWriterRecordScope record(*writer);
    const std::string_view outputRecordName = selectedCallerPlotDictionary
        ? std::string_view("ACDBDICTIONARYWDFLT")
        : std::string_view(obj->name.data(), obj->name.size());
    if (!writer->preflightOpaqueText(outputRecordName,
            obj->m_version >= DRW::AC1021 && version >= DRW::AC1021)
        || !writeString(0, outputRecordName))
        return false;
    const std::uint32_t emittedOwner = ownerOverride == DRW::NoHandle
        ? static_cast<std::uint32_t>(DRW::NoHandle)
        : remapObjectHandle(ownerOverride);
    if (ownerOverride != DRW::NoHandle
        && (emittedOwner == 0 || emittedOwner == DRW::NoHandle)) {
        m_writeError = true;
        return false;
    }
    const bool wroteGroups = ownerOverride == DRW::NoHandle
        ? writeRawDxfGroupsInternal(
              obj->groups, obj->rawValues, obj->hasRawValues,
              obj->m_version, /*remapSourceHandles=*/true,
              profile == DxfClassifierProfile::LibreCadMasterLegacy,
              dxfKeywordEquals(obj->name, "SORTENTSTABLE"), stringOverrides,
              allowMaterialUnsignedColorValues,
              allowVisualStyleUnsignedColorValues, int32Overrides)
        : writeRawDxfEntityGroups(
              obj->groups, obj->rawValues, obj->hasRawValues,
              obj->m_version, /*remapSourceHandles=*/true,
              profile == DxfClassifierProfile::LibreCadMasterLegacy,
              dxfKeywordEquals(obj->name, "SORTENTSTABLE"),
              static_cast<int>(ownerGroupIndex), emittedOwner,
              /*remapEntityXdataHandleReferences=*/false,
              stringOverrides,
              /*allowMaterialUnsignedColorValues=*/false, int32Overrides);
    if (!wroteGroups) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Objects,
            DRW::OperationCause::WriteFailure,
            "raw-object-group-serialization",
            "captured raw object group sequence could not be serialized",
            0, false, obj->handle, obj->handle != 0u);
        return false;
    }
    if (!preflightDxfWrite()) {
        m_writeError = true;
        return false;
    }
    if (selectedCallerPlotDictionary || selectedCallerPlotPlaceholder) {
        if (!promoteMintedDxfWriteObjectIdentity(obj->handle, emittedRawHandle)
            || !bindDxfWriteSourceObjectHandle(obj->handle, emittedRawHandle))
            return failDxfWrite();
    }
    if (!record.commit()) {
        m_writeError = true;
        return false;
    }
    if (selectedCallerPlotDictionary || selectedCallerPlotPlaceholder) {
        try {
            m_dxfCallerPlotReactorTargets.insert(
                m_dxfCallerPlotReactorTargets.end(),
                callerPlotReactorTargets.begin(), callerPlotReactorTargets.end());
        } catch (...) {
            return failDxfWrite();
        }
        if (selectedCallerPlotDictionary)
            m_dxfCallerPlotDictionaryWritten = true;
        else
            m_dxfCallerPlotPlaceholderWritten = true;
    }
    state.commit();
    return true;
}

bool dxfRW::writeRawDxfEntity(DRW_RawDxfObject *entity,
                              std::uint32_t ownerOverride) {
    const auto rejectRawEntity = [this](const char* detail) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "raw-entity-replay-profile", detail);
        return failDxfWrite();
    };
    if (!preflightDxfWrite() || entity == nullptr
        || (entity->m_version != DRW::UNKNOWNV
            && entity->m_version != version))
        return rejectRawEntity(
            "raw entity is null or its source DXF version differs from target");
    const DxfClassifierProfile profile = writer->classifierProfile();
    if (entity->name.empty() || entity->handle == 0
        || !validateRawDxfGroups(entity->groups, entity->rawValues,
                                 entity->hasRawValues, binFile,
                                 /*allowRecordBoundaries=*/false, profile)
        || !hasRawDxfSelfHandle(*entity))
        return rejectRawEntity(
            "raw entity has invalid identity, name, or group encoding");

    std::size_t ownerGroupIndex = entity->groups.size();
    std::size_t selfHandleIndex = entity->groups.size();
    std::size_t ownerGroupCount = 0;
    std::size_t selfHandleCount = 0;
    std::uint64_t sourceOwner = 0;
    std::uint64_t sourceSelf = 0;
    int applicationDepth = 0;
    bool inXdata = false;
    for (std::size_t index = 0; index < entity->groups.size(); ++index) {
        const DRW_Variant& group = entity->groups[index];
        if (group.code() == 102) {
            inXdata = false;
            const char* marker = group.type() == DRW_Variant::STRING
                ? group.c_str() : nullptr;
            if (marker == nullptr)
                return rejectRawEntity(
                    "raw entity application-group marker is not text");
            if (marker[0] == '}' && applicationDepth > 0)
                --applicationDepth;
            else if (marker[0] == '{' && marker[1] != '\0')
                ++applicationDepth;
            else
                return rejectRawEntity(
                    "raw entity application-group delimiters are unbalanced");
            continue;
        }
        // Unknown 102 application groups may assign meanings to handle-like
        // codes that differ from the standard DXF pointer roles. Do not
        // rewrite such data without a parsed application-specific contract.
        if (applicationDepth != 0
            && isDxfTranslatedHandleCode(group.code()))
            return rejectRawEntity(
                "raw entity has an unqualified handle inside application data");
        if (applicationDepth != 0)
            continue;
        if (group.code() == 1001) {
            inXdata = true;
            continue;
        }
        if (inXdata && group.code() >= 1000 && group.code() <= 1071) {
            if (group.code() == 1005) {
                std::uint64_t source = 0;
                if (group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr
                    || !parseRawDxfHandleLexeme(group.c_str(), source)
                    || source > std::numeric_limits<std::uint32_t>::max())
                    return rejectRawEntity(
                        "raw entity XDATA has an invalid 1005 handle");
                if (source != 0) {
                    const std::uint32_t sourceHandle =
                        static_cast<std::uint32_t>(source);
                    if (m_writingContext.ambiguousSourceHandles.count(
                            sourceHandle) != 0)
                        return rejectRawEntity(
                            "raw entity XDATA 1005 target is ambiguous");
                    const std::uint32_t emitted = m_referenceResolver
                        ? resolveReference(sourceHandle)
                        : remapObjectHandle(sourceHandle);
                    if (emitted == 0 || emitted == DRW::NoHandle
                        || writer->recordHandleCount(emitted) != 1u)
                        return rejectRawEntity(
                            "raw entity XDATA 1005 target is not uniquely emitted yet");
                }
            }
            continue;
        }
        inXdata = false;
        if (group.code() == 5) {
            ++selfHandleCount;
            selfHandleIndex = index;
            if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr
                || !parseRawDxfHandleLexeme(group.c_str(), sourceSelf))
                return rejectRawEntity(
                    "raw entity has an invalid self-handle group");
        } else if (group.code() == 330) {
            ++ownerGroupCount;
            ownerGroupIndex = index;
            if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr
                || !parseRawDxfHandleLexeme(group.c_str(), sourceOwner))
                return rejectRawEntity(
                    "raw entity has an invalid owner-handle group");
        }
    }
    if (selfHandleCount != 1u || selfHandleIndex == entity->groups.size()
        || sourceSelf != entity->handle || sourceOwner != entity->parentHandle
        || ownerGroupCount > 1u)
        return rejectRawEntity(
            "raw entity self/owner identity is ambiguous or inconsistent");
    const bool requiresEntityOwner = version > DRW::AC1014;
    const bool hasOwnerOverride = ownerOverride != DRW::NoHandle;
    if ((requiresEntityOwner
         && (ownerGroupCount != 1u || !hasOwnerOverride))
        || (hasOwnerOverride && ownerGroupCount != 1u)) {
        return rejectRawEntity(
            (std::string("raw entity owner is missing or cannot be resolved: groups=")
             + std::to_string(ownerGroupCount) + " source="
             + std::to_string(entity->parentHandle) + " output="
             + std::to_string(ownerOverride)).c_str());
    }
    // Retain common material347 and the existing348 carrier with the same remapping as typed
    // entities. The facade checks its rooted provider and actual output before
    // publication. This is transport, not native semantics for custom bodies;
    // every other unqualified translated reference remains refused here.
    int referenceApplicationDepth = 0;
    bool referenceInXdata = false, referenceCommonEntity = false;
    unsigned commonReferenceFields[2] = {0u,0u};
    for (std::size_t index = 0; index < entity->groups.size(); ++index) {
        const DRW_Variant& group = entity->groups[index];
        if (group.code() == 102) {
            referenceInXdata = false;
            if (!updateRawDxfApplicationDepth(
                    group, referenceApplicationDepth))
                return rejectRawEntity(
                    "raw entity application-group delimiters are invalid");
            continue;
        }
        if (referenceApplicationDepth != 0) {
            if (isDxfTranslatedHandleCode(group.code()))
                return rejectRawEntity(
                    "raw entity has an unqualified handle inside application data");
            continue;
        }
        if (group.code() == 1001)
            referenceInXdata = true;
        else if (referenceInXdata
                 && (group.code() < 1000 || group.code() > 1071))
            referenceInXdata = false;
        if (group.code() == 100) {
            referenceCommonEntity = group.type() == DRW_Variant::STRING
                && group.content.s != nullptr && *group.content.s == "AcDbEntity";
        }
        if (referenceCommonEntity && (group.code() == 347 || group.code() == 348)) {
            std::uint64_t target = 0u;
            if (++commonReferenceFields[group.code()-347] != 1u || version <= DRW::AC1018
                || group.type() != DRW_Variant::STRING || group.c_str() == nullptr
                || !parseRawDxfHandleLexeme(group.c_str(), target)
                || target > std::numeric_limits<std::uint32_t>::max())
                return rejectRawEntity("raw common material/style reference is ambiguous or invalid");
            continue;
        }
        if (index != selfHandleIndex && index != ownerGroupIndex
            && isDxfTranslatedHandleCode(group.code())
            && !(referenceInXdata && group.code() == 1005))
            return rejectRawEntity(
                "raw entity contains a handle reference without qualified graph closure");
    }

    const std::uint32_t sourceHandle = entity->handle;
    if (m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0
        || m_writingContext.writtenSourceEntityHandles.count(sourceHandle) != 0)
        return rejectRawEntity(
            "raw entity source handle is ambiguous or already emitted");
    std::uint32_t emittedHandle = remapObjectHandle(sourceHandle);
    const auto existing = m_writingContext.sourceHandleToMintedMap.find(
        sourceHandle);
    if (existing != m_writingContext.sourceHandleToMintedMap.end())
        emittedHandle = existing->second;
    if (emittedHandle == 0 || emittedHandle == DRW::NoHandle)
        return rejectRawEntity("raw entity output handle is invalid");
    if (isDxfFixedOutputHandle(emittedHandle))
        return rejectRawEntity(
            "raw entity output handle collides with a fixed DXF record");

    RecordStateScope state(*this);
    DxfWriterRecordScope record(*writer);
    if (!bindSourceEntityHandle(sourceHandle, emittedHandle))
        return rejectRawEntity(
            "raw entity source/output identity binding is ambiguous");
    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    if (m_recordStateScopeDepth != 0) {
        m_dxfWriteMutations.push_back({
            DxfWriteMutationKind::WrittenSourceEntityHandleInsert,
            {}, sourceHandle, 0, false});
    }
    try {
        const auto inserted =
            m_writingContext.writtenSourceEntityHandles.insert(sourceHandle);
        if (!inserted.second) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            return rejectRawEntity(
                "raw entity source identity was already recorded as written");
        }
    } catch (...) {
        m_dxfWriteMutations.resize(mutationCheckpoint);
        throw;
    }
    if (!writer->preflightOpaqueText(entity->name,
            entity->m_version >= DRW::AC1021 && version >= DRW::AC1021)
        || !writer->writeString(0, entity->name)
        || !writeRawDxfEntityGroups(
            entity->groups, entity->rawValues, entity->hasRawValues,
            entity->m_version, /*remapSourceHandles=*/true,
            profile == DxfClassifierProfile::LibreCadMasterLegacy, /*sortEntsTableRecord=*/false,
            hasOwnerOverride ? static_cast<int>(ownerGroupIndex) : -1,
            ownerOverride, /*remapEntityXdataHandleReferences=*/true,
            /*stringOverrides=*/nullptr,
            /*allowMaterialUnsignedColorValues=*/false)
        || !preflightDxfWrite() || !record.commit())
        return rejectRawEntity(
            "raw entity groups could not be committed to the DXF stream");
    state.commit();
    return true;
}
