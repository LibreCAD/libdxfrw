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

#include "drw_entities_preamble.h"
#include "intern/dxftable.h"
#line 53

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

bool DRW_Table::releaseDxfCellTextOwners(std::vector<DRW_TableCell>& cells,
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
}

bool DRW_Table::clearDxfPartialCells() {
    if (m_dxfNextCell == 0u)
        return true;
    m_dxfUnsupportedData = true;
    m_semanticContentComplete = false;
    for (DRW_TableRow& row : m_content.m_rows) {
        if (!releaseDxfCellTextOwners(row.m_cells, 0u))
            return false;
        row.m_cells.clear();
    }
    m_dxfNextCell = 0u;
    m_dxfCurrentCell = -1;
    return true;
}

bool DRW_Table::ensureDxfGrid() {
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

    // Retain dimensions encountered before the corresponding axis count.
    const auto resizeAxis = [this](auto& axis, bool known, std::uint32_t count,
                                   std::size_t read) {
        if (!known || axis.size() == count)
            return true;
        if (read > count) {
            m_dxfUnsupportedData = true;
            m_semanticContentComplete = false;
        }
        return clearDxfPartialCells()
            && DRW::reserve(axis, static_cast<int>(count))
            && DRW::resize(axis, static_cast<int>(count));
    };
    if (!resizeAxis(m_content.m_rows, rowsKnown, rows, m_dxfRowHeightsRead)
        || !resizeAxis(m_content.m_columns, columnsKnown, columns, m_dxfColumnWidthsRead))
        return false;

    if (!rowsKnown || !columnsKnown)
        return true;

    for (DRW_TableRow& row : m_content.m_rows) {
        if (row.m_cells.size() > columns
            && !releaseDxfCellTextOwners(row.m_cells, columns))
            return false;
        if (!DRW::reserve(row.m_cells, static_cast<int>(columns))
            || !DRW::resize(row.m_cells, static_cast<int>(columns)))
            return false;
    }

    if (!m_hasSemanticContent)
        m_semanticContentComplete = !m_dxfUnsupportedData;
    m_hasSemanticContent = true;
    return true;
}

DRW_TableCell* DRW_Table::currentDxfCell() {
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
}

void DRW_Table::markDxfIncomplete() {
    m_dxfUnsupportedData = true;
    if (m_hasSemanticContent)
        m_semanticContentComplete = false;
}

void DRW_Table::syncDxfMergedRange() {
    // The selected AC1018 producer uses a grid-level anchor/covered
    // spelling. Defer its ranges until all cell descriptors are known.
    if (m_dxfMergeSourceKnown && m_dxfMergeSourceVersion == DRW::AC1018)
        return;
    DRW_TableCell *cell = currentDxfCell();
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
        markDxfIncomplete();
        return;
    }
    for (const DRW_TableMergedRange& other : m_content.m_mergedRanges) {
        if (other.m_topRow == row && other.m_leftColumn == column)
            continue;
        if (row <= other.m_bottomRow && bottom >= other.m_topRow
            && column <= other.m_rightColumn && right >= other.m_leftColumn) {
            markDxfIncomplete();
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
            markDxfIncomplete();
            return;
        }
        m_content.m_mergedRanges.push_back(range);
    } else {
        *existing = range;
    }
}

bool DRW_Table::allDxfCellsStarted() const noexcept {
    return m_dxfRowsExpected >= 0 && m_dxfColumnsExpected >= 0
        && m_dxfNextCell >= static_cast<std::size_t>(m_dxfRowsExpected)
            * static_cast<std::size_t>(m_dxfColumnsExpected);
}

namespace {

// Title, header and data consume the selected bits in that order. Border
// overrides interleave six edges per row, each with its own read cursor.
constexpr unsigned rowTextColor = 0x000020u;
constexpr unsigned rowFillNone = 0x000100u;
constexpr unsigned rowFillColor = 0x000800u;
constexpr unsigned rowAlignment = 0x004000u;
constexpr unsigned rowStyle = 0x020000u;
constexpr unsigned rowHeight = 0x100000u;

struct TableSlots {
    std::size_t expected = 0;
    std::size_t slot = 0;

