/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2022 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <typeinfo>
#include <type_traits>
#include <utility>
#include <vector>
#include "drw_entities.h"
#include "drw_dxf_extrusion.h"
#include "intern/dxfreader.h"
#include "intern/dxf_hex.h"
#include "intern/dxfnumber.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfvalue.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dxftransparency.h"
#include "intern/drw_textcodec.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwg_tablecontent.h"
#include "intern/dwghatchboundary.h"
#include "intern/dwgreader.h"
#include "intern/dwgsafety.h"
#include "intern/dwg_appdata.h"


#include "drw_entities_detail.h"

namespace {
constexpr std::int32_t kMaxViewportFrozenLayers = 512;
}

namespace {
constexpr std::int32_t kMaxViewportLayerOverrideReferences = 512;
}

namespace {
struct ViewportAmbientCmc {
    std::uint8_t method{0};
    std::uint8_t flags{0};
    bool preserveFlags{false};
    UTF8STRING colorName;
    UTF8STRING bookName;
};
}

namespace {
bool parseViewportLayerOverrideHandle(const char* begin, std::size_t size,
                                      std::uint64_t& handle) noexcept;
}
static bool parseMLeaderRoot(DRW::Version version, dwgBuffer *buf,
                             dwgBuffer *sBuf,
                             std::uint32_t objectSize,
                             std::uint64_t bodyEndBit,
                             std::uint64_t stringEndBit,
                             DRW_MLeaderRoot& root);
static bool parseMLeaderAnnotContext(DRW::Version version, dwgBuffer *buf,
                                     dwgBuffer *sBuf,
                                     std::uint32_t objectSize,
                                     std::uint64_t bodyEndBit,
                                     std::uint64_t stringEndBit,
                                     DRW_MLeaderAnnotContext& ctx);
static bool resolveMLeaderCmcMethod(int scalar, std::int32_t rgb24,
                                    std::uint8_t sourceMethod,
                                    std::uint8_t& method);
static bool validMLeaderCmcMetadata(
    bool metadataPresent, std::uint8_t flags, std::uint16_t reservedIndex,
    const UTF8STRING& name, const UTF8STRING& bookName);
static bool writeMLeaderCmc(
    DRW::Version version, dwgBufferW *body, dwgBufferW *stringBuffer,
    int scalar, std::int32_t rgb24, std::uint8_t method,
    const UTF8STRING& name, const UTF8STRING& bookName,
    bool metadataPresent, std::uint8_t flags);
static bool encodeMLeaderRoot(DRW::Version version, dwgBufferW *buf,
                              dwgBufferW *strBuf,
                              const DRW_MLeaderRoot& root);
static bool encodeMLeaderAnnotContext(DRW::Version version, dwgBufferW *buf,
                                      dwgBufferW *strBuf,
                                      const DRW_MLeaderAnnotContext& ctx);
namespace {
bool prepareViewportAmbientCmc(DRW::Version version,
                               const DRW_Viewport& viewport,
                               dwgBufferW *body, dwgBufferW *stringBuffer,
                               ViewportAmbientCmc& output);
}
namespace {
void writeViewportAmbientCmc(DRW::Version version, dwgBufferW *body,
                             dwgBufferW *stringBuffer,
                             const DRW_Viewport& viewport,
                             const ViewportAmbientCmc& color);
}

namespace {
bool parseViewportLayerOverrideHandle(const char* begin, std::size_t size,
                                      std::uint64_t& handle) noexcept{
    if (size == 0u || size > 16u)
        return false;
    const char* const end = begin + size;
    return DxfHex::parsePrefix(begin, end, handle) == end;
}
}

static bool parseMLeaderRoot(DRW::Version version, dwgBuffer *buf,
                             dwgBuffer *sBuf,
                             std::uint32_t objectSize,
                             std::uint64_t bodyEndBit,
                             std::uint64_t stringEndBit,
                             DRW_MLeaderRoot& root){
    // Layout per ODA Open Design Specification v5.4.1 §20.4.86
    // (MLeaderAnnotContext). The two 3BD coordinates follow flags 290/291
    // unconditionally; the flags are retained as independent state values.
    bool hasLastPt = false;
    bool hasDogleg = false;
    if (!readBoundedBit(*buf, bodyEndBit, hasLastPt)
        || !readBoundedBit(*buf, bodyEndBit, hasDogleg))
        return false;   // 290 has_lastleaderlinepoint, 291 has_dogleg
    root.isContentValid = hasLastPt;
    root.unknown291     = hasDogleg;
    if (!readBoundedBitCoord(*buf, bodyEndBit, root.connectionPoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, root.direction))
        return false;

    std::uint32_t nBreaks = 0;
    if (!readTableBodyCount(version, buf, objectSize, kMaxMLeaderItems, 12,
                            nBreaks))
        return false;
    if (!DRW::reserve(root.breaks, static_cast<int>(nBreaks)))
        return false;
    for (std::uint32_t i = 0; i < nBreaks; ++i) {
        DRW_Coord a;
        DRW_Coord b;
        if (!readBoundedBitCoord(*buf, bodyEndBit, a)
            || !readBoundedBitCoord(*buf, bodyEndBit, b))
            return false;
        root.breaks.emplace_back(a, b);
    }

    if (!readBoundedBitLong(*buf, bodyEndBit, root.leaderIndex)
        || !readBoundedBitDouble(*buf, bodyEndBit, root.landingDistance))
        return false;

    std::uint32_t nLines = 0;
    if (!readTableBodyCount(version, buf, objectSize, kMaxMLeaderItems, 6,
                            nLines))
        return false;
    if (!DRW::reserve(root.leaderLines, static_cast<int>(nLines)))
        return false;
    for (std::uint32_t i = 0; i < nLines; ++i) {
        DRW_MLeaderLeaderLine line;
        // Per libreDWG: BL num_points, points, BL num_breaks, breaks, BL line_index.
        // The previous 5-BL layout (brkInfoCount + segmentIndex + nPairs +
        // pairs + leaderLineIndex) inserted two spurious BL reads, drifting
        // every subsequent entity-level field (overallScale, contentType, …).
        std::uint32_t nPts = 0;
        if (!readTableBodyCount(version, buf, objectSize, kMaxMLeaderItems, 6,
                                nPts))
            return false;
        if (!DRW::reserve(line.points, static_cast<int>(nPts)))
            return false;
        for (std::uint32_t j = 0; j < nPts; ++j) {
            DRW_Coord point;
            if (!readBoundedBitCoord(*buf, bodyEndBit, point))
                return false;
            line.points.push_back(point);
        }
        std::uint32_t nLineBreaks = 0;
        if (!readTableBodyCount(version, buf, objectSize, kMaxMLeaderItems,
                                12, nLineBreaks))
            return false;
        for (std::uint32_t j = 0; j < nLineBreaks; ++j) {
            DRW_Coord a;
            DRW_Coord b;
            if (!readBoundedBitCoord(*buf, bodyEndBit, a)
                || !readBoundedBitCoord(*buf, bodyEndBit, b))
                return false;
            line.breaks.emplace_back(a, b);
        }
        if (!readBoundedBitLong(*buf, bodyEndBit, line.leaderLineIndex))
            return false;

        // R2010+ per-line override block.  The spec marks this block "R2010"
        // (§20.4.86 page 215); the override flags BL 93 says which fields
        // were overridden.  The handle fields (340 line-type, 341 arrow) are
        // deferred to the trailing handle stream.
        if (version >= DRW::AC1024) {
            if (!readBoundedBitShort(*buf, bodyEndBit, line.leaderType))
                return false;
            std::uint32_t parsedColor = 0;
            std::int32_t parsedColorRgb = -1;
            bool parsedColorHasRgb = false;
            std::uint8_t parsedColorMethod = 0xFFu;
            std::uint8_t parsedColorFlags = 0u;
            std::uint16_t parsedColorIndex = 0u;
            if (!readBoundedCmColor(*buf, sBuf, bodyEndBit, version,
                                    parsedColor, &parsedColorRgb,
                                    &parsedColorHasRgb, &line.colorName,
                                    &line.colorBookName, stringEndBit,
                                    &parsedColorMethod,
                                    &parsedColorFlags,
                                    &parsedColorIndex))
                return false;
            line.color = static_cast<int>(parsedColor);
            line.colorRgb = parsedColorHasRgb ? parsedColorRgb : -1;
            line.colorDwgMethod = parsedColorMethod;
            line.colorDwgFlags = parsedColorFlags;
            line.colorDwgIndex = parsedColorIndex;
            line.colorDwgMetadataPresent = version >= DRW::AC1018;
            // line type handle 340 — read from handles section later
            if (!readBoundedBitLong(*buf, bodyEndBit, line.lineWeight)
                || !readBoundedBitDouble(*buf, bodyEndBit, line.arrowSize)
                || !readBoundedBitLong(*buf, bodyEndBit,
                                       line.overrideFlags))
                return false;
            // arrow handle 341 — handles section
        }
        root.leaderLines.push_back(std::move(line));
    }

    if (version >= DRW::AC1024) {
        if (!readBoundedBitShort(*buf, bodyEndBit, root.attachmentDirection))
            return false;
    }

    return buf->isGood();
}

