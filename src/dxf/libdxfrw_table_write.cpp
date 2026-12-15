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
struct DxfDimstyleVariableSpec {
    int code;
    DRW_Variant::TYPE type;
    DRW::Version minimumVersion;
};
}

namespace {
constexpr DxfDimstyleVariableSpec kDxfDimstyleVariableSpecs[] = {
    {3, DRW_Variant::STRING, DRW::AC1009},
    {4, DRW_Variant::STRING, DRW::AC1009},
    {5, DRW_Variant::STRING, DRW::AC1009},
    {6, DRW_Variant::STRING, DRW::AC1009},
    {7, DRW_Variant::STRING, DRW::AC1009},
    {40, DRW_Variant::DOUBLE, DRW::AC1009},
    {41, DRW_Variant::DOUBLE, DRW::AC1009},
    {42, DRW_Variant::DOUBLE, DRW::AC1009},
    {43, DRW_Variant::DOUBLE, DRW::AC1009},
    {44, DRW_Variant::DOUBLE, DRW::AC1009},
    {45, DRW_Variant::DOUBLE, DRW::AC1009},
    {46, DRW_Variant::DOUBLE, DRW::AC1009},
    {47, DRW_Variant::DOUBLE, DRW::AC1009},
    {48, DRW_Variant::DOUBLE, DRW::AC1009},
    {49, DRW_Variant::DOUBLE, DRW::AC1021},
    {50, DRW_Variant::DOUBLE, DRW::AC1021},
    {69, DRW_Variant::INTEGER, DRW::AC1021},
    {70, DRW_Variant::INTEGER, DRW::AC1021},
    {71, DRW_Variant::INTEGER, DRW::AC1009},
    {72, DRW_Variant::INTEGER, DRW::AC1009},
    {73, DRW_Variant::INTEGER, DRW::AC1009},
    {74, DRW_Variant::INTEGER, DRW::AC1009},
    {75, DRW_Variant::INTEGER, DRW::AC1009},
    {76, DRW_Variant::INTEGER, DRW::AC1009},
    {77, DRW_Variant::INTEGER, DRW::AC1009},
    {78, DRW_Variant::INTEGER, DRW::AC1009},
    {79, DRW_Variant::INTEGER, DRW::AC1015},
    {90, DRW_Variant::INTEGER, DRW::AC1021},
    {140, DRW_Variant::DOUBLE, DRW::AC1009},
    {141, DRW_Variant::DOUBLE, DRW::AC1009},
    {142, DRW_Variant::DOUBLE, DRW::AC1009},
    {143, DRW_Variant::DOUBLE, DRW::AC1009},
    {144, DRW_Variant::DOUBLE, DRW::AC1009},
    {145, DRW_Variant::DOUBLE, DRW::AC1009},
    {146, DRW_Variant::DOUBLE, DRW::AC1009},
    {147, DRW_Variant::DOUBLE, DRW::AC1009},
    {148, DRW_Variant::DOUBLE, DRW::AC1015},
    {170, DRW_Variant::INTEGER, DRW::AC1009},
    {171, DRW_Variant::INTEGER, DRW::AC1009},
    {172, DRW_Variant::INTEGER, DRW::AC1009},
    {173, DRW_Variant::INTEGER, DRW::AC1009},
    {174, DRW_Variant::INTEGER, DRW::AC1009},
    {175, DRW_Variant::INTEGER, DRW::AC1009},
    {176, DRW_Variant::INTEGER, DRW::AC1009},
    {177, DRW_Variant::INTEGER, DRW::AC1009},
    {178, DRW_Variant::INTEGER, DRW::AC1009},
    {179, DRW_Variant::INTEGER, DRW::AC1015},
    {270, DRW_Variant::INTEGER, DRW::AC1012},
    {271, DRW_Variant::INTEGER, DRW::AC1012},
    {272, DRW_Variant::INTEGER, DRW::AC1012},
    {273, DRW_Variant::INTEGER, DRW::AC1012},
    {274, DRW_Variant::INTEGER, DRW::AC1012},
    {275, DRW_Variant::INTEGER, DRW::AC1012},
    {276, DRW_Variant::INTEGER, DRW::AC1015},
    {277, DRW_Variant::INTEGER, DRW::AC1015},
    {278, DRW_Variant::INTEGER, DRW::AC1015},
    {279, DRW_Variant::INTEGER, DRW::AC1015},
    {280, DRW_Variant::INTEGER, DRW::AC1012},
    {281, DRW_Variant::INTEGER, DRW::AC1012},
    {282, DRW_Variant::INTEGER, DRW::AC1012},
    {283, DRW_Variant::INTEGER, DRW::AC1012},
    {284, DRW_Variant::INTEGER, DRW::AC1012},
    {285, DRW_Variant::INTEGER, DRW::AC1012},
    {286, DRW_Variant::INTEGER, DRW::AC1012},
    {287, DRW_Variant::INTEGER, DRW::AC1012},
    {288, DRW_Variant::INTEGER, DRW::AC1012},
    {289, DRW_Variant::INTEGER, DRW::AC1015},
    {290, DRW_Variant::INTEGER, DRW::AC1021},
    {295, DRW_Variant::INTEGER, DRW::AC1024},
    {340, DRW_Variant::STRING, DRW::AC1012},
    {341, DRW_Variant::STRING, DRW::AC1015},
    {342, DRW_Variant::STRING, DRW::AC1015},
    {343, DRW_Variant::STRING, DRW::AC1015},
    {344, DRW_Variant::STRING, DRW::AC1015},
    {345, DRW_Variant::STRING, DRW::AC1021},
    {346, DRW_Variant::STRING, DRW::AC1021},
    {347, DRW_Variant::STRING, DRW::AC1021},
    {371, DRW_Variant::INTEGER, DRW::AC1015},
    {372, DRW_Variant::INTEGER, DRW::AC1015},
};
}

namespace {
int closestDxfAci(std::int32_t rgb24) noexcept;
}
namespace {
int dxfLayerColor(const DRW_Layer& layer) noexcept;
}
namespace {
bool samePendingDxfTableReferences(const DRW_TableEntry& left, const DRW_TableEntry& right);
}
namespace {
bool dxfDimstyleVariableIsBoolean(int code);
}
namespace {
const DxfDimstyleVariableSpec* findDxfDimstyleVariableSpec(int code);
}

namespace {
int closestDxfAci(std::int32_t rgb24) noexcept{
    const std::uint32_t rgb = static_cast<std::uint32_t>(rgb24) & 0xFFFFFFu;
    const int red = static_cast<int>((rgb >> 16) & 0xFFu);
    const int green = static_cast<int>((rgb >> 8) & 0xFFu);
    const int blue = static_cast<int>(rgb & 0xFFu);
    int closestIndex = 1;
    int closestDistance = std::numeric_limits<int>::max();
    for (int index = 1; index <= 255; ++index) {
        const int distance = std::abs(red - DRW::dxfColors[index][0])
            + std::abs(green - DRW::dxfColors[index][1])
            + std::abs(blue - DRW::dxfColors[index][2]);
        if (distance < closestDistance) {
            closestDistance = distance;
            closestIndex = index;
        }
    }
    return closestIndex;
}
}

namespace {
int dxfLayerColor(const DRW_Layer& layer) noexcept{
    if (layer.color == static_cast<int>(DRW::ColorByLayer)
        || layer.color == -static_cast<int>(DRW::ColorByLayer)) {
        const int aci = closestDxfAci(layer.color24);
        return layer.color < 0 ? -aci : aci;
    }
    return layer.color;
}
}

namespace {
bool samePendingDxfTableReferences(const DRW_TableEntry& left, const DRW_TableEntry& right){
    const auto same = [](const std::vector<DRW_TableEntry::PendingHandleRef>& a,
                         const std::vector<DRW_TableEntry::PendingHandleRef>& b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (a[i].indexInExtData != b[i].indexInExtData
                || a[i].handleRef != b[i].handleRef || a[i].rawHandleRef != b[i].rawHandleRef
                || a[i].useRawHandleRef != b[i].useRawHandleRef) return false;
        }
        return true;
    };
    return same(left.pendingAppIdResolutions, right.pendingAppIdResolutions)
        && same(left.pendingLayerRefResolutions, right.pendingLayerRefResolutions);
}
}

namespace {
bool dxfDimstyleVariableIsBoolean(int code){
    return code == 290 || code == 295;
}
}

namespace {
const DxfDimstyleVariableSpec* findDxfDimstyleVariableSpec(int code){
    for (const DxfDimstyleVariableSpec& spec : kDxfDimstyleVariableSpecs) {
        if (spec.code == code)
            return &spec;
    }
    return nullptr;
}
}