    TableSlots(std::uint32_t flags, std::size_t read, unsigned firstBit,
               std::size_t start = 0, std::size_t stride = 1) {
        for (std::size_t row = 0; row < 3; ++row) {
            if (flags & (firstBit << (row * stride))) {
                if (expected == read)
                    slot = start + row * stride;
                ++expected;
            }
        }
    }
};

TableSlots borderSlots(std::uint32_t flags, std::size_t read, std::size_t edge) {
    return TableSlots(flags, read, 1u << edge, edge, 6);
}

} // namespace

template<class Retained>
struct dxfTable::Decoder::Fields {
    DRW_Table& t;
    const std::unique_ptr<dxfReader>& reader;

    bool incomplete() const {
        t.markDxfIncomplete();
        return true;
    }

    DRW_TableCellContent* content(int type = 1) const {
        auto* cell = t.currentDxfCell();
        if (!cell)
            return nullptr;
        auto& items = cell->m_contents;
        if (items.empty() || items.back().m_type != type) {
            DRW_TableCellContent next;
            next.m_type = type;
            items.push_back(next);
        }
        return &items.back();
    }

    bool appendText(UTF8STRING text) const {
        auto* item = content();
        if (!item || item->m_text.size() > kMaxTableStringBytes
            || text.size() > kMaxTableStringBytes - item->m_text.size())
            return false;
        // Later chunks replace the same retained typed node. Publish the
        // display text and variant together after charging both copies.
        auto& current = item->m_value;
        if (current.m_value.type() == DRW_Variant::INVALID && !reader->chargeTypedVariantNode())
            return false;
        UTF8STRING combined;
        if (item->m_text.empty())
            combined = std::move(text);
        else {
            combined = item->m_text;
            combined += text;
        }
        if (combined.size() > (std::numeric_limits<std::size_t>::max)() / 2u)
            return false;
        DRW_Variant value = current.m_value;
        value.addString(1, combined);
        if (!t.replaceDxfRetainedStringBytes(reader, Retained::bytes(*item), combined.size() * 2u))
            return false;
        item->m_text = std::move(combined);
        current.m_value = std::move(value);
        if (!t.m_dxfInCellValue || !(t.m_dxfValueFields & DRW_Table::ValueType))
            current.m_dataType = 4;
        else if (current.m_dataType != 4) {
            t.m_dxfUnsupportedData = true;
            t.m_semanticContentComplete = false;
        }
        if (t.m_dxfInCellValue)
            t.m_dxfValueFields |= DRW_Table::ValuePayload;
        return true;
    }

    bool value(int code) const {
        switch (code) {
        case 301:
            t.m_dxfInCellValue = reader->getStringView() == "CELL_VALUE";
            t.m_dxfStructuredCellValue = false;
            t.m_dxfValueFields = 0u;
            if (t.m_dxfInCellValue) {
                auto* cell = t.currentDxfCell();
                if (!cell) {
                    t.m_dxfInCellValue = false;
                    return incomplete();
                }
                // Group 93 starts structured values. Keep FIELD/block
                // preludes until a text slot is actually needed.
                if (cell->m_contents.empty())
                    content();
            }
            return true;
        case 304:
            if (!t.m_dxfInCellValue || reader->getStringView() != "ACVALUE_END")
                t.markDxfIncomplete();
            t.m_dxfInCellValue = false;
            return true;
        case 90:
            if (!t.m_dxfInCellValue) {
                t.m_valueFlag = reader->getInt32();
                return true;
            }
            if (t.m_dxfValueFields & DRW_Table::ValueType)
                t.markDxfIncomplete();
            t.m_dxfValueFields |= DRW_Table::ValueType;
            if (auto* item = content())
                item->m_value.m_dataType = reader->getInt32();
            return true;
        default: {
            auto text = reader->getUtf8String();
            return code == 1 || code == 2 || t.m_dxfInCellValue
                ? appendText(std::move(text)) : incomplete();
        }
        }
    }

    template<class Axis>
    bool extent(std::vector<Axis>& axis, double Axis::*member, std::size_t& read,
                int expected, std::size_t maximum) const {
        if (!t.ensureDxfGrid())
            return false;
        const double size = reader->getDouble();
        if (read >= axis.size()) {
            if (expected >= 0 || axis.size() >= maximum)
                return incomplete();
            if (axis.size() == axis.capacity()) {
                const auto target = std::min(maximum, std::max<std::size_t>(1u, axis.size() * 2u));
                if (!DRW::reserve(axis, static_cast<int>(target)))
                    return false;
            }
            axis.emplace_back();
            axis.back().*member = size;
        } else {
            axis[read].*member = size;
        }
        ++read;
        return (std::isfinite(size) && size > 0.0) || incomplete();
    }