static bool parseMLeaderAnnotContext(DRW::Version version, dwgBuffer *buf,
                                     dwgBuffer *sBuf,
                                     std::uint32_t objectSize,
                                     std::uint64_t bodyEndBit,
                                     std::uint64_t stringEndBit,
                                     DRW_MLeaderAnnotContext& ctx){
    // NOTE: when AcDbMLeaderObjectContextData is embedded INSIDE the MLEADER
    // entity body (rather than serialized as a standalone object), the
    // AcDbObjectContextData base preamble (BS version, B has-file-ext-dict,
    // B default-flag) does NOT appear in the bit stream — those fields are
    // standalone-object metadata.  The embedded AnnotContext starts directly
    // with the leader-roots count.  Its standalone-object scale handle is
    // likewise absent from this embedded payload.

    // Number of leader roots.
    std::int32_t nRoots = 0;
    if (!readBoundedBitLong(*buf, bodyEndBit, nRoots))
        return false;
    if (nRoots == 0) {
        if (!proxyEntityHasBits(*buf, bodyEndBit, 7))
            return false;
        bool rootCountBits[7] = {};
        for (bool& rootCountBit : rootCountBits) {
            if (!readBoundedBit(*buf, bodyEndBit, rootCountBit))
                return false;
        }
        nRoots = rootCountBits[5] ? 2 : 1;
    }
    if (!isValidCount(nRoots, kMaxMLeaderItems)) return false;
    std::uint64_t minimumRootBits = 0;
    if (!dwgSafety::multiply(static_cast<std::uint64_t>(nRoots), 10,
                             minimumRootBits)
        || !proxyEntityHasBits(*buf, bodyEndBit, minimumRootBits)) {
        return false;
    }
    ctx.roots.clear();
    if (!DRW::reserve(ctx.roots, nRoots))
        return false;
    for (std::int32_t i = 0; i < nRoots; ++i) {
        DRW_MLeaderRoot root;
        if (!parseMLeaderRoot(version, buf, sBuf, objectSize, bodyEndBit,
                              stringEndBit, root))
            return false;
        ctx.roots.push_back(std::move(root));
    }

    // Common content fields.
    if (!readBoundedBitDouble(*buf, bodyEndBit, ctx.overallScale)
        || !readBoundedBitCoord(*buf, bodyEndBit, ctx.contentBasePoint)
        || !readBoundedBitDouble(*buf, bodyEndBit, ctx.textHeight)
        || !readBoundedBitDouble(*buf, bodyEndBit, ctx.arrowHeadSize)
        || !readBoundedBitDouble(*buf, bodyEndBit, ctx.landingGap)
        || !readBoundedBitShort(*buf, bodyEndBit, ctx.styleLeftAttach)
        || !readBoundedBitShort(*buf, bodyEndBit, ctx.styleRightAttach)
        || !readBoundedBitShort(*buf, bodyEndBit, ctx.textAlignType)
        || !readBoundedBitShort(*buf, bodyEndBit, ctx.attachmentType)
        || !readBoundedBit(*buf, bodyEndBit, ctx.hasTextContents))
        return false;

    if (ctx.hasTextContents) {
        if (!readBoundedVariableText(*sBuf, stringEndBit, version,
                                     ctx.textLabel))
            return false;
        if (!readBoundedBitCoord(*buf, bodyEndBit, ctx.textNormal))
            return false;
        // text style handle 340 — handles section
        if (!readBoundedBitCoord(*buf, bodyEndBit, ctx.textLocation)
            || !readBoundedBitCoord(*buf, bodyEndBit, ctx.textDirection)
            || !readBoundedBitDouble(*buf, bodyEndBit, ctx.textRotation)
            || !readBoundedBitDouble(*buf, bodyEndBit, ctx.boundaryWidth)
            || !readBoundedBitDouble(*buf, bodyEndBit, ctx.boundaryHeight)
            || !readBoundedBitDouble(*buf, bodyEndBit,
                                     ctx.lineSpacingFactor)
            || !readBoundedBitShort(*buf, bodyEndBit, ctx.lineSpacingStyle))
            return false;
        std::uint32_t parsedTextColor = 0;
        std::int32_t parsedTextColorRgb = -1;
        bool parsedTextColorHasRgb = false;
        std::uint8_t parsedTextColorMethod = 0xFFu;
        std::uint8_t parsedTextColorFlags = 0u;
        std::uint16_t parsedTextColorIndex = 0u;
        if (!readBoundedCmColor(*buf, sBuf, bodyEndBit, version,
                                parsedTextColor, &parsedTextColorRgb,
                                &parsedTextColorHasRgb, &ctx.textColorName,
                                &ctx.textColorBookName,
                                stringEndBit, &parsedTextColorMethod,
                                &parsedTextColorFlags,
                                &parsedTextColorIndex))
            return false;
        ctx.textColor = static_cast<int>(parsedTextColor);
        ctx.textColorRgb = parsedTextColorHasRgb ? parsedTextColorRgb : -1;
        ctx.textColorDwgMethod = parsedTextColorMethod;
        ctx.textColorDwgFlags = parsedTextColorFlags;
        ctx.textColorDwgIndex = parsedTextColorIndex;
        ctx.textColorDwgMetadataPresent = version >= DRW::AC1018;
        if (!readBoundedBitShort(*buf, bodyEndBit, ctx.alignment)
            || !readBoundedBitShort(*buf, bodyEndBit, ctx.flowDirection))
            return false;
        std::uint32_t parsedBgFillColor = 0;
        std::int32_t parsedBgFillColorRgb = -1;
        bool parsedBgFillColorHasRgb = false;
        std::uint8_t parsedBgFillColorMethod = 0xFFu;
        std::uint8_t parsedBgFillColorFlags = 0u;
        std::uint16_t parsedBgFillColorIndex = 0u;
        if (!readBoundedCmColor(*buf, sBuf, bodyEndBit, version,
                                parsedBgFillColor, &parsedBgFillColorRgb,
                                &parsedBgFillColorHasRgb,
                                &ctx.bgFillColorName,
                                &ctx.bgFillColorBookName,
                                stringEndBit, &parsedBgFillColorMethod,
                                &parsedBgFillColorFlags,
                                &parsedBgFillColorIndex))
            return false;
        ctx.bgFillColor = static_cast<int>(parsedBgFillColor);
        ctx.bgFillColorRgb = parsedBgFillColorHasRgb
            ? parsedBgFillColorRgb : -1;
        ctx.bgFillColorDwgMethod = parsedBgFillColorMethod;
        ctx.bgFillColorDwgFlags = parsedBgFillColorFlags;
        ctx.bgFillColorDwgIndex = parsedBgFillColorIndex;
        ctx.bgFillColorDwgMetadataPresent = version >= DRW::AC1018;
        if (!readBoundedBitDouble(*buf, bodyEndBit, ctx.bgScaleFactor)
            || !readBoundedBitLong(*buf, bodyEndBit, ctx.bgTransparency)
            || !readBoundedBit(*buf, bodyEndBit, ctx.bgFillEnabled)
            || !readBoundedBit(*buf, bodyEndBit, ctx.bgMaskFillOn)
            || !readBoundedBitShort(*buf, bodyEndBit, ctx.columnType)
            || !readBoundedBit(*buf, bodyEndBit, ctx.textHeightAuto)
            || !readBoundedBitDouble(*buf, bodyEndBit, ctx.columnWidth)
            || !readBoundedBitDouble(*buf, bodyEndBit, ctx.columnGutter)
            || !readBoundedBit(*buf, bodyEndBit, ctx.columnFlowReversed))
            return false;
        std::uint32_t nColSizes = 0;
        if (!readTableBodyCount(version, buf, objectSize, kMaxMLeaderItems, 2,
                                nColSizes))
            return false;
        if (!DRW::reserve(ctx.columnSizes, static_cast<int>(nColSizes)))
            return false;
        for (std::uint32_t i = 0; i < nColSizes; ++i) {
            double columnSize = 0.0;
            if (!readBoundedBitDouble(*buf, bodyEndBit, columnSize))
                return false;
            ctx.columnSizes.push_back(columnSize);
        }
        bool ignoredBit = false;
        if (!readBoundedBit(*buf, bodyEndBit, ctx.wordBreak)
            || !readBoundedBit(*buf, bodyEndBit, ignoredBit))
            return false;  // unknown trailing bit
    } else {
        if (!readBoundedBit(*buf, bodyEndBit, ctx.hasContentsBlock))
            return false;
        if (ctx.hasContentsBlock) {
            // BlockTableRecord handle 341 — deferred
            if (!readBoundedBitCoord(*buf, bodyEndBit, ctx.blockNormal)
                || !readBoundedBitCoord(*buf, bodyEndBit, ctx.blockLocation)
                || !readBoundedBitCoord(*buf, bodyEndBit, ctx.blockScale)
                || !readBoundedBitDouble(*buf, bodyEndBit,
                                         ctx.blockRotation))
                return false;
            std::uint32_t parsedBlockColor = 0;
            std::int32_t parsedBlockColorRgb = -1;
            bool parsedBlockColorHasRgb = false;
            std::uint8_t parsedBlockColorMethod = 0xFFu;
            std::uint8_t parsedBlockColorFlags = 0u;
            std::uint16_t parsedBlockColorIndex = 0u;
            if (!readBoundedCmColor(*buf, sBuf, bodyEndBit, version,
                                    parsedBlockColor, &parsedBlockColorRgb,
                                    &parsedBlockColorHasRgb,
                                    &ctx.blockColorName,
                                    &ctx.blockColorBookName,
                                    stringEndBit, &parsedBlockColorMethod,
                                    &parsedBlockColorFlags,
                                    &parsedBlockColorIndex))
                return false;
            ctx.blockColor = static_cast<int>(parsedBlockColor);
            ctx.blockColorRgb = parsedBlockColorHasRgb
                ? parsedBlockColorRgb : -1;
            ctx.blockColorDwgMethod = parsedBlockColorMethod;
            ctx.blockColorDwgFlags = parsedBlockColorFlags;
            ctx.blockColorDwgIndex = parsedBlockColorIndex;
            ctx.blockColorDwgMetadataPresent = version >= DRW::AC1018;
            for (size_t i = 0; i < 16; ++i) {
                if (!readBoundedBitDouble(*buf, bodyEndBit,
                                          ctx.blockTransform[i]))
                    return false;
            }
        }
    }

    // Common tail.
    if (!readBoundedBitCoord(*buf, bodyEndBit, ctx.basePoint)
        || !readBoundedBitCoord(*buf, bodyEndBit, ctx.baseDirection)
        || !readBoundedBitCoord(*buf, bodyEndBit, ctx.baseVertical)
        || !readBoundedBit(*buf, bodyEndBit, ctx.isNormalReversed))
        return false;

    if (version >= DRW::AC1024) {
        if (!readBoundedBitShort(*buf, bodyEndBit, ctx.styleTopAttach)
            || !readBoundedBitShort(*buf, bodyEndBit, ctx.styleBottomAttach))
            return false;
    }

    return buf->isGood() && sBuf->isGood();
}

static bool resolveMLeaderCmcMethod(int scalar, std::int32_t rgb24,
                                    std::uint8_t sourceMethod,
                                    std::uint8_t& method){
    if (scalar < 0 || scalar > 256 || rgb24 < -1 || rgb24 > 0x00FFFFFF
        || (rgb24 >= 0 && scalar != 256))
        return false;

    const std::uint8_t canonicalMethod = rgb24 >= 0 ? dwgColor::RGB
        : scalar == 256 ? dwgColor::BYLAYER
        : scalar == 0 ? dwgColor::BYBLOCK : dwgColor::ACI;
    if (sourceMethod == 0xFFu) {
        method = canonicalMethod;
        return true;
    }
    if ((sourceMethod != dwgColor::BYLAYER
         && sourceMethod != dwgColor::BYBLOCK
         && sourceMethod != dwgColor::RGB
         && sourceMethod != dwgColor::ACI)
        || sourceMethod != canonicalMethod)
        return false;
    method = sourceMethod;
    return true;
}

static bool validMLeaderCmcMetadata(
    bool metadataPresent, std::uint8_t flags, std::uint16_t reservedIndex,
    const UTF8STRING& name, const UTF8STRING& bookName){
    if (!metadataPresent)
        return flags == 0u && reservedIndex == 0u;
    return reservedIndex == 0u && (flags & ~0x03u) == 0u
        && ((flags & 0x01u) != 0u || name.empty())
        && ((flags & 0x02u) != 0u || bookName.empty());
}

static bool writeMLeaderCmc(
    DRW::Version version, dwgBufferW *body, dwgBufferW *stringBuffer,
    int scalar, std::int32_t rgb24, std::uint8_t method,
    const UTF8STRING& name, const UTF8STRING& bookName,
    bool metadataPresent, std::uint8_t flags){
    std::uint8_t resolvedMethod = 0u;
    if (!resolveMLeaderCmcMethod(scalar, rgb24, method, resolvedMethod))
        return false;
    if (metadataPresent) {
        body->putCmColorWithFlags(version, resolvedMethod,
            static_cast<std::uint16_t>(scalar), rgb24, name, bookName,
            flags, stringBuffer);
    } else {
        body->putCmColor(version, resolvedMethod,
            static_cast<std::uint16_t>(scalar), rgb24, name, bookName,
            stringBuffer);
    }
    return body->isGood() && (stringBuffer == nullptr || stringBuffer->isGood());
}

