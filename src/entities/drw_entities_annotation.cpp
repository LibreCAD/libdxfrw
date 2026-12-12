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
constexpr std::int32_t kMaxMInsertCount =
    std::numeric_limits<std::int16_t>::max();
}



bool DRW_GeoPositionMarker::parseDwg(DRW::Version v, dwgBuffer *buf,
                                     std::uint32_t bs) {
    resetDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        resetDwgState();
        return false;
    };
    if (sourceBuf == nullptr || v < DRW::AC1027)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    dwgBuffer stringProbe = sourceBuf->forkIndependent();
    if (!DRW_Entity::parseDwg(v, &bodyProbe, &stringProbe, bs)
        || !bodyProbe.isGood() || !stringProbe.isGood())
        return fail();

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t stringStartBit = bodyEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (v > DRW::AC1018
        && (!bodyProbe.getR2007StringStreamBounds(objSize, stringStartBit,
                                                  stringEndBit)
            || currentDwgBit(&stringProbe) > stringEndBit))
        return fail();

    std::int32_t parsedClassVersion = 0;
    DRW_Coord position;
    double radius = 0.0;
    UTF8STRING notes;
    double landingGap = 0.0;
    bool mtextVisible = false;
    std::uint8_t textAlignment = 0;
    bool enableFrameText = false;
    if (!readBoundedBitLong(bodyProbe, bodyEndBit, parsedClassVersion)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit, position)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, radius)
        || !readBoundedVariableText(stringProbe, stringEndBit, v, notes)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, landingGap)
        || !readBoundedBit(bodyProbe, bodyEndBit, mtextVisible)
        || !readBoundedRawChar8(bodyProbe, bodyEndBit, textAlignment)
        || !readBoundedBit(bodyProbe, bodyEndBit, enableFrameText))
        return fail();

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!bodyProbe.isGood() || !stringProbe.isGood()
        || !finite(position) || !std::isfinite(radius)
        || !std::isfinite(landingGap))
        return fail();

    // AcDbMTextObjectEmbedded follows the marker body when framing is enabled.
    // Parse it on a bounded probe before the parent and embedded handle passes;
    // otherwise a truncated nested body can consume parent handle bytes.
    dwgBuffer bodyTailProbe = bodyProbe.forkIndependent();
    std::unique_ptr<DRW_MText> parsedMText;
    EmbeddedMTextHandleInfo embeddedHandles;
    if (enableFrameText) {
        if (objSize == 0
            || !(parsedMText = std::make_unique<DRW_MText>())
            || !parseEmbeddedMTextDwg(v, &bodyTailProbe, &stringProbe,
                                      *parsedMText, embeddedHandles,
                                      bodyEndBit, stringEndBit)
            || !bodyTailProbe.isGood() || !stringProbe.isGood())
            return fail();
    }

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, v, objSize, bs, handleEndBit))
        return fail();

    dwgBuffer handleProbe = bodyTailProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(v, &handleProbe, true, handleEndBit)
        || !handleProbe.isGood())
        return fail();
    if (enableFrameText) {
        if (!consumeEmbeddedMTextHandles(v, &handleProbe, embeddedHandles,
                                         parsedMText.get(), handleEndBit))
            return fail();
    }

    m_classVersion = static_cast<std::uint32_t>(parsedClassVersion);
    m_position = position;
    m_radius = radius;
    m_notes = notes;
    m_landingGap = landingGap;
    m_mtextVisible = mtextVisible;
    m_textAlignment = textAlignment;
    m_enableFrameText = enableFrameText;
    mtext = std::move(parsedMText);
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_Light::encodeDwg(DRW::Version v, dwgBufferW *buf, std::uint32_t bs,
                          dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    if (v < DRW::AC1021 || buf == nullptr
        || m_color > std::numeric_limits<std::uint16_t>::max()
        || m_colorRgb < -1 || m_colorRgb > 0x00FFFFFF
        || (m_colorRgb >= 0 && m_color != 256u)
        || m_name.size() > kMaxTableStringBytes
        || m_webFile.size() > kMaxTableStringBytes)
        return false;
    const std::size_t maxColorStringBytes =
        static_cast<std::size_t>(kMaxTableStringBytes);
    if (m_colorName.size() > maxColorStringBytes
        || m_colorBookName.size()
            > maxColorStringBytes - m_colorName.size())
        return false;
    if (m_colorDwgMetadataPresent
        && (m_colorDwgIndex != 0u || (m_colorDwgFlags & ~0x03u) != 0u
            || ((m_colorDwgFlags & 0x01u) == 0u
                && !m_colorName.empty())
            || ((m_colorDwgFlags & 0x02u) == 0u
                && !m_colorBookName.empty())))
        return false;
    const std::uint8_t colorMethod = m_colorMethod != 0
        ? m_colorMethod
        : m_colorRgb >= 0 ? 0xC2u
        : m_color == 256u ? 0xC0u
        : m_color == 0u ? 0xC1u : 0xC3u;
    if ((colorMethod == 0xC0u
            && (m_color != 256u || m_colorRgb != -1))
        || (colorMethod == 0xC1u
            && (m_color != 0u || m_colorRgb != -1))
        || (colorMethod == 0xC2u
            && (m_color != 256u || m_colorRgb < 0))
        || (colorMethod == 0xC3u
            && (m_color == 0u || m_color > 255u || m_colorRgb != -1))
        || (colorMethod != 0xC0u && colorMethod != 0xC1u
            && colorMethod != 0xC2u && colorMethod != 0xC3u))
        return false;
    const bool hasColorNames = !m_colorName.empty()
        || !m_colorBookName.empty();
    const bool hasColorStringFlags = m_colorDwgMetadataPresent
        && m_colorDwgFlags != 0u;
    if ((hasColorNames || hasColorStringFlags) && v > DRW::AC1018
        && (strBuf == nullptr || strBuf == buf))
        return false;
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!finite(m_position) || !finite(m_target)
        || !std::isfinite(m_intensity)
        || !std::isfinite(m_attenuationStartLimit)
        || !std::isfinite(m_attenuationEndLimit)
        || !std::isfinite(m_hotspotAngle)
        || !std::isfinite(m_falloffAngle))
        return false;
    if (m_hasPhotometricData
        && (!finite(m_webRotation)
            || !std::isfinite(m_physicalIntensity)
            || !std::isfinite(m_illuminanceDistance)
            || !std::isfinite(m_lampColorTemperature)
            || !std::isfinite(m_extendedLightLength)
            || !std::isfinite(m_extendedLightWidth)
            || !std::isfinite(m_extendedLightRadius)))
        return false;

    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [&](dwgBufferW *body, dwgBufferW *strings, dwgBufferW *handles) {
            oType = kDwgClassNum;
            if (!encodeDwgCommon(v, body, strings))
                return false;

            dwgBufferW *sb = strings ? strings : body;
            body->putBitLong(m_classVersion);
            sb->putVariableText(v, m_name);
            body->putBitLong(m_type);
            body->putBit(m_status ? 1 : 0);
            const std::uint16_t colorIndex = colorMethod == 0xC2u
                ? 0u : static_cast<std::uint16_t>(m_color);
            if (m_colorDwgMetadataPresent) {
                body->putCmColorWithFlags(
                    v, colorMethod, colorIndex, m_colorRgb,
                    m_colorName, m_colorBookName, m_colorDwgFlags, sb);
            } else {
                body->putCmColor(v, colorMethod, colorIndex, m_colorRgb,
                                 m_colorName, m_colorBookName, strings);
            }
            body->putBit(m_plotGlyph ? 1 : 0);
            body->putBitDouble(m_intensity);
            body->put3BitDouble(m_position);
            body->put3BitDouble(m_target);
            body->putBitLong(m_attenuationType);
            body->putBit(m_useAttenuationLimits ? 1 : 0);
            body->putBitDouble(m_attenuationStartLimit);
            body->putBitDouble(m_attenuationEndLimit);
            body->putBitDouble(m_hotspotAngle);
            body->putBitDouble(m_falloffAngle);
            body->putBit(m_castShadows ? 1 : 0);
            body->putBitLong(m_shadowType);
            body->putBitShort(m_shadowMapSize);
            body->putRawChar8(m_shadowMapSoftness);

            body->putBit(m_hasPhotometricData ? 1 : 0);
            if (m_hasPhotometricData) {
                body->putBit(m_hasWebFile ? 1 : 0);
                sb->putVariableText(v, m_webFile);
                body->putBitShort(m_physicalIntensityMethod);
                body->putBitDouble(m_physicalIntensity);
                body->putBitDouble(m_illuminanceDistance);
                body->putBitShort(m_lampColorType);
                body->putBitDouble(m_lampColorTemperature);
                body->putBitShort(m_lampColorPreset);
                body->put3BitDouble(m_webRotation);
                body->putBitShort(m_extendedLightShape);
                body->putBitDouble(m_extendedLightLength);
                body->putBitDouble(m_extendedLightWidth);
                body->putBitDouble(m_extendedLightRadius);
            }

            return encodeDwgEntHandle(v, body, handles);
        });
}

bool DRW_SectionObject::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    if (code != 100 && !m_dxfInBody)
        return DRW_Entity::parseCode(code, reader);
    switch (code) {
    case 100:
        m_dxfInBody = reader->getStringView() == "AcDbSection";
        return true;
    case 90:
        m_state = static_cast<std::uint32_t>(reader->getInt32());
        return true;
    case 91:
        m_flags = static_cast<std::uint32_t>(reader->getInt32());
        return true;
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedSectionNameBytes, m_name,
                reader->getUtf8String()))
            return false;
        return true;
    case 10:
        m_vertDir.x = reader->getDouble();
        return true;
    case 20:
        m_vertDir.y = reader->getDouble();
        return true;
    case 30:
        m_vertDir.z = reader->getDouble();
        return true;
    case 40:
        m_topHeight = reader->getDouble();
        return true;
    case 41:
        m_bottomHeight = reader->getDouble();
        return true;
    case 70:
        {
            const int value = reader->getInt32();
            if (value < 0 || value > 0xFFFF)
                return false;
            m_indicatorAlpha = static_cast<std::uint16_t>(value);
        }
        return true;
    case 62: // Accept the legacy libdxfrw output spelling on input.
    case 63:
        m_indicatorColor = static_cast<std::uint32_t>(reader->getInt32());
        m_indicatorColorRgb = -1;
        m_indicatorColorName.clear();
        m_indicatorColorBookName.clear();
        m_indicatorColorDwgMethod = 0;
        m_indicatorColorDwgFlags = 0u;
        m_indicatorColorDwgIndex = 0u;
        m_indicatorColorDwgMetadataPresent = false;
        return true;
    case 92:
        {
        const int value = reader->getInt32();
        if (value < 0
            || static_cast<std::size_t>(value) > DRW_SectionObject::kMaxVertices)
            return false;
        m_verts.clear();
        if (!DRW::reserve(m_verts, value))
            return false;
        return true;
        }
    case 93:
        {
        const int value = reader->getInt32();
        if (value < 0
            || static_cast<std::size_t>(value) > DRW_SectionObject::kMaxVertices)
            return false;
        m_blVerts.clear();
        if (!DRW::reserve(m_blVerts, value))
            return false;
        return true;
        }
    case 11:
        if (m_verts.size() >= DRW_SectionObject::kMaxVertices)
            return false;
        m_verts.emplace_back();
        m_verts.back().x = reader->getDouble();
        return true;
    case 21:
        if (m_verts.empty())
            return false;
        m_verts.back().y = reader->getDouble();
        return true;
    case 31:
        if (m_verts.empty())
            return false;
        m_verts.back().z = reader->getDouble();
        return true;
    case 12:
        if (m_blVerts.size() >= DRW_SectionObject::kMaxVertices)
            return false;
        m_blVerts.emplace_back();
        m_blVerts.back().x = reader->getDouble();
        return true;
    case 22:
        if (m_blVerts.empty())
            return false;
        m_blVerts.back().y = reader->getDouble();
        return true;
    case 32:
        if (m_blVerts.empty())
            return false;
        m_blVerts.back().z = reader->getDouble();
        return true;
    case 360:
        m_sectionSettingsHandle = reader->getHandleString();
        return true;
    default:
        return DRW_Entity::parseCode(code, reader);
    }
}