    bool flags(int code) const {
        int value = 0;
        if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
            return false;
        if (code == 91 || code == 92) {
            const bool row = code == 91;
            int& count = row ? t.m_dxfRowsExpected : t.m_dxfColumnsExpected;
            if (count < 0 && !t.m_dxfInCellValue) {
                if (value > static_cast<int>(row ? kMaxTableRows : kMaxTableColumns))
                    return false;
                count = value;
                return t.ensureDxfGrid();
            }
            auto* cell = t.currentDxfCell();
            if (!cell)
                return incomplete();
            if (row) cell->m_overrideFlags = static_cast<std::uint32_t>(value);
            else cell->m_flags = value;
        } else if (code == 93) {
            // The CELL_VALUE form of 93 was routed to parseDxfCellValue.
            t.m_tableOverrideFlags = static_cast<std::uint32_t>(value);
        } else if (code == 94) {
            if (t.m_dxfInCellValue) {
                auto* item = content();
                if (!item)
                    return incomplete();
                item->m_value.m_unitType = value;
            } else {
                // The row border-color mask is retained for diagnostics.
                // No lossless typed mapping exists for its selected values.
                t.m_borderColorOverrideFlags = static_cast<std::uint32_t>(value);
                if (value != 0)
                    return incomplete();
            }
        } else if (code == 95) {
            t.m_borderLineweightOverrideFlags = static_cast<std::uint32_t>(value);
        } else {
            t.m_borderVisibilityOverrideFlags = static_cast<std::uint32_t>(value);
        }
        return true;
    }

    bool startCell() const {
        t.m_dxfStructuredCellValue = false;
        t.m_dxfValueFields = 0u;
        t.m_dxfCurrentCellAlignmentRead = false;
        t.m_dxfCurrentCellTextStyleRead = false;
        t.m_dxfCurrentCellTextHeightRead = false;
        t.m_dxfCurrentCellOverridesRead = 0u;
        if (t.m_dxfCurrentCell >= 0) {
            if (t.m_dxfMergeCurrentFields != 7u)
                t.m_dxfMergeFieldsInvalid = true;
            ++t.m_dxfMergeCheckedCells;
        }
        t.m_dxfMergeCurrentFields = 0u;
        if (t.m_dxfNextCell == 0u) {
            t.m_dxfMergeSourceKnown = reader->hasSourceVersion();
            t.m_dxfMergeSourceVersion = reader->getSourceVersion();
        } else if (t.m_dxfMergeSourceKnown != reader->hasSourceVersion()
                   || t.m_dxfMergeSourceVersion != reader->getSourceVersion()) {
            t.m_dxfMergeFieldsInvalid = true;
        }
        if (!t.ensureDxfGrid())
            return false;
        if (t.m_dxfNextCell < t.m_content.m_rows.size() * t.m_content.m_columns.size()) {
            t.m_dxfCurrentCell = static_cast<int>(t.m_dxfNextCell++);
            int type = 0;
            if (!readDxfIntInRange(reader, 0, 0xFFFF, type))
                return false;
            if (auto* cell = t.currentDxfCell()) {
                cell->m_type = type;
                if (type == 1)
                    content();
                else if (type != 2)
                    t.markDxfIncomplete();
            }
        } else {
            t.m_dxfCurrentCell = -1;
            if (t.m_dxfMergeSourceKnown && t.m_dxfMergeSourceVersion == DRW::AC1018) {
                // Even a trailing excess descriptor invalidates a legacy grid.
                t.m_dxfMergeFieldsInvalid = true;
                t.markDxfIncomplete();
            }
        }
        t.m_dxfInCellValue = false;
        t.m_dxfAttributesExpected = -1;
        t.m_dxfAttributesRead = 0;
        t.m_dxfAttributesContentIndex = -1;
        return true;
    }