static bool encodeMLeaderRoot(DRW::Version version, dwgBufferW *buf,
                              dwgBufferW *strBuf,
                              const DRW_MLeaderRoot& root){
    if (root.breaks.size() > DRW_MLeader::kMaxLeaderPoints
        || root.leaderLines.size() > DRW_MLeader::kMaxLeaderLines)
        return false;

    buf->putBit(root.isContentValid ? 1 : 0);
    buf->putBit(root.unknown291 ? 1 : 0);
    buf->put3BitDouble(root.connectionPoint);
    buf->put3BitDouble(root.direction);

    buf->putBitLong(static_cast<std::int32_t>(root.breaks.size()));
    for (const auto& brk : root.breaks) {
        buf->put3BitDouble(brk.first);
        buf->put3BitDouble(brk.second);
    }

    buf->putBitLong(root.leaderIndex);
    buf->putBitDouble(root.landingDistance);

    buf->putBitLong(static_cast<std::int32_t>(root.leaderLines.size()));
    for (const DRW_MLeaderLeaderLine& line : root.leaderLines) {
        if (line.points.size() > DRW_MLeader::kMaxLeaderPoints
            || line.breaks.size() > DRW_MLeader::kMaxLeaderPoints)
            return false;
        buf->putBitLong(static_cast<std::int32_t>(line.points.size()));
        for (const DRW_Coord& point : line.points)
            buf->put3BitDouble(point);

        buf->putBitLong(static_cast<std::int32_t>(line.breaks.size()));
        for (const auto& brk : line.breaks) {
            buf->put3BitDouble(brk.first);
            buf->put3BitDouble(brk.second);
        }
        buf->putBitLong(line.leaderLineIndex);

        if (version >= DRW::AC1024) {
            buf->putBitShort(line.leaderType);
            std::uint8_t method = 0;
            if (!resolveMLeaderCmcMethod(line.color, line.colorRgb,
                                         line.colorDwgMethod, method))
                return false;
            if (!validMLeaderCmcMetadata(
                    line.colorDwgMetadataPresent, line.colorDwgFlags,
                    line.colorDwgIndex, line.colorName,
                    line.colorBookName)
                || !writeMLeaderCmc(
                    version, buf, strBuf, line.color, line.colorRgb,
                    line.colorDwgMethod, line.colorName,
                    line.colorBookName, line.colorDwgMetadataPresent,
                    line.colorDwgFlags))
                return false;
            buf->putBitLong(line.lineWeight);
            buf->putBitDouble(line.arrowSize);
            buf->putBitLong(line.overrideFlags);
        }
    }

    if (version >= DRW::AC1024)
        buf->putBitShort(root.attachmentDirection);

    return true;
}

static bool encodeMLeaderAnnotContext(DRW::Version version, dwgBufferW *buf,
                                      dwgBufferW *strBuf,
                                      const DRW_MLeaderAnnotContext& ctx){
    if (ctx.roots.size() > DRW_MLeader::kMaxRoots
        || ctx.columnSizes.size() > DRW_MLeader::kMaxLeaderPoints
        || (ctx.hasTextContents && ctx.hasContentsBlock))
        return false;

    const auto writeContextColor = [version, buf, strBuf](
            int scalar, std::int32_t rgb24, std::uint8_t sourceMethod,
            const UTF8STRING& name, const UTF8STRING& bookName,
            bool metadataPresent, std::uint8_t flags) {
        return writeMLeaderCmc(version, buf, strBuf, scalar, rgb24,
                               sourceMethod, name, bookName,
                               metadataPresent, flags);
    };

    buf->putBitLong(static_cast<std::int32_t>(ctx.roots.size()));
    for (const DRW_MLeaderRoot& root : ctx.roots) {
        if (!encodeMLeaderRoot(version, buf, strBuf, root))
            return false;
    }

    buf->putBitDouble(ctx.overallScale);
    buf->put3BitDouble(ctx.contentBasePoint);
    buf->putBitDouble(ctx.textHeight);
    buf->putBitDouble(ctx.arrowHeadSize);
    buf->putBitDouble(ctx.landingGap);
    buf->putBitShort(ctx.styleLeftAttach);
    buf->putBitShort(ctx.styleRightAttach);
    buf->putBitShort(ctx.textAlignType);
    buf->putBitShort(ctx.attachmentType);
    buf->putBit(ctx.hasTextContents ? 1 : 0);

    if (ctx.hasTextContents) {
        (strBuf ? strBuf : buf)->putVariableText(version, ctx.textLabel);
        buf->put3BitDouble(ctx.textNormal);
        buf->put3BitDouble(ctx.textLocation);
        buf->put3BitDouble(ctx.textDirection);
        buf->putBitDouble(ctx.textRotation);
        buf->putBitDouble(ctx.boundaryWidth);
        buf->putBitDouble(ctx.boundaryHeight);
        buf->putBitDouble(ctx.lineSpacingFactor);
        buf->putBitShort(ctx.lineSpacingStyle);
        if (!writeContextColor(ctx.textColor, ctx.textColorRgb,
                               ctx.textColorDwgMethod, ctx.textColorName,
                               ctx.textColorBookName,
                               ctx.textColorDwgMetadataPresent,
                               ctx.textColorDwgFlags))
            return false;
        buf->putBitShort(ctx.alignment);
        buf->putBitShort(ctx.flowDirection);
        if (!writeContextColor(ctx.bgFillColor, ctx.bgFillColorRgb,
                               ctx.bgFillColorDwgMethod,
                               ctx.bgFillColorName,
                               ctx.bgFillColorBookName,
                               ctx.bgFillColorDwgMetadataPresent,
                               ctx.bgFillColorDwgFlags))
            return false;
        buf->putBitDouble(ctx.bgScaleFactor);
        buf->putBitLong(ctx.bgTransparency);
        buf->putBit(ctx.bgFillEnabled ? 1 : 0);
        buf->putBit(ctx.bgMaskFillOn ? 1 : 0);
        buf->putBitShort(ctx.columnType);
        buf->putBit(ctx.textHeightAuto ? 1 : 0);
        buf->putBitDouble(ctx.columnWidth);
        buf->putBitDouble(ctx.columnGutter);
        buf->putBit(ctx.columnFlowReversed ? 1 : 0);
        buf->putBitLong(static_cast<std::int32_t>(ctx.columnSizes.size()));
        for (double columnSize : ctx.columnSizes)
            buf->putBitDouble(columnSize);
        buf->putBit(ctx.wordBreak ? 1 : 0);
        buf->putBit(0);
    } else {
        buf->putBit(ctx.hasContentsBlock ? 1 : 0);
        if (ctx.hasContentsBlock) {
            buf->put3BitDouble(ctx.blockNormal);
            buf->put3BitDouble(ctx.blockLocation);
            buf->put3BitDouble(ctx.blockScale);
            buf->putBitDouble(ctx.blockRotation);
            if (!writeContextColor(ctx.blockColor, ctx.blockColorRgb,
                                   ctx.blockColorDwgMethod,
                                   ctx.blockColorName,
                                   ctx.blockColorBookName,
                                   ctx.blockColorDwgMetadataPresent,
                                   ctx.blockColorDwgFlags))
                return false;
            for (double value : ctx.blockTransform)
                buf->putBitDouble(value);
        } else if (ctx.blockColorRgb >= 0) {
            // Do not silently drop an RGB value from an inactive branch.
            return false;
        }
    }

    buf->put3BitDouble(ctx.basePoint);
    buf->put3BitDouble(ctx.baseDirection);
    buf->put3BitDouble(ctx.baseVertical);
    buf->putBit(ctx.isNormalReversed ? 1 : 0);

    if (version >= DRW::AC1024) {
        buf->putBitShort(ctx.styleTopAttach);
        buf->putBitShort(ctx.styleBottomAttach);
    }

    return true;
}

DRW_MLeader& DRW_MLeader::operator=(const DRW_MLeader& o) {
    if (this != &o) {
        DRW_Entity::operator=(o);
        context = o.context;
        classVersion = o.classVersion;
        styleHandle = o.styleHandle;
        overrideFlags = o.overrideFlags;
        leaderType = o.leaderType;
        leaderColor = o.leaderColor;
        leaderLineTypeHandle = o.leaderLineTypeHandle;
        leaderLineWeight = o.leaderLineWeight;
        landingEnabled = o.landingEnabled;
        doglegEnabled = o.doglegEnabled;
        landingDistance = o.landingDistance;
        arrowHeadHandle = o.arrowHeadHandle;
        defaultArrowHeadSize = o.defaultArrowHeadSize;
        styleContentType = o.styleContentType;
        styleTextStyleHandle = o.styleTextStyleHandle;
        styleLeftAttach = o.styleLeftAttach;
        styleRightAttach = o.styleRightAttach;
        styleTextAngleType = o.styleTextAngleType;
        unknown175 = o.unknown175;
        styleTextColor = o.styleTextColor;
        styleTextFrameEnabled = o.styleTextFrameEnabled;
        styleBlockHandle = o.styleBlockHandle;
        styleBlockColor = o.styleBlockColor;
        styleBlockScale = o.styleBlockScale;
        styleBlockRotation = o.styleBlockRotation;
        styleAttachmentType = o.styleAttachmentType;
        isAnnotative = o.isAnnotative;
        arrowHeads = o.arrowHeads;
        blockLabels = o.blockLabels;
        isTextDirectionNegative = o.isTextDirectionNegative;
        ipeAlign = o.ipeAlign;
        justification = o.justification;
        scaleFactor = o.scaleFactor;
        attachmentDirection = o.attachmentDirection;
        styleTopAttach = o.styleTopAttach;
        styleBottomAttach = o.styleBottomAttach;
        leaderExtendedToText = o.leaderExtendedToText;
        leaderColorRgb = o.leaderColorRgb;
        styleTextColorRgb = o.styleTextColorRgb;
        styleBlockColorRgb = o.styleBlockColorRgb;
        leaderColorName = o.leaderColorName;
        leaderColorBookName = o.leaderColorBookName;
        styleTextColorName = o.styleTextColorName;
        styleTextColorBookName = o.styleTextColorBookName;
        styleBlockColorName = o.styleBlockColorName;
        styleBlockColorBookName = o.styleBlockColorBookName;
        leaderColorDwgMethod = o.leaderColorDwgMethod;
        styleTextColorDwgMethod = o.styleTextColorDwgMethod;
        styleBlockColorDwgMethod = o.styleBlockColorDwgMethod;
        leaderColorDwgFlags = o.leaderColorDwgFlags;
        leaderColorDwgIndex = o.leaderColorDwgIndex;
        leaderColorDwgMetadataPresent = o.leaderColorDwgMetadataPresent;
        styleTextColorDwgFlags = o.styleTextColorDwgFlags;
        styleTextColorDwgIndex = o.styleTextColorDwgIndex;
        styleTextColorDwgMetadataPresent =
            o.styleTextColorDwgMetadataPresent;
        styleBlockColorDwgFlags = o.styleBlockColorDwgFlags;
        styleBlockColorDwgIndex = o.styleBlockColorDwgIndex;
        styleBlockColorDwgMetadataPresent =
            o.styleBlockColorDwgMetadataPresent;

        // These fields only describe an in-progress DXF CONTEXT_DATA walk.
        // A copied model is a fresh parse destination, never a continuation
        // of the source or destination parser state.
        m_dxfCtxState = 0;
        m_dxfBlockTransformIndex = 0;
        m_dxfLineVertexComponentCounts.fill(0u);
        m_dxfMLeaderSubclassSeen = false;
        m_dxfRetainedContextTextBytes =
            o.m_dxfRetainedContextTextBytes;
        m_dxfRetainedBlockLabelTextBytes =
            o.m_dxfRetainedBlockLabelTextBytes;
    }
    return *this;
}

DRW_MLeader::DRW_MLeader(DRW_MLeader&&) noexcept = default;

DRW_MLeader& DRW_MLeader::operator=(DRW_MLeader&&) noexcept = default;