void DRW_SectionObject::resetDwgState() {
    DRW_Entity::reset();
    m_state = 0;
    m_flags = 0;
    m_name.clear();
    m_dxfRetainedSectionNameBytes = 0u;
    m_vertDir = DRW_Coord{0.0, 0.0, 0.0};
    m_topHeight = 0.0;
    m_bottomHeight = 0.0;
    m_indicatorAlpha = 0;
    m_indicatorColor = 0;
    m_indicatorColorRgb = -1;
    m_indicatorColorName.clear();
    m_indicatorColorBookName.clear();
    m_indicatorColorDwgMethod = 0;
    m_indicatorColorDwgFlags = 0u;
    m_indicatorColorDwgIndex = 0u;
    m_indicatorColorDwgMetadataPresent = false;
    m_verts.clear();
    m_blVerts.clear();
    m_sectionSettingsHandle = 0;
    m_dxfInBody = false;
}

bool DRW_SectionObject::parseDwg(DRW::Version v, dwgBuffer *buf,
                                 std::uint32_t bs) {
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

    // R2007+ stores text in a separate stream. Independent cursors keep a
    // malformed field from consuming the source or a later handle stream.
    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    dwgBuffer stringProbe = sourceBuf->forkIndependent();
    dwgBuffer *stringStream = v > DRW::AC1018 ? &stringProbe : &bodyProbe;
    if (!DRW_Entity::parseDwg(v, &bodyProbe, stringStream, bs)
        || !bodyProbe.isGood() || !stringStream->isGood())
        return fail();
    DRW_DBG("\n***************************** parsing SECTIONOBJECT *********************\n");

    // The common entity parser leaves bodyProbe at the first SECTIONOBJECT
    // field and stringStream at the detached string stream for R2007+.
    // Keep both cursors inside their declared data ranges while staging the
    // complete header before publishing it.
    const std::uint64_t bodyEndBit = tableBodyEndBit(v, stringStream, objSize);
    const std::uint64_t stringEndBit = v > DRW::AC1018
        ? objSize : bodyEndBit;
    std::int32_t stateValue = 0;
    std::int32_t flagsValue = 0;
    UTF8STRING name;
    DRW_Coord vertDir;
    double topHeight = 0.0;
    double bottomHeight = 0.0;
    std::uint16_t indicatorAlpha = 0;
    std::uint32_t indicatorColor = 0;
    std::int32_t indicatorColorRgb = -1;
    bool indicatorHasRgb = false;
    std::uint8_t indicatorColorMethod = 0;
    std::uint8_t indicatorColorFlags = 0;
    std::uint16_t indicatorColorIndex = 0;
    UTF8STRING indicatorColorName;
    UTF8STRING indicatorColorBookName;
    if (!readBoundedBitLong(bodyProbe, bodyEndBit, stateValue)
        || !readBoundedBitLong(bodyProbe, bodyEndBit, flagsValue)
        || !readBoundedVariableText(*stringStream, stringEndBit, v, name)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit, vertDir)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, topHeight)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, bottomHeight)
        || !readBoundedBitShort(bodyProbe, bodyEndBit, indicatorAlpha)
        || !readBoundedCmColor(bodyProbe, stringStream, bodyEndBit, v,
                               indicatorColor, &indicatorColorRgb,
                               &indicatorHasRgb, &indicatorColorName,
                               &indicatorColorBookName,
                               stringEndBit, &indicatorColorMethod,
                               &indicatorColorFlags, &indicatorColorIndex))
        return fail();

    std::uint32_t numVerts = 0;
    if (!readTableBodyCount(
            v, &bodyProbe, bodyEndBit,
            static_cast<std::uint32_t>(DRW_SectionObject::kMaxVertices), 6,
            numVerts)
        || !proxyEntityHasBits(
            bodyProbe, bodyEndBit, static_cast<std::uint64_t>(numVerts) * 6u))
        return fail();
    std::vector<DRW_Coord> verts;
    if (!DRW::reserve(verts, static_cast<int>(numVerts)))
        return fail();
    for (std::uint32_t i = 0; i < numVerts; ++i) {
        DRW_Coord vertex;
        if (!readBoundedBitCoord(bodyProbe, bodyEndBit, vertex))
            return fail();
        verts.push_back(vertex);
    }

    std::uint32_t numBl = 0;
    if (!readTableBodyCount(
            v, &bodyProbe, bodyEndBit,
            static_cast<std::uint32_t>(DRW_SectionObject::kMaxVertices), 6,
            numBl)
        || !proxyEntityHasBits(
            bodyProbe, bodyEndBit, static_cast<std::uint64_t>(numBl) * 6u))
        return fail();
    std::vector<DRW_Coord> blVerts;
    if (!DRW::reserve(blVerts, static_cast<int>(numBl)))
        return fail();
    for (std::uint32_t i = 0; i < numBl; ++i) {
        DRW_Coord vertex;
        if (!readBoundedBitCoord(bodyProbe, bodyEndBit, vertex))
            return fail();
        blVerts.push_back(vertex);
    }

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!bodyProbe.isGood() || !stringStream->isGood()
        || currentDwgBit(&bodyProbe) > bodyEndBit
        || !finite(vertDir) || !std::isfinite(topHeight)
        || !std::isfinite(bottomHeight))
        return fail();
    if (!std::all_of(verts.begin(), verts.end(), finite)
        || !std::all_of(blVerts.begin(), blVerts.end(), finite))
        return fail();

    // The common entity handle stream starts at the object-data boundary for
    // R2007+ and follows the body inline in older versions. The section
    // settings reference is a hard pointer (H 5), after those common handles.
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, v, objSize, bs, handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(v, &handleProbe, true, handleEndBit)
        || !handleProbe.isGood())
        return fail();
    std::uint32_t sectionSettingsHandle = 0;
    if (proxyEntityHasBits(handleProbe, handleEndBit, 8)) {
        dwgHandle settingsHandle;
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, false,
                                  settingsHandle))
            return fail();
        sectionSettingsHandle = settingsHandle.ref;
        DRW_DBG(" section_settings Handle: ");
        DRW_DBGHL(settingsHandle.code, settingsHandle.size,
                  settingsHandle.ref); DRW_DBG("\n");
    }
    if (!handleProbe.isGood())
        return fail();

    m_state = static_cast<std::uint32_t>(stateValue);
    m_flags = static_cast<std::uint32_t>(flagsValue);
    m_name = name;
    m_vertDir = vertDir;
    m_topHeight = topHeight;
    m_bottomHeight = bottomHeight;
    m_indicatorAlpha = indicatorAlpha;
    m_indicatorColor = indicatorColor;
    m_indicatorColorRgb = indicatorHasRgb ? indicatorColorRgb : -1;
    m_indicatorColorName = std::move(indicatorColorName);
    m_indicatorColorBookName = std::move(indicatorColorBookName);
    m_indicatorColorDwgMethod = indicatorColorMethod;
    m_indicatorColorDwgFlags = indicatorColorFlags;
    m_indicatorColorDwgIndex = indicatorColorIndex;
    m_indicatorColorDwgMetadataPresent = v >= DRW::AC1018;
    m_verts = std::move(verts);
    m_blVerts = std::move(blVerts);
    m_sectionSettingsHandle = sectionSettingsHandle;
    *sourceBuf = handleProbe;
    DRW_DBG("SECTIONOBJECT name: "); DRW_DBG(m_name.c_str());
    DRW_DBG(" verts: "); DRW_DBG(static_cast<int>(m_verts.size())); DRW_DBG("\n");
    return true;
}

bool DRW_SectionObject::encodeDwg(DRW::Version v, dwgBufferW *buf,
                                  std::uint32_t bs, dwgBufferW *strBuf,
                                  dwgBufferW *handleBuf) {
    (void)bs;
    const std::uint8_t canonicalColorMethod = m_indicatorColorRgb >= 0
        ? dwgColor::RGB
        : m_indicatorColor == 256u ? dwgColor::BYLAYER
        : m_indicatorColor == 0u ? dwgColor::BYBLOCK : dwgColor::ACIS;
    if (v < DRW::AC1021 || buf == nullptr
        || m_verts.size() > DRW_SectionObject::kMaxVertices
        || m_blVerts.size() > DRW_SectionObject::kMaxVertices
        || m_indicatorColor > 256u
        || m_indicatorColorRgb < -1
        || m_indicatorColorRgb > 0x00FFFFFF
        || (m_indicatorColorRgb >= 0 && m_indicatorColor != 256u)
        || (m_indicatorColorDwgMethod != 0
            && (m_indicatorColorDwgMethod != canonicalColorMethod
                || (m_indicatorColorDwgMethod != dwgColor::BYLAYER
                    && m_indicatorColorDwgMethod != dwgColor::BYBLOCK
                    && m_indicatorColorDwgMethod != dwgColor::RGB
                    && m_indicatorColorDwgMethod != dwgColor::ACIS))))
        return false;
    const bool hasColorNames = !m_indicatorColorName.empty()
        || !m_indicatorColorBookName.empty();
    const bool hasCmcMetadata = m_indicatorColorDwgMetadataPresent;
    if (hasCmcMetadata
        && (m_indicatorColorDwgIndex != 0u
            || (m_indicatorColorDwgFlags & ~0x03u) != 0u
            || ((m_indicatorColorDwgFlags & 0x01u) == 0u
                && !m_indicatorColorName.empty())
            || ((m_indicatorColorDwgFlags & 0x02u) == 0u
                && !m_indicatorColorBookName.empty())))
        return false;
    const bool hasFlaggedStrings = hasCmcMetadata
        && m_indicatorColorDwgFlags != 0u;
    if ((hasColorNames || hasFlaggedStrings)
        && (strBuf == nullptr || strBuf == buf))
        return false;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [&](dwgBufferW *body, dwgBufferW *strings, dwgBufferW *handles) {
            oType = kDwgClassNum;
            if (!encodeDwgCommon(v, body, strings))
                return false;
            dwgBufferW *stringBuffer = strings != nullptr ? strings : body;
            body->putBitLong(static_cast<std::int32_t>(m_state));
            body->putBitLong(static_cast<std::int32_t>(m_flags));
            stringBuffer->putVariableText(v, m_name);
            body->put3BitDouble(m_vertDir);
            body->putBitDouble(m_topHeight);
            body->putBitDouble(m_bottomHeight);
            body->putBitShort(m_indicatorAlpha);
            if (m_indicatorColorRgb >= 0 || hasColorNames || hasFlaggedStrings
                || m_indicatorColorDwgMethod != 0) {
                const std::uint8_t method = m_indicatorColorDwgMethod != 0
                    ? m_indicatorColorDwgMethod : canonicalColorMethod;
                if (hasCmcMetadata) {
                    body->putCmColorWithFlags(
                        v, method,
                        static_cast<std::uint16_t>(m_indicatorColor),
                        m_indicatorColorRgb, m_indicatorColorName,
                        m_indicatorColorBookName,
                        m_indicatorColorDwgFlags, strings);
                } else {
                    body->putCmColor(
                        v, method,
                        static_cast<std::uint16_t>(m_indicatorColor),
                        m_indicatorColorRgb, m_indicatorColorName,
                        m_indicatorColorBookName, strings);
                }
            } else {
                body->putCmColor(
                    v, static_cast<std::uint16_t>(m_indicatorColor));
            }
            body->putBitLong(static_cast<std::int32_t>(m_verts.size()));
            for (const DRW_Coord& point : m_verts)
                body->put3BitDouble(point);
            body->putBitLong(static_cast<std::int32_t>(m_blVerts.size()));
            for (const DRW_Coord& point : m_blVerts)
                body->put3BitDouble(point);
            if (!encodeDwgEntHandle(v, body, handles))
                return false;
            putHardPointerHandle(handles != nullptr ? handles : body,
                                 m_sectionSettingsHandle);
            return true;
        });
}

bool DRW_Tolerance::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes, text,
                reader->getUtf8String()))
            return false;
        break;
    case 3:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedDimStyleBytes, dimStyleName,
                reader->getUtf8String()))
            return false;
        break;
    case 10:
        insertionPoint.x = reader->getDouble();
        break;
    case 20:
        insertionPoint.y = reader->getDouble();
        break;
    case 30:
        insertionPoint.z = reader->getDouble();
        break;
    case 11:
        xAxisDirectionVector.x = reader->getDouble();
        break;
    case 21:
        xAxisDirectionVector.y = reader->getDouble();
        break;
    case 31:
        xAxisDirectionVector.z = reader->getDouble();
        break;
    case 210:
        extPoint.x = reader->getDouble();
        break;
    case 220:
        extPoint.y = reader->getDouble();
        break;
    case 230:
        extPoint.z = reader->getDouble();
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }
    return true;
}