    bool cellField(int code) const {
        auto* cell = t.currentDxfCell();
        if (code == 144 || code == 145) {
            if (!cell)
                return incomplete();
            (code == 144 ? cell->m_blockScale : cell->m_rotation) = reader->getDouble();
            return true;
        }

        int value = 0;
        int minimum = 0;
        int maximum = std::numeric_limits<int>::max();
        switch (code) {
        case 173: case 174: maximum = 1; break;
        case 175: case 176: maximum = static_cast<int>(kMaxTableColumns); break;
        case 177:
            // Binary DXF sign-extends the same 16-bit pattern that ASCII
            // writers may spell as an unsigned value.
            minimum = std::numeric_limits<std::int16_t>::min();
            maximum = std::numeric_limits<std::uint16_t>::max();
            break;
        case 178: maximum = 0xFF; break;
        }
        if (!readDxfIntInRange(reader, minimum, maximum, value))
            return false;
        if (!cell)
            return incomplete();
        switch (code) {
        case 172: cell->m_edgeFlags = value; break;
        case 174: cell->m_autoFit = value != 0; break;
        case 177: cell->m_overrideFlags = static_cast<std::uint16_t>(value); break;
        case 178: cell->m_virtualEdgeFlags = value; break;
        default: {
            const unsigned bit = code == 173 ? 1u : code == 175 ? 2u : 4u;
            if (t.m_dxfMergeCurrentFields & bit)
                t.m_dxfMergeFieldsInvalid = true;
            t.m_dxfMergeCurrentFields |= bit;
            if (code == 173) cell->m_isMerged = value != 0;
            else if (code == 175) cell->m_mergedWidth = value;
            else cell->m_mergedHeight = value;
            t.syncDxfMergedRange();
        }
        }
        return true;
    }

    bool reference(int code) const {
        auto* cell = t.currentDxfCell();
        if (!cell) {
            reader->getHandleString();
            return incomplete();
        }
        if (code == 340) {
            cell->m_blockHandle = reader->getHandleString();
            cell->m_type = 2;
            content(4)->m_handle = cell->m_blockHandle;
            return true;
        }
        auto* item = content();
        item->m_type = 2;
        item->m_handle = reader->getHandleString();
        if (!t.m_dxfStructuredCellValue)
            item->m_value.m_handle = item->m_handle;
        if (t.m_content.m_fieldHandles.size() >= kMaxTableItems)
            return false;
        t.m_content.m_fieldHandles.push_back(item->m_handle);
        return true;
    }

    bool attribute(int code) const {
        auto* cell = t.currentDxfCell();
        if (code == 300) {
            auto text = reader->getUtf8String();
            if (!cell || cell->m_attributes.empty())
                return incomplete();
            auto& attr = cell->m_attributes.back();
            return t.replaceDxfRetainedStringField(reader, Retained::bytes(attr), attr.m_text, std::move(text));
        }
        if (code == 179) {
            int count = 0;
            if (!readDxfIntInRange(reader, 0, static_cast<int>(kMaxTableCellAttributes), count))
                return false;
            if (!cell)
                return incomplete();
            if (cell->m_contents.empty()) {
                t.m_dxfAttributesContentIndex = -1;
                t.markDxfIncomplete();
            } else {
                t.m_dxfAttributesContentIndex = static_cast<int>(cell->m_contents.size() - 1u);
            }
            auto& attrs = cell->m_attributes;
            if (attrs.size() > kMaxTableCellAttributes - static_cast<std::size_t>(count)
                || !DRW::reserve(attrs, static_cast<int>(attrs.size()) + count))
                return false;
            t.m_dxfAttributesExpected = count;
            t.m_dxfAttributesRead = 0;
            return true;
        }
        if (!cell || (t.m_dxfAttributesExpected >= 0 && t.m_dxfAttributesRead >= t.m_dxfAttributesExpected)) {
            reader->getHandleString();
            return incomplete();
        }
        if (cell->m_attributes.size() >= kMaxTableCellAttributes)
            return false;
        DRW_TableCellAttribute attr;
        attr.m_attdefHandle = reader->getHandleString();
        attr.m_index = t.m_dxfAttributesRead++;
        if (t.m_dxfAttributesContentIndex < 0) {
            t.markDxfIncomplete();
            attr.m_contentIndex = std::numeric_limits<std::uint32_t>::max();
        } else {
            attr.m_contentIndex = static_cast<std::uint32_t>(t.m_dxfAttributesContentIndex);
        }
        cell->m_attributes.push_back(attr);
        return true;
    }