void DRW_MLeader::resetDwgState() {
    DRW_Entity::reset();
    context = DRW_MLeaderAnnotContext{};
    classVersion = 2;
    styleHandle = dwgHandle{};
    overrideFlags = 0;
    leaderType = 1;
    leaderColor = 0;
    leaderColorRgb = -1;
    leaderColorDwgMethod = 0xFFu;
    leaderColorDwgFlags = 0u;
    leaderColorDwgIndex = 0u;
    leaderColorDwgMetadataPresent = false;
    leaderColorName.clear();
    leaderColorBookName.clear();
    leaderLineTypeHandle = dwgHandle{};
    leaderLineWeight = 0;
    landingEnabled = true;
    doglegEnabled = true;
    landingDistance = 0.0;
    arrowHeadHandle = dwgHandle{};
    defaultArrowHeadSize = 0.0;
    styleContentType = 2;
    styleTextStyleHandle = dwgHandle{};
    styleLeftAttach = 0;
    styleRightAttach = 0;
    styleTextAngleType = 0;
    unknown175 = 0;
    styleTextColor = 0;
    styleTextColorRgb = -1;
    styleTextColorDwgMethod = 0xFFu;
    styleTextColorDwgFlags = 0u;
    styleTextColorDwgIndex = 0u;
    styleTextColorDwgMetadataPresent = false;
    styleTextColorName.clear();
    styleTextColorBookName.clear();
    styleTextFrameEnabled = false;
    styleBlockHandle = dwgHandle{};
    styleBlockColor = 0;
    styleBlockColorRgb = -1;
    styleBlockColorDwgMethod = 0xFFu;
    styleBlockColorDwgFlags = 0u;
    styleBlockColorDwgIndex = 0u;
    styleBlockColorDwgMetadataPresent = false;
    styleBlockColorName.clear();
    styleBlockColorBookName.clear();
    styleBlockScale = DRW_Coord{1.0, 1.0, 1.0};
    styleBlockRotation = 0.0;
    styleAttachmentType = 0;
    isAnnotative = false;
    arrowHeads.clear();
    blockLabels.clear();
    isTextDirectionNegative = false;
    ipeAlign = 0;
    justification = 0;
    scaleFactor = 1.0;
    attachmentDirection = 0;
    styleTopAttach = 0;
    styleBottomAttach = 0;
    leaderExtendedToText = false;
    m_dxfCtxState = 0;
    m_dxfBlockTransformIndex = 0;
    m_dxfLineVertexComponentCounts.fill(0u);
    m_dxfMLeaderSubclassSeen = false;
    m_dxfRetainedContextTextBytes = 0u;
    m_dxfRetainedBlockLabelTextBytes.clear();
}

bool DRW_MLeader::validateDxf() const {
    const auto finiteCoord = [](const DRW_Coord &value) {
        return std::isfinite(value.x) && std::isfinite(value.y) &&
               std::isfinite(value.z);
    };
    const auto finiteBreaks = [&finiteCoord](
                                  const auto &breaks) {
        if (breaks.size() > static_cast<std::size_t>(kMaxLeaderPoints))
            return false;
        return std::all_of(
            breaks.cbegin(), breaks.cend(),
            [&finiteCoord](const auto &pair) {
                return finiteCoord(pair.first) && finiteCoord(pair.second);
            });
    };
    if (context.roots.size() > kMaxRoots ||
        context.textLabel.size() > kMaxTableStringBytes ||
        !std::isfinite(context.overallScale) ||
        !finiteCoord(context.contentBasePoint) ||
        !std::isfinite(context.textHeight) ||
        !std::isfinite(context.arrowHeadSize) ||
        !std::isfinite(context.landingGap) ||
        !finiteCoord(context.textNormal) ||
        !finiteCoord(context.textLocation) ||
        !finiteCoord(context.textDirection) ||
        !std::isfinite(context.textRotation) ||
        !std::isfinite(context.boundaryWidth) ||
        !std::isfinite(context.boundaryHeight) ||
        !std::isfinite(context.lineSpacingFactor) ||
        !std::isfinite(context.bgScaleFactor) ||
        !std::isfinite(context.columnWidth) ||
        !std::isfinite(context.columnGutter) ||
        context.columnSizes.size() > kMaxLeaderPoints ||
        !std::all_of(context.columnSizes.cbegin(), context.columnSizes.cend(),
                     [](double value) { return std::isfinite(value); }) ||
        !finiteCoord(context.blockNormal) ||
        !finiteCoord(context.blockLocation) ||
        !finiteCoord(context.blockScale) ||
        !std::isfinite(context.blockRotation) ||
        !std::all_of(context.blockTransform.cbegin(),
                     context.blockTransform.cend(),
                     [](double value) { return std::isfinite(value); }) ||
        arrowHeads.size() > kMaxLeaderLines ||
        blockLabels.size() > kMaxLeaderLines ||
        !finiteCoord(context.basePoint) || !finiteCoord(context.baseDirection) ||
        !finiteCoord(context.baseVertical) || !std::isfinite(landingDistance) ||
        !std::isfinite(defaultArrowHeadSize) ||
        !std::isfinite(styleBlockRotation) || !std::isfinite(scaleFactor) ||
        !finiteCoord(styleBlockScale)) {
        return false;
    }
    for (const BlockLabelEntry &entry : blockLabels) {
        if (entry.labelText.size() > kMaxTableStringBytes
            || !std::isfinite(entry.width))
            return false;
    }
    for (const DRW_MLeaderRoot &root : context.roots) {
        if (!finiteCoord(root.connectionPoint) ||
            !finiteCoord(root.direction) || !finiteBreaks(root.breaks) ||
            root.leaderLines.size() > kMaxLeaderLines ||
            !std::isfinite(root.landingDistance)) {
            return false;
        }
        for (const DRW_MLeaderLeaderLine &line : root.leaderLines) {
            if (line.points.size() > kMaxLeaderPoints ||
                !std::all_of(line.points.cbegin(), line.points.cend(),
                             [&finiteCoord](const DRW_Coord &point) {
                                 return finiteCoord(point);
                             }) ||
                !finiteBreaks(line.breaks) || !std::isfinite(line.arrowSize)) {
                return false;
            }
        }
    }
    return true;
}

bool DRW_MLeader::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    buf = &bodyProbe;

    dwgBuffer sBuff = buf->forkIndependent();
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {  // 2007+
        sBuf = &sBuff;
    }
    bool ret = DRW_Entity::parseDwg(version, buf, sBuf, bs);
    if (!ret) return fail();
    DRW_DBG("\n***************************** parsing MLEADER ***************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1021) {
        std::uint64_t ignoredBodyEndBit = 0;
        if (!entityBodyDataEndBit(*sBuf, version, objSize,
                                  ignoredBodyEndBit, &stringEndBit))
            return fail();
    }

    // R2010b+ class version (BS, default 2; <=R2004 was 1). libreDWG
    // dwg2.spec:1303-1306. Absent in R2007 streams; reading it would drift.
    if (version >= DRW::AC1024) {
        if (!readBoundedBitShort(*buf, bodyEndBit, classVersion))
            return fail();
        if (classVersion > 10) {
            DRW_DBG("\nMLEADER: implausible classVersion=");
            DRW_DBG(static_cast<int>(classVersion));
            DRW_DBG(", aborting body\n");
            return fail();
        }
    }

    // Phase 4 — embedded AcDbMLeaderObjectContextData / MLeaderAnnotContext.
    if (!parseMLeaderAnnotContext(version, buf, sBuf, objSize, bodyEndBit,
                                  stringEndBit, context)) {
        DRW_DBG("\nMLEADER: AnnotContext parse failed\n");
        return fail();
    }

    // Phase 3 — entity-level fields per §20.4.48 (after the AnnotContext).
    // Many handle slots are deferred to the trailing handle stream and not
    // stored here yet (resolution comes in Phase 7).
    const auto readEntityColor = [version, buf, sBuf, bodyEndBit,
                                  stringEndBit](int& scalar,
                                                std::int32_t& rgb24,
                                                std::uint8_t& method,
                                                std::uint8_t& flags,
                                                std::uint16_t& reservedIndex,
                                                bool& metadataPresent,
                                                UTF8STRING& name,
                                                UTF8STRING& bookName) {
        std::uint32_t parsedScalar = 0;
        std::int32_t parsedRgb = -1;
        bool hasRgbColor = false;
        std::uint8_t parsedMethod = 0xFFu;
        std::uint8_t parsedFlags = 0u;
        std::uint16_t parsedIndex = 0u;
        if (!readBoundedCmColor(*buf, sBuf, bodyEndBit, version,
                                parsedScalar, &parsedRgb, &hasRgbColor,
                                &name, &bookName, stringEndBit,
                                &parsedMethod, &parsedFlags,
                                &parsedIndex))
            return false;
        scalar = static_cast<int>(parsedScalar);
        rgb24 = hasRgbColor ? parsedRgb : -1;
        method = parsedMethod;
        flags = parsedFlags;
        reservedIndex = parsedIndex;
        metadataPresent = version >= DRW::AC1018;
        return true;
    };
    if (!readBoundedBitLong(*buf, bodyEndBit, overrideFlags)
        || !readBoundedBitShort(*buf, bodyEndBit, leaderType))
        return fail();
    if (!readEntityColor(leaderColor, leaderColorRgb, leaderColorDwgMethod,
                         leaderColorDwgFlags, leaderColorDwgIndex,
                         leaderColorDwgMetadataPresent,
                         leaderColorName, leaderColorBookName))
        return fail();
    // leader line type handle 341 — handle stream
    if (!readBoundedBitLong(*buf, bodyEndBit, leaderLineWeight)
        || !readBoundedBit(*buf, bodyEndBit, landingEnabled)
        || !readBoundedBit(*buf, bodyEndBit, doglegEnabled)
        || !readBoundedBitDouble(*buf, bodyEndBit, landingDistance))
        return fail();
    // arrow head handle 342 — handle stream
    if (!readBoundedBitDouble(*buf, bodyEndBit, defaultArrowHeadSize)
        || !readBoundedBitShort(*buf, bodyEndBit, styleContentType))
        return fail();
    // text style handle 343 — handle stream
    if (!readBoundedBitShort(*buf, bodyEndBit, styleLeftAttach)
        || !readBoundedBitShort(*buf, bodyEndBit, styleRightAttach)
        || !readBoundedBitShort(*buf, bodyEndBit, styleTextAngleType)
        || !readBoundedBitShort(*buf, bodyEndBit, unknown175))
        return fail();
    if (!readEntityColor(styleTextColor, styleTextColorRgb,
                         styleTextColorDwgMethod, styleTextColorDwgFlags,
                         styleTextColorDwgIndex,
                         styleTextColorDwgMetadataPresent,
                         styleTextColorName,
                         styleTextColorBookName))
        return fail();
    if (!readBoundedBit(*buf, bodyEndBit, styleTextFrameEnabled))
        return fail();
    // style block handle 344 — handle stream (optional)
    if (!readEntityColor(styleBlockColor, styleBlockColorRgb,
                         styleBlockColorDwgMethod, styleBlockColorDwgFlags,
                         styleBlockColorDwgIndex,
                         styleBlockColorDwgMetadataPresent,
                         styleBlockColorName,
                         styleBlockColorBookName))
        return fail();
    if (!readBoundedBitCoord(*buf, bodyEndBit, styleBlockScale)
        || !readBoundedBitDouble(*buf, bodyEndBit, styleBlockRotation)
        || !readBoundedBitShort(*buf, bodyEndBit, styleAttachmentType)
        || !readBoundedBit(*buf, bodyEndBit, isAnnotative))
        return fail();

    // R2007 arrays (pre-R2010 only): per spec §20.4.48.  Bounds-check the
    // counts; a misaligned bit stream would produce huge nonsense values.
    if (version < DRW::AC1024) {
        std::uint32_t nArrows = 0;
        if (!readTableBodyCount(version, buf, objSize, kMaxMLeaderItems, 1,
                                nArrows))
            return fail();
        if (!DRW::reserve(arrowHeads, static_cast<int>(nArrows)))
            return fail();
        for (std::uint32_t i = 0; i < nArrows; ++i) {
            ArrowHeadEntry e;
            if (!readBoundedBit(*buf, bodyEndBit, e.isDefault))
                return fail();
            arrowHeads.push_back(e);
        }
        std::uint32_t nLabels = 0;
        if (!readTableBodyCount(version, buf, objSize, kMaxMLeaderItems, 4,
                                nLabels))
            return fail();
        if (!DRW::reserve(blockLabels, static_cast<int>(nLabels)))
            return fail();
        for (std::uint32_t i = 0; i < nLabels; ++i) {
            BlockLabelEntry e;
            if (!readBoundedVariableText(*sBuf, stringEndBit, version,
                                         e.labelText))
                return fail();
            if (!readBoundedBitShort(*buf, bodyEndBit, e.uiIndex)
                || !readBoundedBitDouble(*buf, bodyEndBit, e.width))
                return fail();
            blockLabels.push_back(std::move(e));
        }
        if (!readBoundedBit(*buf, bodyEndBit, isTextDirectionNegative)
            || !readBoundedBitShort(*buf, bodyEndBit, ipeAlign)
            || !readBoundedBitShort(*buf, bodyEndBit, justification)
            || !readBoundedBitDouble(*buf, bodyEndBit, scaleFactor))
            return fail();
    } else {  // R2010+
        if (!readBoundedBitShort(*buf, bodyEndBit, attachmentDirection)
            || !readBoundedBitShort(*buf, bodyEndBit, styleTopAttach)
            || !readBoundedBitShort(*buf, bodyEndBit, styleBottomAttach))
            return fail();
    }
    if (version >= DRW::AC1027) {  // R2013+
        if (!readBoundedBit(*buf, bodyEndBit, leaderExtendedToText))
            return fail();
    }

    if (!buf->isGood() || !sBuf->isGood()
        || currentDwgBit(buf) > bodyEndBit
        || currentDwgBit(sBuf) > stringEndBit)
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    // Common entity handles first (owner/reactors/xdic/layer/ltype/...) —
    // entity-specific handles follow in declared order from libreDWG
    // dwg2.spec.  Read order in the trailing handle stream:
    //   1. (R2010b+ only) per-leader-line ltype + arrow handles, in the
    //      same iteration order as the body block.
    //   2. AnnotContext content handle (text_style 340 if hasTextContents,
    //      else block_table 341 if hasContentsBlock).
    //   3. mleaderstyle (340), line_ltype (341), arrow_handle (342),
    //      text_style (343), block_style (344) entity-level handles.
    //   4. (R14-R2007 only) per-arrowhead + per-blocklabel handles.
    ret = DRW_Entity::parseDwgEntHandle(version, buf, true, handleEndBit);
    if (!ret)
        return fail();

    auto safeHandle = [&](dwgHandle& slot, const char* tag) {
        if (!readBoundedDwgHandle(*buf, handleEndBit, 0, false, slot))
            return false;
        DRW_DBG(" "); DRW_DBG(tag); DRW_DBG(": ");
        DRW_DBGHL(slot.code, slot.size, slot.ref); DRW_DBG("\n");
        return true;
    };

    // 1. R2010b+ per-line handles, in body iteration order.
    if (version >= DRW::AC1024) {
        for (auto& root : context.roots) {
            for (auto& line : root.leaderLines) {
                if (!safeHandle(line.lineTypeHandle, "line.ltype")) return fail();
                if (!safeHandle(line.arrowHandle,    "line.arrow")) return fail();
            }
        }
    }

    // 2. AnnotContext content handle.
    if (context.hasTextContents) {
        if (!safeHandle(context.textStyleHandle, "ctx.text_style")) return fail();
    } else if (context.hasContentsBlock) {
        if (!safeHandle(context.blockTableRecordHandle, "ctx.block_table")) return fail();
        if (context.blockTableRecordHandle.code != DRW::DwgSoftPointer)
            return fail();
    }

    // 3. Entity-level handles.
    if (!safeHandle(styleHandle,           "mleaderstyle")) return fail();
    if (!safeHandle(leaderLineTypeHandle,  "line_ltype"))   return fail();
    if (!safeHandle(arrowHeadHandle,       "arrow_handle")) return fail();
    if (!safeHandle(styleTextStyleHandle,  "text_style"))   return fail();
    if (!safeHandle(styleBlockHandle,      "block_style"))  return fail();

    // 4. R14-R2007 per-arrowhead + per-blocklabel handles (counts came
    //    from the body-side arrays read earlier).
    if (version < DRW::AC1024) {
        for (auto& a  : arrowHeads)
            if (!safeHandle(a.handle,        "arrowheads.handle"))      return fail();
        for (auto& bl : blockLabels)
            if (!safeHandle(bl.attDefHandle, "blocklabels.attdef"))     return fail();
    }

    const int rb = buf->numRemainingBytes();
    DRW_DBG("\nMLEADER tail rb="); DRW_DBG(rb); DRW_DBG("\n");
    if (rb > 4) {
        DRW_DBG("MLEADER: handle-stream tail "); DRW_DBG(rb);
        DRW_DBG(" bytes unconsumed (handle ");
        DRW_DBGH(handle); DRW_DBG(") — review tail handle list\n");
    }

    if (!buf->isGood() || !sBuf->isGood())
        return fail();
    *sourceBuf = *buf;
    return true;
}