void DRW_Tolerance::resetDwgState() {
    DRW_Entity::reset();
    text.clear();
    m_dxfRetainedTextBytes = 0u;
    dimStyleName = "STANDARD";
    m_dxfRetainedDimStyleBytes = 0u;
    dimStyleH = dwgHandle{};
    insertionPoint = DRW_Coord{0.0, 0.0, 0.0};
    xAxisDirectionVector = DRW_Coord{0.0, 0.0, 0.0};
    extPoint = DRW_Coord{0.0, 0.0, 1.0};
}

bool DRW_Tolerance::parseDwg(DRW::Version v, dwgBuffer *buf,
                             std::uint32_t bs) {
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
    dwgBuffer stringProbe = sourceBuf->forkIndependent();
    dwgBuffer *stringStream = v > DRW::AC1018 ? &stringProbe : &bodyProbe;
    if (!DRW_Entity::parseDwg(v, &bodyProbe, stringStream, bs)
        || !bodyProbe.isGood() || !stringStream->isGood())
        return fail();

    DRW_DBG("\n***************************** parsing tolerance *********************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    const std::uint64_t stringStartBit = currentDwgBit(stringStream);
    std::uint64_t stringEndBit = bodyEndBit;
    if (v > DRW::AC1021) {
        std::uint64_t ignoredBodyEndBit = 0;
        if (!entityBodyDataEndBit(*stringStream, v, objSize,
                                  ignoredBodyEndBit, &stringEndBit))
            return fail();
    }
    auto read3BitDoubleChecked = [&](DRW_Coord& point) {
        return readBoundedBitDouble(bodyProbe, bodyEndBit, point.x)
            && readBoundedBitDouble(bodyProbe, bodyEndBit, point.y)
            && readBoundedBitDouble(bodyProbe, bodyEndBit, point.z);
    };

    if (v < DRW::AC1015) {
        std::uint16_t unknown = 0;
        double heightAtCreation = 0.0;
        double dimGapAtCreation = 0.0;
        if (!readBoundedBitShort(bodyProbe, bodyEndBit, unknown)
            || !readBoundedBitDouble(bodyProbe, bodyEndBit,
                                     heightAtCreation)
            || !readBoundedBitDouble(bodyProbe, bodyEndBit,
                                     dimGapAtCreation)
            || !std::isfinite(heightAtCreation)
            || !std::isfinite(dimGapAtCreation))
            return fail();
    }

    DRW_Coord parsedInsertionPoint;
    DRW_Coord parsedXAxisDirectionVector;
    DRW_Coord parsedExtPoint;
    if (!read3BitDoubleChecked(parsedInsertionPoint)
        || !read3BitDoubleChecked(parsedXAxisDirectionVector)
        || !read3BitDoubleChecked(parsedExtPoint))
        return fail();
    UTF8STRING parsedText;
    if (v > DRW::AC1018 && stringStartBit >= stringEndBit) {
        parsedText.clear();
    } else if (!readBoundedVariableText(*stringStream, stringEndBit, v,
                                        parsedText)) {
        return fail();
    }

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!bodyProbe.isGood() || !stringStream->isGood()
        || currentDwgBit(&bodyProbe) > bodyEndBit
        || currentDwgBit(stringStream) > stringEndBit
        || !finite(parsedInsertionPoint)
        || !finite(parsedXAxisDirectionVector)
        || !finite(parsedExtPoint))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, v, objSize, bs, handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(v, &handleProbe, true, handleEndBit)
        || !handleProbe.isGood())
        return fail();
    dwgHandle parsedDimStyleH;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, handle, false,
                              parsedDimStyleH)
        || !handleProbe.isGood())
        return fail();

    insertionPoint = parsedInsertionPoint;
    xAxisDirectionVector = parsedXAxisDirectionVector;
    extPoint = parsedExtPoint;
    text = parsedText;
    dimStyleH = parsedDimStyleH;
    *sourceBuf = handleProbe;
    DRW_DBG("insertionPoint: ");
    DRW_DBGPT(insertionPoint.x, insertionPoint.y, insertionPoint.z);
    DRW_DBG("\ntolerance text: "); DRW_DBG(text.c_str()); DRW_DBG("\n");
    DRW_DBG("dim style Handle: ");
    DRW_DBGHL(dimStyleH.code, dimStyleH.size, dimStyleH.ref);
    DRW_DBG("\n");
    return true;
}

bool DRW_Tolerance::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                              dwgBufferW *strBuf, dwgBufferW *handleBuf) {
    (void)bs;
    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [this, version](dwgBufferW *body, dwgBufferW *strings,
                        dwgBufferW *handles) {
            oType = 46;
            if (!encodeDwgCommon(version, body, strings))
                return false;

            if (version < DRW::AC1015) {
                body->putBitShort(0);
                body->putBitDouble(0.0);
                body->putBitDouble(0.0);
            }

            body->put3BitDouble(insertionPoint);
            body->put3BitDouble(xAxisDirectionVector);
            body->put3BitDouble(extPoint);
            (strings ? strings : body)->putVariableText(version, text);

            if (!encodeDwgEntHandle(version, body, handles))
                return false;

            dwgBufferW *handleTarget = handles ? handles : body;
            putHardPointerHandle(handleTarget,
                                 (dimStyleH.ref == 0) ? 0x15 : dimStyleH.ref);
            return handleTarget->isGood();
        });
}

bool DRW_Block::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedXrefPathBytes, xrefPath,
                reader->getUtf8String()))
            return false;
        break;
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedNameBytes, name,
                reader->getUtf8String()))
            return false;
        break;
    case 4:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedDescriptionBytes, description,
                reader->getUtf8String()))
            return false;
        hasDescription = true;
        break;
    case 70:
        flags = reader->getInt32();
        break;
    case 71:
        xrefUnloaded = reader->getInt32() != 0;
        break;
    default:
        return DRW_Point::parseCode(code, reader);
    }

    return true;
}

void DRW_Block::resetDwgState() {
    const bool endBlock = isEnd;
    DRW_Point::resetDwgState();
    m_dxfRetainedXrefPathBytes = 0u;
    m_dxfRetainedNameBytes = 0u;
    m_dxfRetainedDescriptionBytes = 0u;
    name = endBlock ? UTF8STRING() : UTF8STRING("*U0");
    flags = 0;
    xrefUnloaded = false;
    insUnits = 0;
    xrefPath.clear();
    description.clear();
    hasDescription = false;
    previewData.clear();
    isEnd = endBlock;
}

bool DRW_Block::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    resetDwgState();
    if (buf == nullptr)
        return false;
    auto fail = [this, buf]() {
        buf->invalidate();
        resetDwgState();
        return false;
    };
    dwgBuffer bodyProbe = buf->forkIndependent();
    dwgBuffer sBuff = bodyProbe.forkIndependent();
    dwgBuffer *sBuf = &bodyProbe;
    if (version > DRW::AC1018) {//2007+
        sBuf = &sBuff; //separate buffer for strings
    }
    bool ret = DRW_Entity::parseDwg(version, &bodyProbe, sBuf, bs);
    if (!ret)
        return fail();

    // BLOCK/ENDBLK carry one entity-specific bit after the common data range;
    // the detached string stream begins at dwgDataEndBit and is independent.
    const std::uint64_t bodyEndBit = version > DRW::AC1018
        && dwgDataEndBit < std::numeric_limits<std::uint64_t>::max()
        ? dwgDataEndBit + 1 : dwgDataEndBit;
    std::uint64_t stringStartBit = bodyEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1018
        && (!bodyProbe.getR2007StringStreamBounds(objSize, stringStartBit,
                                                  stringEndBit)
            || currentDwgBit(sBuf) > stringEndBit))
        return fail();

    UTF8STRING parsedName;
    if (!isEnd){
        DRW_DBG("\n***************************** parsing block *********************************************\n");
        if (!readBoundedVariableText(*sBuf, stringEndBit, version,
                                     parsedName))
            return fail();
        DRW_DBG("Block name: "); DRW_DBG(parsedName.c_str()); DRW_DBG("\n");
    } else {
        DRW_DBG("\n***************************** parsing end block *********************************************\n");
    }
    if (version > DRW::AC1018) {//2007+
        bool ignoredUnknown = false;
        if (!readBoundedBit(bodyProbe, bodyEndBit, ignoredUnknown))
            return fail();
        DRW_DBG("unknown bit: "); DRW_DBG(ignoredUnknown); DRW_DBG("\n");
    }
//    X handleAssoc;   //X
    if (!bodyProbe.isGood() || currentDwgBit(&bodyProbe) > bodyEndBit)
        return fail();
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*buf, version, objSize, bs, handleEndBit))
        return fail();
    ret = DRW_Entity::parseDwgEntHandle(version, &bodyProbe, true,
                                         handleEndBit);
    if (!ret || !bodyProbe.isGood())
        return fail();
    //    RS crc;   //RS */
    // R13-R2004 keep the handle stream inline and may consume the final
    // byte-alignment padding beyond the declared object-data bit count.
    // Only R2007+ has a separate string stream range to validate here.
    if (!bodyProbe.isGood() || !sBuf->isGood()
        || (version > DRW::AC1018 && currentDwgBit(sBuf) > stringEndBit))
        return fail();
    *buf = bodyProbe;
    if (!isEnd)
        name = std::move(parsedName);
    return true;
}

bool DRW_Insert::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedNameBytes, name,
                reader->getUtf8String()))
            return false;
        break;
    case 41:
        xscale = reader->getDouble();
        break;
    case 42:
        yscale = reader->getDouble();
        break;
    case 43:
        zscale = reader->getDouble();
        break;
    case 50:
        angle = reader->getDouble();
        angle = angle/ARAD; //convert to radian
        break;
    case 70: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0, kMaxMInsertCount, value))
            return false;
        colcount = value;
        break;
    }
    case 71: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0, kMaxMInsertCount, value))
            return false;
        rowcount = value;
        break;
    }
    case 44:
        colspace = reader->getDouble();
        break;
    case 45:
        rowspace = reader->getDouble();
        break;
    default:
        return DRW_Point::parseCode(code, reader);
    }

    return true;
}

DRW_TableCellContent* DRW_Table::dxfValueContent() noexcept {
    if(m_dxfCurrentCell<0||m_content.m_columns.empty())return nullptr;
    const auto index=static_cast<std::size_t>(m_dxfCurrentCell),columns=m_content.m_columns.size();
    const auto row=index/columns,column=index%columns;
    if(row>=m_content.m_rows.size()||column>=m_content.m_rows[row].m_cells.size())return nullptr;
    auto& contents=m_content.m_rows[row].m_cells[column].m_contents;
    return contents.empty()?nullptr:&contents.back();
}