    bool textFormat(bool style) const {
        auto& read = style ? t.m_dxfTableRowTextStylesRead : t.m_dxfTableRowTextHeightsRead;
        auto& seen = style ? t.m_dxfCurrentCellTextStyleRead : t.m_dxfCurrentCellTextHeightRead;
        const TableSlots rows(t.m_tableOverrideFlags, read, style ? rowStyle : rowHeight);
        auto* cell = t.currentDxfCell();
        const bool selected = cell && (cell->m_overrideFlags & (style ? 0x10u : 0x20u)) && !seen;
        // Once a row style/height sequence begins, excess entries still
        // belong to that sequence and cannot overwrite the final cell.
        const bool tableField = rows.expected && (t.m_dxfTablePropertiesStarted
            || (t.allDxfCellsStarted() && !selected) || read != 0u);
        if (style) {
            auto name = reader->getUtf8String();
            if (tableField) {
                if (read++ >= rows.expected || name.empty() || name.size() > 255u)
                    return incomplete();
                t.m_tableRowTextStyleNames[rows.slot] = std::move(name);
            } else {
                if (!cell || t.m_dxfTablePropertiesStarted)
                    return incomplete();
                if (!t.replaceDxfRetainedStringField(reader, Retained::bytes(*cell),
                                                     cell->m_textStyleName, std::move(name)))
                    return false;
                seen = true;
            }
        } else {
            const double height = reader->getDouble();
            if (tableField) {
                if (read++ >= rows.expected || !std::isfinite(height))
                    return incomplete();
                t.m_tableRowHeightOverrides[rows.slot] = height;
            } else {
                if (!cell || t.m_dxfTablePropertiesStarted)
                    return incomplete();
                cell->m_textHeight = height;
                seen = true;
            }
        }
        return true;
    }

    bool appearance(int code, unsigned cellFlag, unsigned rowBit, std::size_t& read) const {
        const TableSlots rows(t.m_tableOverrideFlags, read, rowBit);
        auto* cell = t.currentDxfCell();
        const bool seen = code == 170 ? t.m_dxfCurrentCellAlignmentRead
                                      : (t.m_dxfCurrentCellOverridesRead & cellFlag) != 0u;
        const bool selected = cell && (cell->m_overrideFlags & cellFlag) && !seen;
        const bool allCells = t.allDxfCellsStarted();
        const int value = reader->getInt32();
        if (code == 283 && value != 0 && value != 1)
            return false;
        if (t.m_dxfTablePropertiesStarted || (allCells && read < rows.expected && !selected)) {
            if (read >= rows.expected)
                return incomplete();
            ++read;
            if (code == 170) {
                // Invalid alignment still consumes the selected row.
                if (value < 1 || value > 9)
                    return incomplete();
                t.m_tableRowAlignmentOverrides[rows.slot] = value;
            } else if (code == 283) {
                t.m_tableRowFillNone[rows.slot] = value == 0;
            } else {
                if (value < 0 || value > 256)
                    return incomplete();
                DRW_DwgCmColor color;
                color.sourceVersion = reader->getSourceVersion();
                color.index = static_cast<std::uint16_t>(value);
                color.method = value == 256 ? 0xC0u : value == 0 ? 0xC1u : 0xC3u;
                auto& colors = code == 64 ? t.m_tableRowTextColors : t.m_tableRowFillColors;
                colors[rows.slot] = std::move(color);
            }
        } else if (!cell) {
            return incomplete();
        } else if (code == 170) {
            cell->m_textAlignment = value;
            if (selected)
                t.m_dxfCurrentCellAlignmentRead = true;
            else if (allCells && rows.expected != 0u)
                return incomplete();
        } else {
            if (code == 283) cell->m_backgroundEnabled = value != 0;
            else if (code == 64) cell->m_textColorRgb = value;
            else cell->m_fillColorRgb = value;
            if (selected)
                t.m_dxfCurrentCellOverridesRead |= cellFlag;
        }
        return true;
    }