bool DRW_MLeader::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                            dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [&](dwgBufferW *body, dwgBufferW *strings, dwgBufferW *handles) {
            return encodeDwgBody(version, body, bs, strings, handles);
        });
}

bool DRW_MLeader::encodeDwgBody(DRW::Version version, dwgBufferW *buf,
                                std::uint32_t bs, dwgBufferW *strBuf,
                                dwgBufferW *handleBuf) {
    (void)bs;
    if (version < DRW::AC1024)
        return false;

    const auto validCmcColor = [](int scalar, std::int32_t rgb24,
                                  std::uint8_t sourceMethod) {
        std::uint8_t method = 0;
        return resolveMLeaderCmcMethod(scalar, rgb24, sourceMethod, method);
    };
    if (!validCmcColor(leaderColor, leaderColorRgb,
                       leaderColorDwgMethod)
        || !validMLeaderCmcMetadata(leaderColorDwgMetadataPresent,
                                    leaderColorDwgFlags,
                                    leaderColorDwgIndex,
                                    leaderColorName,
                                    leaderColorBookName)
        || !validCmcColor(styleTextColor, styleTextColorRgb,
                          styleTextColorDwgMethod)
        || !validMLeaderCmcMetadata(styleTextColorDwgMetadataPresent,
                                    styleTextColorDwgFlags,
                                    styleTextColorDwgIndex,
                                    styleTextColorName,
                                    styleTextColorBookName)
        || !validCmcColor(styleBlockColor, styleBlockColorRgb,
                          styleBlockColorDwgMethod)
        || !validMLeaderCmcMetadata(styleBlockColorDwgMetadataPresent,
                                    styleBlockColorDwgFlags,
                                    styleBlockColorDwgIndex,
                                    styleBlockColorName,
                                    styleBlockColorBookName)
        || !validCmcColor(context.textColor, context.textColorRgb,
                          context.textColorDwgMethod)
        || !validMLeaderCmcMetadata(
            context.textColorDwgMetadataPresent,
            context.textColorDwgFlags, context.textColorDwgIndex,
            context.textColorName, context.textColorBookName)
        || !validCmcColor(context.bgFillColor, context.bgFillColorRgb,
                          context.bgFillColorDwgMethod)
        || !validMLeaderCmcMetadata(
            context.bgFillColorDwgMetadataPresent,
            context.bgFillColorDwgFlags, context.bgFillColorDwgIndex,
            context.bgFillColorName, context.bgFillColorBookName)
        || !validCmcColor(context.blockColor, context.blockColorRgb,
                          context.blockColorDwgMethod)
        || !validMLeaderCmcMetadata(
            context.blockColorDwgMetadataPresent,
            context.blockColorDwgFlags, context.blockColorDwgIndex,
            context.blockColorName, context.blockColorBookName))
        return false;
    if (context.hasTextContents && context.hasContentsBlock)
        return false;
    const bool contextBlockHasColor = context.blockColorRgb != -1
        || !context.blockColorName.empty()
        || !context.blockColorBookName.empty()
        || context.blockColorDwgMetadataPresent
        || context.blockColorDwgFlags != 0u
        || context.blockColorDwgIndex != 0u;
    const bool contextTextHasColor = context.textColorRgb != -1
        || !context.textColorName.empty()
        || !context.textColorBookName.empty()
        || context.textColorDwgMetadataPresent
        || context.textColorDwgFlags != 0u
        || context.textColorDwgIndex != 0u;
    const bool contextBackgroundHasColor = context.bgFillColorRgb != -1
        || !context.bgFillColorName.empty()
        || !context.bgFillColorBookName.empty()
        || context.bgFillColorDwgMetadataPresent
        || context.bgFillColorDwgFlags != 0u
        || context.bgFillColorDwgIndex != 0u;
    if ((context.hasTextContents && contextBlockHasColor)
        || (!context.hasTextContents && context.hasContentsBlock
            && (contextTextHasColor || contextBackgroundHasColor))
        || (!context.hasTextContents && !context.hasContentsBlock
            && (contextTextHasColor || contextBackgroundHasColor
                || contextBlockHasColor)))
        return false;

    const auto hasColorNames = [](const UTF8STRING& name,
                                  const UTF8STRING& bookName) {
        return !name.empty() || !bookName.empty();
    };
    bool anyColorNames = hasColorNames(leaderColorName, leaderColorBookName)
        || hasColorNames(styleTextColorName, styleTextColorBookName)
        || hasColorNames(styleBlockColorName, styleBlockColorBookName)
        || hasColorNames(context.textColorName, context.textColorBookName)
        || hasColorNames(context.bgFillColorName,
                         context.bgFillColorBookName)
        || hasColorNames(context.blockColorName,
                         context.blockColorBookName)
        || (leaderColorDwgMetadataPresent && leaderColorDwgFlags != 0u)
        || (styleTextColorDwgMetadataPresent
            && styleTextColorDwgFlags != 0u)
        || (styleBlockColorDwgMetadataPresent
            && styleBlockColorDwgFlags != 0u)
        || (context.textColorDwgMetadataPresent
            && context.textColorDwgFlags != 0u)
        || (context.bgFillColorDwgMetadataPresent
            && context.bgFillColorDwgFlags != 0u)
        || (context.blockColorDwgMetadataPresent
            && context.blockColorDwgFlags != 0u);

    for (const DRW_MLeaderRoot& root : context.roots) {
        for (const DRW_MLeaderLeaderLine& line : root.leaderLines) {
            std::uint8_t method = 0;
            if (!resolveMLeaderCmcMethod(line.color, line.colorRgb,
                                         line.colorDwgMethod, method))
                return false;
            if (!validMLeaderCmcMetadata(
                    line.colorDwgMetadataPresent, line.colorDwgFlags,
                    line.colorDwgIndex, line.colorName,
                    line.colorBookName))
                return false;
            anyColorNames = anyColorNames
                || hasColorNames(line.colorName, line.colorBookName)
                || (line.colorDwgMetadataPresent
                    && line.colorDwgFlags != 0u);
        }
    }
    if (version > DRW::AC1021 && anyColorNames
        && (strBuf == nullptr || strBuf == buf))
        return false;

    oType = kDwgClassNum;
    if (!encodeDwgCommon(version, buf, strBuf))
        return false;

    const auto writeEntityColor = [version, buf, strBuf](
            int scalar, std::int32_t rgb24, std::uint8_t sourceMethod,
            const UTF8STRING& name, const UTF8STRING& bookName,
            bool metadataPresent, std::uint8_t flags) {
        return writeMLeaderCmc(version, buf, strBuf, scalar, rgb24,
                               sourceMethod, name, bookName,
                               metadataPresent, flags);
    };

    buf->putBitShort(classVersion == 0 ? 2 : classVersion);
    if (!encodeMLeaderAnnotContext(version, buf, strBuf, context))
        return false;

    buf->putBitLong(overrideFlags);
    buf->putBitShort(leaderType);
    if (!writeEntityColor(leaderColor, leaderColorRgb,
                          leaderColorDwgMethod, leaderColorName,
                          leaderColorBookName,
                          leaderColorDwgMetadataPresent,
                          leaderColorDwgFlags))
        return false;
    buf->putBitLong(leaderLineWeight);
    buf->putBit(landingEnabled ? 1 : 0);
    buf->putBit(doglegEnabled ? 1 : 0);
    buf->putBitDouble(landingDistance);
    buf->putBitDouble(defaultArrowHeadSize);
    buf->putBitShort(styleContentType);
    buf->putBitShort(styleLeftAttach);
    buf->putBitShort(styleRightAttach);
    buf->putBitShort(styleTextAngleType);
    buf->putBitShort(unknown175);
    if (!writeEntityColor(styleTextColor, styleTextColorRgb,
                          styleTextColorDwgMethod, styleTextColorName,
                          styleTextColorBookName,
                          styleTextColorDwgMetadataPresent,
                          styleTextColorDwgFlags))
        return false;
    buf->putBit(styleTextFrameEnabled ? 1 : 0);
    if (!writeEntityColor(styleBlockColor, styleBlockColorRgb,
                          styleBlockColorDwgMethod, styleBlockColorName,
                          styleBlockColorBookName,
                          styleBlockColorDwgMetadataPresent,
                          styleBlockColorDwgFlags))
        return false;
    buf->put3BitDouble(styleBlockScale);
    buf->putBitDouble(styleBlockRotation);
    buf->putBitShort(styleAttachmentType);
    buf->putBit(isAnnotative ? 1 : 0);
    buf->putBitShort(attachmentDirection);
    buf->putBitShort(styleTopAttach);
    buf->putBitShort(styleBottomAttach);
    if (version >= DRW::AC1027)
        buf->putBit(leaderExtendedToText ? 1 : 0);

    if (!encodeDwgEntHandle(version, buf, handleBuf))
        return false;

    dwgBufferW *hb = handleBuf ? handleBuf : buf;
    for (const DRW_MLeaderRoot& root : context.roots) {
        for (const DRW_MLeaderLeaderLine& line : root.leaderLines) {
            putHardPointerHandle(hb, line.lineTypeHandle.ref);
            putHardPointerHandle(hb, line.arrowHandle.ref);
        }
    }

    if (context.hasTextContents) {
        putHardPointerHandle(hb, context.textStyleHandle.ref);
    } else if (context.hasContentsBlock) {
        putDwgReference(hb, DRW::DwgSoftPointer,
                        context.blockTableRecordHandle.ref);
    }

    putHardPointerHandle(hb, styleHandle.ref);
    putHardPointerHandle(hb, leaderLineTypeHandle.ref);
    putHardPointerHandle(hb, arrowHeadHandle.ref);
    putHardPointerHandle(hb, styleTextStyleHandle.ref);
    putHardPointerHandle(hb, styleBlockHandle.ref);

    return true;
}

