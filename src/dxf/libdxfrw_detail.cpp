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

namespace drw_detail {

int dictionaryEntryCode(const DRW_Dictionary::Entry& entry,
                        int defaultCode) noexcept{
    using Code = DRW_Dictionary::Entry::DxfHandleCode;
    switch (entry.m_dxfHandleCode) {
    case Code::SoftOwner:
        return 350;
    case Code::HardOwner:
        return 360;
    case Code::Unspecified:
    default:
        return defaultCode;
    }
}

bool dxfAsciiNameEquals(std::string_view left,
                        std::string_view right) noexcept{
    return left.size() == right.size()
        && std::equal(left.begin(), left.end(), right.begin(),
            [](unsigned char lhs, unsigned char rhs) {
                return dxfAsciiUpper(lhs) == dxfAsciiUpper(rhs);
            });
}

thread_local DxfDimstyleHeaderHandleSink* activeDxfDimstyleHeaderHandleSink =
    nullptr;

thread_local DxfCanonicalAppIdFlagSink* activeDxfCanonicalAppIdFlagSink = nullptr;

bool normalizedDxfInfiniteLineDirection(const DRW_Coord& input,
                                        DRW_Coord& unit) noexcept{
    if (!std::isfinite(input.x) || !std::isfinite(input.y)
        || !std::isfinite(input.z))
        return false;
    const double scale = std::max({std::abs(input.x), std::abs(input.y),
                                   std::abs(input.z)});
    if (scale == 0.0)
        return false;

    // Scaling first prevents subnormal or DBL_MAX inputs from acquiring a zero
    // or infinite length. At least one scaled component has magnitude one, so
    // the remaining length calculation is bounded to [1, sqrt(3)].
    const double x = input.x / scale;
    const double y = input.y / scale;
    const double z = input.z / scale;
    const double length = std::sqrt(x * x + y * y + z * z);
    unit = {x / length, y / length, z / length};
    return true;
}

bool isDxfHexText(std::string_view text){
    if ((text.size() & 1u) != 0)
        return false;
    return std::all_of(text.begin(), text.end(), [](char value) {
        return std::isxdigit(static_cast<unsigned char>(value)) != 0;
    });
}

bool isValidDxfEedVariant(const DRW_Variant *value){
    if (value == nullptr)
        return false;

    switch (value->code()) {
    case 1000:
    case 1001:
    case 1002:
    case 1005:
        return value->type() == DRW_Variant::STRING
            && value->content.s != nullptr;
    case 1003:
        // An unresolved DWG handle is not a DXF layer name. Keep the raw
        // value for DWG replay, but never publish its hex spelling as XDATA.
        return value->type() == DRW_Variant::STRING
            && value->content.s != nullptr && !value->activeDwgLayerReference();
    case 1004:
        if (value->type() == DRW_Variant::BINARY) {
            return value->content.b != nullptr
                && value->content.b->size()
                    <= DRW::kMaxDxfBinaryPayloadBytes;
        }
        return value->type() == DRW_Variant::STRING
            && value->content.s != nullptr
            && isDxfHexText(*value->content.s)
            && value->content.s->size() / 2u
                <= DRW::kMaxDxfBinaryPayloadBytes;
    case 1010:
    case 1011:
    case 1012:
    case 1013:
        return value->type() == DRW_Variant::COORD
            && value->content.v != nullptr
            && std::isfinite(value->content.v->x)
            && std::isfinite(value->content.v->y)
            && std::isfinite(value->content.v->z);
    case 1040:
    case 1041:
    case 1042:
        return value->type() == DRW_Variant::DOUBLE
            && std::isfinite(value->content.d);
    case 1070:
        return value->type() == DRW_Variant::INTEGER;
    case 1071:
        if (value->type() == DRW_Variant::INTEGER)
            return true;
        return value->type() == DRW_Variant::INTEGER64
            && value->content.i64 >= std::numeric_limits<std::int32_t>::min()
            && value->content.i64 <= std::numeric_limits<std::int32_t>::max();
    default:
        return false;
    }
}

bool isSafeDxfRecordText(std::string_view text){
    return text.find('\0') == std::string_view::npos
        && text.find('\r') == std::string_view::npos
        && text.find('\n') == std::string_view::npos;
}

bool hasHatchGradientDxfPayload(const DRW_Hatch& hatch){
    // Preserve meaningful inactive companions with the complete DXF group
    // set, which permits a zero stop count when the fill flag is clear.
    return hatch.isGradient != 0 || hatch.gradReserved != 0
        || hatch.gradAngle != 0.0 || hatch.gradShift != 0.0
        || hatch.singleColor != 0 || hatch.gradTint != 0.0
        || !hatch.gradName.empty() || !hatch.gradColors.empty();
}

bool isSafeDxfMTextContent(const std::string& text){
    if (text.find('\0') != std::string::npos)
        return false;
    for (std::size_t offset = 0; offset < text.size(); ++offset) {
        if (text[offset] == '\r') {
            if (offset + 1u >= text.size() || text[offset + 1u] != '\n')
                return false;
            ++offset;
        }
    }
    return true;
}

bool isUtf8ScalarText(const std::string& text){
    return DRW_TextCodec::isUtf8ScalarText(text);
}

bool isFiniteDxfCoord(const DRW_Coord& point){
    return std::isfinite(point.x) && std::isfinite(point.y)
        && std::isfinite(point.z);
}

bool isValidDxfExtrusionDirection(const DRW_Coord& direction){
    if (!isFiniteDxfCoord(direction))
        return false;
    const double magnitude = std::hypot(
        std::hypot(direction.x, direction.y), direction.z);
    return std::isfinite(magnitude) && magnitude > 0.0;
}

bool isValidDxfCircleGeometry(const DRW_Circle& circle){
    return isFiniteDxfCoord(circle.basePoint)
        && std::isfinite(circle.thickness)
        && std::isfinite(circle.radious) && circle.radious > 0.0
        && isValidDxfExtrusionDirection(circle.extPoint);
}

bool isValidDxfArcGeometry(const DRW_Arc& arc){
    return isValidDxfCircleGeometry(arc)
        && std::isfinite(arc.staangle)
        && std::isfinite(arc.endangle);
}

bool isValidDxfEllipseGeometry(const DRW_Ellipse& ellipse){
    if (!isFiniteDxfCoord(ellipse.basePoint)
        || !isFiniteDxfCoord(ellipse.secPoint)
        || !std::isfinite(ellipse.ratio) || ellipse.ratio <= 0.0
        || !std::isfinite(ellipse.staparam)
        || !std::isfinite(ellipse.endparam))
        return false;

    DRW_Coord majorUnit, normalUnit;
    if (!normalizedDxfInfiniteLineDirection(ellipse.secPoint, majorUnit)
        || !normalizedDxfInfiniteLineDirection(ellipse.extPoint, normalUnit))
        return false;

    const double alignment = majorUnit.x * normalUnit.x
        + majorUnit.y * normalUnit.y + majorUnit.z * normalUnit.z;
    // ObjectARX defines the major axis as perpendicular to the ellipse normal
    // within 1e-6. Normalize both vectors first so scaled DXF normals do not
    // change the geometric check.
    return std::isfinite(alignment) && std::abs(alignment) <= 1.0e-6;
}

bool isValidDxfLineWeight(DRW_LW_Conv::lineWidth value){
    switch (value) {
    case DRW_LW_Conv::width00:
    case DRW_LW_Conv::width01:
    case DRW_LW_Conv::width02:
    case DRW_LW_Conv::width03:
    case DRW_LW_Conv::width04:
    case DRW_LW_Conv::width05:
    case DRW_LW_Conv::width06:
    case DRW_LW_Conv::width07:
    case DRW_LW_Conv::width08:
    case DRW_LW_Conv::width09:
    case DRW_LW_Conv::width10:
    case DRW_LW_Conv::width11:
    case DRW_LW_Conv::width12:
    case DRW_LW_Conv::width13:
    case DRW_LW_Conv::width14:
    case DRW_LW_Conv::width15:
    case DRW_LW_Conv::width16:
    case DRW_LW_Conv::width17:
    case DRW_LW_Conv::width18:
    case DRW_LW_Conv::width19:
    case DRW_LW_Conv::width20:
    case DRW_LW_Conv::width21:
    case DRW_LW_Conv::width22:
    case DRW_LW_Conv::width23:
    case DRW_LW_Conv::widthByLayer:
    case DRW_LW_Conv::widthByBlock:
    case DRW_LW_Conv::widthDefault:
        return true;
    }
    return false;
}

bool hasTypedProxyGraphics(const DRW_Entity& entity) noexcept{
    return entity.numProxyGraph != 0 || !entity.proxyGraphics.empty();
}

bool sameDxfTableVariant(const DRW_Variant& a, const DRW_Variant& b){
    if (a.code() != b.code() || a.type() != b.type()
        || a.isLayerRef() != b.isLayerRef()) return false;
    switch (a.type()) {
    case DRW_Variant::STRING:
        return a.content.s && b.content.s && *a.content.s == *b.content.s;
    case DRW_Variant::INTEGER: return a.i_val() == b.i_val();
    case DRW_Variant::INTEGER64: return a.i64_val() == b.i64_val();
    case DRW_Variant::DOUBLE: return a.d_val() == b.d_val();
    case DRW_Variant::COORD:
        return a.content.v && b.content.v && a.content.v->x == b.content.v->x
            && a.content.v->y == b.content.v->y && a.content.v->z == b.content.v->z;
    case DRW_Variant::BINARY:
        return a.content.b && b.content.b && *a.content.b == *b.content.b;
    default: return false;
    }
}

bool sameDxfTableEntryApplicationData(const DRW_TableEntry& original, const DRW_TableEntry& copy){
    if (original.appData.size() != copy.appData.size()
        || original.extData.size() != copy.extData.size()) return false;
    auto left = original.appData.cbegin();
    auto right = copy.appData.cbegin();
    for (; left != original.appData.cend(); ++left, ++right) {
        if (left->size() != right->size()) return false;
        auto a = left->cbegin(); auto b = right->cbegin();
        for (; a != left->cend(); ++a, ++b)
            if (!sameDxfTableVariant(*a, *b)) return false;
    }
    for (std::size_t i = 0; i < original.extData.size(); ++i) {
        const auto* a = original.extData[i]; const auto* b = copy.extData[i];
        if ((a == nullptr) != (b == nullptr)
            || (a && !sameDxfTableVariant(*a, *b))) return false;
    }
    return true;
}

thread_local LightListResolverContext* lightListResolverContext = nullptr;

LightListResolverContext* findLightListResolver(const dxfRW* writer) noexcept{
    for (auto* scope = lightListResolverContext; scope; scope = scope->previous)
        if (scope->writer == writer) return scope;
    return nullptr;
}

thread_local LightPreviewContext* lightPreviewContext = nullptr;

thread_local WipeoutPreviewContext wipeoutPreviewContext{nullptr, nullptr, false};

bool matchesLightPreview(const DRW_Entity& entity, DRW::Version targetVersion,
                         const std::string& targetCodePage){
    const auto& p = entity.proxyGraphicsProvenance();
    static constexpr char expected[] = {8,0,0,0,0,0,0,0};
    return entity.eType == DRW::LIGHT && typeid(entity) == typeid(DRW_Light)
        && p.replayAuthorized && p.origin == DRW_ProxyGraphicsOrigin::ParsedDxf
        && (p.encoding == DRW_ProxyGraphicsEncoding::DxfAscii
            || p.encoding == DRW_ProxyGraphicsEncoding::DxfBinary)
        && p.sourceVersion == DRW::AC1027 && targetVersion == DRW::AC1027
        && p.countCode == 160 && !p.sourceCodePage.empty() && p.sourceCodePage == targetCodePage
        && p.declaredByteCount == sizeof(expected) && entity.numProxyGraph == sizeof(expected)
        && entity.proxyGraphics.size() == sizeof(expected)
        && std::memcmp(entity.proxyGraphics.data(), expected, sizeof(expected)) == 0;
}

bool isValidDxfEntityFields(const DRW_Entity& entity){
    if (entity.space != DRW::ModelSpace && entity.space != DRW::PaperSpace)
        return false;
    if (!isSafeDxfRecordText(entity.layer)
        || !isSafeDxfRecordText(entity.lineType)
        || !isSafeDxfRecordText(entity.colorName))
        return false;
    if (!std::isfinite(entity.ltypeScale) || entity.ltypeScale <= 0.0
        || entity.color < -255 || entity.color > DRW::ColorByLayer
        || (entity.color24 < -1 || entity.color24 > 0xFFFFFF)
        || !isValidDxfLineWeight(entity.lWeight)
        || entity.numProxyGraph < 0
        || entity.reactorHandles.size() > dwgSafety::MaxReactorCount)
        return false;
    if (std::any_of(entity.reactorHandles.cbegin(),
                    entity.reactorHandles.cend(),
                    [](std::uint32_t handle) { return handle == 0; }))
        return false;
    if (std::any_of(entity.extData.cbegin(), entity.extData.cend(),
                    [](const std::shared_ptr<DRW_Variant>& value) {
                        return !isValidDxfEedVariant(value.get());
                    }))
        return false;

    if (const auto *point = dynamic_cast<const DRW_Point*>(&entity)) {
        if (!isFiniteDxfCoord(point->basePoint)
            || !isFiniteDxfCoord(point->extPoint)
            || !std::isfinite(point->thickness)
            || !std::isfinite(point->xAxisAngle))
            return false;
    }
    if (const auto *line = dynamic_cast<const DRW_Line*>(&entity)) {
        if (!isFiniteDxfCoord(line->secPoint))
            return false;
    }
    if (const auto *trace = dynamic_cast<const DRW_Trace*>(&entity)) {
        if (!isFiniteDxfCoord(trace->thirdPoint)
            || !isFiniteDxfCoord(trace->fourPoint))
            return false;
    }
    if (const auto *circle = dynamic_cast<const DRW_Circle*>(&entity)) {
        if (!isValidDxfCircleGeometry(*circle))
            return false;
    }
    if (const auto *arc = dynamic_cast<const DRW_Arc*>(&entity)) {
        if (!isValidDxfArcGeometry(*arc))
            return false;
    }
    if (const auto *ellipse = dynamic_cast<const DRW_Ellipse*>(&entity)) {
        if (!isValidDxfEllipseGeometry(*ellipse))
            return false;
        if (ellipse->ratio > 1.0) {
            // The transformed axis components, rather than its scalar norm,
            // determine whether normalization is representable. correctAxis
            // performs that scaled check before any record is emitted.
            if (!std::isfinite(ellipse->endparam - ellipse->staparam))
                return false;
        }
    }
    if (const auto *text = dynamic_cast<const DRW_Text*>(&entity)) {
        const auto* mtext = dynamic_cast<const DRW_MText*>(text);
        const bool singleLine = typeid(*text) == typeid(DRW_Text)
            || typeid(*text) == typeid(DRW_Attrib)
            || typeid(*text) == typeid(DRW_Attdef);
        const bool safeText = mtext != nullptr
            ? isSafeDxfMTextContent(text->text)
            : singleLine ? text->text.find('\0') == std::string::npos
                         : isSafeDxfRecordText(text->text);
        if (!std::isfinite(text->height) || !std::isfinite(text->angle)
            || !std::isfinite(text->widthscale)
            || !std::isfinite(text->oblique)
            || !safeText
            || !isSafeDxfRecordText(text->style))
            return false;
    }
    // MTEXT's own fields. m_backgroundColorName reaches writeUtf8String, which
    // refuses a string carrying a control character -- and that refusal is a
    // sticky write error that drops the whole record while fileExport still
    // reports success. Every other string this entity writes (layer, lineType,
    // colorName, text, style) is screened here instead; this one has to be too.
    if (const auto *mtext = dynamic_cast<const DRW_MText*>(&entity)) {
        if (!isSafeDxfRecordText(mtext->m_backgroundColorName)
            || !std::isfinite(mtext->m_backgroundScale)
            || !std::isfinite(mtext->m_definedHeight)
            || !std::isfinite(mtext->interlin)
            || mtext->backgroundTrueColorForOutput() < -1
            || mtext->backgroundTrueColorForOutput() > 0xFFFFFF
            || mtext->m_backgroundColor < -255
            || mtext->m_backgroundColor > DRW::ColorByLayer)
            return false;
    }
    if (const auto *insert = dynamic_cast<const DRW_Insert*>(&entity)) {
        if (!std::isfinite(insert->xscale)
            || !std::isfinite(insert->yscale)
            || !std::isfinite(insert->zscale)
            || !std::isfinite(insert->angle)
            || !std::isfinite(insert->colspace)
            || !std::isfinite(insert->rowspace))
            return false;
    }
    return true;
}

bool isValidDxfAppData(const std::list<std::list<DRW_Variant>>& appData){
    for (const std::list<DRW_Variant>& group : appData) {
        bool opened = false;
        int depth = 0;
        for (const DRW_Variant& data : group) {
            if (data.code() == 102) {
                if (data.type() != DRW_Variant::STRING
                    || data.content.s == nullptr)
                    return false;
                const std::string& marker = *data.content.s;
                if (!opened) {
                    if (marker.empty() || marker == "}")
                        return false;
                    opened = true;
                    depth = 1;
                } else if (marker == "}") {
                    if (--depth < 0)
                        return false;
                } else if (!marker.empty() && marker.front() == '{') {
                    if (++depth > DRW::kMaxDxfApplicationGroupNesting)
                        return false;
                } else {
                    return false;
                }
                continue;
            }
            if (!opened || depth == 0)
                return false;
            switch (data.type()) {
            case DRW_Variant::STRING:
                if (data.content.s == nullptr)
                    return false;
                break;
            case DRW_Variant::INTEGER:
            case DRW_Variant::INTEGER64:
                break;
            case DRW_Variant::DOUBLE:
                if (!std::isfinite(data.content.d))
                    return false;
                break;
            default:
                return false;
            }
        }
        if (!group.empty() && (!opened || depth != 0))
            return false;
    }
    return true;
}

bool dxfKeywordEquals(std::string_view value, const char* keyword){
    if (keyword == nullptr || value.size() != std::strlen(keyword))
        return false;
    for (std::size_t i = 0; i < value.size(); ++i) {
        const unsigned char valueChar =
            static_cast<unsigned char>(value[i]);
        const unsigned char keywordChar =
            static_cast<unsigned char>(keyword[i]);
        if (dxfAsciiUpper(valueChar) != dxfAsciiUpper(keywordChar))
            return false;
    }
    return true;
}

std::string dxfSymbolNameKey(std::string_view value){
    std::string key(value);
    std::transform(key.begin(), key.end(), key.begin(),
                   [](unsigned char ch) {
                       return static_cast<char>(dxfAsciiUpper(ch));
                   });
    return key;
}

bool insertDxfXdataAppIdsAtomically(
        std::unordered_set<std::string>& required,
        const std::vector<std::string>& appIds){
    std::vector<std::string> pending;
    try {
        pending.reserve(appIds.size());
        for (const std::string& appId : appIds) {
            if (required.find(appId) == required.end())
                pending.push_back(appId);
        }
        if (pending.size() > required.max_size() - required.size())
            return false;
        required.reserve(required.size() + pending.size());
        for (const std::string& appId : pending)
            required.insert(appId);
    } catch (...) {
        for (const std::string& appId : pending)
            required.erase(appId);
        return false;
    }
    return true;
}

bool isDxfFixedOutputHandle(std::uint32_t handle){
    switch (handle) {
    case 0x1u: case 0x2u: case 0x3u: case 0x5u: case 0x6u: case 0x7u:
    case 0x8u: case 0x9u: case 0xAu: case 0xCu: case 0xDu: case 0x10u:
    case 0x12u: case 0x14u: case 0x15u: case 0x16u: case 0x1Cu:
    case 0x1Du: case 0x1Eu: case 0x1Fu: case 0x20u: case 0x21u:
        return true;
    default:
        return false;
    }
}

bool checkedDxfHandleOffset(std::uint32_t base, std::uint32_t delta,
                            std::uint32_t& result) noexcept{
    if (base > std::numeric_limits<std::uint32_t>::max() - delta)
        return false;
    result = base + delta;
    return true;
}

std::string dxfFieldHandleText(std::uint32_t handle){
    return DxfNumeric::formatHex(handle);
}

bool dxfFieldValuePayloadIsSuppressed(
    DRW::Version version, const DRW_CadValue& value){
    return !value.hasDwgFieldPayload(version);
}

const std::vector<std::uint8_t>* dxfFieldBinaryData(
    const DRW_CadValue& value){
    if (!value.m_rawData.empty())
        return &value.m_rawData;
    if (value.m_value.type() == DRW_Variant::BINARY)
        return value.m_value.binary();
    return nullptr;
}

bool canWriteDxfFieldValue(
    DRW::Version version, const DRW_CadValue& value){
    // This DXF profile suppresses group 302 for unit 12, whereas DWG
    // carries the value string. Do not silently discard a nonempty cache.
    if (version > DRW::AC1018 && value.m_unitType == 12
        && !value.m_valueString.empty())
        return false;
    if ((value.m_dataType == 0 || value.m_dataType == 1 || value.m_dataType == 2
         || value.m_dataType == 4 || value.m_dataType == 64)
        && (value.m_dataSize != 0u || !value.m_rawData.empty()))
        return false;
    if (dxfFieldValuePayloadIsSuppressed(version, value)
        && (value.m_value.type() != DRW_Variant::INVALID
            || value.m_handle != 0u || value.m_dataSize != 0u
            || !value.m_rawData.empty()))
        return false;
    switch (value.m_dataType) {
    case 0:
    case 1:
        return dxfFieldValuePayloadIsSuppressed(version, value)
            || value.m_value.type() == DRW_Variant::INTEGER;
    case 2:
        return dxfFieldValuePayloadIsSuppressed(version, value)
            || (value.m_value.type() == DRW_Variant::DOUBLE
                && std::isfinite(value.m_value.d_val()));
    case 4:
        return dxfFieldValuePayloadIsSuppressed(version, value)
            || (value.m_value.type() == DRW_Variant::STRING
                && value.m_value.content.s != nullptr);
    case 8: {
        const std::vector<std::uint8_t>* data = dxfFieldBinaryData(value);
        return dxfFieldValuePayloadIsSuppressed(version, value)
            || (data != nullptr
                && data->size()
                    <= static_cast<std::size_t>(
                        std::numeric_limits<int>::max())
                && (value.m_dataSize == 0 || value.m_dataSize == data->size()));
    }
    case 16:
    case 32: {
        const std::uint32_t expectedSize =
            static_cast<std::uint32_t>(value.m_dataType == 16 ? 16 : 24);
        if (dxfFieldValuePayloadIsSuppressed(version, value))
            return true;
        if (value.m_value.type() != DRW_Variant::COORD)
            return false;
        const DRW_Coord* point = value.m_value.coord();
        return point != nullptr && std::isfinite(point->x)
            && std::isfinite(point->y)
            && (value.m_dataType == 16 || std::isfinite(point->z))
            && value.m_rawData.empty()
            && (value.m_dataSize == 0 || value.m_dataSize == expectedSize);
    }
    case 64:
        if (dxfFieldValuePayloadIsSuppressed(version, value))
            return true;
        if (value.m_handle == 0u)
            return value.m_value.type() == DRW_Variant::INTEGER
                && value.m_value.i_val() > 0;
        return value.m_handle != DRW::NoHandle
            && value.m_value.type() == DRW_Variant::INTEGER
            && value.m_value.i_val() > 0
            && value.m_handle
                == static_cast<std::uint32_t>(value.m_value.i_val());
    default:
        return false;
    }
}

bool writeDxfBinaryChunks(dxfWriter *writer, const std::string& data){
    static const char hexd[] = "0123456789ABCDEF";
    constexpr std::size_t kChunkBytes = 127;
    for (std::size_t off = 0; off < data.size(); off += kChunkBytes) {
        const std::size_t n = std::min(kChunkBytes, data.size() - off);
        std::string chunk;
        chunk.reserve(n * 2u);
        for (std::size_t i = 0; i < n; ++i) {
            const auto byte = static_cast<unsigned char>(data[off + i]);
            chunk.push_back(hexd[byte >> 4u]);
            chunk.push_back(hexd[byte & 0x0fu]);
        }
        if (!writer->writeString(310, chunk))
            return false;
    }
    return !writer->hasWriteError();
}

void writeDxfBinaryChunks(dxfWriter *writer, const std::vector<std::uint8_t>& data){
    static const char hexd[] = "0123456789ABCDEF";
    constexpr std::size_t kChunkBytes = 127;
    char chunk[kChunkBytes * 2u];
    for (std::size_t off = 0; off < data.size(); off += kChunkBytes) {
        const std::size_t n = std::min(kChunkBytes, data.size() - off);
        for (std::size_t i = 0; i < n; ++i) {
            const std::uint8_t byte = data[off + i];
            chunk[2u * i] = hexd[byte >> 4];
            chunk[2u * i + 1u] = hexd[byte & 0x0F];
        }
        if (!writer->writeString(310, std::string_view(chunk, n * 2u)))
            return;
    }
}

RawValType classifyDxfCode(int code,
                           DxfClassifierProfile profile){
    switch (dxfValueKindForCode(code, profile)) {
    case DxfValueKind::Dbl: return RawValType::Dbl;
    case DxfValueKind::I16: return RawValType::Int16;
    case DxfValueKind::I32: return RawValType::Int32;
    case DxfValueKind::I64: return RawValType::Int64;
    case DxfValueKind::Bln: return RawValType::Bool;
    case DxfValueKind::Bin:
    case DxfValueKind::Str:
    case DxfValueKind::Unknown:
    default: return RawValType::Str;
    }
}

bool isDxfHandleReferenceCode(int code){
    return isDxfHandleCode(code);
}

bool parseRawDxfHandleLexeme(std::string_view text, std::uint64_t& value){
    if (text.empty() || text.size() > 16)
        return false;
    const char* end = text.data() + text.size();
    return DxfHex::parsePrefix(text.data(), end, value) == end;
}

bool updateRawDxfApplicationDepth(const DRW_Variant& value, int& depth){
    if (value.code() != 102)
        return true;
    if (value.type() != DRW_Variant::STRING || value.c_str() == nullptr)
        return false;

    const std::string_view marker(value.c_str());
    if (marker.size() > 1 && marker.front() == '{') {
        if (++depth > DRW::kMaxDxfApplicationGroupNesting)
            return false;
    } else if (marker == "}") {
        if (depth == 0)
            return false;
        --depth;
    } else {
        return false;
    }
    return true;
}

bool isDxfBinaryChunkCode(int code){
    return (code >= 310 && code <= 319) || code == 1004;
}

bool isDxfHexString(std::string_view text){
    if ((text.size() & 1u) != 0u || text.size() / 2u > 127u)
        return false;
    return std::all_of(text.begin(), text.end(), [](unsigned char ch) {
        return std::isxdigit(ch) != 0;
    });
}

bool isValidDxfHandleString(std::string_view text){
    std::uint64_t value = 0;
    return parseRawDxfHandleLexeme(text, value);
}

bool parseDxfIntegerString(const std::string& text, std::int64_t minimum,
                           std::int64_t maximum){
    const char* begin = text.data();
    const char* end = begin + text.size();
    while (begin != end && DxfNumeric::isSpace(*begin))
        ++begin;
    while (end != begin && DxfNumeric::isSpace(end[-1]))
        --end;
    if (begin == end)
        return false;
    if (*begin == '+') {
        if (++begin == end)
            return false;
    }

    std::int64_t value = 0;
    return DxfNumeric::parseSignedDecimalPrefix(begin, end, value) == end
        && value >= minimum && value <= maximum;
}

bool isValidDxfDoubleString(const std::string& text){
    char* end = nullptr;
    errno = 0;
    const double value = DxfNumeric::strtodC(text.c_str(), &end);
    while (end != nullptr && *end != '\0'
           && DxfNumeric::isSpace(*end)) {
        ++end;
    }
    // Match typed ASCII DXF parsing: finite underflow (including zero) is
    // admitted, while overflow remains rejected by the finite-value check.
    // The original raw spelling is emitted unchanged, so no lexical detail is
    // lost by the validation conversion.
    return end != text.c_str() && end != nullptr && end == text.c_str() + text.size()
        && std::isfinite(value);
}

bool isValidRawDxfNumericString(RawValType type, const std::string& text){
    switch (type) {
    case RawValType::Int16:
        return parseDxfIntegerString(
            text, std::numeric_limits<std::int16_t>::min(),
            std::numeric_limits<std::uint16_t>::max());
    case RawValType::Int32:
    case RawValType::Bool:
        return parseDxfIntegerString(
            text, std::numeric_limits<std::int32_t>::min(),
            std::numeric_limits<std::int32_t>::max());
    case RawValType::Int64:
        return parseDxfIntegerString(
            text, std::numeric_limits<std::int64_t>::min(),
            std::numeric_limits<std::int64_t>::max());
    case RawValType::Dbl:
        return isValidDxfDoubleString(text);
    case RawValType::Str:
        return false;
    }
    return false;
}

bool isSafeAsciiDxfLexeme(const std::string& text){
    return text.find_first_of("\r\n") == std::string::npos
        && text.find('\0') == std::string::npos;
}

bool isValidRawDxfMaterialColorLexeme(const std::string& text){
    if (!isSafeAsciiDxfLexeme(text))
        return false;
    std::size_t begin = 0u;
    std::size_t end = text.size();
    while (begin < end && DxfNumeric::isSpace(text[begin]))
        ++begin;
    while (begin < end && DxfNumeric::isSpace(text[end - 1u]))
        --end;
    if (begin == end)
        return false;
    std::int64_t value = 0;
    const char* first = text.data() + begin;
    const char* last = text.data() + end;
    if (*first == '+') {
        if (++first == last || *first < '0' || *first > '9')
            return false;
    }
    return DxfNumeric::parseSignedDecimalPrefix(first, last, value) == last
        && value >= std::numeric_limits<std::int32_t>::min()
        && value <= static_cast<std::int64_t>(
            std::numeric_limits<std::uint32_t>::max());
}

bool isValidRawDxfLexeme(int code, RawValType type,
                         const std::string& text,
                         bool opaqueApplicationSelf){
    if (!isSafeAsciiDxfLexeme(text))
        return false;
    if (isDxfBinaryChunkCode(code))
        return isDxfHexString(text);
    if (isDxfHandleReferenceCode(code) && !opaqueApplicationSelf)
        return isValidDxfHandleString(text);
    return type == RawValType::Str || isValidRawDxfNumericString(type, text);
}

bool validateRawDxfGroups(const std::vector<DRW_Variant>& groups,
                          const std::vector<UTF8STRING>& rawValues,
                          bool hasRawValues,
                          bool binaryOutput,
                          bool allowRecordBoundaries,
                          DxfClassifierProfile profile,
                          bool allowMaterialUnsignedColorValues,
                          bool allowVisualStyleUnsignedColorValues,
                          std::size_t* failedGroupIndex){
    if (failedGroupIndex != nullptr)
        *failedGroupIndex = groups.size();
    if (groups.size() > DRW::kMaxDxfRawRecordGroups
        || (hasRawValues && rawValues.size() != groups.size())) {
        return false;
    }

    const bool writesRawValues = hasRawValues && !binaryOutput;
    int applicationDepth = 0;
    bool xrecordData = false;
    for (std::size_t groupIndex = 0; groupIndex < groups.size(); ++groupIndex) {
        if (failedGroupIndex != nullptr)
            *failedGroupIndex = groupIndex;
        const DRW_Variant& group = groups[groupIndex];
        const int code = group.code();
        if (code < 0 || code > 1071
            || (!allowRecordBoundaries && code == 0)) {
            return false;
        }

        const RawValType type = classifyDxfCode(code, profile);
        const bool opaqueApplicationSelf = code == 5 && applicationDepth != 0;
        const bool materialUnsignedColor =
            allowMaterialUnsignedColorValues
            && (code == 90 || code == 91 || code == 92)
            && group.type() == DRW_Variant::INTEGER64;
        const bool visualStyleUnsignedColor =
            allowVisualStyleUnsignedColorValues
            && code >= 421 && code <= 425
            && (group.type() == DRW_Variant::INTEGER
                || group.type() == DRW_Variant::INTEGER64);
        if (writesRawValues
            && !((materialUnsignedColor || visualStyleUnsignedColor)
                     ? isValidRawDxfMaterialColorLexeme(rawValues[groupIndex])
                     : isValidRawDxfLexeme(code, type,
                                           rawValues[groupIndex], opaqueApplicationSelf))) {
            return false;
        }

        switch (type) {
        case RawValType::Str: {
            if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
                return false;
            const std::string_view value(group.c_str());
            if ((isDxfBinaryChunkCode(code) && !isDxfHexString(value))
                || (isDxfHandleReferenceCode(code) && !opaqueApplicationSelf
                    && !isValidDxfHandleString(value))) {
                return false;
            }
            break;
        }
        case RawValType::Int16:
            if (group.type() == DRW_Variant::STRING && !binaryOutput
                && isValidRawDxfNumericString(
                    RawValType::Int16, group.c_str())) {
                break;
            }
            if (group.type() != DRW_Variant::INTEGER
                || group.i_val() < std::numeric_limits<std::int16_t>::min()
                || group.i_val() > std::numeric_limits<std::uint16_t>::max()) {
                return false;
            }
            break;
        case RawValType::Int32:
        case RawValType::Bool:
            if (materialUnsignedColor
                && group.i64_val() >= 0
                && static_cast<std::uint64_t>(group.i64_val())
                    <= std::numeric_limits<std::uint32_t>::max())
                break;
            if (visualStyleUnsignedColor
                && group.i64_val() >= 0
                && static_cast<std::uint64_t>(group.i64_val())
                    <= std::numeric_limits<std::uint32_t>::max())
                break;
            if (group.type() == DRW_Variant::STRING && !binaryOutput
                && isValidRawDxfNumericString(classifyDxfCode(code, profile),
                                               group.c_str())) {
                break;
            }
            if (group.type() != DRW_Variant::INTEGER)
                return false;
            break;
        case RawValType::Int64:
            if (group.type() == DRW_Variant::STRING && !binaryOutput
                && isValidRawDxfNumericString(
                    RawValType::Int64, group.c_str())) {
                break;
            }
            if (group.type() != DRW_Variant::INTEGER64)
                return false;
            break;
        case RawValType::Dbl:
            if (group.type() == DRW_Variant::STRING && !binaryOutput
                && isValidRawDxfNumericString(
                    RawValType::Dbl, group.c_str())) {
                break;
            }
            if (group.type() != DRW_Variant::DOUBLE
                || !std::isfinite(group.d_val())) {
                return false;
            }
            break;
        }

        if (code == 0 || (code == 100 && applicationDepth == 0))
            xrecordData = code == 100
                && std::string_view(group.c_str()) == "AcDbXrecord";
        if (code == 102 && xrecordData)
            continue;
        if (code == 102 && writesRawValues) {
            const DRW_Variant rawMarker(code, rawValues[groupIndex]);
            if (!updateRawDxfApplicationDepth(rawMarker, applicationDepth))
                return false;
        } else if (!updateRawDxfApplicationDepth(group, applicationDepth)) {
            return false;
        }
    }
    return applicationDepth == 0;
}

bool validateCapturedRawDxfObject(const DRW_RawDxfObject& object,
                                  bool binaryOutput,
                                  DxfClassifierProfile profile){
    return validateRawDxfGroups(object.groups, object.rawValues,
                                object.hasRawValues, binaryOutput,
                                /*allowRecordBoundaries=*/false, profile);
}

} // namespace drw_detail