bool DRW_Table::parseDxfCellValue(int code,const std::unique_ptr<dxfReader>& reader) {
    auto* content=dxfValueContent();if(!content||!reader)return false;
    auto& value=content->m_value;const auto budget=reader->retainedByteBudget();
    const auto incomplete=[this]() {m_dxfUnsupportedData=true;m_semanticContentComplete=false;};
    const auto once=[&](unsigned field) {if(m_dxfValueFields&field){incomplete();return false;}m_dxfValueFields|=field;return true;};
    const auto payload=[&]() {
        if(!(m_dxfValueFields&ValueType)||(value.m_formatFlags&1)
            ||(m_dxfValueFields&(ValueUnits|ValueFormat|ValueCache))){incomplete();return false;}
        return true;
    };
    const auto node=[&]() {return value.m_value.type()!=DRW_Variant::INVALID||reader->chargeTypedVariantNode();};
    const auto replaceText=[&](UTF8STRING& target) {
        auto decoded=reader->getUtf8String();if(decoded.size()>kMaxTableStringBytes)return false;
        const auto previous=budget?target.size():0u;std::size_t owned=previous;
        if(previous>content->m_dxfRetainedTextBytes)return false;
        if(!replaceDxfRetainedStringField(reader,owned,target,std::move(decoded)))return false;
        content->m_dxfRetainedTextBytes=content->m_dxfRetainedTextBytes-previous+owned;return true;
    };
    switch(code) {
    case 93: {
        int flags=0;if(!readDxfIntInRange(reader,0,std::numeric_limits<int>::max(),flags))return false;
        if(!m_dxfStructuredCellValue&&m_dxfValueFields==0u) {
            if(!releaseDxfRetainedStringBytes(content->m_dxfRetainedTextBytes))return false;
            content->m_text.clear();value=DRW_CadValue{};
        }
        if(m_dxfValueFields&ValueType)incomplete();
        m_dxfStructuredCellValue=true;
        if(once(ValueFlags))value.m_formatFlags=flags;
        break;
    }
    case 90:
        if(once(ValueType))value.m_dataType=reader->getInt32();
        break;
    case 91:
        if(payload()&&(value.m_dataType==0||value.m_dataType==1)&&once(ValuePayload)) {
            if (!node())
                return false;
            value.m_value.addInt(91, reader->getInt32());
        }else incomplete();
        break;
    case 140:
        if(payload()&&value.m_dataType==2&&once(ValuePayload)) {
            const auto number=reader->getDouble();if(!std::isfinite(number)||!node())return false;
            value.m_value.addDouble(140,number);
        }else incomplete();
        break;
    case 1:case 2: {
        if(!payload()||value.m_dataType!=4){incomplete();break;}
        auto decoded=reader->getUtf8String();
        const auto prior=value.m_value.type()==DRW_Variant::STRING?value.m_value.content.s->size():0u;
        if(prior>kMaxTableStringBytes||decoded.size()>kMaxTableStringBytes-prior||!node())return false;
        DxfReadRetainedLeaseCheckpoint checkpoint(m_dxfRetainedStringLease);
        const auto bytes=decoded.size();
        if(!retainDxfReadBytes(m_dxfRetainedStringLease,budget,bytes))return false;
        value.m_value.appendString(1,std::move(decoded));
        if(budget)content->m_dxfRetainedTextBytes+=bytes;
        checkpoint.commit();m_dxfValueFields|=ValuePayload;break;
    }
    case 92: {
        int size=0;
        if(!readDxfIntInRange(reader,0,static_cast<int>(DRW::kMaxDxfBinaryPayloadBytes),size))return false;
        if(!payload()||(value.m_dataType!=8&&value.m_dataType!=16&&value.m_dataType!=32&&value.m_dataType!=512)){incomplete();break;}
        if(once(ValueSize))value.m_dataSize=static_cast<std::uint32_t>(size);
        break;
    }
    case 11:case 21:case 31: {
        if(!payload()||(value.m_dataType!=16&&value.m_dataType!=32)){incomplete();break;}
        const auto coordinate=reader->getDouble();if(!std::isfinite(coordinate))return false;
        if(code==11&&once(ValueX)) {
            if (!node())
                return false;
            value.m_value.addCoord(11, DRW_Coord(coordinate, 0.0, 0.0));
        }else if(code==21&&(m_dxfValueFields&ValueX)&&once(ValueY))value.m_value.setCoordY(coordinate);
        else if(code==31&&value.m_dataType==32&&(m_dxfValueFields&ValueY)&&once(ValueZ))value.m_value.setCoordZ(coordinate);
        else incomplete();
        m_dxfValueFields|=ValuePayload;break;
    }
    case 330:
        if(payload()&&value.m_dataType==64&&once(ValuePayload)) {
            const auto handle=reader->getHandleString();
            if(handle>std::numeric_limits<std::uint32_t>::max()||!node())return false;
            value.m_handle=static_cast<std::uint32_t>(handle);
            value.m_value.addInt(330,static_cast<std::int32_t>(value.m_handle));
        }else incomplete();
        break;
    case 310: {
        if(!payload()||(value.m_dataType!=8&&value.m_dataType!=512)||!(m_dxfValueFields&ValueSize)){incomplete();break;}
        const auto text=reader->getStringView();
        if(text.size()>254u||!dxfValue::validHexChunk(text,value.m_rawData.size(),value.m_dataSize))return false;
        DxfReadRetainedLeaseCheckpoint checkpoint(m_dxfRetainedStringLease);
        const auto bytes=text.size()/2u;
        if(!retainDxfReadBytes(m_dxfRetainedStringLease,budget,bytes)
            ||!dxfValue::appendHexChunk(text,value.m_rawData,value.m_dataSize))return false;
        if(budget)content->m_dxfRetainedTextBytes+=bytes;
        checkpoint.commit();m_dxfValueFields|=ValuePayload;break;
    }
    case 94: {
        int units=0;if(!readDxfIntInRange(reader,0,std::numeric_limits<int>::max(),units))return false;
        if(!(m_dxfValueFields&ValueType)||(m_dxfValueFields&(ValueFormat|ValueCache)))incomplete();
        if(once(ValueUnits))value.m_unitType=units;
        break;
    }
    case 300:
        if(!(m_dxfValueFields&ValueUnits))incomplete();
        if(once(ValueFormat)&&!replaceText(value.m_formatString))return false;
        break;
    case 302:
        if(!(m_dxfValueFields&ValueFormat))incomplete();
        if(once(ValueCache)&&!replaceText(value.m_valueString))return false;
        break;
    case 304:
        if(reader->getStringView()!="ACVALUE_END")incomplete();
        return finishDxfCellValue(reader);
    default:incomplete();break;
    }
    return true;
}

bool DRW_Table::finishDxfCellValue(const std::unique_ptr<dxfReader>& reader) {
    auto* content=dxfValueContent();if(!content||!reader)return false;
    auto& value=content->m_value;const auto budget=reader->retainedByteBudget();
    const auto required=ValueFlags|ValueType|ValueUnits|ValueFormat|ValueCache;
    // Pinned DXF producer envelopes use4/5/6/7 as well as the older0..3.
    // Only bit0 suppresses their payload; preserve the other witnessed bits
    // without interpreting them or inferring a native DWG flag profile.
    // DXF also witnesses currency16/percentage32. Keep that extension local;
    // the native DWG unit whitelist is a separately qualified profile.
    bool complete=(m_dxfValueFields&required)==required
        &&(value.m_formatFlags&~7)==0&&(hasDocumentedTableCadValueUnits(value)
            ||value.m_unitType==16||value.m_unitType==32);
    const bool binary=!(value.m_formatFlags&1)&&(value.m_dataType==8||value.m_dataType==512)
        &&(m_dxfValueFields&ValueSize);
    if(value.m_formatFlags&1) {
        complete=complete&&!(m_dxfValueFields&(ValuePayload|ValueSize|ValueX|ValueY|ValueZ));
        // Payload suppression cannot qualify an unknown declared kind.
        switch(value.m_dataType) {
        case 0:case 1:case 2:case 4:case 8:case 16:case 32:case 64:break;
        default:complete=false;break;
        }
    }else switch(value.m_dataType) {
    case 0:case 1:complete=complete&&value.m_value.type()==DRW_Variant::INTEGER;break;
    case 2:complete=complete&&value.m_value.type()==DRW_Variant::DOUBLE;break;
    case 4:complete=complete&&value.m_value.type()==DRW_Variant::STRING;break;
    case 8:case 512:
        complete=complete&&binary&&value.m_dataSize==value.m_rawData.size()
            &&value.m_dataType==8&&(value.m_dataSize==8u||value.m_dataSize==16u);
        break;
    case 16:case 32: {
        const auto coordinates=ValueX|ValueY|(value.m_dataType==32?ValueZ:0u);
        // Observed DXF points omit the native byte-count field. Do not invent a
        // count; validate an explicitly supplied count separately from absence.
        complete=complete&&(m_dxfValueFields&coordinates)==coordinates
            &&value.m_value.type()==DRW_Variant::COORD&&(!(m_dxfValueFields&ValueSize)
                ||value.m_dataSize==(value.m_dataType==16?16u:24u));
        break;
    }
    case 64:complete=complete&&(m_dxfValueFields&ValuePayload)&&value.m_value.type()==DRW_Variant::INTEGER;break;
    default:complete=false;break;
    }
    // A suppressed Unknown is an observed empty envelope, not an unknown
    // payload. Unsuppressed Unknown/General still lack qualified semantics.
    // Date bytes remain opaque:8/16-byte carriers do not establish an epoch.
    if((value.m_dataType==0&&!(value.m_formatFlags&1))||value.m_dataType==512)complete=false;
    const auto display=!binary&&value.m_value.type()==DRW_Variant::STRING
        ?std::string_view(*value.m_value.content.s):std::string_view(value.m_valueString);
    if(display.size()>kMaxTableStringBytes)return false;
    const auto bytes=binary?value.m_rawData.size():0u;
    const auto oldDisplay=budget?content->m_text.size():0u;
    const auto oldValue=budget&&binary?(value.m_value.type()==DRW_Variant::STRING?value.m_value.content.s->size()
        :value.m_value.type()==DRW_Variant::BINARY?value.m_value.binary()->size():0u):0u;
    if(oldDisplay+oldValue>content->m_dxfRetainedTextBytes)return false;
    // Admit and construct both destinations before publishing either. A close
    // failure must not leave a binary mirror without its display/owner charge.
    if(binary&&value.m_value.type()==DRW_Variant::INVALID&&!reader->chargeTypedVariantNode())return false;
    DxfReadRetainedLeaseCheckpoint checkpoint(m_dxfRetainedStringLease);
    if(!retainDxfReadBytes(m_dxfRetainedStringLease,budget,bytes+display.size()))return false;
    DRW_Variant payload;if(binary)payload.addBinary(310,value.m_rawData);
    UTF8STRING text(display);
    std::size_t replaced=oldDisplay+oldValue;
    if(!releaseDxfRetainedStringBytes(replaced))return false;
    if(binary)value.m_value=std::move(payload);
    content->m_text=std::move(text);
    if(budget)content->m_dxfRetainedTextBytes=content->m_dxfRetainedTextBytes-oldDisplay-oldValue+bytes+display.size();
    checkpoint.commit();
    if(!complete){m_dxfUnsupportedData=true;m_semanticContentComplete=false;}
    m_dxfInCellValue=false;return true;
}