bool DRW_Viewport::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 40:
        pswidth = reader->getDouble();
        break;
    case 41:
        psheight = reader->getDouble();
        break;
    case 68:
        vpstatus = reader->getInt32();
        break;
    case 69:
        vpID = reader->getInt32();
        break;
    case 12:
        centerPX = reader->getDouble();
        break;
    case 22:
        centerPY = reader->getDouble();
        break;
    case 13:
        snapPX = reader->getDouble();
        break;
    case 23:
        snapPY = reader->getDouble();
        break;
    case 14:
        snapSpPX = reader->getDouble();
        break;
    case 24:
        snapSpPY = reader->getDouble();
        break;
    case 15:
        gridSpX = reader->getDouble();
        break;
    case 25:
        gridSpY = reader->getDouble();
        break;
    case 16:
        viewDir.x = reader->getDouble();
        break;
    case 26:
        viewDir.y = reader->getDouble();
        break;
    case 36:
        viewDir.z = reader->getDouble();
        break;
    case 17:
        viewTarget.x = reader->getDouble();
        break;
    case 27:
        viewTarget.y = reader->getDouble();
        break;
    case 37:
        viewTarget.z = reader->getDouble();
        break;
    case 42:
        viewLength = reader->getDouble();
        break;
    case 43:
        frontClip = reader->getDouble();
        break;
    case 44:
        backClip = reader->getDouble();
        break;
    case 45:
        viewHeight = reader->getDouble();
        break;
    case 50:
        snapAngle = reader->getDouble();
        break;
    case 51:
        twistAngle = reader->getDouble();
        break;
    case 46:
        // VIEWPORT circle zoom is group 72. Group 46 is not part of the
        // Autodesk VIEWPORT schema; tolerate it as an unknown entity value
        // rather than aliasing it to a documented setting.
        return DRW_Point::parseCode(code, reader);
    case 61:
        majorGridLines = reader->getInt32();
        break;
    case 63:
        // Groups 63, 421 and 431 are independent ambient color fields;
        // their order in a DXF record is not fixed.
        ambientColor = static_cast<std::uint32_t>(reader->getInt32());
        ambientColorMethod = 0u;
        ambientColorDwgFlags = 0u;
        ambientColorDwgIndex = 0u;
        ambientColorDwgMetadataPresent = false;
        break;
    case 72:
        circleZoom = reader->getInt32();
        break;
    case 90:
        statusFlags = reader->getInt32();
        break;
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedStyleSheetBytes, styleSheet,
                reader->getUtf8String()))
            return false;
        break;
    case 281:
        renderMode = reader->getInt32();
        break;
    case 71:
        ucsPerViewport = reader->getInt32() != 0;
        break;
    case 74:
        ucsAtOrigin = reader->getInt32() != 0;
        break;
    case 110: case 120: case 130:
    case 111: case 121: case 131:
    case 112: case 122: case 132:
        readCoordTripletCode(code, reader, ucsOrigin, ucsXAxis, ucsYAxis);
        break;
    case 146:
        ucsElevation = reader->getDouble();
        break;
    case 76:
        break;
    case 79:
        ucsOrthographicType = reader->getInt32();
        break;
    case 148:
        shadePlotMode = reader->getInt32();
        break;
    case 170:
        shadePlotMode = reader->getInt32();
        break;
    case 292:
        useDefaultLighting = reader->getInt32() != 0;
        break;
    case 282:
        defaultLightingType = reader->getInt32();
        break;
    case 451:
        brightness = reader->getDouble();
        break;
    case 452:
        contrast = reader->getDouble();
        break;
    case 141:
        brightness = reader->getDouble();
        break;
    case 142:
        contrast = reader->getDouble();
        break;
    case 421:
        ambientColorRgb = reader->getInt32();
        ambientColorMethod = 0u;
        ambientColorDwgFlags = 0u;
        ambientColorDwgIndex = 0u;
        ambientColorDwgMetadataPresent = false;
        break;
    case 431:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedAmbientColorNameBytes,
                ambientColorName, reader->getUtf8String()))
            return false;
        ambientColorMethod = 0u;
        ambientColorDwgFlags = 0u;
        ambientColorDwgIndex = 0u;
        ambientColorDwgMetadataPresent = false;
        break;
    case 331:
        if(frozenLayerHandles.size()>=static_cast<std::size_t>(kMaxViewportFrozenLayers)
            ||!DRW::reserve(frozenLayerHandles,static_cast<int>(frozenLayerHandles.size()+1u)))return false;
        frozenLayerHandles.push_back(
            static_cast<std::uint32_t>(reader->getHandleString()));
        break;
    case 332:
        backgroundHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 333:
        shadePlotHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 340:
        clipBoundaryHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 345:
        namedUcsHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 346:
        baseUcsHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 361:
        m_sunHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 348:
        visualStyleHandle = static_cast<std::uint32_t>(reader->getHandleString());
        fullVisualStyleHandle = visualStyleHandle;
        break;
    case 335: case 343: case 344: {
        if (layerOverrideReferences.size()
                >= static_cast<std::size_t>(
                    kMaxViewportLayerOverrideReferences)
            || !DRW::reserve(
                layerOverrideReferences,
                static_cast<int>(layerOverrideReferences.size() + 1u)))
            return false;
        LayerOverrideReference reference;
        reference.groupCode = code;
        const auto text = reader->getStringView();
        if (!parseViewportLayerOverrideHandle(text.data(), text.size(),
                                              reference.handle))
            return false;
        layerOverrideReferences.push_back(reference);
        break;
    }
    case 91:
        // Autodesk's VIEWPORT-specific table calls this a soft pointer, but
        // its generic DXF type tables classify 90-99 as int32. Keep the
        // ambiguous carrier out of the typed model until a producer/binary
        // witness resolves the representation.
        return false;
    case 349:
        // Code 349 is HEADER $DRAGVS, not a VIEWPORT shade-plot target.
        // Reject this out-of-schema carrier value rather than aliasing it to
        // code 333 and silently serializing it under the wrong meaning.
        return false;
    default:
        return DRW_Point::parseCode(code, reader);
    }

    return true;
}

bool DRW_Viewport::validatePayloadFields() const {
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto fitsSignedShort = [](int value) {
        return value >= static_cast<int>(std::numeric_limits<std::int16_t>::min())
            && value <= static_cast<int>(std::numeric_limits<std::int16_t>::max());
    };
    const auto fitsByte = [](int value) {
        return value >= 0
            && value <= static_cast<int>(std::numeric_limits<std::uint8_t>::max());
    };
    const auto fitsBitShort = [](int value) {
        return value >= 0
            && value <= static_cast<int>(std::numeric_limits<std::uint16_t>::max());
    };
    const bool integralCircleZoom = std::isfinite(circleZoom)
        && std::trunc(circleZoom) == circleZoom;
    return finite(basePoint) && finite(viewTarget) && finite(viewDir)
        && finite(ucsOrigin) && finite(ucsXAxis) && finite(ucsYAxis)
        && std::isfinite(pswidth) && std::isfinite(psheight)
        && std::isfinite(centerPX) && std::isfinite(centerPY)
        && std::isfinite(snapPX) && std::isfinite(snapPY)
        && std::isfinite(snapSpPX) && std::isfinite(snapSpPY)
        && std::isfinite(gridSpX) && std::isfinite(gridSpY)
        && std::isfinite(viewLength) && std::isfinite(frontClip)
        && std::isfinite(backClip) && std::isfinite(viewHeight)
        && std::isfinite(snapAngle) && std::isfinite(twistAngle)
        && std::isfinite(ucsElevation) && std::isfinite(brightness)
        && std::isfinite(contrast) && fitsSignedShort(vpstatus)
        && fitsSignedShort(vpID) && integralCircleZoom
        && circleZoom >= 0.0
        && circleZoom <= static_cast<double>(std::numeric_limits<std::uint16_t>::max())
        && fitsBitShort(majorGridLines) && fitsByte(renderMode)
        && fitsBitShort(ucsOrthographicType) && fitsBitShort(shadePlotMode)
        && fitsByte(defaultLightingType)
        && ambientColor <= std::numeric_limits<std::uint16_t>::max()
        && ambientColorRgb >= -1 && ambientColorRgb <= 0xFFFFFF
        && frozenLayerHandles.size() <= kMaxViewportFrozenLayers
        && layerOverrideReferences.size()
            <= static_cast<std::size_t>(
                kMaxViewportLayerOverrideReferences);
}

bool DRW_Viewport::validateDxf() const {
    // ObjectARX ShadePlotType adds VisualStyle (4) and RenderPreset (5) to
    // the three basic modes. Their group-333 target is validated by the
    // adapter's shade-consumer graph check.
    return validatePayloadFields()
        && vpstatus >= -1
        && shadePlotMode <= 5
        && renderMode <= 6
        && defaultLightingType <= 1
        && ucsOrthographicType <= 6
        && std::all_of(
            layerOverrideReferences.cbegin(), layerOverrideReferences.cend(),
            [](const LayerOverrideReference& reference) {
                return (reference.groupCode == 335
                        || reference.groupCode == 343
                        || reference.groupCode == 344)
                    && reference.handle != 0u
                    && reference.handle != DRW::NoHandle
                    && reference.handle
                        <= std::numeric_limits<std::uint32_t>::max();
            });
}