bool dxfRW::writeLineType(DRW_LType *ent){
    if (!preflightTableEntry(ent))
        return false;
    const std::string strname = dxfSymbolNameKey(ent->name);
    //do not write linetypes handled by library
    if (strname == "BYLAYER" || strname == "BYBLOCK" || strname == "CONTINUOUS") {
        // These fixed rows have no pattern. The callback comes after their
        // emission, so a supplied pattern cannot be preserved on this route.
        if (ent->size != 0 || ent->length != 0.0 || ent->alignment != 'A'
            || !ent->path.empty() || !ent->segments.empty() || !ent->shapeHandles.empty())
            return failDxfWrite();
        RecordStateScope state(*this, ent);
        const auto cached = std::find_if(
            m_canonicalLineTypeMetadata.cbegin(),
            m_canonicalLineTypeMetadata.cend(),
            [&strname](const DRW_LType& candidate) {
                return dxfSymbolNameKey(candidate.name) == strname;
            });
        // The fixed row was emitted before this callback. Nondefault flags
        // can be retained only when supplied in the predeclared metadata.
        if (ent->flags != 0
            && (cached == m_canonicalLineTypeMetadata.cend()
                || cached->flags != ent->flags))
            return failDxfWrite();
        const std::string_view defaultDescription = strname == "CONTINUOUS"
            ? std::string_view("Solid line") : std::string_view{};
        if (!ent->desc.empty() && std::string_view(ent->desc) != defaultDescription
            && (cached == m_canonicalLineTypeMetadata.cend()
                || cached->desc != ent->desc))
            return failDxfWrite();
        const bool hasMetadata = !ent->appData.empty() || !ent->extData.empty()
            || !ent->reactorHandles.empty() || ent->xDictHandle != 0;
        if (hasMetadata && cached == m_canonicalLineTypeMetadata.cend()) {
            m_writeError = true;
            return false;
        }
        if (cached != m_canonicalLineTypeMetadata.cend()
            && (cached->handle != ent->handle
                || cached->xDictHandle != ent->xDictHandle
                || cached->reactorHandles != ent->reactorHandles
                || cached->reactorCount() != ent->reactorCount()
                || cached->extensionDictionaryFlag() != ent->extensionDictionaryFlag()
                || !sameDxfTableEntryApplicationData(*cached, *ent)
                || !samePendingDxfTableReferences(*cached, *ent))) {
            m_writeError = true;
            return false;
        }
        if (version > DRW::AC1009) {
            const std::uint32_t fixedHandle = strname == "BYBLOCK"
                ? 0x14u : strname == "BYLAYER" ? 0x15u : 0x16u;
            if (!recordSourceLinetypeTarget(
                    ent->handle, strname, fixedHandle))
                return false;
        }
        state.commit();
        return true;
    }
    if (ent->path.size() >
            static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())) {
        m_writeError = true;
        return false;
    }
    // update() normalizes path/segments and recomputes size/length, but it is
    // mutating. Work on a copy so a failed write never changes caller state.
    DRW_LType normalized = *ent;
    if (!normalized.update()
        || normalized.path.size() >
            static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())
        || !normalized.validateDxf()) {
        m_writeError = true;
        return false;
    }
    const bool hasComplexSegments = std::any_of(
        normalized.segments.cbegin(), normalized.segments.cend(),
        [](const DRW_LTypeSegment& segment) {
            return segment.shapeFlags != 0;
        });
    // The Autodesk Release 12 DXF reference describes LTYPE using only
    // groups 49 for dash lengths. Complex text/shape elements (group 74 and
    // their associated fields) are not representable in AC1009.
    if (version <= DRW::AC1009 && hasComplexSegments) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    bool result = true;
    const auto write = [&result](bool ok) { result = ok && result; };
    // Autodesk's current ObjectARX table names group 9 explicitly and gives
    // it a 255-character maximum (fewer for Unicode). A separate group-range
    // table documents 2049 for codes 0-9 in AutoCAD 2000+, so use the direct
    // code-9 bound until a qualifying native profile resolves the discrepancy.
    constexpr std::size_t kMaxLTypeTextEncodedBytes = 255u;
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009 && !allocateDxfHandle(allocatedHandle))
        return false;
    if (version > DRW::AC1009 && ent->handle != 0
        && ent->handle != DRW::NoHandle
        && !bindSourceEntityHandle(ent->handle, allocatedHandle)) {
        m_writeError = true;
        return false;
    }
    if (version > DRW::AC1009
        && !recordSourceLinetypeTarget(ent->handle, strname,
                                       allocatedHandle))
        return false;
    write(writer->writeString(0, "LTYPE"));
    if (version > DRW::AC1009) {
        write(writer->writeString(5, toHexStr(allocatedHandle)));
        m_writingContext.lineTypesMap.emplace_back(
            strname, allocatedHandle);
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1009) {
        if (version > DRW::AC1012) {
            write(writer->writeString(330, "5"));
        }
        write(writer->writeString(100, "AcDbSymbolTableRecord"));
        write(writer->writeString(100, "AcDbLinetypeTableRecord"));
        write(writer->writeUtf8String(2, normalized.name));
    } else
        write(writer->writeUtf8Caps(2, normalized.name));
    write(writer->writeInt16(70, normalized.flags));
    write(writer->writeUtf8String(3, normalized.desc));
    write(writer->writeInt16(72, normalized.alignment));
    write(writer->writeInt16(73, normalized.size));
    write(writer->writeDouble(40, normalized.length));

    for (std::size_t i = 0; i < normalized.segments.size(); ++i) {
        const DRW_LTypeSegment& segment = normalized.segments[i];
        write(writer->writeDouble(49, segment.length));
        if (version > DRW::AC1009) {
            write(writer->writeInt16(74, segment.shapeFlags));
            if (segment.shapeFlags != 0) {
                std::uint32_t emittedStyleHandle = 0;
                if (segment.styleHandle.ref != 0) {
                    auto style =
                        m_writingContext.sourceHandleToWrittenTableMap.find(
                            segment.styleHandle.ref);
                    if (style == m_writingContext.sourceHandleToWrittenTableMap.end()
                        && m_dxfWriteAttemptActive && m_dxfTableRowCountActive) {
                        if (preallocateTableRecordHandle(segment.styleHandle.ref) == 0)
                            return failDxfWrite();
                        style = m_writingContext.sourceHandleToWrittenTableMap.find(
                            segment.styleHandle.ref);
                    }
                    if (style == m_writingContext.sourceHandleToWrittenTableMap.end()
                        || style->second == 0)
                        return failDxfWrite();
                    emittedStyleHandle = style->second;
                    if (m_dxfWriteAttemptActive && m_dxfTableRowCountActive)
                        m_pendingLTypeStyleReferences.emplace_back(
                            segment.styleHandle.ref, emittedStyleHandle);
                }
                write(writer->writeInt16(75, segment.complexShapeCode));
                write(writer->writeString(
                    340, toHexStr(emittedStyleHandle)));
                write(writer->writeDouble(46, segment.scale));
                write(writer->writeDouble(50, segment.rotation * ARAD));
                write(writer->writeDouble(44, segment.xOffset));
                write(writer->writeDouble(45, segment.yOffset));
                if ((segment.shapeFlags & 0x02) != 0)
                    write(writer->writeUtf8StringBounded(
                        9, segment.text, kMaxLTypeTextEncodedBytes));
            }
        }
    }
    if (!ent->extData.empty())
        result = writeExtData(ent->extData) && result;
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (!preflightDxfWrite() || !recordDxfTableRow() || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::recordDxfTableRow() noexcept {
    if (!m_dxfTableRowCountActive)
        return true;
    if (!DRW::intern::dxfTableCapacityFitsGroup70(
            m_dxfTableRowCount + 1u)) {
        m_writeError = true;
        return false;
    }
    ++m_dxfTableRowCount;
    return true;
}

bool dxfRW::writeLayer(DRW_Layer *ent){
    std::uint32_t material = 0u;
    bool hasMaterial = false;
    std::uint32_t plotStyle = 0u;
    bool hasPlotStyle = false;
    const auto* sourceBoundAudited = dynamic_cast<const DRW_Ac1027BoundLayer*>(ent);
    const auto* sourceBound1024 = dynamic_cast<const DRW_Ac1024BoundLayer*>(ent);
    const bool sourceBound = sourceBoundAudited != nullptr || sourceBound1024 != nullptr;
    const auto sourcePlotStyle = sourceBoundAudited ? sourceBoundAudited->sourcePlotStyle
        : sourceBound1024 ? sourceBound1024->sourcePlotStyle : 0u;
    if (!preflightTableEntry(ent)
        || !ent->validateDxf()
        || !ent->getDxfMaterialHandle(material, hasMaterial)
        || !ent->getDxfPlotStyleHandle(plotStyle, hasPlotStyle)
        || (hasMaterial && version < DRW::AC1021)
        || (ent->color24 >= 0 && version <= DRW::AC1015)
        || (!ent->colorName.empty() && version <= DRW::AC1015)
        // R13/R14 DWG VIEW records lack both fields; an ODA R14
        // DXF-to-DWG roundtrip also drops them. Refuse their loss.
        || (version <= DRW::AC1014
            && (!ent->plotF
                || ent->lWeight != DRW_LW_Conv::widthDefault
                || (hasPlotStyle && plotStyle != 0x0Fu)))
        || (sourceBound && hasPlotStyle && plotStyle != sourcePlotStyle)) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this, static_cast<DRW_TableEntry*>(ent));
    DxfWriterRecordScope record(*writer);
    bool result = true;
    const auto write = [&result](bool ok) { result = ok && result; };
    std::uint32_t allocatedHandle = 0;
    const bool isLayerZero = !wlayer0 && ent->name == "0";
    if (version > DRW::AC1009) {
        if (isLayerZero) {
            allocatedHandle = 0x10u;
            if (ent->handle != 0 && ent->handle != DRW::NoHandle) {
                const auto planned = m_writingContext.sourceHandleToWrittenTableMap.find(ent->handle);
                if (planned != m_writingContext.sourceHandleToWrittenTableMap.end()) {
                    if (planned->second != allocatedHandle) return failDxfWrite();
                } else if (!bindSourceEntityHandle(ent->handle, allocatedHandle)) return failDxfWrite();
            }
        } else if (ent->handle == 0 || ent->handle == DRW::NoHandle) {
            if (!allocateDxfHandle(allocatedHandle))
                return false;
        } else {
            allocatedHandle = preallocateTableRecordHandle(ent->handle);
            if (allocatedHandle == 0)
                return false;
        }
    }
    write(writer->writeString(0, "LAYER"));
    if (isLayerZero) {
        wlayer0 = true;
        if (version > DRW::AC1009) {
            write(writer->writeString(5, "10"));
        }
    } else {
        if (version > DRW::AC1009) {
            write(writer->writeString(5, toHexStr(allocatedHandle)));
        }
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1012) {
        write(writer->writeString(330, "2"));
    }
    if (version > DRW::AC1009) {
        write(writer->writeString(100, "AcDbSymbolTableRecord"));
        write(writer->writeString(100, "AcDbLayerTableRecord"));
        write(writer->writeUtf8String(2, ent->name));
    } else {
        write(writer->writeUtf8Caps(2, ent->name));
    }
    // R2007+ material hard pointer: preserve supplied presence, including
    // explicit null, and emit the final target identity.
    if (hasMaterial) {
        const auto target = material
            ? (m_referenceResolver ? resolveReference(material)
                                   : remapObjectHandle(material))
            : 0u;
        if (material && (!target || target == DRW::NoHandle))
            return failDxfWrite();
        write(writer->writeString(347, toHexStr(target)));
    }
    write(writer->writeInt16(70, ent->flags));
    // A C2 DWG LAYER has exact RGB but no source ACI. 256 is an internal
    // sentinel, not a legal LAYER group-62 value, so write the closest valid
    // palette index as a compatibility fallback and retain RGB in group 420
    // whenever the target DXF version supports truecolor.
    write(writer->writeInt16(62, dxfLayerColor(*ent)));
    if (version > DRW::AC1015 && ent->color24 >= 0) {
        write(writer->writeInt32(420, ent->color24));
    }
    if (version > DRW::AC1015 && !ent->colorName.empty()) {
        write(writer->writeUtf8String(430, ent->colorName));
    }
    const UTF8STRING outputLineType = (ent->flags & 0x10u) != 0u
        ? UTF8STRING("CONTINUOUS") : ent->lineType;
    if (version > DRW::AC1009) {
        write(writer->writeUtf8String(6, outputLineType));
        // plot (290), lineweight (370) and plotstyle handle (390) are R2000+
        // LAYER fields (ezdxf acdb_symbol_table_record: all DXF2000); they did
        // not exist in R13/R14, so emitting them there is non-conformant.
        if (version > DRW::AC1014) {
            // Emit the plot flag unconditionally, matching lineweight (370) and
            // plotstyle (390) below and AutoCAD/ezdxf, which always write every
            // R2000+ LAYER field. The previous code wrote 290 only when plotF
            // was false and relied on "absent => true"; that dropped an explicit
            // "290 1" written by a strict external tool on re-save and was
            // inconsistent with the sibling fields. Reading is unaffected:
            // DRW_Layer defaults plotF=true, so legacy files without 290 still
            // load as plot-on.
            write(writer->writeBool(290, ent->plotF));
            write(writer->writeInt16(370,
                                     DRW_LW_Conv::lineWidth2dxfInt(ent->lWeight)));
            if (sourceBound) {
                if ((sourceBoundAudited != nullptr && version != DRW::AC1027
                        && version != DRW::AC1032)
                    || (sourceBound1024 != nullptr && version != DRW::AC1024)
                    || !m_requireResolvedBlockOwners
                    || sourcePlotStyle == 0u || sourcePlotStyle == DRW::NoHandle)
                    return failDxfWrite();
                const auto target = m_referenceResolver
                    ? resolveReference(sourcePlotStyle)
                    : remapObjectHandle(sourcePlotStyle);
                if (target == 0u || target == DRW::NoHandle
                    || (m_dxfDefaultPlotPlaceholder != 0u
                        && target == m_dxfDefaultPlotPlaceholder))
                    return failDxfWrite();
                write(writer->writeString(390, toHexStr(target)));
            } else {
                std::uint32_t sourcePlotStyle = 0u;
                bool hasPlotStyle = false;
                if (!ent->getDxfPlotStyleHandle(sourcePlotStyle,
                                                hasPlotStyle))
                    return failDxfWrite();
                if (!hasPlotStyle) {
                    // Bind the ordinary default to the planned placeholder.
                    // Caller-provided plot-style graphs keep their old route.
                    const auto target = m_dxfDefaultPlotPlaceholder != 0u
                        ? m_dxfDefaultPlotPlaceholder : m_dxfCallerPlotPlaceholderTarget;
                    write(writer->writeString(390, target != 0u ? toHexStr(target) : "F"));
                } else if (sourcePlotStyle == 0u) {
                    write(writer->writeString(390, "0"));
                } else if (m_dxfCallerPlotPlaceholderTarget != 0u
                           && sourcePlotStyle == m_dxfCallerPlotPlaceholderSource) {
                    if (m_referenceResolver
                        && resolveReference(sourcePlotStyle) != m_dxfCallerPlotPlaceholderTarget)
                        return failDxfWrite();
                    write(writer->writeString(390, toHexStr(m_dxfCallerPlotPlaceholderTarget)));
                } else if (sourcePlotStyle == 0x0Fu) {
                    // F is a source handle, not a symbolic default. An active
                    // resolver may still explicitly preserve that identity;
                    // accept it only when the output's Normal placeholder
                    // also remains F. A changed target is an ordinary resolved
                    // graph edge and must not collapse onto either default
                    // placeholder.
                    const std::uint32_t target = m_referenceResolver
                        ? resolveReference(sourcePlotStyle) : sourcePlotStyle;
                    if (target == 0u || target == DRW::NoHandle)
                        return failDxfWrite();
                    if (target == sourcePlotStyle) {
                        if ((m_dxfDefaultPlotPlaceholder != 0u
                             && m_dxfDefaultPlotPlaceholder != target)
                            || m_dxfCallerPlotPlaceholderTarget == target)
                            return failDxfWrite();
                    } else if (target == m_dxfDefaultPlotPlaceholder
                               || (m_dxfCallerPlotPlaceholderTarget != 0u
                                   && target == m_dxfCallerPlotPlaceholderTarget)) {
                        return failDxfWrite();
                    }
                    write(writer->writeString(390, toHexStr(target)));
                } else {
                    // A nondefault group-390 value is a graph edge. Do not
                    // emit its source handle (or silently replace it with F)
                    // unless the caller closes that edge in the output graph.
                    if (!m_referenceResolver)
                        return failDxfWrite();
                    const std::uint32_t target =
                        resolveReference(sourcePlotStyle);
                    if (target == 0u || target == DRW::NoHandle
                        || (m_dxfDefaultPlotPlaceholder != 0u
                            && target == m_dxfDefaultPlotPlaceholder)
                        || (m_dxfCallerPlotPlaceholderTarget != 0u
                            && target == m_dxfCallerPlotPlaceholderTarget))
                        return failDxfWrite();
                    write(writer->writeString(390, toHexStr(target)));
                }
            }
        }
    } else
        write(writer->writeUtf8Caps(6, outputLineType));
    if (!ent->extData.empty()){
        write(writeExtData(ent->extData));
    }
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (!preflightDxfWrite() || !recordDxfTableRow()
        || (version > DRW::AC1009 && ent->handle != 0u && ent->handle != DRW::NoHandle
            && !bindDxfWriteSourceTableHandle(ent->handle, allocatedHandle, isLayerZero))
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeTextstyle(DRW_Textstyle *ent){
    if (!preflightTableEntry(ent)
        || !ent->validateDxf()) {
        m_writeError = true;
        return false;
    }
    // R12 has no standalone font-family projection. Only the recognized ACAD
    // font XDATA can carry a nondefault value through the legacy path.
    if (version <= DRW::AC1009 && ent->fontFamily != 0
        && dxfStyleFont::flags(ent->extData) == nullptr)
        return failDxfWrite();
    RecordStateScope state(*this, static_cast<DRW_TableEntry*>(ent));
    DxfWriterRecordScope record(*writer);
    bool result = true;
    const auto write = [&result](bool ok) { result = ok && result; };
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009) {
        if (ent->handle == 0) {
            if (!allocateDxfHandle(allocatedHandle))
                return false;
        } else {
            allocatedHandle = preallocateTableRecordHandle(ent->handle);
            if (allocatedHandle == 0)
                return false;
        }
    }
    write(writer->writeString(0, "STYLE"));
    //stringstream cause crash in OS/X, bug#3597944
    const std::string name = dxfSymbolNameKey(ent->name);
    if (!dimstyleStd) {
        if (name == "STANDARD"){
            dimstyleStd = true;
        }
    }
    if (version > DRW::AC1009) {
        write(writer->writeString(5, toHexStr(allocatedHandle)));
        const auto existing = textStyleMap.find(name);
        const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
        if (m_recordStateScopeDepth != 0) {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::TextStyleMapSet, name, 0,
                existing == textStyleMap.end() ? 0 : existing->second,
                existing != textStyleMap.end()});
        }
        try {
            textStyleMap[name] = allocatedHandle;
        } catch (...) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            throw;
        }
        if (ent->handle != 0 && ent->handle != DRW::NoHandle) {
            const std::size_t sourceNameCheckpoint =
                m_dxfWriteMutations.size();
            try {
                if (m_recordStateScopeDepth != 0) {
                    m_dxfWriteMutations.push_back({
                        DxfWriteMutationKind::SourceTextStyleNameInsert,
                        {}, ent->handle, 0, false});
                }
                const auto inserted = m_sourceTextStyleNamesByHandle.emplace(
                    ent->handle, name);
                if (!inserted.second) {
                    m_dxfWriteMutations.resize(sourceNameCheckpoint);
                    m_writeError = true;
                    return false;
                }
            } catch (...) {
                m_sourceTextStyleNamesByHandle.erase(ent->handle);
                m_dxfWriteMutations.resize(sourceNameCheckpoint);
                m_writeError = true;
                return false;
            }
        }
        }

    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1012) {
        write(writer->writeString(330, "3"));
    }
    if (version > DRW::AC1009) {
        write(writer->writeString(100, "AcDbSymbolTableRecord"));
        write(writer->writeString(100, "AcDbTextStyleTableRecord"));
        write(writer->writeUtf8String(2, ent->name));
    } else {
        write(writer->writeUtf8Caps(2, ent->name));
    }
    write(writer->writeInt16(70, ent->flags));
    write(writer->writeDouble(40, ent->height));
    write(writer->writeDouble(41, ent->width));
    write(writer->writeDouble(50, ent->oblique));
    write(writer->writeInt16(71, ent->genFlag));
    write(writer->writeDouble(42, ent->lastHeight));
    if (version > DRW::AC1009) {
        write(writer->writeUtf8String(3, ent->font));
        write(writer->writeUtf8String(4, ent->bigFont));
        if (ent->fontFamily != 0)
            write(writer->writeInt32(1071, ent->fontFamily));
    } else {
        write(writer->writeUtf8Caps(3, ent->font));
        write(writer->writeUtf8Caps(4, ent->bigFont));
    }
    if (!ent->extData.empty()) {
        const auto* fontFlags=dxfStyleFont::flags(ent->extData);
        const DRW_Variant projected(1071,ent->fontFamily);
        // Keep recognized ACAD font metadata consistent with an edited font
        // projection. Borrow all other values unchanged; never mutate/copy the
        // caller's sequence or mask malformed original flag variants.
        result = writeExtDataRange(ent->extData,[&](const DRW_Variant* value) {
            return fontFlags&&value==fontFlags?&projected:value;
        }) && result;
    }
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (!preflightDxfWrite() || !recordDxfTableRow()
        || (version > DRW::AC1009 && ent->handle != 0u && ent->handle != DRW::NoHandle
            && !bindDxfWriteSourceTableHandle(ent->handle, allocatedHandle))
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeVport(DRW_Vport *ent){
    const DRW_Vport defaultVport;
    const bool hasShadePlotFields = ent != nullptr
        && (ent->hasDxfShadePlotMode || ent->shadePlotMode != 0
            || ent->hasDxfShadePlotHandle || ent->shadePlotHandle != 0);
    const bool hasUcsReferences = ent != nullptr
        && (ent->namedUcsHandle != 0 || ent->baseUcsHandle != 0);
    const bool hasPreR2000Fields = ent != nullptr
        && (ent->renderMode != defaultVport.renderMode
            || ent->ucsPerVP != defaultVport.ucsPerVP
            || ent->ucsOrigin.x != defaultVport.ucsOrigin.x
            || ent->ucsOrigin.y != defaultVport.ucsOrigin.y
            || ent->ucsOrigin.z != defaultVport.ucsOrigin.z
            || ent->ucsXAxis.x != defaultVport.ucsXAxis.x
            || ent->ucsXAxis.y != defaultVport.ucsXAxis.y
            || ent->ucsXAxis.z != defaultVport.ucsXAxis.z
            || ent->ucsYAxis.x != defaultVport.ucsYAxis.x
            || ent->ucsYAxis.y != defaultVport.ucsYAxis.y
            || ent->ucsYAxis.z != defaultVport.ucsYAxis.z
            || ent->ucsElevation != defaultVport.ucsElevation
            || ent->ucsOrthoType != defaultVport.ucsOrthoType);
    const bool hasPreR2007Fields = ent != nullptr
        && (ent->gridBehavior != defaultVport.gridBehavior
            || ent->gridMajorLines != defaultVport.gridMajorLines
            || ent->useDefaultLighting != defaultVport.useDefaultLighting
            || ent->defaultLightingType != defaultVport.defaultLightingType
            || ent->brightness != defaultVport.brightness
            || ent->contrast != defaultVport.contrast);
    const bool hasPreR2007References = ent != nullptr
        && (ent->backgroundHandle != 0 || ent->visualStyleHandle != 0
            || ent->shadePlotHandle != 0 || ent->m_sunHandle != 0);
    const bool entryValid = preflightTableEntry(ent);
    const bool payloadValid = ent != nullptr && ent->validateDxf(version);
    const bool shadeVersionValid = !hasShadePlotFields
        || version >= DRW::AC1021;
    const bool ucsVersionValid = !hasUcsReferences
        || version > DRW::AC1014;
    const bool r2000VersionValid = !hasPreR2000Fields
        || version > DRW::AC1014;
    const bool r2007VersionValid = !hasPreR2007Fields
        || version >= DRW::AC1021;
    const bool r2007ReferenceVersionValid = !hasPreR2007References
        || version >= DRW::AC1021;
    const bool orthoValid = ent != nullptr && ent->ucsOrthoType >= 0
        && ent->ucsOrthoType <= 6
        && (ent->baseUcsHandle == 0 || ent->ucsOrthoType != 0);
    const bool shadeTargetValid = ent != nullptr
        && ent->shadePlotMode <= 3;
    const bool backgroundTargetValid = ent != nullptr
        && (ent->backgroundHandle == 0
            || std::find(m_resolvedBackgroundHandles.begin(),
                         m_resolvedBackgroundHandles.end(),
                         ent->backgroundHandle)
                != m_resolvedBackgroundHandles.end());
    const bool sunTargetValid = ent != nullptr
        && (ent->m_sunHandle == 0
            || (version >= DRW::AC1021
                && std::find(m_resolvedSunHandles.begin(),
                             m_resolvedSunHandles.end(), ent->m_sunHandle)
                    != m_resolvedSunHandles.end()));
    if (!entryValid || !payloadValid || !shadeVersionValid
        || !ucsVersionValid || !r2000VersionValid || !r2007VersionValid
        || !r2007ReferenceVersionValid || !orthoValid || !shadeTargetValid
        || !backgroundTargetValid || !sunTargetValid) {
        m_writeError = true;
        return false;
    }
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    const std::uint32_t emittedNamedUcsHandle =
        version > DRW::AC1014 && ent->namedUcsHandle != 0u
            ? emittedReference(ent->namedUcsHandle) : 0u;
    const std::uint32_t emittedBaseUcsHandle =
        version > DRW::AC1014 && ent->baseUcsHandle != 0u
            ? emittedReference(ent->baseUcsHandle) : 0u;
    const std::uint32_t emittedBackgroundHandle =
        version > DRW::AC1018 && ent->backgroundHandle != 0u
            ? emittedReference(ent->backgroundHandle) : 0u;
    const std::uint32_t emittedVisualStyleHandle =
        version > DRW::AC1018 && ent->visualStyleHandle != 0u
            ? emittedReference(ent->visualStyleHandle) : 0u;
    const std::uint32_t emittedShadePlotHandle =
        version > DRW::AC1018 && ent->shadePlotHandle != 0u
            ? emittedReference(ent->shadePlotHandle) : 0u;
    const std::uint32_t emittedSunHandle =
        version > DRW::AC1018 && ent->m_sunHandle != 0u
            ? emittedReference(ent->m_sunHandle) : 0u;
    const auto isResolvedOptional = [](std::uint32_t source,
                                       std::uint32_t emitted) {
        return source == 0u
            || (source != DRW::NoHandle && emitted != 0u
                && emitted != DRW::NoHandle);
    };
    if ((version > DRW::AC1014
         && (!isResolvedOptional(ent->namedUcsHandle,
                                 emittedNamedUcsHandle)
             || !isResolvedOptional(ent->baseUcsHandle,
                                    emittedBaseUcsHandle)))
        || (version > DRW::AC1018
            && (!isResolvedOptional(ent->backgroundHandle,
                                    emittedBackgroundHandle)
                || !isResolvedOptional(ent->visualStyleHandle,
                                       emittedVisualStyleHandle)
                || !isResolvedOptional(ent->shadePlotHandle,
                                       emittedShadePlotHandle)
                || !isResolvedOptional(ent->m_sunHandle, emittedSunHandle))))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    // Preserve named configurations even if they precede the active one.
    // An unnamed first active viewport remains a legacy shorthand used by
    // callers that relied on the writer supplying the mandatory name.
    const bool active = dxfSymbolNameKey(ent->name) == "*ACTIVE"
        || (ent->name.empty() && !dimstyleStd);
    const std::string emittedName = active && !dimstyleStd ? "*ACTIVE" : ent->name;
    if (active) {
        dimstyleStd = true;
    }
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009) {
        if (ent->m_sunHandle != 0) {
            if (ent->handle == 0 || ent->handle == DRW::NoHandle) {
                m_writeError = true;
                return false;
            }
            allocatedHandle = preallocateTableRecordHandle(ent->handle);
            if (allocatedHandle == 0)
                return false;
        } else if (ent->handle != 0 && ent->handle != DRW::NoHandle) {
            // LAYOUT group 331 and other retained references may target a
            // VPORT table row. Register its emitted handle even when the row
            // has no SUN owner edge, so later object references are remapped.
            allocatedHandle = preallocateTableRecordHandle(ent->handle);
            if (allocatedHandle == 0)
                return false;
        } else if (!allocateDxfHandle(allocatedHandle)) {
            return false;
        }
    }
    writer->writeString(0, "VPORT");
    if (version > DRW::AC1009) {
        writer->writeString(5, toHexStr(allocatedHandle));
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1009) {
        if (version > DRW::AC1012)
            writer->writeString(330, "8");
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbViewportTableRecord");
        writer->writeUtf8String(2, emittedName);
    } else
        writer->writeUtf8Caps(2, emittedName);
    writer->writeInt16(70, ent->flags);
    writer->writeDouble(10, ent->lowerLeft.x);
    writer->writeDouble(20, ent->lowerLeft.y);
    writer->writeDouble(11, ent->UpperRight.x);
    writer->writeDouble(21, ent->UpperRight.y);
    writer->writeDouble(12, ent->center.x);
    writer->writeDouble(22, ent->center.y);
    writer->writeDouble(13, ent->snapBase.x);
    writer->writeDouble(23, ent->snapBase.y);
    writer->writeDouble(14, ent->snapSpacing.x);
    writer->writeDouble(24, ent->snapSpacing.y);
    writer->writeDouble(15, ent->gridSpacing.x);
    writer->writeDouble(25, ent->gridSpacing.y);
    writer->writeDouble(16, ent->viewDir.x);
    writer->writeDouble(26, ent->viewDir.y);
    writer->writeDouble(36, ent->viewDir.z);
    writer->writeDouble(17, ent->viewTarget.x);
    writer->writeDouble(27, ent->viewTarget.y);
    writer->writeDouble(37, ent->viewTarget.z);
    writer->writeDouble(40, ent->height);
    writer->writeDouble(41, ent->ratio);
    writer->writeDouble(42, ent->lensHeight);
    writer->writeDouble(43, ent->frontClip);
    writer->writeDouble(44, ent->backClip);
    writer->writeDouble(50, ent->snapAngle);
    writer->writeDouble(51, ent->twistAngle);
    writer->writeInt16(71, ent->viewMode);
    writer->writeInt16(72, ent->circleZoom);
    writer->writeInt16(73, ent->fastZoom);
    writer->writeInt16(74, ent->ucsIcon);
    writer->writeInt16(75, ent->snap);
    writer->writeInt16(76, ent->grid);
    writer->writeInt16(77, ent->snapStyle);
    writer->writeInt16(78, ent->snapIsopair);
    if (version > DRW::AC1014) {
        writer->writeInt16(281, static_cast<int>(ent->renderMode));
        writer->writeInt16(65, ent->ucsPerVP ? 1 : 0);
        writer->writeDouble(110, ent->ucsOrigin.x);
        writer->writeDouble(120, ent->ucsOrigin.y);
        writer->writeDouble(130, ent->ucsOrigin.z);
        writer->writeDouble(111, ent->ucsXAxis.x);
        writer->writeDouble(121, ent->ucsXAxis.y);
        writer->writeDouble(131, ent->ucsXAxis.z);
        writer->writeDouble(112, ent->ucsYAxis.x);
        writer->writeDouble(122, ent->ucsYAxis.y);
        writer->writeDouble(132, ent->ucsYAxis.z);
        writer->writeInt16(79, ent->ucsOrthoType);
        writer->writeDouble(146, ent->ucsElevation);
        if (ent->namedUcsHandle != 0)
            writer->writeString(345, toHexStr(emittedNamedUcsHandle));
        if (ent->baseUcsHandle != 0)
            writer->writeString(346, toHexStr(emittedBaseUcsHandle));
        if (version > DRW::AC1018) {
            writer->writeInt16(60, ent->gridBehavior);
            writer->writeInt16(61, ent->gridMajorLines);
            writer->writeBool(292, ent->useDefaultLighting ? 1 : 0);
            writer->writeInt16(282, ent->defaultLightingType);
            writer->writeDouble(141, ent->brightness);
            writer->writeDouble(142, ent->contrast);
            writer->writeInt16(63, static_cast<int>(ent->ambientColor));
            if (ent->ambientColorRgb >= 0)
                writer->writeInt32(421, ent->ambientColorRgb);
            if (!ent->ambientColorName.empty())
                writer->writeUtf8String(431, ent->ambientColorName);
            if (ent->backgroundHandle != 0)
                writer->writeString(332, toHexStr(emittedBackgroundHandle));
            if (ent->hasDxfShadePlotMode || ent->shadePlotMode != 0)
                writer->writeInt16(170, ent->shadePlotMode);
            if (ent->hasDxfShadePlotHandle || ent->shadePlotHandle != 0)
                writer->writeString(333, toHexStr(emittedShadePlotHandle));
            if (ent->visualStyleHandle != 0)
                writer->writeString(348, toHexStr(emittedVisualStyleHandle));
            if (ent->m_sunHandle != 0)
                writer->writeString(361, toHexStr(emittedSunHandle));
    }
    }
    bool result = !writer->hasWriteError();
    if (!ent->extData.empty())
        result = writeExtData(ent->extData) && result;
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (!preflightDxfWrite() || !recordDxfTableRow()
        || (version > DRW::AC1009 && ent->handle != 0u && ent->handle != DRW::NoHandle
            && !bindDxfWriteSourceTableHandle(ent->handle, allocatedHandle))
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeDimstyle(DRW_Dimstyle *ent){
    if (!preflightTableEntry(ent))
        return false;
    if (!ent->canWriteDxfDimensionColors()) {
        m_writeError = true;
        return false;
    }
    int legacyDimunit = ent->dimunit;
    int legacyDimfit = ent->dimfit;
    if (version < DRW::AC1015
        && !ent->resolveLegacyDxfDimensionVariables(
            legacyDimunit, legacyDimfit)) {
        m_writeError = true;
        return false;
    }
    if (version > DRW::AC1018
        && ent->dimfxlon != 0 && ent->dimfxlon != 1) {
        m_writeError = true;
        return false;
    }
    if (!std::isfinite(ent->dimjogang)
        || (ent->dimjogang != 0.0
            && (ent->dimjogang < 5.0 || ent->dimjogang > 90.0))) {
        return failDxfWrite();
    }
    const auto dimstyleTextFillColorIsDefault = [&]() {
        // DWG CMC spells the same default ACI 0 as an explicit BYBLOCK
        // method. DXF's untagged index 0 and that method are equivalent;
        // neither carries a nondefault fill color into an older target.
        return ent->dimtfillclr == 0 && ent->dimtfillclrRgb == -1
            && (ent->dimtfillclrMethod == 0
                || ent->dimtfillclrMethod == dwgColor::BYBLOCK)
            && ent->dimtfillclrFlags == 0
            && ent->dimtfillclrRawIndex == 0
            && ent->dimtfillclrName.empty()
            && ent->dimtfillclrBookName.empty();
    };
    const auto dimstyleTextFillColorHasDxfProjection = [&]() {
        if (ent->dimtfillclrRgb != -1 || ent->dimtfillclrFlags != 0
            || ent->dimtfillclrRawIndex != 0
            || !ent->dimtfillclrName.empty()
            || !ent->dimtfillclrBookName.empty())
            return false;
        switch (ent->dimtfillclrMethod) {
        case 0:
            return ent->dimtfillclr >= 0 && ent->dimtfillclr <= 256;
        case dwgColor::BYBLOCK:
            return ent->dimtfillclr == 0;
        case dwgColor::ACI:
            return ent->dimtfillclr > 0 && ent->dimtfillclr < 256;
        case dwgColor::BYLAYER:
            return ent->dimtfillclr == 256;
        default:
            return false;
        }
    };
    if (ent->dimtfill < 0 || ent->dimtfill > 2
        || ent->dimarcsym < 0 || ent->dimarcsym > 2
        || !dimstyleTextFillColorHasDxfProjection()) {
        return failDxfWrite();
    }
    if (version < DRW::AC1021
        && ((ent->dimtfill != 0 && !ent->get("$DIMTFILL"))
            || (ent->dimarcsym != 0 && !ent->get("$DIMARCSYM"))
            || (ent->dimjogang != 0.0 && !ent->get("$DIMJOGANG"))
            || (!dimstyleTextFillColorIsDefault()
                && !ent->get("$DIMTFILLCLR")))) {
        return failDxfWrite();
    }

    // Validate dynamic DIMSTYLE overrides before the record prefix is
    // emitted.  Unknown codes are rejected rather than silently dropped;
    // callers that need a new DIMSTYLE field must extend the descriptor table
    // with its DXF type and version first.
    const bool strictModernConversion = m_requireResolvedBlockOwners
        && version > DRW::AC1009;
    std::set<int> dimVarCodes;
    std::map<int, const DRW_Variant*> resourceVars;
    for (const auto& kv : ent->vars) {
        const DRW_Variant* value = kv.second;
        if (value == nullptr) {
            m_writeError = true;
            return false;
        }
        const DxfDimstyleVariableSpec* spec =
            findDxfDimstyleVariableSpec(value->code());
        if (spec == nullptr) {
            m_writeError = true;
            return false;
        }
        if (value->code() == 70
            && (kv.first != "$DIMTFILLCLR"
                || value->type() != DRW_Variant::INTEGER
                || value->i_val() < 0 || value->i_val() > 256)) {
            // The second group 70 is the peer-documented DIMTFILLCLR ACI
            // index; other dynamic aliases must not overwrite table flags.
            return failDxfWrite();
        }
        if (version < DRW::AC1021 && value->code() == 70
            && value->i_val() != 0) {
            return failDxfWrite();
        }
        if (version < DRW::AC1021 && value->code() == 49
            && (value->type() != DRW_Variant::DOUBLE
                || !std::isfinite(value->content.d)
                || value->content.d != 1.0)) {
            // DIMFXL is available starting with AutoCAD 2007. Older targets
            // can omit its documented default, but must not lose an override.
            return failDxfWrite();
        }
        if (version < DRW::AC1015 && value->code() == 148
            && (value->type() != DRW_Variant::DOUBLE
                || !std::isfinite(value->content.d)
                || value->content.d != 0.0)) {
            // DIMALTRND was introduced with AutoCAD 2000; R14 has no
            // equivalent DIMSTYLE field for a nonzero alternate-unit round.
            return failDxfWrite();
        }
        if (version < DRW::AC1021 && value->code() == 290
            && (value->type() != DRW_Variant::INTEGER
                || value->content.i != 0)) {
            // DIMFXLON is a 2007-era switch; pre-2007 output has no field
            // that represents enabled fixed-length extension lines.
            return failDxfWrite();
        }
        if (version < DRW::AC1024 && value->code() == 295
            && (value->type() != DRW_Variant::INTEGER
                || value->content.i != 0)) {
            // DIMTXTDIRECTION first appears in AutoCAD 2010; older targets
            // have no established equivalent direction field.
            return failDxfWrite();
        }
        if ((value->code() == 69 || value->code() == 90)
            && (value->type() != DRW_Variant::INTEGER
                || value->i_val() < 0 || value->i_val() > 2)) {
            m_writeError = true;
            return false;
        }
        if (version < DRW::AC1021
            && ((value->code() == 69 || value->code() == 90)
                && value->i_val() != 0)) {
            // DIMTFILL and DIMARCSYM are R2007-era DIMSTYLE variables.
            return failDxfWrite();
        }
        if (value->code() == 50
            && (value->type() != DRW_Variant::DOUBLE
                || !std::isfinite(value->d_val())
                || (value->d_val() != 0.0
                    && (value->d_val() < 5.0 || value->d_val() > 90.0)))) {
            m_writeError = true;
            return false;
        }
        if (version < DRW::AC1021 && value->code() == 50
            && value->d_val() != 0.0) {
            return failDxfWrite();
        }
        if (version < spec->minimumVersion)
            continue;
        if (value->type() != spec->type
            || (value->type() == DRW_Variant::STRING
                && value->content.s == nullptr)
            || (value->type() == DRW_Variant::DOUBLE
                && !std::isfinite(value->content.d))) {
            m_writeError = true;
            return false;
        }
        if (dxfDimstyleVariableIsBoolean(value->code())
            && value->i_val() != 0 && value->i_val() != 1) {
            m_writeError = true;
            return false;
        }
        if (version >= spec->minimumVersion) {
            dimVarCodes.insert(value->code());
            if (version > DRW::AC1009 && value->code() >= 340
                && value->code() <= 347
                && !resourceVars.emplace(value->code(), value).second) {
                recordOperationDiagnostic(DRW::OperationPhase::Tables,
                    DRW::OperationCause::ValidationFailure,
                    "duplicate-dimstyle-resource-reference",
                    "DIMSTYLE contains duplicate resource handle fields", 0,
                    false, ent->handle,
                    ent->handle != DRW::NoHandle);
                return failDxfWrite();
            }
        }
    }
    if (version < DRW::AC1021 && ent->dimfxl != 1.0)
        return failDxfWrite();
    if (version < DRW::AC1015 && ent->dimaltrnd != 0.0)
        return failDxfWrite();
    if (version < DRW::AC1021 && ent->dimfxlon != 0)
        return failDxfWrite();
    if (version < DRW::AC1024 && ent->dimtxtdirection != 0)
        return failDxfWrite();

    std::uint32_t emittedDimTextStyleHandle = 0;
    bool hasEmittedDimTextStyleHandle = false;
    std::map<int, std::uint32_t> emittedArrowBlockHandles;
    std::map<int, std::uint32_t> emittedLinetypeHandles;
    std::map<int, std::string> compatibleArrowNames;
    std::vector<std::string> pendingArrowBlockNames;
    if (strictModernConversion) {
        const auto rejectResource = [this, ent](const char *code,
                                                const char *message) {
            recordOperationDiagnostic(DRW::OperationPhase::Tables,
                DRW::OperationCause::ValidationFailure, code, message, 0,
                false, ent->handle, ent->handle != DRW::NoHandle);
            return failDxfWrite();
        };
        const auto handleLexemeMatches = [](std::string_view value,
                                            std::uint32_t sourceHandle) {
            std::uint64_t parsed = 0;
            return parseRawDxfHandleLexeme(value, parsed)
                && parsed == sourceHandle;
        };
        const auto dynamicName = [&resourceVars](int code)
                -> std::string_view {
            const auto value = resourceVars.find(code);
            if (value == resourceVars.end()
                || value->second->c_str() == nullptr)
                return {};
            return value->second->c_str();
        };

        if (ent->xrefBlockHandle.ref != 0u
            && ent->xrefBlockHandle.ref != DRW::NoHandle)
            return rejectResource("unresolved-dimstyle-xref-block",
                "DIMSTYLE external-reference block has no emitted target identity");

        std::string_view textStyleName = ent->dimtxsty;
        if (resourceVars.count(340) != 0) {
            const std::string_view overrideName = dynamicName(340);
            if (!overrideName.empty())
                textStyleName = overrideName;
        }
        const std::uint32_t sourceTextStyleHandle = ent->dimtxstyH.ref;
        if (sourceTextStyleHandle != 0
            && sourceTextStyleHandle != DRW::NoHandle) {
            const auto sourceName = m_sourceTextStyleNamesByHandle.find(
                sourceTextStyleHandle);
            if (sourceName == m_sourceTextStyleNamesByHandle.end())
                return rejectResource("unresolved-dimstyle-text-style",
                    "DIMSTYLE group-340 source handle has no emitted STYLE row");
            const std::string requestedKey =
                dxfSymbolNameKey(textStyleName);
            if (!requestedKey.empty()
                && requestedKey != sourceName->second
                && !handleLexemeMatches(textStyleName,
                                        sourceTextStyleHandle))
                return rejectResource("dimstyle-text-style-identity-mismatch",
                    "DIMSTYLE text-style name and source handle disagree");
            textStyleName = sourceName->second;
        }
        const std::string textStyleKey = dxfSymbolNameKey(textStyleName);
        const auto textStyle = textStyleMap.find(textStyleKey);
        if (textStyleKey.empty() || textStyle == textStyleMap.end())
            return rejectResource("unresolved-dimstyle-text-style",
                "DIMSTYLE group-340 name has no emitted STYLE table row");
        if (sourceTextStyleHandle != 0
            && sourceTextStyleHandle != DRW::NoHandle) {
            const auto remapped =
                m_writingContext.sourceHandleToWrittenTableMap.find(
                    sourceTextStyleHandle);
            if (remapped == m_writingContext.sourceHandleToWrittenTableMap.end()
                || remapped->second != textStyle->second)
                return rejectResource("dimstyle-text-style-identity-mismatch",
                    "DIMSTYLE group-340 does not resolve to the emitted STYLE row");
        }
        emittedDimTextStyleHandle = textStyle->second;
        hasEmittedDimTextStyleHandle = true;

        if (version > DRW::AC1014) {
            const auto resolveArrowBlock = [&](int code,
                    std::string_view podName,
                    const dwgHandle& sourceHandle) -> bool {
                const auto field = resourceVars.find(code);
                std::string_view name = podName;
                if (field != resourceVars.end()) {
                    const std::string_view overrideName = dynamicName(code);
                    if (!overrideName.empty())
                        name = overrideName;
                }

                const std::uint32_t sourceRef = sourceHandle.ref;
                std::string key = dxfSymbolNameKey(name);
                if (sourceRef != 0 && sourceRef != DRW::NoHandle) {
                    const auto sourceName =
                        m_sourceBlockRecordNamesByHandle.find(sourceRef);
                    if (sourceName
                        == m_sourceBlockRecordNamesByHandle.end())
                        return rejectResource(
                            "unresolved-dimstyle-arrow-block",
                            "DIMSTYLE arrow handle has no source BLOCK_RECORD");
                    if (!key.empty() && key != sourceName->second
                        && !handleLexemeMatches(name, sourceRef))
                        return rejectResource(
                            "dimstyle-arrow-block-identity-mismatch",
                            "DIMSTYLE arrow name and source handle disagree");
                    key = sourceName->second;
                }

                const bool closeFilled = key == "_CLOSEDFILLED"
                    || key == "CLOSEDFILLED";
                if (key == "0" || closeFilled) {
                    if (sourceRef != 0 && sourceRef != DRW::NoHandle)
                        return rejectResource(
                            "dimstyle-arrow-block-identity-mismatch",
                            "closed-filled arrow sentinel has a nonzero BLOCK_RECORD handle");
                    emittedArrowBlockHandles[code] = 0;
                    return true;
                }
                if (key.empty()) {
                    // An unset DIMSTYLE arrow field means the format's default
                    // arrow. It is not a missing named BLOCK reference.
                    return true;
                }
                const auto block = blockMap.find(key);
                if (block == blockMap.end())
                    return rejectResource(
                        "unresolved-dimstyle-arrow-block",
                        "DIMSTYLE arrow name has no planned BLOCK_RECORD");
                if (sourceRef != 0 && sourceRef != DRW::NoHandle) {
                    const auto remapped =
                        m_sourceBlockRecordHandles.find(sourceRef);
                    if (remapped == m_sourceBlockRecordHandles.end()
                        || remapped->second != block->second)
                        return rejectResource(
                            "dimstyle-arrow-block-identity-mismatch",
                            "DIMSTYLE arrow does not resolve to its emitted BLOCK_RECORD");
                }
                emittedArrowBlockHandles[code] = block->second;
                pendingArrowBlockNames.push_back(std::move(key));
                return true;
            };

            if (!resolveArrowBlock(341, ent->dimldrblk,
                                   ent->dimldrblkH)
                || !resolveArrowBlock(342, ent->dimblk,
                                      ent->dimblkH)
                || !resolveArrowBlock(343, ent->dimblk1,
                                      ent->dimblk1H)
                || !resolveArrowBlock(344, ent->dimblk2,
                                      ent->dimblk2H))
                return false;
        }

        if (version >= DRW::AC1021) {
            const auto resolveLinetype = [&](int code,
                    const dwgHandle& sourceHandle) -> bool {
                const std::string_view name = dynamicName(code);
                const std::string key = dxfSymbolNameKey(name);
                const std::uint32_t sourceRef = sourceHandle.ref;
                std::uint32_t emittedHandle = 0;
                if (sourceRef != 0 && sourceRef != DRW::NoHandle) {
                    const auto source =
                        m_sourceLinetypeTargetsByHandle.find(sourceRef);
                    if (source == m_sourceLinetypeTargetsByHandle.end())
                        return rejectResource(
                            "unresolved-dimstyle-linetype",
                            "DIMSTYLE linetype handle has no emitted LTYPE row");
                    if (!key.empty() && key != source->second.name
                        && !handleLexemeMatches(name, sourceRef))
                        return rejectResource(
                            "dimstyle-linetype-identity-mismatch",
                            "DIMSTYLE linetype name and source handle disagree");
                    emittedHandle = source->second.emittedHandle;
                } else if (!key.empty() && key != "0") {
                    if (key == "BYBLOCK")
                        emittedHandle = 0x14u;
                    else if (key == "BYLAYER")
                        emittedHandle = 0x15u;
                    else if (key == "CONTINUOUS")
                        emittedHandle = 0x16u;
                    else {
                        bool found = false;
                        for (const auto& outputLineType :
                             m_writingContext.lineTypesMap) {
                            if (outputLineType.first != key)
                                continue;
                            if (found
                                && emittedHandle != outputLineType.second)
                                return rejectResource(
                                    "ambiguous-dimstyle-linetype",
                                    "DIMSTYLE linetype name maps to multiple emitted LTYPE rows");
                            emittedHandle = outputLineType.second;
                            found = true;
                        }
                        if (!found)
                            return rejectResource(
                                "unresolved-dimstyle-linetype",
                                "DIMSTYLE linetype name has no emitted LTYPE row");
                    }
                } else if (key == "0"
                           || (ent->hasDxfDimensionLinetypeReference(code)
                               && sourceHandle.code == 5)) {
                    // Explicit zero is the DXF null/default reference. Keep it
                    // distinct from a field that was not present at all.
                    emittedHandle = 0;
                } else if (ent->hasDxfDimensionLinetypeReference(code)) {
                    return rejectResource(
                        "invalid-dimstyle-linetype-reference",
                        "DIMSTYLE linetype reference is present but malformed");
                } else {
                    return true;
                }
                emittedLinetypeHandles[code] = emittedHandle;
                return true;
            };

            if (!resolveLinetype(345, ent->dimltypeH)
                || !resolveLinetype(346, ent->dimltex1H)
                || !resolveLinetype(347, ent->dimltex2H))
                return false;
        }
    }

    if (!strictModernConversion && version > DRW::AC1009) {
        const std::array<const dwgHandle*, 8> sources{{&ent->dimtxstyH,
            &ent->dimldrblkH, &ent->dimblkH, &ent->dimblk1H, &ent->dimblk2H,
            &ent->dimltypeH, &ent->dimltex1H, &ent->dimltex2H}};
        const std::array<std::string_view, 5> names{{ent->dimtxsty, ent->dimldrblk,
            ent->dimblk, ent->dimblk1, ent->dimblk2}};
        for (int code = 340; code <= 347; ++code) {
            if ((code >= 341 && version <= DRW::AC1014)
                || (code >= 345 && version < DRW::AC1021)) continue;
            const auto field = resourceVars.find(code);
            const std::string_view token = field != resourceVars.end()
                ? std::string_view(*field->second->content.s)
                : code <= 344 ? names[code - 340] : std::string_view{};
            if (field != resourceVars.end() && token.empty()) continue;
            const auto& source = *sources[code - 340];
            std::uint64_t lexicalHandle = 0u;
            const bool matchingHandle = parseRawDxfHandleLexeme(token, lexicalHandle)
                && lexicalHandle == source.ref;
            if (source.ref == 0u) {
                if (code == 340 && source.code == 0 && !token.empty()) {
                    // Compatible DIMSTYLE input can contain a modeled STYLE
                    // name, including the default synthesized by import. A
                    // hexadecimal token remains a literal handle, even if a
                    // STYLE with that spelling exists. Test the syntax rather
                    // than the bounded handle parser so an over-wide hex
                    // token cannot accidentally become a name.
                    const bool hexToken = std::all_of(token.begin(), token.end(),
                        [](char c) {
                            return (c >= '0' && c <= '9')
                                || (c >= 'A' && c <= 'F')
                                || (c >= 'a' && c <= 'f');
                        });
                    if (!hexToken) {
                        const auto row = textStyleMap.find(dxfSymbolNameKey(token));
                        if (row == textStyleMap.end()) {
                            recordOperationDiagnostic(DRW::OperationPhase::Tables,
                                DRW::OperationCause::ValidationFailure,
                                "unresolved-dimstyle-text-style",
                                "DIMSTYLE group-340 name has no emitted STYLE row", 0,
                                false, ent->handle, ent->handle != DRW::NoHandle);
                            return failDxfWrite();
                        }
                        emittedDimTextStyleHandle = row->second;
                        hasEmittedDimTextStyleHandle = true;
                    }
                }
                if (code >= 341 && source.code == 5 && (token.empty() || matchingHandle)) {
                    if (code <= 344) emittedArrowBlockHandles[code] = 0u;
                    else emittedLinetypeHandles[code] = 0u;
                }
                continue;
            }
            std::uint32_t emitted = 0u;
            std::string key;
            if (code == 340) {
                const auto named = m_sourceTextStyleNamesByHandle.find(source.ref);
                const auto target = m_writingContext.sourceHandleToWrittenTableMap.find(source.ref);
                if (named != m_sourceTextStyleNamesByHandle.end()
                    && target != m_writingContext.sourceHandleToWrittenTableMap.end()) {
                    const auto row = textStyleMap.find(named->second);
                    if (row != textStyleMap.end() && row->second == target->second) {
                        key = named->second; emitted = target->second;
                    }
                }
            } else if (code <= 344) {
                const auto named = m_sourceBlockRecordNamesByHandle.find(source.ref);
                const auto target = m_sourceBlockRecordHandles.find(source.ref);
                if (named != m_sourceBlockRecordNamesByHandle.end()
                    && target != m_sourceBlockRecordHandles.end()) {
                    const auto row = blockMap.find(named->second);
                    if (row != blockMap.end() && row->second == target->second) {
                        key = named->second; emitted = target->second;
                    }
                }
            } else {
                const auto row = m_sourceLinetypeTargetsByHandle.find(source.ref);
                if (row != m_sourceLinetypeTargetsByHandle.end()) {
                    key = row->second.name; emitted = row->second.emittedHandle;
                }
            }
            // A known source identity, its field role, and the emitted row
            // must agree. Never reinterpret arbitrary legacy name text as a
            // handle or bind it through an unrelated table's alias map.
            if (emitted && (token.empty() || matchingHandle || dxfSymbolNameKey(token) == key)) {
                if (code == 340) { emittedDimTextStyleHandle = emitted; hasEmittedDimTextStyleHandle = true; }
                else if (code <= 344) {
                    emittedArrowBlockHandles[code] = emitted;
                    compatibleArrowNames[code] = key;
                    pendingArrowBlockNames.push_back(key);
                } else emittedLinetypeHandles[code] = emitted;
            } else if (code >= 341 && source.code == 5
                       && (matchingHandle || (code >= 345 && field == resourceVars.end()))) {
                // Compatible transport retains explicit unresolved references;
                // it does not qualify them. Strict conversion still refuses.
                if (code <= 344) emittedArrowBlockHandles[code] = source.ref;
                else emittedLinetypeHandles[code] = source.ref;
            }
        }
    }

    RecordStateScope state(*this, ent);
    for (const std::string& name : pendingArrowBlockNames) {
        if (!recordPendingDxfDimstyleBlockResource(name, ent->handle))
            return false;
    }
    DxfWriterRecordScope record(*writer);
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009 && !allocateDxfHandle(allocatedHandle))
        return false;
    writer->writeString(0, "DIMSTYLE");
    if (!dimstyleStd) {
        const std::string name = dxfSymbolNameKey(ent->name);
        if (name == "STANDARD")
            dimstyleStd = true;
    }
    if (version > DRW::AC1009) {
        writer->writeString(105, toHexStr(allocatedHandle));
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1012) {
        writer->writeString(330, "A");
    }
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbDimStyleTableRecord");
        writer->writeUtf8String(2, ent->name);
    } else
        writer->writeUtf8Caps(2, ent->name);
    writer->writeInt16(70, ent->flags);
    if ( version == DRW::AC1009 || !(ent->dimpost.empty()) )
        writer->writeUtf8String(3, ent->dimpost);
    if ( version == DRW::AC1009 || !(ent->dimapost.empty()) )
        writer->writeUtf8String(4, ent->dimapost);
    if ( version == DRW::AC1009 || !(ent->dimblk.empty()) )
        writer->writeUtf8String(5, ent->dimblk);
    if ( version == DRW::AC1009 || !(ent->dimblk1.empty()) )
        writer->writeUtf8String(6, ent->dimblk1);
    if ( version == DRW::AC1009 || !(ent->dimblk2.empty()) )
        writer->writeUtf8String(7, ent->dimblk2);
    // De-dup: the prepareDRWDimStyle* helpers populate ent->vars (via d.add)
    // with the real modified values; the POD members below keep reset() defaults.
    // Emitting both produced DUPLICATE DXF group codes (default + real) that ezdxf
    // flags. Route the POD writes through guards that skip any code already in
    // ent->vars, so the vars loop below emits the single real value. (P3 #6)
    auto wD = [&](int code, double val) {
        if (!dimVarCodes.count(code)) writer->writeDouble(code, val); };
    auto wI = [&](int code, int val) {
        if (!dimVarCodes.count(code)) writer->writeInt16(code, val); };
    wD(40, ent->dimscale);
    wD(41, ent->dimasz);
    wD(42, ent->dimexo);
    wD(43, ent->dimdli);
    wD(44, ent->dimexe);
    wD(45, ent->dimrnd);
    wD(46, ent->dimdle);
    wD(47, ent->dimtp);
    wD(48, ent->dimtm);
    if (version >= DRW::AC1021)
        wD(49, ent->dimfxl);
    if (version >= DRW::AC1021 && !dimVarCodes.count(50)
        && ent->dimjogang != 0.0)
        writer->writeDouble(50, ent->dimjogang);
    wD(140, ent->dimtxt);
    wD(141, ent->dimcen);
    wD(142, ent->dimtsz);
    wD(143, ent->dimaltf);
    wD(144, ent->dimlfac);
    wD(145, ent->dimtvp);
    wD(146, ent->dimtfac);
    wD(147, ent->dimgap);
    if (version > DRW::AC1014) {
        wD(148, ent->dimaltrnd);
    }
    wI(71, ent->dimtol);
    wI(72, ent->dimlim);
    wI(73, ent->dimtih);
    wI(74, ent->dimtoh);
    wI(75, ent->dimse1);
    wI(76, ent->dimse2);
    wI(77, ent->dimtad);
    wI(78, ent->dimzin);
    if (version >= DRW::AC1021) {
        if (!dimVarCodes.count(69))
            writer->writeInt16(69, ent->dimtfill);
        if (!dimVarCodes.count(90))
            writer->writeInt32(90, ent->dimarcsym);
        if (!dimVarCodes.count(70)
            && (!dimstyleTextFillColorIsDefault()
                || ent->hasDxfDimensionFillColor()))
            writer->writeInt16(70, ent->dimtfillclr);
    }
    if (version > DRW::AC1014) {
        wI(79, ent->dimazin);
    }
    wI(170, ent->dimalt);
    wI(171, ent->dimaltd);
    wI(172, ent->dimtofl);
    wI(173, ent->dimsah);
    wI(174, ent->dimtix);
    wI(175, ent->dimsoxd);
    wI(176, ent->dimclrd);
    wI(177, ent->dimclre);
    wI(178, ent->dimclrt);
    if (version > DRW::AC1014) {
        wI(179, ent->dimadec);
    }
    if (version > DRW::AC1009) {
        if (version < DRW::AC1015)
            wI(270, legacyDimunit);
        wI(271, ent->dimdec);
        wI(272, ent->dimtdec);
        wI(273, ent->dimaltu);
        wI(274, ent->dimalttd);
        wI(275, ent->dimaunit);
    }
    if (version > DRW::AC1014) {
        wI(276, ent->dimfrac);
        wI(277, ent->dimlunit);
        wI(278, ent->dimdsep);
        wI(279, ent->dimtmove);
    }
    if (version > DRW::AC1009) {
        wI(280, ent->dimjust);
        wI(281, ent->dimsd1);
        wI(282, ent->dimsd2);
        wI(283, ent->dimtolj);
        wI(284, ent->dimtzin);
        wI(285, ent->dimaltz);
        wI(286, ent->dimaltttz);
        if (version < DRW::AC1015)
            wI(287, legacyDimfit);
        wI(288, ent->dimupt);
    }
    if (version > DRW::AC1014) {
        wI(289, ent->dimatfit);
    }
    if (version > DRW::AC1018 && ent->dimfxlon != 0
        && !dimVarCodes.count(290))
        writer->writeBool(290, ent->dimfxlon != 0);
    if (version >= DRW::AC1024 && !dimVarCodes.count(295))
        writer->writeBool(295, ent->dimtxtdirection != 0);
    if (version > DRW::AC1009) {
        if (!dimVarCodes.count(340)) {
            if (hasEmittedDimTextStyleHandle) {
                writer->writeUtf8String(
                    340, toHexStr(emittedDimTextStyleHandle));
            } else {
                const std::string txstyname =
                    dxfSymbolNameKey(ent->dimtxsty);
                if (textStyleMap.count(txstyname) > 0) {
                    const std::uint32_t txstyHandle =
                        (*(textStyleMap.find(txstyname))).second;
                    writer->writeUtf8String(340, toHexStr(txstyHandle));
                }
            }
        }
    }
    if (version > DRW::AC1014) {
        const auto writeBlockHandle = [this, &dimVarCodes,
                                       &emittedArrowBlockHandles,
                                       strictModernConversion](int code,
                                                               const UTF8STRING& name) {
            if (dimVarCodes.count(code))
                return;
            if (strictModernConversion || emittedArrowBlockHandles.count(code) != 0u) {
                const auto emitted = emittedArrowBlockHandles.find(code);
                if (emitted != emittedArrowBlockHandles.end())
                    writer->writeUtf8String(code, toHexStr(emitted->second));
                return;
            }
            const auto block = blockMap.find(dxfSymbolNameKey(name));
            if (block != blockMap.end())
                writer->writeUtf8String(code, toHexStr(block->second));
        };
        writeBlockHandle(341, ent->dimldrblk);
        writeBlockHandle(342, ent->dimblk);
        writeBlockHandle(343, ent->dimblk1);
        writeBlockHandle(344, ent->dimblk2);
        wI(371, ent->dimlwd);
        wI(372, ent->dimlwe);
    }
    for (const auto& linetype : emittedLinetypeHandles) {
        writer->writeUtf8String(linetype.first,
                                toHexStr(linetype.second));
    }
    for (auto& kv : ent->vars) {
        DRW_Variant* v = kv.second;
        if (v == nullptr)
            continue;
        if (v->code() == 50 && v->type() == DRW_Variant::DOUBLE
            && v->d_val() == 0.0)
            continue;
        const DxfDimstyleVariableSpec* spec =
            findDxfDimstyleVariableSpec(v->code());
        if (spec == nullptr || version < spec->minimumVersion)
            continue;
        if ((strictModernConversion || (v->code() == 340 && hasEmittedDimTextStyleHandle)
                || emittedArrowBlockHandles.count(v->code()) != 0u)
            && v->code() >= 340 && v->code() <= 344) {
            if (v->code() == 340) {
                if (hasEmittedDimTextStyleHandle)
                    writer->writeUtf8String(
                        340, toHexStr(emittedDimTextStyleHandle));
            } else {
                const auto emitted =
                    emittedArrowBlockHandles.find(v->code());
                if (emitted != emittedArrowBlockHandles.end())
                    writer->writeUtf8String(v->code(),
                                            toHexStr(emitted->second));
            }
            continue;
        }
        if ((strictModernConversion || emittedLinetypeHandles.count(v->code()) != 0u) && version >= DRW::AC1021
            && v->code() >= 345 && v->code() <= 347)
            continue;
        if (!strictModernConversion && version > DRW::AC1014 && v->code() >= 5 && v->code() <= 7) {
            const auto name = compatibleArrowNames.find(v->code() + 337);
            if (name != compatibleArrowNames.end()) {
                writer->writeUtf8String(v->code(), name->second);
                continue;
            }
        }
        switch (v->type()) {
            case DRW_Variant::STRING:
                // syncStructToVars() supplies empty optional references for
                // unset fields. Match the POD path's omission policy instead
                // of emitting an invalid empty handle. Explicit "0" and
                // nonempty source lexemes keep their existing semantics;
                // resource identity resolution is a separate concern.
                if (v->code() >= 341 && v->code() <= 347
                    && v->c_str()[0] == '\0')
                    break;
                writer->writeUtf8String(v->code(), v->c_str());
                break;
            case DRW_Variant::INTEGER:
                if (dxfDimstyleVariableIsBoolean(v->code()))
                    writer->writeBool(v->code(), v->i_val() != 0);
                else if (v->code() == 90)
                    writer->writeInt32(v->code(), v->i_val());
                else
                    writer->writeInt16(v->code(), v->i_val());
                break;
            case DRW_Variant::INTEGER64: writer->writeInt64(v->code(), v->i64_val()); break;
            case DRW_Variant::DOUBLE:  writer->writeDouble(v->code(), v->d_val()); break;
            default: break;
        }
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData)) {
        m_writeError = true;
        return false;
    }
    if (writer->hasWriteError()) {
        m_writeError = true;
        return false;
    }
    if (!recordEmittedDxfDimStyleName(ent->name)
        || !preflightDxfWrite() || !recordDxfTableRow() || !record.commit()) {
        m_writeError = true;
        return false;
    }
    if (version == DRW::AC1024) {
        for (DxfDimstyleHeaderHandleSink* sink =
                 activeDxfDimstyleHeaderHandleSink;
             sink != nullptr; sink = sink->previous) {
            if (sink->owner == this) {
                sink->handles->push_back(allocatedHandle);
                break;
            }
        }
    }
    state.commit();
    return true;
}