bool DRW_Table::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    auto releaseCellTextOwners = [this](std::vector<DRW_TableCell>& cells,
                                        std::size_t firstCell) {
        if (firstCell > cells.size())
            return false;
        std::size_t bytes = 0u;
        for (std::size_t i = firstCell; i < cells.size(); ++i) {
            const DRW_TableCell& cell = cells[i];
            const auto addBytes = [&bytes](std::size_t value) {
                if (value > (std::numeric_limits<std::size_t>::max)() - bytes)
                    return false;
                bytes += value;
                return true;
            };
            if (!addBytes(cell.m_dxfRetainedTextStyleBytes))
                return false;
            for (const DRW_TableCellAttribute& attribute : cell.m_attributes) {
                if (!addBytes(attribute.m_dxfRetainedTextBytes))
                    return false;
            }
            for (const DRW_TableCellContent& content : cell.m_contents) {
                if (!addBytes(content.m_dxfRetainedTextBytes))
                    return false;
            }
        }
        if (!releaseDxfRetainedStringBytes(bytes))
            return false;
        for (std::size_t i = firstCell; i < cells.size(); ++i) {
            DRW_TableCell& cell = cells[i];
            cell.m_dxfRetainedTextStyleBytes = 0u;
            for (DRW_TableCellAttribute& attribute : cell.m_attributes)
                attribute.m_dxfRetainedTextBytes = 0u;
            for (DRW_TableCellContent& content : cell.m_contents)
                content.m_dxfRetainedTextBytes = 0u;
        }
        return true;
    };

    auto ensureGrid = [this, &releaseCellTextOwners]() {
        const bool rowsKnown = m_dxfRowsExpected >= 0;
        const bool columnsKnown = m_dxfColumnsExpected >= 0;
        if (!rowsKnown && !columnsKnown)
            return true;

        const std::uint32_t rows = rowsKnown
            ? static_cast<std::uint32_t>(m_dxfRowsExpected) : 0u;
        const std::uint32_t columns = columnsKnown
            ? static_cast<std::uint32_t>(m_dxfColumnsExpected) : 0u;
        if ((rowsKnown && rows > kMaxTableRows)
            || (columnsKnown && columns > kMaxTableColumns)
            || (rowsKnown && columnsKnown && columns != 0
                && rows > kMaxTableCells / columns))
            return false;

        // Size the known axes independently. This retains row heights and
        // column widths that precede the corresponding dimension records.
        if (rowsKnown && m_content.m_rows.size() != rows) {
            if (m_dxfRowHeightsRead > rows) {
                m_dxfUnsupportedData = true;
                m_semanticContentComplete = false;
            }
            if (m_dxfNextCell != 0u) {
                m_dxfUnsupportedData = true;
                m_semanticContentComplete = false;
                for (DRW_TableRow& row : m_content.m_rows) {
                    if (!releaseCellTextOwners(row.m_cells, 0u))
                        return false;
                    row.m_cells.clear();
                }
                m_dxfNextCell = 0u;
                m_dxfCurrentCell = -1;
            }
            if (!DRW::reserve(m_content.m_rows, static_cast<int>(rows))
                || !DRW::resize(m_content.m_rows, static_cast<int>(rows)))
                return false;
        }
        if (columnsKnown && m_content.m_columns.size() != columns) {
            if (m_dxfColumnWidthsRead > columns) {
                m_dxfUnsupportedData = true;
                m_semanticContentComplete = false;
            }
            if (m_dxfNextCell != 0u) {
                m_dxfUnsupportedData = true;
                m_semanticContentComplete = false;
                for (DRW_TableRow& row : m_content.m_rows) {
                    if (!releaseCellTextOwners(row.m_cells, 0u))
                        return false;
                    row.m_cells.clear();
                }
                m_dxfNextCell = 0u;
                m_dxfCurrentCell = -1;
            }
            if (!DRW::reserve(m_content.m_columns, static_cast<int>(columns))
                || !DRW::resize(m_content.m_columns, static_cast<int>(columns)))
                return false;
        }

        if (!rowsKnown || !columnsKnown)
            return true;

        for (DRW_TableRow& row : m_content.m_rows) {
            if (row.m_cells.size() > columns
                && !releaseCellTextOwners(row.m_cells, columns))
                return false;
            if (!DRW::reserve(row.m_cells, static_cast<int>(columns))
                || !DRW::resize(row.m_cells, static_cast<int>(columns)))
                return false;
        }

        if (!m_hasSemanticContent)
            m_semanticContentComplete = !m_dxfUnsupportedData;
        m_hasSemanticContent = true;
        return true;
    };

    auto currentCell = [this]() -> DRW_TableCell* {
        if (m_dxfCurrentCell < 0 || m_content.m_columns.empty()
            || m_content.m_rows.empty()) {
            return nullptr;
        }

        const std::size_t columns = m_content.m_columns.size();
        const std::size_t cell = static_cast<std::size_t>(m_dxfCurrentCell);
        const std::size_t row = cell / columns;
        const std::size_t column = cell % columns;
        if (row >= m_content.m_rows.size()
            || column >= m_content.m_rows[row].m_cells.size()) {
            return nullptr;
        }
        return &m_content.m_rows[row].m_cells[column];
    };

    auto currentContent = [&currentCell](int type = 1) -> DRW_TableCellContent* {
        DRW_TableCell *cell = currentCell();
        if (cell == nullptr)
            return nullptr;
        if (cell->m_contents.empty() || cell->m_contents.back().m_type != type) {
            DRW_TableCellContent content;
            content.m_type = type;
            cell->m_contents.push_back(content);
        }
        return &cell->m_contents.back();
    };

    auto appendCellText = [this, &currentContent, &reader](UTF8STRING text) {
        if (DRW_TableCellContent *content = currentContent()) {
            if (content->m_text.size() > kMaxTableStringBytes
                || text.size() > kMaxTableStringBytes - content->m_text.size())
                return false;
            // Each cell has one retained typed value; later text chunks rewrite it.
            if (content->m_value.m_value.type() == DRW_Variant::INVALID
                && !reader->chargeTypedVariantNode())
                return false;

            UTF8STRING newText;
            if (content->m_text.empty()) {
                newText = std::move(text);
            } else {
                newText = content->m_text;
                newText += text;
            }
            if (newText.size()
                > (std::numeric_limits<std::size_t>::max)() / 2u)
                return false;
            DRW_Variant newValue = content->m_value.m_value;
            newValue.addString(1, newText);
            if (!replaceDxfRetainedStringBytes(
                    reader, content->m_dxfRetainedTextBytes,
                    newText.size() * 2u))
                return false;

            content->m_text = std::move(newText);
            content->m_value.m_value = std::move(newValue);
            if(!m_dxfInCellValue||!(m_dxfValueFields&ValueType))content->m_value.m_dataType=4;
            else if(content->m_value.m_dataType!=4){m_dxfUnsupportedData=true;m_semanticContentComplete=false;}
            if(m_dxfInCellValue)m_dxfValueFields|=ValuePayload;
            return true;
        }
        return false;
    };

    auto markIncomplete = [this]() {
        m_dxfUnsupportedData = true;
        if (m_hasSemanticContent)
            m_semanticContentComplete = false;
    };

    auto syncMergedRange = [this, &currentCell, &markIncomplete]() {
        // The selected AC1018 producer uses a grid-level anchor/covered
        // spelling. Defer its ranges until all cell descriptors are known.
        if (m_dxfMergeSourceKnown && m_dxfMergeSourceVersion == DRW::AC1018)
            return;
        DRW_TableCell *cell = currentCell();
        if (cell == nullptr)
            return;
        const std::size_t columns = m_content.m_columns.size();
        const std::size_t index = static_cast<std::size_t>(m_dxfCurrentCell);
        const int row = static_cast<int>(index / columns);
        const int column = static_cast<int>(index % columns);
        const auto existing = std::find_if(m_content.m_mergedRanges.begin(),
            m_content.m_mergedRanges.end(), [row, column](const DRW_TableMergedRange& range) {
                return range.m_topRow == row && range.m_leftColumn == column;
            });
        if (!cell->m_isMerged) {
            if (existing != m_content.m_mergedRanges.end())
                m_content.m_mergedRanges.erase(existing);
            return;
        }
        // Group 173 normally precedes 175/176, so missing spans here are
        // pending values rather than an incomplete record.
        if (cell->m_mergedWidth <= 0 || cell->m_mergedHeight <= 0)
            return;
        const int bottom = row + cell->m_mergedHeight - 1;
        const int right = column + cell->m_mergedWidth - 1;
        if (bottom >= static_cast<int>(m_content.m_rows.size())
            || right >= static_cast<int>(columns)) {
            markIncomplete();
            return;
        }
        for (const DRW_TableMergedRange& other : m_content.m_mergedRanges) {
            if (other.m_topRow == row && other.m_leftColumn == column)
                continue;
            if (row <= other.m_bottomRow && bottom >= other.m_topRow
                && column <= other.m_rightColumn && right >= other.m_leftColumn) {
                markIncomplete();
                return;
            }
        }
        DRW_TableMergedRange range;
        range.m_topRow = row;
        range.m_leftColumn = column;
        range.m_bottomRow = bottom;
        range.m_rightColumn = right;
        if (existing == m_content.m_mergedRanges.end()) {
            if (m_content.m_mergedRanges.size() >= kMaxTableItems) {
                markIncomplete();
                return;
            }
            m_content.m_mergedRanges.push_back(range);
        } else {
            *existing = range;
        }
    };

    if(m_dxfInCellValue&&code==100){markIncomplete();return true;}
    if (code == 100) {
        const std::string_view subclass = reader->getStringView();
        if (subclass == "AcDbBlockReference") {
            m_dxfSubclass = DxfSubclass::BlockReference;
        } else if (subclass == "AcDbTable") {
            m_dxfSubclass = DxfSubclass::Table;
        } else if (subclass == "AcDbEntity") {
            m_dxfSubclass = DxfSubclass::Entity;
        }
        return true;
    }

    if (m_dxfSubclass != DxfSubclass::Table)
        return DRW_Insert::parseCode(code, reader);

    if(m_dxfInCellValue&&(code==102||code>=1000)) {
        markIncomplete();return DRW_Entity::parseCode(code,reader);
    }
    if(m_dxfInCellValue&&(code==171||code==301)){markIncomplete();m_dxfInCellValue=false;}
    if(m_dxfInCellValue&&(m_dxfStructuredCellValue||code==93))return parseDxfCellValue(code,reader);
    if(m_dxfStructuredCellValue&&!m_dxfInCellValue&&(code==1||code==2||code==302||code==303)) {
        markIncomplete();return true;
    }
    if (m_dxfInCellValue
        && (code == 11 || code == 21 || code == 31 || code == 140
            || code == 310 || code == 330)) {
        markIncomplete();
        return true;
    }

    if (m_dxfAttributesExpected >= 0
        && m_dxfAttributesRead != m_dxfAttributesExpected
        && code != 300 && code != 331)
        markIncomplete();

    switch (code) {
    case 342:
        m_tableStyleHandle = static_cast<std::uint32_t>(reader->getHandleString());
        m_content.m_tableStyleHandle = m_tableStyleHandle;
        break;
    case 343:
        m_ownerBlockRecordHandle = static_cast<std::uint32_t>(reader->getHandleString());
        break;
    case 280:
        if (!m_dxfDataVersionRead && !m_dxfTablePropertiesStarted
            && m_dxfRowsExpected < 0 && m_dxfColumnsExpected < 0) {
            if (!readDxfIntInRange(reader, 0, 0xFFFF, m_dataVersion))
                return false;
            m_dxfDataVersionRead = true;
        } else {
            m_dxfTablePropertiesStarted = true;
            if (!readDxfBool(reader, m_titleSuppressed))
                return false;
        }
        break;
    case 281:
        m_dxfTablePropertiesStarted = true;
        if (!readDxfBool(reader, m_headerSuppressed))
            return false;
        break;
    case 11:
        m_horizontalDirection.x = reader->getDouble();
        break;
    case 21:
        m_horizontalDirection.y = reader->getDouble();
        break;
    case 31:
        m_horizontalDirection.z = reader->getDouble();
        break;
    case 90:
        if (m_dxfInCellValue) {
            if(m_dxfValueFields&ValueType)markIncomplete();
            m_dxfValueFields|=ValueType;
            if (DRW_TableCellContent *content = currentContent())
                content->m_value.m_dataType = reader->getInt32();
            else
                reader->getInt32();
        } else {
            m_valueFlag = reader->getInt32();
        }
        break;
    case 91:
        if (m_dxfRowsExpected < 0 && !m_dxfInCellValue) {
            int value = 0;
            if (!readDxfIntInRange(reader, 0,
                                   static_cast<int>(kMaxTableRows), value))
                return false;
            m_dxfRowsExpected = value;
            if (!ensureGrid())
                return false;
        } else {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            if (DRW_TableCell *cell = currentCell())
                cell->m_overrideFlags = static_cast<std::uint32_t>(value);
            else
                markIncomplete();
        }
        break;
    case 92:
        if (m_dxfColumnsExpected < 0 && !m_dxfInCellValue) {
            int value = 0;
            if (!readDxfIntInRange(reader, 0,
                                   static_cast<int>(kMaxTableColumns), value))
                return false;
            m_dxfColumnsExpected = value;
            if (!ensureGrid())
                return false;
        } else {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            if (DRW_TableCell *cell = currentCell())
                cell->m_flags = value;
            else
                markIncomplete();
        }
        break;
    case 93:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            // ODA 5.4.1, 20.4.99: within CELL_VALUE this is the
            // CadValue format flag, not the table-level override mask.
            if (m_dxfInCellValue) {
                if (DRW_TableCellContent *content = currentContent())
                    content->m_value.m_formatFlags = value;
                else
                    markIncomplete();
            } else {
                m_tableOverrideFlags = static_cast<std::uint32_t>(value);
            }
        }
        break;
    case 94:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            // The same scalar code is a unit type inside the value
            // envelope; it must not mutate the table's border colors.
            if (m_dxfInCellValue) {
                if (DRW_TableCellContent *content = currentContent())
                    content->m_value.m_unitType = value;
                else
                    markIncomplete();
            } else {
                m_borderColorOverrideFlags = static_cast<std::uint32_t>(value);
                // Border-color row overrides have no lossless representation
                // in the current typed DXF TABLE model. Preserve the mask for
                // diagnostics and refuse semantic completeness until its
                // selected group-63..69 values can be mapped without loss.
                if (m_borderColorOverrideFlags != 0u)
                    markIncomplete();
            }
        }
        break;
    case 95:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            m_borderLineweightOverrideFlags = static_cast<std::uint32_t>(value);
        }
        break;
    case 96:
        {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            m_borderVisibilityOverrideFlags = static_cast<std::uint32_t>(value);
        }
        break;
    case 172: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
            return false;
        if (DRW_TableCell *cell = currentCell())
            cell->m_edgeFlags = value;
        else
            markIncomplete();
        break;
    }
    case 173: {
        bool value = false;
        if (!readDxfBool(reader, value))
            return false;
        if (DRW_TableCell *cell = currentCell()) {
            if ((m_dxfMergeCurrentFields & 1u) != 0u)
                m_dxfMergeFieldsInvalid = true;
            m_dxfMergeCurrentFields |= 1u;
            cell->m_isMerged = value;
        } else
            markIncomplete();
        syncMergedRange();
        break;
    }
    case 174: {
        bool value = false;
        if (!readDxfBool(reader, value))
            return false;
        if (DRW_TableCell *cell = currentCell())
            cell->m_autoFit = value;
        else
            markIncomplete();
        break;
    }
    case 175:
    case 176: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0, static_cast<int>(kMaxTableColumns), value))
            return false;
        if (DRW_TableCell *cell = currentCell()) {
            const unsigned bit = code == 175 ? 2u : 4u;
            if ((m_dxfMergeCurrentFields & bit) != 0u)
                m_dxfMergeFieldsInvalid = true;
            m_dxfMergeCurrentFields |= bit;
            if (code == 175)
                cell->m_mergedWidth = value;
            else
                cell->m_mergedHeight = value;
            syncMergedRange();
        } else {
            markIncomplete();
        }
        break;
    }
    case 178: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0, 0xFF, value))
            return false;
        if (DRW_TableCell *cell = currentCell())
            cell->m_virtualEdgeFlags = value;
        else
            markIncomplete();
        break;
    }
    case 141:
        if (!ensureGrid())
            return false;
        {
            const double height = reader->getDouble();
            if (m_dxfRowHeightsRead < m_content.m_rows.size()) {
                m_content.m_rows[m_dxfRowHeightsRead++].m_height = height;
            } else if (m_dxfRowsExpected < 0
                       && m_content.m_rows.size() < kMaxTableRows) {
                if (m_content.m_rows.size() == m_content.m_rows.capacity()) {
                    const std::size_t target = std::min<std::size_t>(
                        kMaxTableRows,
                        std::max<std::size_t>(1u,
                            m_content.m_rows.size() * 2u));
                    if (!DRW::reserve(m_content.m_rows,
                                      static_cast<int>(target)))
                        return false;
                }
                m_content.m_rows.emplace_back();
                m_content.m_rows.back().m_height = height;
                ++m_dxfRowHeightsRead;
            } else {
                markIncomplete();
            }
            if (!std::isfinite(height) || height <= 0.0)
                markIncomplete();
        }
        break;
    case 142:
        if (!ensureGrid())
            return false;
        {
            const double width = reader->getDouble();
            if (m_dxfColumnWidthsRead < m_content.m_columns.size()) {
                m_content.m_columns[m_dxfColumnWidthsRead++].m_width = width;
            } else if (m_dxfColumnsExpected < 0
                       && m_content.m_columns.size() < kMaxTableColumns) {
                if (m_content.m_columns.size() == m_content.m_columns.capacity()) {
                    const std::size_t target = std::min<std::size_t>(
                        kMaxTableColumns,
                        std::max<std::size_t>(1u,
                            m_content.m_columns.size() * 2u));
                    if (!DRW::reserve(m_content.m_columns,
                                      static_cast<int>(target)))
                        return false;
                }
                m_content.m_columns.emplace_back();
                m_content.m_columns.back().m_width = width;
                ++m_dxfColumnWidthsRead;
            } else {
                markIncomplete();
            }
            if (!std::isfinite(width) || width <= 0.0)
                markIncomplete();
        }
        break;
    case 145:
        if (DRW_TableCell *cell = currentCell())
            cell->m_rotation = reader->getDouble();
        else {
            reader->getDouble();
            markIncomplete();
        }
        break;
    case 171:
        m_dxfStructuredCellValue=false;m_dxfValueFields=0u;
        m_dxfCurrentCellAlignmentRead = false;
        m_dxfCurrentCellTextStyleRead = false;
        m_dxfCurrentCellTextHeightRead = false;
        m_dxfCurrentCellOverridesRead = 0u;
        if (m_dxfCurrentCell >= 0) {
            if (m_dxfMergeCurrentFields != 7u)
                m_dxfMergeFieldsInvalid = true;
            ++m_dxfMergeCheckedCells;
        }
        m_dxfMergeCurrentFields = 0u;
        if (m_dxfNextCell == 0u) {
            m_dxfMergeSourceKnown = reader->hasSourceVersion();
            m_dxfMergeSourceVersion = reader->getSourceVersion();
        } else if (m_dxfMergeSourceKnown != reader->hasSourceVersion()
                   || m_dxfMergeSourceVersion != reader->getSourceVersion()) {
            m_dxfMergeFieldsInvalid = true;
        }
        if (!ensureGrid())
            return false;
        if (m_dxfAttributesExpected >= 0
            && m_dxfAttributesRead != m_dxfAttributesExpected)
            markIncomplete();
        if (!m_content.m_rows.empty() && !m_content.m_columns.empty()
            && m_dxfNextCell < m_content.m_rows.size() * m_content.m_columns.size()) {
            m_dxfCurrentCell = static_cast<int>(m_dxfNextCell++);
            int value = 0;
            if (!readDxfIntInRange(reader, 0, 0xFFFF, value))
                return false;
            if (DRW_TableCell *cell = currentCell()) {
                cell->m_type = value;
                if (value == 1)
                    currentContent();
                else if (value != 2)
                    markIncomplete();
            }
        } else {
            m_dxfCurrentCell = -1;
            reader->getInt32();
            if (m_dxfMergeSourceKnown && m_dxfMergeSourceVersion == DRW::AC1018) {
                // An excess cell descriptor invalidates the selected grid,
                // even when no later cell field forces a parse failure.
                m_dxfMergeFieldsInvalid = true;
                markIncomplete();
            }
        }
        m_dxfInCellValue = false;
        m_dxfAttributesExpected = -1;
        m_dxfAttributesRead = 0;
        m_dxfAttributesContentIndex = -1;
        break;
    case 301:
        m_dxfInCellValue = reader->getStringView() == "CELL_VALUE";
        m_dxfStructuredCellValue=false;m_dxfValueFields=0u;
        if (m_dxfInCellValue) {
            auto* cell=currentCell();
            if(!cell){markIncomplete();m_dxfInCellValue=false;break;}
            // Wait for93 before selecting structured Value semantics. Legacy
            // FIELD/block preludes still create their own text slot on use.
            if(cell->m_contents.empty())currentContent();
        }
        break;
    case 1:
    case 2:
    case 302:
    case 303: {
        UTF8STRING text = reader->getUtf8String();
        if ((code == 1 || code == 2) || m_dxfInCellValue)
            {
                if (!appendCellText(std::move(text)))
                    return false;
            }
        else
            markIncomplete();
        break;
    }
    case 300:
        if (DRW_TableCell *cell = currentCell()) {
            if (!cell->m_attributes.empty()) {
                DRW_TableCellAttribute& attribute = cell->m_attributes.back();
                if (!replaceDxfRetainedStringField(
                        reader, attribute.m_dxfRetainedTextBytes,
                        attribute.m_text, reader->getUtf8String()))
                    return false;
            } else {
                reader->getUtf8String();
                markIncomplete();
            }
        } else {
            reader->getUtf8String();
            markIncomplete();
        }
        break;
    case 340:
        if (DRW_TableCell *cell = currentCell()) {
            cell->m_blockHandle = static_cast<std::uint32_t>(reader->getHandleString());
            cell->m_type = 2;
            DRW_TableCellContent *content = currentContent(4);
            if (content != nullptr)
                content->m_handle = cell->m_blockHandle;
        } else {
            reader->getHandleString();
            markIncomplete();
        }
        break;
    case 344:
        if (currentCell() != nullptr) {
            DRW_TableCellContent *content = currentContent();
            if (content != nullptr) {
                content->m_type = 2;
                content->m_handle = static_cast<std::uint32_t>(reader->getHandleString());
                if(!m_dxfStructuredCellValue)content->m_value.m_handle = content->m_handle;
                if (m_content.m_fieldHandles.size() >= kMaxTableItems)
                    return false;
                m_content.m_fieldHandles.push_back(content->m_handle);
            } else {
                reader->getHandleString();
                markIncomplete();
            }
        } else {
            reader->getHandleString();
            markIncomplete();
        }
        break;
    case 144:
        if (DRW_TableCell *cell = currentCell())
            cell->m_blockScale = reader->getDouble();
        else {
            reader->getDouble();
            markIncomplete();
        }
        break;
    case 179: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0,
                               static_cast<int>(kMaxTableCellAttributes), value))
            return false;
        if (DRW_TableCell *cell = currentCell()) {
            if (cell->m_contents.empty()) {
                m_dxfAttributesContentIndex = -1;
                markIncomplete();
            } else {
                m_dxfAttributesContentIndex = static_cast<int>(
                    cell->m_contents.size() - 1u);
            }
            if (cell->m_attributes.size()
                    > kMaxTableCellAttributes - static_cast<std::size_t>(value)
                || !DRW::reserve(cell->m_attributes,
                                 static_cast<int>(cell->m_attributes.size()
                                                  + static_cast<std::size_t>(value))))
                return false;
            m_dxfAttributesExpected = value;
            m_dxfAttributesRead = 0;
        } else {
            markIncomplete();
        }
        break;
    }
    case 331:
        if (DRW_TableCell *cell = currentCell()) {
            if (m_dxfAttributesExpected >= 0
                && m_dxfAttributesRead >= m_dxfAttributesExpected) {
                reader->getHandleString();
                markIncomplete();
            } else {
                if (cell->m_attributes.size() >= kMaxTableCellAttributes)
                    return false;
                DRW_TableCellAttribute attribute;
                attribute.m_attdefHandle = static_cast<std::uint32_t>(reader->getHandleString());
                attribute.m_index = m_dxfAttributesRead++;
                if (m_dxfAttributesContentIndex < 0) {
                    markIncomplete();
                    attribute.m_contentIndex =
                        std::numeric_limits<std::uint32_t>::max();
                } else {
                    attribute.m_contentIndex = static_cast<std::uint32_t>(
                        m_dxfAttributesContentIndex);
                }
                cell->m_attributes.push_back(attribute);
            }
        } else {
            reader->getHandleString();
            markIncomplete();
        }
        break;
    case 7:
    {
        constexpr std::uint32_t rowTextStyleFlags[] = {
            0x00020000u, 0x00040000u, 0x00080000u
        };
        std::size_t expected = 0u;
        std::size_t slot = 0u;
        for (std::size_t i = 0u; i < 3u; ++i) {
            if ((m_tableOverrideFlags & rowTextStyleFlags[i]) != 0u) {
                if (expected == m_dxfTableRowTextStylesRead)
                    slot = i;
                ++expected;
            }
        }
        const bool allCellsStarted = m_dxfRowsExpected >= 0
            && m_dxfColumnsExpected >= 0
            && m_dxfNextCell >= static_cast<std::size_t>(m_dxfRowsExpected)
                * static_cast<std::size_t>(m_dxfColumnsExpected);
        DRW_TableCell *cell = currentCell();
        const bool cellStyleSelected = cell != nullptr
            && (cell->m_overrideFlags & 0x00000010u) != 0u
            && !m_dxfCurrentCellTextStyleRead;
        const bool tableStyleField = expected != 0u
            && (m_dxfTablePropertiesStarted
                || (allCellsStarted && !cellStyleSelected)
                || m_dxfTableRowTextStylesRead != 0u);
        UTF8STRING name = reader->getUtf8String();
        if (tableStyleField) {
            if (m_dxfTableRowTextStylesRead >= expected
                || name.empty() || name.size() > 255u) {
                markIncomplete();
            } else {
                m_tableRowTextStyleNames[slot] = std::move(name);
            }
            ++m_dxfTableRowTextStylesRead;
        } else if (!m_dxfTablePropertiesStarted && cell != nullptr) {
            if (!replaceDxfRetainedStringField(
                    reader, cell->m_dxfRetainedTextStyleBytes,
                    cell->m_textStyleName, std::move(name)))
                return false;
            m_dxfCurrentCellTextStyleRead = true;
        } else {
            markIncomplete();
        }
        break;
    }
    case 140:
    {
        constexpr std::uint32_t rowTextHeightFlags[] = {
            0x00100000u, 0x00200000u, 0x00400000u
        };
        std::size_t expected = 0u;
        std::size_t slot = 0u;
        for (std::size_t i = 0u; i < 3u; ++i) {
            if ((m_tableOverrideFlags & rowTextHeightFlags[i]) != 0u) {
                if (expected == m_dxfTableRowTextHeightsRead)
                    slot = i;
                ++expected;
            }
        }
        const bool allCellsStarted = m_dxfRowsExpected >= 0
            && m_dxfColumnsExpected >= 0
            && m_dxfNextCell >= static_cast<std::size_t>(m_dxfRowsExpected)
                * static_cast<std::size_t>(m_dxfColumnsExpected);
        DRW_TableCell *cell = currentCell();
        const bool cellHeightSelected = cell != nullptr
            && (cell->m_overrideFlags & 0x00000020u) != 0u
            && !m_dxfCurrentCellTextHeightRead;
        const bool tableHeightField = expected != 0u
            && (m_dxfTablePropertiesStarted
                || (allCellsStarted && !cellHeightSelected)
                || m_dxfTableRowTextHeightsRead != 0u);
        const double value = reader->getDouble();
        if (tableHeightField) {
            if (m_dxfTableRowTextHeightsRead >= expected
                || !std::isfinite(value)) {
                markIncomplete();
            } else {
                m_tableRowHeightOverrides[slot] = value;
            }
            ++m_dxfTableRowTextHeightsRead;
        } else if (!m_dxfTablePropertiesStarted && cell != nullptr) {
            cell->m_textHeight = value;
            m_dxfCurrentCellTextHeightRead = true;
        } else {
            markIncomplete();
        }
        break;
    }
    case 170: {
        constexpr std::uint32_t rowAlignmentFlags[] = {
            0x00004000u, 0x00008000u, 0x00010000u
        };
        std::size_t slot = 0u;
        std::size_t expected = 0u;
        for (std::size_t i = 0u; i < 3u; ++i) {
            if ((m_tableOverrideFlags & rowAlignmentFlags[i]) != 0u) {
                if (expected == m_dxfTableAlignmentOverridesRead)
                    slot = i;
                ++expected;
            }
        }
        const bool allCellsStarted = m_dxfRowsExpected >= 0
            && m_dxfColumnsExpected >= 0
            && m_dxfNextCell >= static_cast<std::size_t>(m_dxfRowsExpected)
                * static_cast<std::size_t>(m_dxfColumnsExpected);
        DRW_TableCell *cell = currentCell();
        const bool hasCellAlignmentOverride = cell != nullptr
            && (cell->m_overrideFlags & 0x00000001u) != 0u
            && !m_dxfCurrentCellAlignmentRead;
        const bool hasTableAlignmentOverride = expected != 0u
            && m_dxfTableAlignmentOverridesRead < expected;
        const bool tableAlignmentField = m_dxfTablePropertiesStarted
            || (allCellsStarted && hasTableAlignmentOverride
                && !hasCellAlignmentOverride);
        const int alignment = reader->getInt32();
        if (tableAlignmentField) {
            if (!hasTableAlignmentOverride) {
                markIncomplete();
            } else if (alignment < 1 || alignment > 9) {
                // ODA §20.4.96.1 uses the same nine-position alignment values
                // as TABLE cell overrides. Preserve tolerant import while
                // refusing invalid enums for output.
                markIncomplete();
                ++m_dxfTableAlignmentOverridesRead;
            } else {
                m_tableRowAlignmentOverrides[slot] = alignment;
                ++m_dxfTableAlignmentOverridesRead;
            }
        } else if (cell != nullptr) {
            cell->m_textAlignment = alignment;
            if (hasCellAlignmentOverride)
                m_dxfCurrentCellAlignmentRead = true;
            else if (allCellsStarted && expected != 0u)
                markIncomplete();
        } else {
            markIncomplete();
        }
        break;
    }
    case 177: {
        int value = 0;
        // Legacy TABLE cell overrides use a 16-bit flag field. Binary DXF
        // reads its high bit as a signed short, while ASCII may spell the
        // same two-byte pattern as a positive unsigned value.
        if (!readDxfIntInRange(reader, std::numeric_limits<std::int16_t>::min(),
                               std::numeric_limits<std::uint16_t>::max(), value))
            return false;
        if (DRW_TableCell *cell = currentCell())
            cell->m_overrideFlags = static_cast<std::uint16_t>(value);
        else
            markIncomplete();
        break;
    }
    case 63:
    case 64: {
        constexpr std::uint32_t textColorFlags[] = {
            0x00000020u, 0x00000040u, 0x00000080u
        };
        constexpr std::uint32_t fillColorFlags[] = {
            0x00000800u, 0x00001000u, 0x00002000u
        };
        const bool textColor = code == 64;
        const auto& tableFlags = textColor ? textColorFlags : fillColorFlags;
        std::size_t slot = 0u;
        std::size_t expected = 0u;
        for (std::size_t i = 0u; i < 3u; ++i) {
            if ((m_tableOverrideFlags & tableFlags[i]) != 0u) {
                if (expected == (textColor ? m_dxfTableRowTextColorsRead
                                           : m_dxfTableRowFillColorsRead))
                    slot = i;
                ++expected;
            }
        }
        const bool allCellsStarted = m_dxfRowsExpected >= 0
            && m_dxfColumnsExpected >= 0
            && m_dxfNextCell >= static_cast<std::size_t>(m_dxfRowsExpected)
                * static_cast<std::size_t>(m_dxfColumnsExpected);
        DRW_TableCell *cell = currentCell();
        const unsigned cellFlag = textColor ? 0x00000008u : 0x00000004u;
        const bool hasCellOverride = cell != nullptr
            && (cell->m_overrideFlags & cellFlag) != 0u
            && (m_dxfCurrentCellOverridesRead & cellFlag) == 0u;
        std::size_t& readCount = textColor ? m_dxfTableRowTextColorsRead
                                           : m_dxfTableRowFillColorsRead;
        const bool hasTableOverride = expected != 0u && readCount < expected;
        const bool tableField = m_dxfTablePropertiesStarted
            || (allCellsStarted && hasTableOverride && !hasCellOverride);
        const int color = reader->getInt32();
        if (tableField) {
            if (!hasTableOverride) {
                markIncomplete();
            } else if (color < 0 || color > 256) {
                markIncomplete();
                ++readCount;
            } else {
                DRW_DwgCmColor cmc;
                cmc.sourceVersion = reader->getSourceVersion();
                cmc.index = static_cast<std::uint16_t>(color);
                cmc.method = color == 256 ? 0xC0u
                    : color == 0 ? 0xC1u : 0xC3u;
                if (textColor)
                    m_tableRowTextColors[slot] = std::move(cmc);
                else
                    m_tableRowFillColors[slot] = std::move(cmc);
                ++readCount;
            }
        } else if (cell != nullptr) {
            if (textColor)
                cell->m_textColorRgb = color;
            else
                cell->m_fillColorRgb = color;
            if (hasCellOverride)
                m_dxfCurrentCellOverridesRead |= cellFlag;
            else if (allCellsStarted && hasTableOverride)
                markIncomplete();
        } else {
            markIncomplete();
        }
        break;
    }
    case 420: {
        const int rgb = reader->getInt32();
        (void)rgb;
        // The TABLE DXF definition names group 63/64 ACI color values but does
        // not define a row-style true-color companion. Do not pair a generic
        // entity group 420 with retained row CMC values by guesswork.
        if ((m_tableOverrideFlags & 0x000038E0u) != 0u)
            markIncomplete();
        break;
    }
    case 430: {
        const UTF8STRING colorName = reader->getUtf8String();
        (void)colorName;
        if ((m_tableOverrideFlags & 0x000038E0u) != 0u)
            markIncomplete();
        break;
    }
    case 69:
    case 65:
    case 66:
    case 68: {
        static const int codes[] = {69, 65, 66, 68};
        const auto found = std::find(std::begin(codes), std::end(codes), code);
        const std::size_t borderIndex = static_cast<std::size_t>(found - std::begin(codes));
        if (!m_dxfTablePropertiesStarted && currentCell() != nullptr)
            currentCell()->m_borders[borderIndex].m_colorRgb = reader->getInt32();
        else {
            reader->getInt32();
            markIncomplete();
        }
        break;
    }
    case 274:
    case 277:
    case 279:
    case 275:
    case 276:
    case 278: {
        static const int codes[] = {279, 275, 276, 278};
        const bool allCellsStarted = m_dxfRowsExpected >= 0
            && m_dxfColumnsExpected >= 0
            && m_dxfNextCell >= static_cast<std::size_t>(m_dxfRowsExpected)
                * static_cast<std::size_t>(m_dxfColumnsExpected);
        const std::size_t edge = static_cast<std::size_t>(code - 274);
        std::size_t expected = 0u;
        std::size_t slot = 0u;
        for (std::size_t i = edge; i < 18u; i += 6u) {
            if ((m_borderLineweightOverrideFlags & (1u << i)) != 0u) {
                if (expected == m_dxfTableBorderLineweightReads[edge])
                    slot = i;
                ++expected;
            }
        }
        const bool tableField = m_dxfTablePropertiesStarted
            || (allCellsStarted && expected != 0u
                && m_dxfTableBorderLineweightReads[edge] < expected);
        if (tableField && expected != 0u
            && m_dxfTableBorderLineweightReads[edge] < expected) {
            const int wireValue = reader->getInt32();
            if (wireValue < -32768 || wireValue > 32767
                || !isValidTableLineWeight(wireValue)) {
                markIncomplete();
                break;
            }
            m_tableBorderLineweights[slot] = static_cast<std::uint16_t>(wireValue);
            m_hasTableBorderLineweightOverrides[slot] = true;
            ++m_dxfTableBorderLineweightReads[edge];
            m_dxfTablePropertiesStarted = true;
        } else if (!m_dxfTablePropertiesStarted && currentCell() != nullptr
                   && std::find(std::begin(codes), std::end(codes), code)
                       != std::end(codes)) {
            const auto found = std::find(std::begin(codes), std::end(codes), code);
            const std::size_t borderIndex = static_cast<std::size_t>(found - std::begin(codes));
            const int value = reader->getInt32();
            currentCell()->m_borders[borderIndex].m_lineWeight = value;
            if (!isValidTableLineWeight(value))
                markIncomplete();
        } else {
            reader->getInt32();
            markIncomplete();
        }
        break;
    }
    case 284:
    case 287:
    case 289:
    case 285:
    case 286:
    case 288: {
        const bool allCellsStarted = m_dxfRowsExpected >= 0
            && m_dxfColumnsExpected >= 0
            && m_dxfNextCell >= static_cast<std::size_t>(m_dxfRowsExpected)
                * static_cast<std::size_t>(m_dxfColumnsExpected);
        const std::size_t edge = static_cast<std::size_t>(code - 284);
        std::size_t expected = 0u;
        std::size_t slot = 0u;
        for (std::size_t i = edge; i < 18u; i += 6u) {
            if ((m_borderVisibilityOverrideFlags & (1u << i)) != 0u) {
                if (expected == m_dxfTableBorderVisibilityReads[edge])
                    slot = i;
                ++expected;
            }
        }
        const bool tableField = m_dxfTablePropertiesStarted
            || (allCellsStarted && expected != 0u
                && m_dxfTableBorderVisibilityReads[edge] < expected);
        if (tableField && expected != 0u
            && m_dxfTableBorderVisibilityReads[edge] < expected) {
            bool visible = false;
            if (!readDxfBool(reader, visible))
                return false;
            m_tableBorderVisibilities[slot] = visible ? 0 : 1;
            m_hasTableBorderVisibilityOverrides[slot] = true;
            ++m_dxfTableBorderVisibilityReads[edge];
            m_dxfTablePropertiesStarted = true;
        } else if (!m_dxfTablePropertiesStarted && currentCell() != nullptr
                   && (code == 289 || code == 285 || code == 286 || code == 288)) {
            static const int codes[] = {289, 285, 286, 288};
            const auto found = std::find(std::begin(codes), std::end(codes), code);
            const std::size_t borderIndex = static_cast<std::size_t>(found - std::begin(codes));
            DRW_TableCell *cell = currentCell();
            bool value = false;
            if (!readDxfBool(reader, value))
                return false;
            cell->m_borders[borderIndex].m_visible = value;
            cell->m_borders[borderIndex].m_hasDxfVisibility = true;
        } else {
            bool ignored = false;
            if (!readDxfBool(reader, ignored))
                return false;
            markIncomplete();
        }
        break;
    }
    case 283: {
        constexpr std::uint32_t fillNoneFlags[] = {
            0x00000100u, 0x00000200u, 0x00000400u
        };
        std::size_t slot = 0u;
        std::size_t expected = 0u;
        for (std::size_t i = 0u; i < 3u; ++i) {
            if ((m_tableOverrideFlags & fillNoneFlags[i]) != 0u) {
                if (expected == m_dxfTableRowFillNoneRead)
                    slot = i;
                ++expected;
            }
        }
        const bool allCellsStarted = m_dxfRowsExpected >= 0
            && m_dxfColumnsExpected >= 0
            && m_dxfNextCell >= static_cast<std::size_t>(m_dxfRowsExpected)
                * static_cast<std::size_t>(m_dxfColumnsExpected);
        DRW_TableCell *cell = currentCell();
        constexpr unsigned cellFlag = 0x00000002u;
        const bool hasCellOverride = cell != nullptr
            && (cell->m_overrideFlags & cellFlag) != 0u
            && (m_dxfCurrentCellOverridesRead & cellFlag) == 0u;
        const bool hasTableOverride = expected != 0u
            && m_dxfTableRowFillNoneRead < expected;
        const bool tableField = m_dxfTablePropertiesStarted
            || (allCellsStarted && hasTableOverride && !hasCellOverride);
        bool value = false;
        if (!readDxfBool(reader, value))
            return false;
        if (tableField) {
            if (!hasTableOverride) {
                markIncomplete();
            } else {
                m_tableRowFillNone[slot] = !value;
                ++m_dxfTableRowFillNoneRead;
            }
        } else if (cell != nullptr) {
            cell->m_backgroundEnabled = value;
            if (hasCellOverride)
                m_dxfCurrentCellOverridesRead |= cellFlag;
            else if (allCellsStarted && hasTableOverride)
                markIncomplete();
        } else {
            markIncomplete();
        }
        break;
    }
    case 70:
        m_dxfTablePropertiesStarted = true;
        m_flowDirection = reader->getInt32();
        break;
    case 40:
        m_horizontalCellMargin = reader->getDouble();
        break;
    case 41:
        m_verticalCellMargin = reader->getDouble();
        break;
    case 97:
    case 98:
    case 4:
        if (code == 97 || code == 98)
            reader->getInt32();
        else
            reader->getUtf8String();
        markIncomplete();
        break;
    case 304:
        if(!m_dxfInCellValue||reader->getStringView()!="ACVALUE_END")markIncomplete();
        m_dxfInCellValue = false;
        break;
    default:
        return DRW_Entity::parseCode(code, reader);
    }

    return true;
}