void DRW_Viewport::resetDwgState() {
    DRW_Point::resetDwgState();
    pswidth = 205.0;
    psheight = 156.0;
    vpstatus = 0;
    vpID = 0;
    centerPX = 128.5;
    centerPY = 97.5;
    snapPX = snapPY = 0.0;
    snapSpPX = snapSpPY = 10.0;
    gridSpX = gridSpY = 10.0;
    viewDir = DRW_Coord{0.0, 0.0, 1.0};
    viewTarget = DRW_Coord{0.0, 0.0, 0.0};
    viewLength = 50.0;
    frontClip = backClip = 0.0;
    viewHeight = 1.0;
    snapAngle = twistAngle = 0.0;
    circleZoom = 100.0;
    majorGridLines = 0;
    statusFlags = 0;
    styleSheet.clear();
    m_dxfRetainedStyleSheetBytes = 0u;
    renderMode = 0;
    ucsAtOrigin = false;
    ucsPerViewport = false;
    ucsOrigin = DRW_Coord{0.0, 0.0, 0.0};
    ucsXAxis = DRW_Coord{1.0, 0.0, 0.0};
    ucsYAxis = DRW_Coord{0.0, 1.0, 0.0};
    ucsElevation = 0.0;
    ucsOrthographicType = 0;
    shadePlotMode = 0;
    useDefaultLighting = true;
    defaultLightingType = 1;
    brightness = contrast = 0.0;
    ambientColor = 250;
    ambientColorRgb = -1;
    ambientColorMethod = 0;
    ambientColorName.clear();
    m_dxfRetainedAmbientColorNameBytes = 0u;
    ambientColorDwgFlags = 0u;
    ambientColorDwgIndex = 0u;
    ambientColorDwgMetadataPresent = false;
    vpHeaderHandle = 0;
    clipBoundaryHandle = 0;
    namedUcsHandle = 0;
    baseUcsHandle = 0;
    backgroundHandle = 0;
    visualStyleHandle = 0;
    shadePlotHandle = 0;
    m_sunHandle = 0;
    frozenLayerHandles.clear();
    layerOverrideReferences.clear();
    frozenLyCount = 0;
}

bool drwHasEncodableDwgViewportAngles(const DRW_Viewport& viewport) noexcept {
    const auto encodable = [](double degrees) noexcept {
        if (!std::isfinite(degrees)) return false;
        const double radians = degrees / ARAD;
        return degrees == 0.0 || (radians != 0.0
            && std::fpclassify(radians) != FP_SUBNORMAL);
    };
    return encodable(viewport.snapAngle) && encodable(viewport.twistAngle);
}

bool DRW_Viewport::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    buf = &bodyProbe;
    dwgBuffer sBuff = bodyProbe.forkIndependent();
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {//2007+
        sBuf = &sBuff; //separate buffer for strings
    }
    bool ret = DRW_Entity::parseDwg(version, buf, sBuf, bs);
    if (!ret)
        return fail();
    DRW_DBG("\n***************************** parsing viewport *****************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1021) {
        std::uint64_t ignoredBodyEndBit = 0;
        if (!entityBodyDataEndBit(*sBuf, version, objSize,
                                  ignoredBodyEndBit, &stringEndBit))
            return fail();
    }
    if (!readBoundedBitCoord(*buf, bodyEndBit, basePoint)
        || !readBoundedBitDouble(*buf, bodyEndBit, pswidth)
        || !readBoundedBitDouble(*buf, bodyEndBit, psheight))
        return fail();
    DRW_DBG("center "); DRW_DBGPT(basePoint.x, basePoint.y, basePoint.z);
    DRW_DBG("\nWidth: "); DRW_DBG(pswidth); DRW_DBG(", Height: "); DRW_DBG(psheight); DRW_DBG("\n");
    if (version > DRW::AC1014) {//2000+
        if (!readBoundedBitCoord(*buf, bodyEndBit, viewTarget)
            || !readBoundedBitCoord(*buf, bodyEndBit, viewDir)
            || !readBoundedBitDouble(*buf, bodyEndBit, twistAngle)
            || !readBoundedBitDouble(*buf, bodyEndBit, viewHeight)
            || !readBoundedBitDouble(*buf, bodyEndBit, viewLength)
            || !readBoundedBitDouble(*buf, bodyEndBit, frontClip)
            || !readBoundedBitDouble(*buf, bodyEndBit, backClip)
            || !readBoundedBitDouble(*buf, bodyEndBit, snapAngle)
            || !readBoundedRawDouble(*buf, bodyEndBit, centerPX)
            || !readBoundedRawDouble(*buf, bodyEndBit, centerPY)
            || !readBoundedRawDouble(*buf, bodyEndBit, snapPX)
            || !readBoundedRawDouble(*buf, bodyEndBit, snapPY)
            || !readBoundedRawDouble(*buf, bodyEndBit, snapSpPX)
            || !readBoundedRawDouble(*buf, bodyEndBit, snapSpPY)
            || !readBoundedRawDouble(*buf, bodyEndBit, gridSpX)
            || !readBoundedRawDouble(*buf, bodyEndBit, gridSpY))
            return fail();
        snapAngle *= ARAD;
        twistAngle *= ARAD;
        DRW_DBG("view Target "); DRW_DBGPT(viewTarget.x, viewTarget.y, viewTarget.z);
        DRW_DBG("\nview direction "); DRW_DBGPT(viewDir.x, viewDir.y, viewDir.z);
        DRW_DBG("\nView twist Angle: "); DRW_DBG(twistAngle);
        DRW_DBG("\nview Height: "); DRW_DBG(viewHeight);
        DRW_DBG(" Lens Length: "); DRW_DBG(viewLength);
        DRW_DBG("\nfront Clip Z: "); DRW_DBG(frontClip);
        DRW_DBG(" back Clip Z: "); DRW_DBG(backClip);
        DRW_DBG("\n snap Angle: "); DRW_DBG(snapAngle);
        DRW_DBG("\nview center X: "); DRW_DBG(centerPX); DRW_DBG(", Y: "); DRW_DBG(centerPY);
        DRW_DBG("\nSnap base point X: "); DRW_DBG(snapPX); DRW_DBG(", Y: "); DRW_DBG(snapPY);
        DRW_DBG("\nSnap spacing X: "); DRW_DBG(snapSpPX); DRW_DBG(", Y: "); DRW_DBG(snapSpPY);
        std::uint16_t parsedCircleZoom = 0;
        if (!readBoundedBitShort(*buf, bodyEndBit, parsedCircleZoom))
            return fail();
        circleZoom = parsedCircleZoom;
    }
    if (version > DRW::AC1018) {//2007+
        std::uint16_t parsedMajorGridLines = 0;
        if (!readBoundedBitShort(*buf, bodyEndBit, parsedMajorGridLines))
            return fail();
        majorGridLines = parsedMajorGridLines;
    }
    if (version > DRW::AC1014) {//2000+
        std::int32_t parsedFrozenLyCount = 0;
        if (!readBoundedBitLong(*buf, bodyEndBit, parsedFrozenLyCount))
            return fail();
        if (!isValidCount(parsedFrozenLyCount, kMaxViewportFrozenLayers))
            return fail();
        frozenLyCount = static_cast<std::uint32_t>(parsedFrozenLyCount);
        DRW_DBG("Frozen Layer count?: "); DRW_DBG(frozenLyCount); DRW_DBG("\n");
        if (!readBoundedBitLong(*buf, bodyEndBit, statusFlags))
            return fail();
        if (!readBoundedVariableText(*sBuf, stringEndBit, version,
                                     styleSheet))
            return fail();
        std::uint8_t parsedRenderMode = 0;
        if (!readBoundedRawChar8(*buf, bodyEndBit, parsedRenderMode))
            return fail();
        renderMode = parsedRenderMode;
        // ODA order is UCS-at-origin (74), then UCS-per-viewport (71).
        if (!readBoundedBit(*buf, bodyEndBit, ucsAtOrigin)
            || !readBoundedBit(*buf, bodyEndBit, ucsPerViewport)
            || !readBoundedBitCoord(*buf, bodyEndBit, ucsOrigin)
            || !readBoundedBitCoord(*buf, bodyEndBit, ucsXAxis)
            || !readBoundedBitCoord(*buf, bodyEndBit, ucsYAxis)
            || !readBoundedBitDouble(*buf, bodyEndBit, ucsElevation))
            return fail();
        std::uint16_t parsedUcsOrthographicType = 0;
        if (!readBoundedBitShort(*buf, bodyEndBit,
                                 parsedUcsOrthographicType))
            return fail();
        ucsOrthographicType = parsedUcsOrthographicType;
    }
    if (version > DRW::AC1015) {//2004+
        std::uint16_t parsedShadePlotMode = 0;
        if (!readBoundedBitShort(*buf, bodyEndBit, parsedShadePlotMode))
            return fail();
        shadePlotMode = parsedShadePlotMode;
    }
    if (version > DRW::AC1018) {//2007+
        std::uint8_t parsedDefaultLightingType = 0;
        if (!readBoundedBit(*buf, bodyEndBit, useDefaultLighting)
            || !readBoundedRawChar8(*buf, bodyEndBit,
                                     parsedDefaultLightingType)
            || !readBoundedBitDouble(*buf, bodyEndBit, brightness)
            || !readBoundedBitDouble(*buf, bodyEndBit, contrast))
            return fail();
        defaultLightingType = parsedDefaultLightingType;
        // ODA §20.4.38: ambient color is CMC, not ENC — confirmed by libreDWG dwg.spec:2512
        bool hasRgbColor = false;
        int parsedAmbientColorRgb = -1;
        std::uint8_t parsedAmbientColorMethod = 0;
        std::uint8_t parsedAmbientColorFlags = 0;
        std::uint16_t parsedAmbientColorIndex = 0;
        UTF8STRING parsedAmbientColorName;
        UTF8STRING parsedAmbientColorBookName;
        dwgBuffer colorProbe = buf->forkIndependent();
        dwgBuffer colorStringProbe = sBuf->forkIndependent();
        const std::uint32_t parsedAmbientColor = colorProbe.getCmColor(
            version, &parsedAmbientColorRgb, &colorStringProbe,
            &parsedAmbientColorName, &parsedAmbientColorBookName,
            &hasRgbColor, &parsedAmbientColorMethod,
            &parsedAmbientColorFlags, &parsedAmbientColorIndex);
        if (!colorProbe.isGood() || !colorStringProbe.isGood()
            || currentDwgBit(&colorProbe) > bodyEndBit
            || currentDwgBit(&colorStringProbe) > stringEndBit)
            return fail();
        *buf = colorProbe;
        *sBuf = colorStringProbe;
        ambientColor = parsedAmbientColor;
        ambientColorRgb = parsedAmbientColorRgb;
        ambientColorMethod = parsedAmbientColorMethod;
        ambientColorDwgFlags = parsedAmbientColorFlags;
        ambientColorDwgIndex = parsedAmbientColorIndex;
        ambientColorDwgMetadataPresent = true;
        ambientColorName = parsedAmbientColorBookName.empty()
            ? std::move(parsedAmbientColorName)
            : (parsedAmbientColorBookName + "$"
               + parsedAmbientColorName);
        if (!hasRgbColor)
            ambientColorRgb = -1;
    }
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!finite(basePoint) || !finite(viewTarget) || !finite(viewDir)
        || !finite(ucsOrigin) || !finite(ucsXAxis) || !finite(ucsYAxis)
        || !std::isfinite(pswidth) || !std::isfinite(psheight)
        || !std::isfinite(centerPX) || !std::isfinite(centerPY)
        || !std::isfinite(snapPX) || !std::isfinite(snapPY)
        || !std::isfinite(snapSpPX) || !std::isfinite(snapSpPY)
        || !std::isfinite(gridSpX) || !std::isfinite(gridSpY)
        || !std::isfinite(viewLength) || !std::isfinite(frontClip)
        || !std::isfinite(backClip) || !std::isfinite(viewHeight)
        || !std::isfinite(snapAngle) || !std::isfinite(twistAngle)
        || !std::isfinite(ucsElevation) || !std::isfinite(brightness)
        || !std::isfinite(contrast))
        return fail();
    if (!validatePayloadFields())
        return fail();
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    ret = DRW_Entity::parseDwgEntHandle(version, buf, true, handleEndBit);
    if (!ret || !buf->isGood() || !sBuf->isGood())
        return fail();

    if (!buf->isGood() || !sBuf->isGood()
        || (sBuf != buf && currentDwgBit(sBuf) > stringEndBit))
        return fail();

    dwgBuffer handleProbe = buf->forkIndependent();
    auto readHandleRef = [&handleProbe, handleEndBit, this](
                             std::uint32_t& target,
                             DwgHandleReferenceRole role) {
        dwgHandle parsed;
        if (!readBoundedDwgHandleWithRole(handleProbe, handleEndBit, handle,
                                          role, parsed)) {
            return false;
        }
        target = parsed.ref;
        return true;
    };
    if (version < DRW::AC1015) {//R13 & R14 only
        if (!readHandleRef(vpHeaderHandle,
                           DwgHandleReferenceRole::HardPointer))
            return fail();
    }
    if (version > DRW::AC1014) {//2000+
        if (!DRW::reserve(frozenLayerHandles, static_cast<int>(frozenLyCount)))
            return fail();
        const DwgHandleReferenceRole frozenLayerRole =
            version == DRW::AC1015
                ? DwgHandleReferenceRole::HardPointer
                : DwgHandleReferenceRole::SoftPointer;
        for (std::uint32_t i = 0; i < frozenLyCount; ++i) {
            std::uint32_t ref = 0;
            if (!readHandleRef(ref, frozenLayerRole))
                return fail();
            frozenLayerHandles.push_back(ref);
        }
        if (!readHandleRef(clipBoundaryHandle,
                           DwgHandleReferenceRole::SoftPointer)) {
            // ODA §20.4.38 specifies a soft pointer. The hash-pinned AC1021
            // colorwh source encodes its two non-null clip-boundary links as
            // hard pointers; keep this single-field compatibility path while
            // retaining strict roles for all other viewport references.
            if (version != DRW::AC1021
                || !readHandleRef(clipBoundaryHandle,
                                  DwgHandleReferenceRole::HardPointer))
                return fail();
            DRW_DBG("AC1021 VIEWPORT clip-boundary compatibility: observed hard pointer\n");
        }
        if (version == DRW::AC1015) {//2000 only
            if (!readHandleRef(vpHeaderHandle,
                               DwgHandleReferenceRole::HardPointer))
                return fail();
        }
        if (!readHandleRef(namedUcsHandle,
                           DwgHandleReferenceRole::HardPointer)
            || !readHandleRef(baseUcsHandle,
                              DwgHandleReferenceRole::HardPointer))
            return fail();
    }
    if (version > DRW::AC1018) {//2007+
        if (!readHandleRef(backgroundHandle,
                           DwgHandleReferenceRole::SoftPointer)
            || !readHandleRef(visualStyleHandle,
                              DwgHandleReferenceRole::HardPointer)
            || !readHandleRef(shadePlotHandle,
                              DwgHandleReferenceRole::SoftPointer))
            return fail();
    }
    if (version > DRW::AC1018
        && !readHandleRef(m_sunHandle,
                          DwgHandleReferenceRole::HardOwner))
        return fail();
    if (!handleProbe.isGood() || !sBuf->isGood())
        return fail();
    *sourceBuf = handleProbe;
    return true;
}