    bool border(int code) const {
        const bool visibility = code >= 284;
        const bool weight = code >= 274 && !visibility;
        const int value = reader->getInt32();
        if (visibility && value != 0 && value != 1)
            return false;
        if (visibility || weight) {
            const auto edge = static_cast<std::size_t>(code - (visibility ? 284 : 274));
            auto& read = visibility ? t.m_dxfTableBorderVisibilityReads[edge]
                                    : t.m_dxfTableBorderLineweightReads[edge];
            const auto flags = visibility ? t.m_borderVisibilityOverrideFlags : t.m_borderLineweightOverrideFlags;
            const auto rows = borderSlots(flags, read, edge);
            if (read < rows.expected && (t.m_dxfTablePropertiesStarted || t.allDxfCellsStarted())) {
                if (visibility) {
                    t.m_tableBorderVisibilities[rows.slot] = value == 0 ? 1 : 0;
                    t.m_hasTableBorderVisibilityOverrides[rows.slot] = true;
                } else {
                    if (value < -32768 || value > 32767 || !isValidTableLineWeight(value))
                        return incomplete();
                    t.m_tableBorderLineweights[rows.slot] = static_cast<std::uint16_t>(value);
                    t.m_hasTableBorderLineweightOverrides[rows.slot] = true;
                }
                ++read;
                t.m_dxfTablePropertiesStarted = true;
                return true;
            }
        }

        // Cell edges have the same order for ACI (69,65,66,68), lineweight
        // (279,275,276,278) and visibility (289,285,286,288).
        auto* cell = t.currentDxfCell();
        if (!cell || t.m_dxfTablePropertiesStarted)
            return incomplete();
        constexpr int digits[] = {9, 5, 6, 8};
        const auto found = std::find(std::begin(digits), std::end(digits), code % 10);
        if (found == std::end(digits))
            return incomplete();
        auto& border = cell->m_borders[static_cast<std::size_t>(found - digits)];
        if (visibility) {
            border.m_visible = value != 0;
            border.m_hasDxfVisibility = true;
        } else if (weight) {
            border.m_lineWeight = value;
            if (!isValidTableLineWeight(value))
                return incomplete();
        } else {
            border.m_colorRgb = value;
        }
        return true;
    }
};