bool dxfRW::writeView(DRW_View *ent){
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    const bool hasUcsReferences = ent != nullptr
        && (ent->namedUCS_ID != 0 || ent->baseUCS_ID != 0);
    const bool hasLiveSectionReference = ent != nullptr
        && ent->m_liveSectionHandle != 0u;
    if (!preflightTableEntry(ent)
        || !ent->validateDxf(version)
        // VIEW group 79 is part of the UCS payload only when group 72 is set.
        // Do not reject ordinary no-UCS records because the model's legacy
        // default orthographic type is nonzero; the field is not serialized.
        || (!ent->hasUCS && hasUcsReferences)
        || (version <= DRW::AC1014
            && (ent->hasUCS || ent->renderMode != 0u))
        || (ent->hasUCS
            && (ent->ucsOrthoType < 0 || ent->ucsOrthoType > 6))
        || (ent->baseUCS_ID != 0 && ent->ucsOrthoType == 0)
        || (ent->m_backgroundHandle != 0
            && std::find(m_resolvedBackgroundHandles.begin(),
                         m_resolvedBackgroundHandles.end(),
                         ent->m_backgroundHandle)
                == m_resolvedBackgroundHandles.end())
        || (ent->m_sunHandle != 0
            && (version < DRW::AC1021
                || std::find(m_resolvedSunHandles.begin(),
                             m_resolvedSunHandles.end(), ent->m_sunHandle)
                    == m_resolvedSunHandles.end()))
        || (hasLiveSectionReference
            && (version < DRW::AC1021
                || std::find(m_resolvedLiveSectionHandles.begin(),
                             m_resolvedLiveSectionHandles.end(),
                             ent->m_liveSectionHandle)
                    == m_resolvedLiveSectionHandles.end()))) {
        m_writeError = true;
        return false;
    }
    // R2007 added camera plottability, viewport lighting, and the background
    // and visual-style references. Do not silently discard populated state
    // when targeting an earlier VIEW table schema.
    if (version <= DRW::AC1018
        && (ent->cameraPlottable || !ent->m_useDefaultLights
            || ent->m_defaultLightingType != 1u
            || ent->m_brightness != 0.0 || ent->m_contrast != 0.0
            || ent->m_backgroundHandle != 0u
            || ent->m_visualStyleHandle != 0u)) {
        m_writeError = true;
        return false;
    }
    const std::uint32_t emittedBackgroundHandle =
        version > DRW::AC1018 && ent->m_backgroundHandle != 0u
            ? emittedReference(ent->m_backgroundHandle) : 0u;
    const std::uint32_t emittedVisualStyleHandle =
        version > DRW::AC1018 && ent->m_visualStyleHandle != 0u
            ? emittedReference(ent->m_visualStyleHandle) : 0u;
    const std::uint32_t emittedBaseUcsHandle =
        version > DRW::AC1009 && ent->hasUCS && ent->baseUCS_ID != 0u
            ? emittedReference(ent->baseUCS_ID) : 0u;
    const std::uint32_t emittedNamedUcsHandle =
        version > DRW::AC1009 && ent->hasUCS && ent->namedUCS_ID != 0u
            ? emittedReference(ent->namedUCS_ID) : 0u;
    const std::uint32_t emittedLiveSectionHandle =
        hasLiveSectionReference
            ? emittedReference(ent->m_liveSectionHandle) : 0u;
    const std::uint32_t emittedSunHandle =
        version > DRW::AC1018 && ent->m_sunHandle != 0u
            ? emittedReference(ent->m_sunHandle) : 0u;
    if ((ent->m_backgroundHandle != 0u
         && version > DRW::AC1018
         && (emittedBackgroundHandle == 0u
             || emittedBackgroundHandle == DRW::NoHandle))
        || (ent->m_visualStyleHandle != 0u
            && version > DRW::AC1018
            && (emittedVisualStyleHandle == 0u
                || emittedVisualStyleHandle == DRW::NoHandle))
        || (ent->baseUCS_ID != 0u && ent->hasUCS
            && version > DRW::AC1009
            && (emittedBaseUcsHandle == 0u
                || emittedBaseUcsHandle == DRW::NoHandle))
        || (ent->namedUCS_ID != 0u && ent->hasUCS
            && version > DRW::AC1009
            && (emittedNamedUcsHandle == 0u
                || emittedNamedUcsHandle == DRW::NoHandle))
        || (hasLiveSectionReference
            && (emittedLiveSectionHandle == 0u
                || emittedLiveSectionHandle == DRW::NoHandle))
        || (ent->m_sunHandle != 0u
            && (emittedSunHandle == 0u || emittedSunHandle == DRW::NoHandle)))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009) {
        const bool hasSourceHandle = ent->handle != 0u
            && ent->handle != DRW::NoHandle;
        if (hasSourceHandle) {
            const auto existing =
                m_writingContext.sourceHandleToWrittenTableMap.find(
                    ent->handle);
            if (m_writtenDxfViewTableSources.count(ent->handle) != 0u
                || m_writtenDxfSourceTableHandles.count(ent->handle) != 0u)
                return failDxfWrite();
            allocatedHandle = existing ==
                    m_writingContext.sourceHandleToWrittenTableMap.end()
                ? preallocateTableRecordHandle(ent->handle)
                : existing->second;
            if (allocatedHandle == 0u)
                return false;
        } else if (!allocateDxfHandle(allocatedHandle)) {
            return false;
        }
    }
    bool result = writer->writeString(0, "VIEW");
    if (version > DRW::AC1009) {
        writer->writeString(5, toHexStr(allocatedHandle));
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1009) {
        if (version > DRW::AC1012)
            writer->writeString(330, "6");
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbViewTableRecord");
        writer->writeUtf8String(2, ent->name);
    } else
        writer->writeUtf8Caps(2, ent->name);
    writer->writeInt16(70, ent->flags);
    writer->writeDouble(40, ent->size.y);
    writer->writeDouble(10, ent->center.x);
    writer->writeDouble(20, ent->center.y);
    writer->writeDouble(41, ent->size.x);
    writer->writeDouble(11, ent->viewDirectionFromTarget.x);
    writer->writeDouble(21, ent->viewDirectionFromTarget.y);
    writer->writeDouble(31, ent->viewDirectionFromTarget.z);
    writer->writeDouble(12, ent->targetPoint.x);
    writer->writeDouble(22, ent->targetPoint.y);
    writer->writeDouble(32, ent->targetPoint.z);
    writer->writeDouble(42, ent->lensLen);
    writer->writeDouble(43, ent->frontClippingPlaneOffset);
    writer->writeDouble(44, ent->backClippingPlaneOffset);
    writer->writeDouble(50, ent->twistAngle);
    writer->writeInt16(71, ent->viewMode);
    if (version > DRW::AC1009) {
        writer->writeInt16(281, static_cast<int>(ent->renderMode));
        // Boolean semantics do not change the 60-79 DXF wire width: these
        // flags are 16-bit integers, including in binary DXF.
        writer->writeInt16(72, ent->hasUCS ? 1 : 0);
        if (ent->hasUCS) {
            writer->writeDouble(110, ent->ucsOrigin.x);
            writer->writeDouble(120, ent->ucsOrigin.y);
            writer->writeDouble(130, ent->ucsOrigin.z);
            writer->writeDouble(111, ent->ucsXAxis.x);
            writer->writeDouble(121, ent->ucsXAxis.y);
            writer->writeDouble(131, ent->ucsXAxis.z);
            writer->writeDouble(112, ent->ucsYAxis.x);
            writer->writeDouble(122, ent->ucsYAxis.y);
            writer->writeDouble(132, ent->ucsYAxis.z);
            writer->writeInt16(79, ent->ucsOrthoType);
            writer->writeDouble(146, ent->ucsElevation);
        }
        if (version > DRW::AC1018)
            writer->writeInt16(73, ent->cameraPlottable ? 1 : 0);
    }
    if (version > DRW::AC1018) {
        writer->writeBool(292, ent->m_useDefaultLights);
        writer->writeInt16(282, ent->m_defaultLightingType);
        writer->writeDouble(141, ent->m_brightness);
        writer->writeDouble(142, ent->m_contrast);
        writer->writeInt16(63, static_cast<int>(ent->m_ambientColor));
        if (ent->m_backgroundHandle != 0)
            writer->writeString(332, toHexStr(emittedBackgroundHandle));
        if (hasLiveSectionReference)
            writer->writeString(334, toHexStr(emittedLiveSectionHandle));
        if (ent->m_visualStyleHandle != 0)
            writer->writeString(348, toHexStr(emittedVisualStyleHandle));
        if (ent->m_sunHandle != 0)
            writer->writeString(361, toHexStr(emittedSunHandle));
    }
    if (version > DRW::AC1009 && ent->hasUCS) {
        if (ent->baseUCS_ID != 0)
            writer->writeString(346, toHexStr(emittedBaseUcsHandle));
        if (ent->namedUCS_ID != 0)
            writer->writeString(345, toHexStr(emittedNamedUcsHandle));
    }
    if (!ent->extData.empty())
        result = writeExtData(ent->extData) && result;
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (version > DRW::AC1009 && ent->handle != 0u
        && ent->handle != DRW::NoHandle) {
        if (!bindDxfWriteSourceTableHandle(ent->handle, allocatedHandle))
            return false;
        const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
        try {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::ViewTableIdentityInsert, {},
                ent->handle, allocatedHandle, false});
            if (!m_writtenDxfViewTableSources.insert(ent->handle).second) {
                m_dxfWriteMutations.resize(mutationCheckpoint);
                return failDxfWrite();
            }
        } catch (...) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            return failDxfWrite();
        }
    }
    if (!preflightDxfWrite() || !recordDxfTableRow() || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeUCS(DRW_UCS *ent){
    if (ent == nullptr)
        return failDxfWrite();
    const auto isZeroPoint = [](const DRW_Coord& point) {
        return point.x == 0.0 && point.y == 0.0 && point.z == 0.0;
    };
    const auto samePoint = [](const DRW_Coord& left,
                              const DRW_Coord& right) {
        return left.x == right.x && left.y == right.y
            && left.z == right.z;
    };
    const bool hasLegacyOrigin = !isZeroPoint(ent->orthoOrigin);
    const bool hasOptions = !ent->orthographicOptions.empty();
    const bool oldTarget = version <= DRW::AC1014;
    // orthographicOptions is the canonical repeated DXF tuple vector.
    // orthoOrigin remains a compatibility projection of its first point. A
    // zero legacy field is also the default for vector-only API callers; a
    // conflicting nonzero mirror is ambiguous and must not be silently lost.
    const bool conflictingLegacyOrigin = hasOptions && hasLegacyOrigin
        && !samePoint(ent->orthoOrigin,
                      ent->orthographicOptions.front().point);
    const bool legacyOriginWithoutOption = !hasOptions && hasLegacyOrigin;
    if (ent->orthoType != 0 || ent->baseUcsHandle.ref != 0
        || (oldTarget && (hasOptions || hasLegacyOrigin
                          || ent->elevation != 0.0))
        || conflictingLegacyOrigin || legacyOriginWithoutOption)
        return failDxfWrite();
    if (!preflightTableEntry(ent)
        || !ent->validateDxf()) {
        return failDxfWrite();
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    bool result = true;
    const auto write = [&result](bool ok) { result = ok && result; };
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009) {
        allocatedHandle = remapObjectHandle(ent->handle);
        if (allocatedHandle != 0) {
            if (isDxfFixedOutputHandle(allocatedHandle)
                || !reserveHandle(allocatedHandle))
                return false;
        } else if (!allocateDxfHandle(allocatedHandle)) {
            return false;
        }
    }
    write(writer->writeString(0, "UCS"));
    if (version > DRW::AC1009) {
        write(writer->writeString(5, toHexStr(allocatedHandle)));
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1009) {
        if (version > DRW::AC1012)
            write(writer->writeString(330, "7"));
        write(writer->writeString(100, "AcDbSymbolTableRecord"));
        write(writer->writeString(100, "AcDbUCSTableRecord"));
        write(writer->writeUtf8String(2, ent->name));
    } else
        write(writer->writeUtf8Caps(2, ent->name));
    write(writer->writeInt16(70, ent->flags));
    write(writer->writeDouble(10, ent->origin.x));
    write(writer->writeDouble(20, ent->origin.y));
    write(writer->writeDouble(30, ent->origin.z));
    write(writer->writeDouble(11, ent->xAxisDirection.x));
    write(writer->writeDouble(21, ent->xAxisDirection.y));
    write(writer->writeDouble(31, ent->xAxisDirection.z));
    write(writer->writeDouble(12, ent->yAxisDirection.x));
    write(writer->writeDouble(22, ent->yAxisDirection.y));
    write(writer->writeDouble(32, ent->yAxisDirection.z));
    if (version > DRW::AC1014) {
        // The UCS DXF table-record contract documents group 79 as zero.
        // Nonzero shared/DWG state is refused above until its DXF mapping is
        // resolved independently from the repeated group-71 option tuples.
        write(writer->writeInt16(79, 0));
        write(writer->writeDouble(146, ent->elevation));
        for (const DRW_UCSOrthoPoint& option : ent->orthographicOptions) {
            write(writer->writeInt16(71, option.type));
            write(writer->writeDouble(13, option.point.x));
            write(writer->writeDouble(23, option.point.y));
            write(writer->writeDouble(33, option.point.z));
        }
    }
    if (!ent->extData.empty())
        result = writeExtData(ent->extData) && result;
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (!preflightDxfWrite() || !recordDxfTableRow() || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeAppId(DRW_AppId *ent){
    // APPID DXF records define groups 2 and 70 (plus the R2000+ subclass
    // marker).  unknown71 is retained for DWG compatibility only; group 71
    // has no documented APPID meaning, so do not emit an unqualified field.
    if (ent != nullptr && ent->unknown71 != 0)
        return failDxfWrite();
    if (!preflightTableEntry(ent)
        || !ent->validateDxf()) {
        m_writeError = true;
        return false;
    }
    const std::string strname = dxfSymbolNameKey(ent->name);
    // The built-in is serialized by writeTables before this callback. Bind
    // only that actual route, never a synthetic row requested elsewhere.
    if (strname == "ACAD") {
        // Non-flag metadata cannot be added to the already-written built-in
        // row. Its fixed-width flags can be backpatched after the callback.
        if (!ent->appData.empty() || !ent->extData.empty()
            || !ent->reactorHandles.empty() || ent->reactorCount() != 0
            || ent->xDictHandle != 0 || !ent->pendingAppIdResolutions.empty()
            || !ent->pendingLayerRefResolutions.empty())
            return failDxfWrite();
        auto* flagSink = activeDxfCanonicalAppIdFlagSink;
        if (flagSink == nullptr || flagSink->owner != this) {
            if (ent->flags != 0) return failDxfWrite();
        } else {
            if (flagSink->seen && flagSink->flags != ent->flags)
                return failDxfWrite();
            flagSink->seen = true;
            flagSink->flags = ent->flags;
        }
        if (version <= DRW::AC1009 || ent->handle == 0u || ent->handle == DRW::NoHandle)
            return true;
        if (m_registeredDxfXdataAppIds.count("ACAD") != 1u) return failDxfWrite();
        RecordStateScope state(*this);
        if (!bindDxfWriteSourceTableHandle(ent->handle, 0x12u)) return false;
        state.commit();
        return true;
    }
    if (m_registeredDxfXdataAppIds.count(strname) != 0) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    std::uint32_t allocatedHandle = 0;
    if (version > DRW::AC1009) {
        if (ent->handle == 0u || ent->handle == DRW::NoHandle) {
            if (!allocateDxfHandle(allocatedHandle)) return false;
        } else {
            allocatedHandle = preallocateTableRecordHandle(ent->handle);
            if (allocatedHandle == 0u) return false;
        }
    }
    bool result = writer->writeString(0, "APPID");
    if (version > DRW::AC1009) {
        result = writer->writeString(5, toHexStr(allocatedHandle)) && result;
    }
    if (!writeTableEntryAppData(*ent))
        return false;
    if (version > DRW::AC1009) {
        if (version > DRW::AC1014) {
            result = writer->writeString(330, "9") && result;
        }
        result = writer->writeString(100, "AcDbSymbolTableRecord") && result;
        result = writer->writeString(100, "AcDbRegAppTableRecord") && result;
        result = writer->writeUtf8String(2, ent->name) && result;
    } else {
        result = writer->writeUtf8Caps(2, ent->name) && result;
    }
    result = writer->writeInt16(70, ent->flags) && result;
    if (!ent->extData.empty())
        result = writeExtData(ent->extData) && result;
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (!preflightDxfWrite() || !recordDxfTableRow()
        || (version > DRW::AC1009 && ent->handle != 0u && ent->handle != DRW::NoHandle
            && !bindDxfWriteSourceTableHandle(ent->handle, allocatedHandle))
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    try {
        if (!m_registeredDxfXdataAppIds.insert(strname).second) {
            m_writeError = true;
            return false;
        }
    } catch (...) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

std::uint32_t dxfRW::remapEntityHandle(std::uint32_t sourceHandle) const {
    const auto it = m_writingContext.sourceHandleToMintedMap.find(sourceHandle);
    return it == m_writingContext.sourceHandleToMintedMap.end()
        ? sourceHandle : it->second;
}