namespace {
bool prepareViewportAmbientCmc(DRW::Version version,
                               const DRW_Viewport& viewport,
                               dwgBufferW *body, dwgBufferW *stringBuffer,
                               ViewportAmbientCmc& output){
    if (body == nullptr || viewport.ambientColor > 256u
        || viewport.ambientColorRgb < -1
        || viewport.ambientColorRgb > 0x00FFFFFF)
        return false;

    const std::string::size_type separator =
        viewport.ambientColorName.find('$');
    if (separator == std::string::npos) {
        output.colorName = viewport.ambientColorName;
    } else {
        output.bookName = viewport.ambientColorName.substr(0, separator);
        output.colorName = viewport.ambientColorName.substr(separator + 1);
    }

    if (version <= DRW::AC1018) {
        // VIEWPORT ambient CMC is only present in R2007+. Do not silently
        // discard explicitly retained or caller-authored non-default state.
        return !viewport.ambientColorDwgMetadataPresent
            && viewport.ambientColorDwgFlags == 0u
            && viewport.ambientColorDwgIndex == 0u
            && viewport.ambientColor == 250u
            && viewport.ambientColorRgb == -1
            && viewport.ambientColorName.empty()
            && (viewport.ambientColorMethod == 0u
                || viewport.ambientColorMethod == 0xFFu);
    }

    if (!viewport.ambientColorDwgMetadataPresent
        && (viewport.ambientColorDwgFlags != 0u
            || viewport.ambientColorDwgIndex != 0u))
        return false;

    const bool hasRgb = viewport.ambientColorRgb >= 0;
    if (hasRgb && viewport.ambientColor != 256u)
        return false;
    const std::uint8_t canonicalMethod = hasRgb ? dwgColor::RGB
        : viewport.ambientColor == 256u ? dwgColor::BYLAYER
        : viewport.ambientColor == 0u ? dwgColor::BYBLOCK
        : dwgColor::ACI;
    const bool hasSourceMethod = viewport.ambientColorDwgMetadataPresent
        || (viewport.ambientColorMethod != 0u
            && viewport.ambientColorMethod != 0xFFu);
    output.method = hasSourceMethod
        ? viewport.ambientColorMethod : canonicalMethod;
    if (output.method != dwgColor::BYLAYER
        && output.method != dwgColor::BYBLOCK
        && output.method != dwgColor::RGB
        && output.method != dwgColor::ACI)
        return false;
    if (output.method != canonicalMethod)
        return false;

    if (viewport.ambientColorDwgMetadataPresent) {
        const std::uint8_t sourceFlags = viewport.ambientColorDwgFlags;
        if (viewport.ambientColorDwgIndex != 0u
            || (sourceFlags & ~0x03u) != 0u
            || ((sourceFlags & 0x01u) == 0u
                && !output.colorName.empty())
            || ((sourceFlags & 0x02u) == 0u
                && !output.bookName.empty()))
            return false;
        output.flags = sourceFlags;
        output.preserveFlags = true;
    } else {
        output.flags = static_cast<std::uint8_t>(
            (output.colorName.empty() ? 0u : 1u)
            | (output.bookName.empty() ? 0u : 2u));
    }

    // R2007+ optional CMC TV strings live in the detached string stream.
    if (output.flags != 0u
        && (stringBuffer == nullptr || stringBuffer == body))
        return false;
    return true;
}
}

namespace {
void writeViewportAmbientCmc(DRW::Version version, dwgBufferW *body,
                             dwgBufferW *stringBuffer,
                             const DRW_Viewport& viewport,
                             const ViewportAmbientCmc& color){
    if (color.preserveFlags) {
        body->putCmColorWithFlags(
            version, color.method,
            static_cast<std::uint16_t>(viewport.ambientColor),
            viewport.ambientColorRgb, color.colorName, color.bookName,
            color.flags, stringBuffer);
    } else {
        body->putCmColor(version, color.method,
                         static_cast<std::uint16_t>(viewport.ambientColor),
                         viewport.ambientColorRgb, color.colorName,
                         color.bookName, stringBuffer);
    }
}
}

bool DRW_Viewport::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                               dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    if (buf == nullptr || !validatePayloadFields()
        || !layerOverrideReferences.empty()
        || (version > DRW::AC1014 && !drwHasEncodableDwgViewportAngles(*this)))
        return false;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            ViewportAmbientCmc ambientCmc;
            if (!prepareViewportAmbientCmc(version, *this, body, strings,
                                           ambientCmc))
                return false;
            oType = 34;
            // Use detached strings in R2007+; older versions inline them.
            dwgBufferW *stringOutput =
                (strings != nullptr && version > DRW::AC1018)
                    ? strings : body;
            if (!encodeDwgCommon(version, body))
                return false;

            body->putBitDouble(basePoint.x);
            body->putBitDouble(basePoint.y);
            body->putBitDouble(basePoint.z);
            body->putBitDouble(pswidth);
            body->putBitDouble(psheight);

            if (version > DRW::AC1014) {
                body->putBitDouble(viewTarget.x);
                body->putBitDouble(viewTarget.y);
                body->putBitDouble(viewTarget.z);
                body->putBitDouble(viewDir.x);
                body->putBitDouble(viewDir.y);
                body->putBitDouble(viewDir.z);
                body->putBitDouble(twistAngle / ARAD);
                body->putBitDouble(viewHeight);
                body->putBitDouble(viewLength);
                body->putBitDouble(frontClip);
                body->putBitDouble(backClip);
                body->putBitDouble(snapAngle / ARAD);
                body->putRawDouble(centerPX);
                body->putRawDouble(centerPY);
                body->putRawDouble(snapPX);
                body->putRawDouble(snapPY);
                body->putRawDouble(snapSpPX);
                body->putRawDouble(snapSpPY);
                body->putRawDouble(gridSpX);
                body->putRawDouble(gridSpY);
                body->putBitShort(static_cast<std::uint16_t>(circleZoom));
            }

            if (version > DRW::AC1018)
                body->putBitShort(static_cast<std::uint16_t>(majorGridLines));

            if (version > DRW::AC1014) {
                body->putBitLong(
                    static_cast<std::int32_t>(frozenLayerHandles.size()));
                body->putBitLong(statusFlags);
                stringOutput->putVariableText(version, styleSheet);
                body->putRawChar8(static_cast<std::uint8_t>(renderMode));
                body->putBit(ucsAtOrigin ? 1 : 0);
                body->putBit(ucsPerViewport ? 1 : 0);
                body->put3BitDouble(ucsOrigin);
                body->put3BitDouble(ucsXAxis);
                body->put3BitDouble(ucsYAxis);
                body->putBitDouble(ucsElevation);
                body->putBitShort(static_cast<std::uint16_t>(ucsOrthographicType));
            }

            if (version > DRW::AC1015)
                body->putBitShort(static_cast<std::uint16_t>(shadePlotMode));

            if (version > DRW::AC1018) {
                body->putBit(useDefaultLighting ? 1 : 0);
                body->putRawChar8(defaultLightingType);
                body->putBitDouble(brightness);
                body->putBitDouble(contrast);
                writeViewportAmbientCmc(version, body, strings, *this,
                                        ambientCmc);
            }

            if (!encodeDwgEntHandle(version, body, handles))
                return false;

            dwgBufferW *handleOutput = handles != nullptr ? handles : body;
            if (version < DRW::AC1015)
                putNullableDwgReference(handleOutput, 5, vpHeaderHandle);
            if (version > DRW::AC1014) {
                const std::uint8_t frozenCode =
                    version == DRW::AC1015 ? 5 : 4;
                for (const std::uint32_t ref : frozenLayerHandles)
                    putNullableDwgReference(handleOutput, frozenCode, ref);
                putNullableDwgReference(handleOutput, 4, clipBoundaryHandle);
                if (version == DRW::AC1015)
                    putNullableDwgReference(handleOutput, 5, vpHeaderHandle);
                putNullableDwgReference(handleOutput, 5, namedUcsHandle);
                putNullableDwgReference(handleOutput, 5, baseUcsHandle);
            }
            if (version > DRW::AC1018) {
                putNullableDwgReference(handleOutput, 4, backgroundHandle);
                putNullableDwgReference(handleOutput, 5, visualStyleHandle);
                putNullableDwgReference(handleOutput, 4, shadePlotHandle);
                putNullableDwgReference(handleOutput, 3, m_sunHandle);
            }

            return body->isGood() && stringOutput->isGood()
                && (strings == nullptr || strings->isGood())
                && handleOutput->isGood();
        });
}