bool DRW_Table::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    if (code == 100) {
        if (m_dxfInCellValue) {
            markDxfIncomplete();
            return true;
        }
        const auto subclass = reader->getStringView();
        if (subclass == "AcDbBlockReference")
            m_dxfSubclass = DxfSubclass::BlockReference;
        else if (subclass == "AcDbTable")
            m_dxfSubclass = DxfSubclass::Table;
        else if (subclass == "AcDbEntity")
            m_dxfSubclass = DxfSubclass::Entity;
        return true;
    }
    if (m_dxfSubclass != DxfSubclass::Table)
        return DRW_Insert::parseCode(code, reader);

    if (m_dxfInCellValue && (code == 102 || code >= 1000)) {
        markDxfIncomplete();
        return DRW_Entity::parseCode(code, reader);
    }
    if (m_dxfInCellValue && (code == 171 || code == 301)) {
        markDxfIncomplete();
        m_dxfInCellValue = false;
    }
    if (m_dxfInCellValue && (m_dxfStructuredCellValue || code == 93))
        return parseDxfCellValue(code, reader);
    const bool text = code == 1 || code == 2 || code == 302 || code == 303;
    if ((m_dxfStructuredCellValue && !m_dxfInCellValue && text)
        || (m_dxfInCellValue && (code == 11 || code == 21 || code == 31
                                 || code == 140 || code == 310 || code == 330))) {
        markDxfIncomplete();
        return true;
    }
    if (m_dxfAttributesExpected >= 0 && m_dxfAttributesRead != m_dxfAttributesExpected
        && code != 300 && code != 331)
        markDxfIncomplete();

    // Only DRW_Table can access the byte charges on these three owners.
    struct Retained {
        static std::size_t& bytes(DRW_TableCell& cell) { return cell.m_dxfRetainedTextStyleBytes; }
        static std::size_t& bytes(DRW_TableCellContent& item) { return item.m_dxfRetainedTextBytes; }
        static std::size_t& bytes(DRW_TableCellAttribute& attr) { return attr.m_dxfRetainedTextBytes; }
    };
    const dxfTable::Decoder::Fields<Retained> field{*this, reader};
    switch (code) {
    case 342:
        m_tableStyleHandle = reader->getHandleString();
        m_content.m_tableStyleHandle = m_tableStyleHandle;
        return true;
    case 343: m_ownerBlockRecordHandle = reader->getHandleString(); return true;
    case 280:
        if (!m_dxfDataVersionRead && !m_dxfTablePropertiesStarted
            && m_dxfRowsExpected < 0 && m_dxfColumnsExpected < 0) {
            if (!readDxfIntInRange(reader, 0, 0xFFFF, m_dataVersion))
                return false;
            m_dxfDataVersionRead = true;
            return true;
        }
        m_dxfTablePropertiesStarted = true;
        return readDxfBool(reader, m_titleSuppressed);
    case 281:
        m_dxfTablePropertiesStarted = true;
        return readDxfBool(reader, m_headerSuppressed);
    case 11: m_horizontalDirection.x = reader->getDouble(); return true;
    case 21: m_horizontalDirection.y = reader->getDouble(); return true;
    case 31: m_horizontalDirection.z = reader->getDouble(); return true;
    case 40: m_horizontalCellMargin = reader->getDouble(); return true;
    case 41: m_verticalCellMargin = reader->getDouble(); return true;
    case 70:
        m_dxfTablePropertiesStarted = true;
        m_flowDirection = reader->getInt32();
        return true;
    case 91: case 92: case 93: case 94: case 95: case 96:
        return field.flags(code);
    case 141:
        return field.extent(m_content.m_rows, &DRW_TableRow::m_height,
                            m_dxfRowHeightsRead, m_dxfRowsExpected, kMaxTableRows);
    case 142:
        return field.extent(m_content.m_columns, &DRW_TableColumn::m_width,
                            m_dxfColumnWidthsRead, m_dxfColumnsExpected, kMaxTableColumns);
    case 171: return field.startCell();
    case 144: case 145: case 172: case 173: case 174: case 175: case 176: case 177: case 178:
        return field.cellField(code);
    case 1: case 2: case 90: case 301: case 302: case 303: case 304:
        return field.value(code);
    case 340: case 344: return field.reference(code);
    case 179: case 300: case 331: return field.attribute(code);
    case 7: case 140: return field.textFormat(code == 7);
    case 170: return field.appearance(code, 0x01u, rowAlignment, m_dxfTableAlignmentOverridesRead);
    case 283: return field.appearance(code, 0x02u, rowFillNone, m_dxfTableRowFillNoneRead);
    case 63: return field.appearance(code, 0x04u, rowFillColor, m_dxfTableRowFillColorsRead);
    case 64: return field.appearance(code, 0x08u, rowTextColor, m_dxfTableRowTextColorsRead);
    case 69: case 65: case 66: case 68:
    case 274: case 275: case 276: case 277: case 278: case 279:
    case 284: case 285: case 286: case 287: case 288: case 289:
        return field.border(code);
    case 420: case 430:
        // Generic entity color data cannot be attributed to a TABLE row.
        if (code == 430)
            reader->getUtf8String();
        return !(m_tableOverrideFlags & 0x000038E0u) || field.incomplete();
    case 4: case 97: case 98:
        if (code == 4)
            reader->getUtf8String();
        return field.incomplete();
    default:
        return DRW_Entity::parseCode(code, reader);
    }
}