void DRW_Table::finalizeDxfParse() noexcept {
    if (m_dxfMergeFinalized)
        return;
    m_dxfMergeFinalized = true;
    if (m_dxfCurrentCell >= 0) {
        if (m_dxfMergeCurrentFields != 7u)
            m_dxfMergeFieldsInvalid = true;
        ++m_dxfMergeCheckedCells;
    }
    constexpr std::uint32_t rowAlignmentFlags = 0x0001C000u;
    std::size_t expectedRowAlignmentOverrides = 0u;
    for (std::uint32_t bit = 0x00004000u; bit <= 0x00010000u; bit <<= 1u) {
        if ((m_tableOverrideFlags & bit) != 0u)
            ++expectedRowAlignmentOverrides;
    }
    if ((m_tableOverrideFlags & rowAlignmentFlags) != 0u
        && m_dxfTableAlignmentOverridesRead != expectedRowAlignmentOverrides) {
        m_dxfUnsupportedData = true;
        m_semanticContentComplete = false;
    }
    constexpr std::array<std::uint32_t, 3> rowTextStyleFlags{{
        0x00020000u, 0x00040000u, 0x00080000u
    }};
    std::size_t expectedRowTextStyles = 0u;
    for (const std::uint32_t bit : rowTextStyleFlags)
        if ((m_tableOverrideFlags & bit) != 0u)
            ++expectedRowTextStyles;
    if (m_dxfTableRowTextStylesRead != expectedRowTextStyles) {
        m_dxfUnsupportedData = true;
        m_semanticContentComplete = false;
    }
    constexpr std::array<std::uint32_t, 3> rowTextHeightFlags{{
        0x00100000u, 0x00200000u, 0x00400000u
    }};
    std::size_t expectedRowTextHeights = 0u;
    for (const std::uint32_t bit : rowTextHeightFlags)
        if ((m_tableOverrideFlags & bit) != 0u)
            ++expectedRowTextHeights;
    if (m_dxfTableRowTextHeightsRead != expectedRowTextHeights) {
        m_dxfUnsupportedData = true;
        m_semanticContentComplete = false;
    }
    const auto countSelected = [this](
            const std::array<std::uint32_t, 3>& flags) {
        std::size_t count = 0u;
        for (const std::uint32_t bit : flags)
            if ((m_tableOverrideFlags & bit) != 0u)
                ++count;
        return count;
    };
    const std::array<std::uint32_t, 3> tableTextColorFlags{{
        0x00000020u, 0x00000040u, 0x00000080u
    }};
    const std::array<std::uint32_t, 3> tableFillNoneFlags{{
        0x00000100u, 0x00000200u, 0x00000400u
    }};
    const std::array<std::uint32_t, 3> tableFillColorFlags{{
        0x00000800u, 0x00001000u, 0x00002000u
    }};
    const std::size_t expectedTextColors = countSelected(tableTextColorFlags);
    const std::size_t expectedFillNone = countSelected(tableFillNoneFlags);
    const std::size_t expectedFillColors = countSelected(tableFillColorFlags);
    if (m_dxfTableRowTextColorsRead != expectedTextColors
        || m_dxfTableRowFillNoneRead != expectedFillNone
        || m_dxfTableRowFillColorsRead != expectedFillColors) {
        m_dxfUnsupportedData = true;
        m_semanticContentComplete = false;
    }
    if ((m_borderLineweightOverrideFlags & ~0x0003FFFFu) != 0u
        || (m_borderVisibilityOverrideFlags & ~0x0003FFFFu) != 0u) {
        m_dxfUnsupportedData = true;
        m_semanticContentComplete = false;
    }
    for (std::size_t edge = 0u; edge < 6u; ++edge) {
        std::size_t expectedLineweights = 0u;
        std::size_t expectedVisibilities = 0u;
        for (std::size_t slot = edge; slot < 18u; slot += 6u) {
            if ((m_borderLineweightOverrideFlags & (1u << slot)) != 0u)
                ++expectedLineweights;
            if ((m_borderVisibilityOverrideFlags & (1u << slot)) != 0u)
                ++expectedVisibilities;
        }
        if (m_dxfTableBorderLineweightReads[edge] != expectedLineweights
            || m_dxfTableBorderVisibilityReads[edge] != expectedVisibilities) {
            m_dxfUnsupportedData = true;
            m_semanticContentComplete = false;
        }
    }
    if (!m_hasSemanticContent)
        return;
    if (m_dxfUnsupportedData || m_dxfInCellValue || m_dxfRowsExpected < 0
        || m_dxfColumnsExpected < 0
        || m_content.m_rows.size() != static_cast<std::size_t>(m_dxfRowsExpected)
        || m_content.m_columns.size() != static_cast<std::size_t>(m_dxfColumnsExpected)
        || m_dxfRowHeightsRead != m_content.m_rows.size()
        || m_dxfColumnWidthsRead != m_content.m_columns.size()
        || m_dxfNextCell
            != m_content.m_rows.size() * m_content.m_columns.size()
        || (m_dxfAttributesExpected >= 0
            && m_dxfAttributesRead != m_dxfAttributesExpected)) {
        m_semanticContentComplete = false;
    }
    for (const DRW_TableRow& row : m_content.m_rows) {
        for (const DRW_TableCell& cell : row.m_cells) {
            if ((cell.m_type != 1 && cell.m_type != 2)
                || cell.m_contents.empty()
                || (cell.m_type == 2 && cell.m_blockHandle == 0)
                || (cell.m_isMerged
                    && (cell.m_mergedWidth <= 0 || cell.m_mergedHeight <= 0))) {
                m_semanticContentComplete = false;
            }
        }
    }

    // AC1018 also has an observed spelling where the top-left anchor has
    // 173=0 and the other cells have 173=1 with unit spans. Classify only a
    // complete grid with explicit, unique descriptors; the established
    // 173=1 spanning-anchor spelling remains a separate compatibility path.
    bool inferredAnchor = false;
    bool anyExplicitAnchor = false;
    std::size_t inferredAnchorCount = 0u;
    std::size_t explicitAnchorCount = 0u;
    for (const DRW_TableRow& row : m_content.m_rows) {
        for (const DRW_TableCell& cell : row.m_cells) {
            if (!cell.m_isMerged && (cell.m_mergedWidth > 1 || cell.m_mergedHeight > 1)) {
                inferredAnchor = true;
                ++inferredAnchorCount;
            }
            if (cell.m_isMerged) {
                anyExplicitAnchor = true;
                ++explicitAnchorCount;
            }
        }
    }
    const bool legacy = m_dxfMergeSourceKnown
        && m_dxfMergeSourceVersion == DRW::AC1018;
    if (!legacy && !inferredAnchor)
        return;

    const auto failMerge = [this]() noexcept {
        m_content.m_mergedRanges.clear();
        m_dxfUnsupportedData = true;
        m_semanticContentComplete = false;
    };
    if (inferredAnchor && (!legacy || m_dxfMergeFieldsInvalid
                           || m_dxfMergeCheckedCells != m_dxfNextCell)) {
        failMerge();
        return;
    }
    if (!inferredAnchor && !anyExplicitAnchor)
        return;

    const std::size_t rows = m_content.m_rows.size();
    const std::size_t columns = m_content.m_columns.size();
    if (rows == 0u || columns == 0u || rows > kMaxTableRows
        || columns > kMaxTableColumns || rows > kMaxTableCells / columns
        || (inferredAnchor && (m_dxfRowsExpected < 0 || m_dxfColumnsExpected < 0
            || m_dxfNextCell != rows * columns))) {
        failMerge();
        return;
    }
    for (const DRW_TableRow& row : m_content.m_rows) {
        if (row.m_cells.size() != columns) {
            failMerge();
            return;
        }
    }
    const std::size_t anchorCount = inferredAnchor
        ? inferredAnchorCount : explicitAnchorCount;
    if (anchorCount > kMaxTableItems) {
        failMerge();
        return;
    }

    try {
        const std::size_t cells = rows * columns;
        // These are bounded by kMaxTableCells and kMaxTableItems. Each cell
        // is occupied once; a collision terminates the pass immediately.
        std::vector<std::uint8_t> occupancy(cells, 0u);
        std::vector<DRW_TableMergedRange> ranges;
        ranges.reserve(anchorCount);
        for (std::size_t row = 0u; row < rows; ++row) {
            for (std::size_t column = 0u; column < columns; ++column) {
                const DRW_TableCell& cell = m_content.m_rows[row].m_cells[column];
                const bool anchor = inferredAnchor
                    ? (!cell.m_isMerged && (cell.m_mergedWidth > 1 || cell.m_mergedHeight > 1))
                    : cell.m_isMerged;
                if (!anchor)
                    continue;
                if (cell.m_mergedWidth <= 0 || cell.m_mergedHeight <= 0
                    || static_cast<std::size_t>(cell.m_mergedWidth) > columns - column
                    || static_cast<std::size_t>(cell.m_mergedHeight) > rows - row
                    || ranges.size() >= kMaxTableItems) {
                    failMerge();
                    return;
                }
                const std::size_t right = column + static_cast<std::size_t>(cell.m_mergedWidth) - 1u;
                const std::size_t bottom = row + static_cast<std::size_t>(cell.m_mergedHeight) - 1u;
                for (std::size_t r = row; r <= bottom; ++r) {
                    for (std::size_t c = column; c <= right; ++c) {
                        const std::size_t index = r * columns + c;
                        const bool isAnchor = r == row && c == column;
                        const DRW_TableCell& member = m_content.m_rows[r].m_cells[c];
                        if (occupancy[index] != 0u
                            || (inferredAnchor && !isAnchor
                                && (!member.m_isMerged || member.m_mergedWidth != 1
                                    || member.m_mergedHeight != 1))) {
                            failMerge();
                            return;
                        }
                        occupancy[index] = isAnchor ? 1u : 2u;
                    }
                }
                DRW_TableMergedRange range;
                range.m_topRow = static_cast<int>(row);
                range.m_leftColumn = static_cast<int>(column);
                range.m_bottomRow = static_cast<int>(bottom);
                range.m_rightColumn = static_cast<int>(right);
                ranges.push_back(range);
            }
        }
        if (inferredAnchor) {
            for (std::size_t row = 0u; row < rows; ++row) {
                for (std::size_t column = 0u; column < columns; ++column) {
                    const DRW_TableCell& cell = m_content.m_rows[row].m_cells[column];
                    const std::uint8_t role = occupancy[row * columns + column];
                    if ((cell.m_isMerged && role != 2u)
                        || (!cell.m_isMerged && role == 0u
                            && (cell.m_mergedWidth != 1 || cell.m_mergedHeight != 1))) {
                        failMerge();
                        return;
                    }
                }
            }
        }
        m_content.m_mergedRanges.swap(ranges);
    } catch (...) {
        failMerge();
    }
}