namespace {

bool collectTableMerges(DRW_TableContent& content, bool inferredAnchor,
                        std::size_t anchorCount, std::size_t started) noexcept {
    const auto rows = content.m_rows.size();
    const auto columns = content.m_columns.size();
    if (rows == 0u || columns == 0u || rows > kMaxTableRows
        || columns > kMaxTableColumns || rows > kMaxTableCells / columns
        || (inferredAnchor && started != rows * columns) || anchorCount > kMaxTableItems)
        return false;
    for (const auto& row : content.m_rows) {
        if (row.m_cells.size() != columns)
            return false;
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
                const DRW_TableCell& cell = content.m_rows[row].m_cells[column];
                const bool anchor = inferredAnchor
                    ? (!cell.m_isMerged && (cell.m_mergedWidth > 1 || cell.m_mergedHeight > 1))
                    : cell.m_isMerged;
                if (!anchor)
                    continue;
                if (cell.m_mergedWidth <= 0 || cell.m_mergedHeight <= 0
                    || static_cast<std::size_t>(cell.m_mergedWidth) > columns - column
                    || static_cast<std::size_t>(cell.m_mergedHeight) > rows - row
                    || ranges.size() >= kMaxTableItems)
                    return false;
                const std::size_t right = column + static_cast<std::size_t>(cell.m_mergedWidth) - 1u;
                const std::size_t bottom = row + static_cast<std::size_t>(cell.m_mergedHeight) - 1u;
                for (std::size_t r = row; r <= bottom; ++r) {
                    for (std::size_t c = column; c <= right; ++c) {
                        const std::size_t index = r * columns + c;
                        const bool isAnchor = r == row && c == column;
                        const DRW_TableCell& member = content.m_rows[r].m_cells[c];
                        if (occupancy[index] != 0u
                            || (inferredAnchor && !isAnchor
                                && (!member.m_isMerged || member.m_mergedWidth != 1
                                    || member.m_mergedHeight != 1)))
                            return false;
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
                    const DRW_TableCell& cell = content.m_rows[row].m_cells[column];
                    const std::uint8_t role = occupancy[row * columns + column];
                    if ((cell.m_isMerged && role != 2u)
                        || (!cell.m_isMerged && role == 0u
                            && (cell.m_mergedWidth != 1 || cell.m_mergedHeight != 1)))
                        return false;
                }
            }
        }
        content.m_mergedRanges.swap(ranges);
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace

void DRW_Table::finalizeDxfParse() noexcept {
    if (m_dxfMergeFinalized)
        return;
    m_dxfMergeFinalized = true;
    if (m_dxfCurrentCell >= 0) {
        if (m_dxfMergeCurrentFields != 7u)
            m_dxfMergeFieldsInvalid = true;
        ++m_dxfMergeCheckedCells;
    }
    const auto expected = [this](unsigned firstBit) {
        return TableSlots(m_tableOverrideFlags, 0, firstBit).expected;
    };
    const auto alignments = expected(rowAlignment);
    if ((alignments && m_dxfTableAlignmentOverridesRead != alignments)
        || m_dxfTableRowTextStylesRead != expected(rowStyle)
        || m_dxfTableRowTextHeightsRead != expected(rowHeight)
        || m_dxfTableRowTextColorsRead != expected(rowTextColor)
        || m_dxfTableRowFillNoneRead != expected(rowFillNone)
        || m_dxfTableRowFillColorsRead != expected(rowFillColor)
        || (m_borderLineweightOverrideFlags & ~0x0003FFFFu) != 0u
        || (m_borderVisibilityOverrideFlags & ~0x0003FFFFu) != 0u) {
        m_dxfUnsupportedData = true;
        m_semanticContentComplete = false;
    }
    for (std::size_t edge = 0; edge < 6; ++edge) {
        if (m_dxfTableBorderLineweightReads[edge] != borderSlots(m_borderLineweightOverrideFlags, 0, edge).expected
            || m_dxfTableBorderVisibilityReads[edge] != borderSlots(m_borderVisibilityOverrideFlags, 0, edge).expected) {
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

    // AC1018 also has an observed spelling where the top-left anchor has
    // 173=0 and the other cells have 173=1 with unit spans. Classify only a
    // complete grid with explicit, unique descriptors; the established
    // 173=1 spanning-anchor spelling remains a separate compatibility path.
    std::size_t inferredCount = 0;
    std::size_t explicitCount = 0;
    for (const DRW_TableRow& row : m_content.m_rows) {
        for (const DRW_TableCell& cell : row.m_cells) {
            if ((cell.m_type != 1 && cell.m_type != 2)
                || cell.m_contents.empty()
                || (cell.m_type == 2 && cell.m_blockHandle == 0)
                || (cell.m_isMerged
                    && (cell.m_mergedWidth <= 0 || cell.m_mergedHeight <= 0))) {
                m_semanticContentComplete = false;
            }
            if (cell.m_isMerged)
                ++explicitCount;
            else if (cell.m_mergedWidth > 1 || cell.m_mergedHeight > 1)
                ++inferredCount;
        }
    }

    const bool inferred = inferredCount != 0;
    const bool legacy = m_dxfMergeSourceKnown && m_dxfMergeSourceVersion == DRW::AC1018;
    if (!inferred && (!legacy || explicitCount == 0u))
        return;
    const bool validDescriptors = legacy && !m_dxfMergeFieldsInvalid
        && m_dxfMergeCheckedCells == m_dxfNextCell && m_dxfRowsExpected >= 0 && m_dxfColumnsExpected >= 0;
    if ((inferred && !validDescriptors)
        || !collectTableMerges(m_content, inferred, inferred ? inferredCount : explicitCount, m_dxfNextCell)) {
        m_content.m_mergedRanges.clear();
        m_dxfUnsupportedData = true;
        m_semanticContentComplete = false;
    }
}
