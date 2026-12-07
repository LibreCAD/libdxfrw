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
struct DwgTextBodyData {
    DRW_Coord basePoint{0.0, 0.0, 0.0};
    DRW_Coord secPoint{0.0, 0.0, 0.0};
    DRW_Coord extPoint{0.0, 0.0, 1.0};
    double thickness = 0.0;
    double oblique = 0.0;
    double angle = 0.0;
    double height = 0.0;
    double widthscale = 1.0;
    UTF8STRING text;
    int textgen = 0;
    DRW_Text::HAlign alignH = DRW_Text::HLeft;
    DRW_Text::VAlign alignV = DRW_Text::VBaseLine;
};
}

namespace {
bool readBoundedDwgTextBody(
    DRW::Version version, dwgBuffer& body, dwgBuffer& stringBuffer,
    std::uint64_t bodyEndBit, std::uint64_t stringStartBit,
    std::uint64_t stringEndBit, DwgTextBodyData& data);
}
namespace {
void appendBitBuffer(dwgBufferW *destination, const dwgBufferW& source);
}
namespace {
std::vector<std::shared_ptr<DRW_HatchLoop>> cloneHatchLoops(
    const std::vector<std::shared_ptr<DRW_HatchLoop>>& source);
}
namespace {
static bool encodeEmbeddedMTextEntityMode(DRW::Version version, dwgBufferW *buf,
                                          const DRW_MText& mtext);
}
namespace {
static bool encodeEmbeddedMTextDwg(DRW::Version version, dwgBufferW *buf,
                                   dwgBufferW *strBuf, dwgBufferW *handleBuf,
                                   const DRW_MText &mtext);
}

namespace {
bool readBoundedDwgTextBody(
    DRW::Version version, dwgBuffer& body, dwgBuffer& stringBuffer,
    std::uint64_t bodyEndBit, std::uint64_t stringStartBit,
    std::uint64_t stringEndBit, DwgTextBodyData& data){
    std::uint8_t dataFlags = 0;
    if (version > DRW::AC1014) {
        if (!readBoundedRawChar8(body, bodyEndBit, dataFlags))
            return false;
        if (!(dataFlags & 0x01)
            && !readBoundedRawDouble(body, bodyEndBit, data.basePoint.z))
            return false;
    } else if (!readBoundedBitDouble(body, bodyEndBit, data.basePoint.z)) {
        return false;
    }

    if (!readBoundedRawDouble(body, bodyEndBit, data.basePoint.x)
        || !readBoundedRawDouble(body, bodyEndBit, data.basePoint.y))
        return false;

    if (version > DRW::AC1014) {
        if (!(dataFlags & 0x02)) {
            if (!readBoundedDefaultDouble(body, bodyEndBit,
                                          data.basePoint.x, data.secPoint.x)
                || !readBoundedDefaultDouble(body, bodyEndBit,
                                              data.basePoint.y,
                                              data.secPoint.y))
                return false;
        } else {
            data.secPoint = data.basePoint;
        }
    } else if (!readBoundedRawDouble(body, bodyEndBit, data.secPoint.x)
               || !readBoundedRawDouble(body, bodyEndBit, data.secPoint.y)) {
        return false;
    }
    data.secPoint.z = data.basePoint.z;

    if (!readBoundedExtrusion(body, bodyEndBit, version > DRW::AC1014,
                              data.extPoint)
        || !readBoundedThickness(body, bodyEndBit, version > DRW::AC1014,
                                 data.thickness))
        return false;

    if (version > DRW::AC1014) {
        if (!(dataFlags & 0x04)
            && !readBoundedRawDouble(body, bodyEndBit, data.oblique))
            return false;
        if (!(dataFlags & 0x08)
            && !readBoundedRawDouble(body, bodyEndBit, data.angle))
            return false;
        if (!readBoundedRawDouble(body, bodyEndBit, data.height))
            return false;
        if (!(dataFlags & 0x10)
            && !readBoundedRawDouble(body, bodyEndBit, data.widthscale))
            return false;
    } else if (!readBoundedBitDouble(body, bodyEndBit, data.oblique)
               || !readBoundedBitDouble(body, bodyEndBit, data.angle)
               || !readBoundedBitDouble(body, bodyEndBit, data.height)
               || !readBoundedBitDouble(body, bodyEndBit, data.widthscale)) {
        return false;
    }
    // The public TEXT/attribute model follows DXF degrees; DWG stores both
    // rotation and oblique angles in radians (ODA20.4.3–5).
    data.oblique *= ARAD;
    data.angle *= ARAD;

    if (version > DRW::AC1018 && stringStartBit >= stringEndBit) {
        data.text.clear();
    } else if (!readBoundedVariableText(stringBuffer, stringEndBit, version,
                                         data.text)) {
        return false;
    }

    std::uint16_t parsedTextgen = 0;
    std::uint16_t parsedAlignH = 0;
    std::uint16_t parsedAlignV = 0;
    if (!(dataFlags & 0x20)
        && !readBoundedBitShort(body, bodyEndBit, parsedTextgen))
        return false;
    if (!(dataFlags & 0x40)
        && !readBoundedBitShort(body, bodyEndBit, parsedAlignH))
        return false;
    if (!(dataFlags & 0x80)
        && !readBoundedBitShort(body, bodyEndBit, parsedAlignV))
        return false;
    data.textgen = parsedTextgen;
    data.alignH = static_cast<DRW_Text::HAlign>(parsedAlignH);
    data.alignV = static_cast<DRW_Text::VAlign>(parsedAlignV);

    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    return body.isGood() && stringBuffer.isGood() && finite(data.basePoint)
        && finite(data.secPoint) && finite(data.extPoint)
        && std::isfinite(data.thickness) && std::isfinite(data.oblique)
        && std::isfinite(data.angle) && std::isfinite(data.height)
        && std::isfinite(data.widthscale);
}
}

namespace {
void appendBitBuffer(dwgBufferW *destination, const dwgBufferW& source){
    if (destination == nullptr)
        return;
    const auto& bytes = source.data();
    for (std::uint64_t bit = 0; bit < source.bitCount(); ++bit) {
        const std::uint8_t value =
            static_cast<std::uint8_t>(
                (bytes[static_cast<std::size_t>(bit / 8)]
                 >> (7u - static_cast<unsigned>(bit % 8))) & 1u);
        destination->putBit(value);
    }
}
}

namespace {
std::vector<std::shared_ptr<DRW_HatchLoop>> cloneHatchLoops(
    const std::vector<std::shared_ptr<DRW_HatchLoop>>& source){
    std::vector<std::shared_ptr<DRW_HatchLoop>> copies;
    copies.reserve(source.size());
    for (const auto& loop : source)
        copies.push_back(loop ? std::make_shared<DRW_HatchLoop>(*loop)
                              : nullptr);
    return copies;
}
}

DRW_Coord DRW_Hatch::boundaryVectorToWcs(
    const DRW_Coord& ocsVector) const {
    return transformOcsCoordinate(
        extPoint, DRW_Coord(ocsVector.x, ocsVector.y, ocsVector.z));
}

DRW_Hatch::DRW_Hatch(const DRW_Hatch& rhs)
    : DRW_Point(rhs), name(rhs.name), solid(rhs.solid),
      associative(rhs.associative), hstyle(rhs.hstyle),
      hpattern(rhs.hpattern), doubleflag(rhs.doubleflag),
      loopsnum(rhs.loopsnum), angle(rhs.angle), scale(rhs.scale),
      deflines(rhs.deflines), pixelSize(rhs.pixelSize),
      patternLines(rhs.patternLines), looplist(cloneHatchLoops(rhs.looplist)),
      isGradient(rhs.isGradient), gradReserved(rhs.gradReserved),
      gradAngle(rhs.gradAngle), gradShift(rhs.gradShift),
      singleColor(rhs.singleColor), gradTint(rhs.gradTint),
      gradName(rhs.gradName), gradColors(rhs.gradColors),
      seedPoints(rhs.seedPoints),
      m_dxfRetainedNameBytes(rhs.m_dxfRetainedNameBytes),
      m_dxfRetainedGradientNameBytes(
          rhs.m_dxfRetainedGradientNameBytes) {
    eType = rhs.eType;
    clearParserState();
}

DRW_Hatch& DRW_Hatch::operator=(const DRW_Hatch& rhs) {
    if (this != &rhs) {
        auto copies = cloneHatchLoops(rhs.looplist);
        DRW_Point::operator=(rhs);
        eType = rhs.eType;
        name = rhs.name;
        m_dxfRetainedNameBytes = rhs.m_dxfRetainedNameBytes;
        m_dxfRetainedGradientNameBytes =
            rhs.m_dxfRetainedGradientNameBytes;
        solid = rhs.solid;
        associative = rhs.associative;
        hstyle = rhs.hstyle;
        hpattern = rhs.hpattern;
        doubleflag = rhs.doubleflag;
        loopsnum = rhs.loopsnum;
        angle = rhs.angle;
        scale = rhs.scale;
        deflines = rhs.deflines;
        pixelSize = rhs.pixelSize;
        patternLines = rhs.patternLines;
        looplist.swap(copies);
        isGradient = rhs.isGradient;
        gradReserved = rhs.gradReserved;
        gradAngle = rhs.gradAngle;
        gradShift = rhs.gradShift;
        singleColor = rhs.singleColor;
        gradTint = rhs.gradTint;
        gradName = rhs.gradName;
        gradColors = rhs.gradColors;
        seedPoints = rhs.seedPoints;
        clearParserState();
    }
    return *this;
}

DRW_GeoPositionMarker::~DRW_GeoPositionMarker() = default;

DRW_GeoPositionMarker::DRW_GeoPositionMarker(
    const DRW_GeoPositionMarker& o)
    : DRW_Entity(o), m_classVersion(o.m_classVersion),
      m_position(o.m_position), m_radius(o.m_radius), m_notes(o.m_notes),
      m_landingGap(o.m_landingGap), m_mtextVisible(o.m_mtextVisible),
      m_textAlignment(o.m_textAlignment),
      m_enableFrameText(o.m_enableFrameText),
      mtext(o.mtext ? std::make_unique<DRW_MText>(*o.mtext) : nullptr),
      m_dxfDouble40Count(0),
      m_dxfBool290Count(0),
      m_dxfRetainedNotesBytes(o.m_dxfRetainedNotesBytes) {
    copyExtDataFrom(o);
}

DRW_GeoPositionMarker& DRW_GeoPositionMarker::operator=(
    const DRW_GeoPositionMarker& o) {
    if (this != &o) {
        DRW_Entity::operator=(o);
        m_classVersion = o.m_classVersion;
        m_position = o.m_position;
        m_radius = o.m_radius;
        m_notes = o.m_notes;
        m_dxfRetainedNotesBytes = o.m_dxfRetainedNotesBytes;
        m_landingGap = o.m_landingGap;
        m_mtextVisible = o.m_mtextVisible;
        m_textAlignment = o.m_textAlignment;
        m_enableFrameText = o.m_enableFrameText;
        mtext = o.mtext ? std::make_unique<DRW_MText>(*o.mtext) : nullptr;
        // These counters only disambiguate repeated DXF group codes while a
        // record is being parsed; assignment must not inherit either the
        // source's completed walk or the destination's prior walk.
        m_dxfDouble40Count = 0;
        m_dxfBool290Count = 0;
        copyExtDataFrom(o);
    }
    return *this;
}

DRW_GeoPositionMarker::DRW_GeoPositionMarker(
    DRW_GeoPositionMarker&&) noexcept = default;

DRW_GeoPositionMarker& DRW_GeoPositionMarker::operator=(
    DRW_GeoPositionMarker&&) noexcept = default;

namespace {
static bool encodeEmbeddedMTextEntityMode(DRW::Version version, dwgBufferW *buf,
                                          const DRW_MText& mtext){
    if (version < DRW::AC1032)
        return false;

    // Embedded MTEXT begins at AcDbEntity mode, not with an object type,
    // object size, own handle, EED, or graphics data.
    if (mtext.reactorHandles.size()
        > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
        return false;
    buf->put2Bits(mtext.parentHandle == DRW::NoHandle ? 2 : 0);
    buf->putBitLong(static_cast<std::int32_t>(mtext.reactorHandles.size()));
    buf->putBit(mtext.xDictHandle == 0 ? 1 : 0);
    buf->putBit(mtext.hasDataStorageBinaryData() ? 1 : 0);
    UTF8STRING colorName = mtext.colorName;
    UTF8STRING bookName;
    const std::string::size_type separator = colorName.find('$');
    if (separator != std::string::npos) {
        bookName = colorName.substr(0, separator);
        colorName.erase(0, separator + 1);
    }
    std::uint32_t alphaRaw = 0;
    if (!DRW_Transparency::toDwgAlphaRaw(mtext.transparency, alphaRaw))
        return false;
    buf->putEnColor(version, static_cast<std::uint16_t>(mtext.color),
                    mtext.color24, colorName, bookName,
                    alphaRaw,
                    mtext.hasDwgAcDbColorHandle());
    buf->putBitDouble(mtext.ltypeScale);
    std::uint8_t ltFlags = 0;
    if (mtext.dwgLinetypeHandle() != 0 || mtext.lineType.empty())
        ltFlags = 3;
    else if (mtext.lineType == "BYBLOCK")
        ltFlags = 1;
    else if (mtext.lineType == "CONTINUOUS")
        ltFlags = 2;
    buf->put2Bits(ltFlags);
    buf->put2Bits(mtext.plotStyle == DRW::DefaultPlotStyle ? 0 : 3);
    buf->put2Bits(mtext.material == DRW::MaterialByLayer ? 0 : 3);
    buf->putRawChar8(static_cast<std::uint8_t>(mtext.shadow));
    buf->putBit(mtext.fullVisualStyleHandle != 0);
    buf->putBit(mtext.faceVisualStyleHandle != 0);
    buf->putBit(mtext.edgeVisualStyleHandle != 0);
    buf->putBitShort(mtext.visible ? 0 : 1);
    buf->putRawChar8(static_cast<std::uint8_t>(mtext.lWeight));
    return true;
}
}

namespace {
static bool encodeEmbeddedMTextDwg(DRW::Version version, dwgBufferW *buf,
                                   dwgBufferW *strBuf, dwgBufferW *handleBuf,
                                   const DRW_MText &mtext){
  if (!std::isfinite(mtext.m_definedHeight)
      || mtext.m_r2018ReallyLocked
      || !mtext.m_r2018AnnotativeData.empty()
      || mtext.m_r2018AnnotativeUnknown != 0
      || mtext.m_r2018AnnotativeAppHandle != 0)
    return false;
  const bool hasBackground =
      (mtext.m_backgroundFlags & 0x01) ||
      (version >= DRW::AC1032 && (mtext.m_backgroundFlags & 0x10));
  MTextBackgroundCmc backgroundCmc;
  if (hasBackground && !prepareMTextBackgroundCmc(
                           version, buf, strBuf, mtext.m_backgroundColor,
                           mtext.backgroundTrueColorForOutput(), mtext.m_backgroundScale,
                           mtext.m_backgroundColorName,
                           mtext.m_backgroundColorDwgMethod,
                           mtext.m_backgroundColorDwgFlags,
                           mtext.m_backgroundColorDwgIndex,
                           mtext.m_backgroundColorDwgMetadataPresent,
                           backgroundCmc))
    return false;
  if (!encodeEmbeddedMTextEntityMode(version, buf, mtext))
    return false;

  buf->put3BitDouble(mtext.basePoint);
  buf->put3BitDouble(mtext.extPoint);
  buf->put3BitDouble(mtext.secPoint);
  buf->putBitDouble(mtext.widthscale);
  buf->putBitDouble(mtext.m_definedHeight);
  buf->putBitDouble(mtext.height);
  buf->putBitShort(static_cast<std::uint16_t>(mtext.textgen));
  buf->putBitShort(static_cast<std::uint16_t>(mtext.alignH));
  buf->putBitDouble(mtext.m_r2018ExtentsHeight);
  buf->putBitDouble(mtext.m_r2018ExtentsWidth);
  (strBuf ? strBuf : buf)->putVariableText(version, mtext.text);

  buf->putBitShort(0); // linespacing style
  buf->putBitDouble(mtext.interlin);
  buf->putBit(0);
  buf->putBitLong(mtext.m_backgroundFlags);
  if (hasBackground) {
    buf->putBitDouble(mtext.m_backgroundScale); // BitDouble, not BitLong
    writeMTextBackgroundCmc(version, buf, strBuf, mtext.m_backgroundColor,
                            mtext.backgroundTrueColorForOutput(), backgroundCmc);
    buf->putBitLong(mtext.m_backgroundTransparency);
  }

  if (version >= DRW::AC1032
      && !writeR2018MTextContext(*buf, mtext))
    return false;

  dwgBufferW *hb = handleBuf ? handleBuf : buf;
  if (mtext.parentHandle != DRW::NoHandle)
    putHardPointerHandle(hb, mtext.parentHandle);
  for (const std::uint32_t reactor : mtext.reactorHandles)
    putHardPointerHandle(hb, reactor);
  if (mtext.xDictHandle != 0)
    putHardPointerHandle(hb, mtext.xDictHandle);
  if (mtext.hasDwgAcDbColorHandle())
    putHardPointerHandle(hb, mtext.dwgAcDbColorHandle());
  putHardPointerHandle(
      hb, mtext.dwgLayerHandle() == 0 ? 0x12 : mtext.dwgLayerHandle());
  if (mtext.dwgLinetypeHandle() != 0 || mtext.lineType.empty())
    putHardPointerHandle(hb, mtext.dwgLinetypeHandle());
  if (mtext.material != DRW::MaterialByLayer)
    putHardPointerHandle(hb, mtext.material);
  if (mtext.shadow == DRW::IgnoreShadows)
    putHardPointerHandle(hb, mtext.shadowHandle);
  if (mtext.plotStyle != DRW::DefaultPlotStyle)
    putHardPointerHandle(hb, static_cast<std::uint32_t>(mtext.plotStyle));
  if (mtext.fullVisualStyleHandle != 0)
    putHardPointerHandle(hb, mtext.fullVisualStyleHandle);
  if (mtext.faceVisualStyleHandle != 0)
    putHardPointerHandle(hb, mtext.faceVisualStyleHandle);
  if (mtext.edgeVisualStyleHandle != 0)
    putHardPointerHandle(hb, mtext.edgeVisualStyleHandle);
  putHardPointerHandle(hb, (mtext.styleH.ref == 0) ? 0x13 : mtext.styleH.ref);
  if (mtext.m_r2018IsNotAnnotative)
    putHardPointerHandle(
        hb, (mtext.m_r2018AppIdHandle == 0) ? 0x14 : mtext.m_r2018AppIdHandle);
  return true;
}
}

bool DRW_GeoPositionMarker::encodeDwg(DRW::Version v, dwgBufferW *buf,
                                      std::uint32_t bs, dwgBufferW *strBuf,
                                      dwgBufferW *handleBuf) {
    (void)bs;
    if (v < DRW::AC1027 || buf == nullptr
        || !std::isfinite(m_position.x) || !std::isfinite(m_position.y)
        || !std::isfinite(m_position.z) || !std::isfinite(m_radius)
        || !std::isfinite(m_landingGap))
        return false;
    // The embedded AcDbMTextObjectEmbedded wire form was introduced with
    // AC1032. Reject an AC1027 framed marker rather than emitting a body that
    // a reader will interpret as the parent handle stream.
    if (m_enableFrameText && (v < DRW::AC1032 || mtext == nullptr))
        return false;

    return encodeEntityDwgTransaction(
        oType, buf, strBuf, handleBuf,
        [&](dwgBufferW *body, dwgBufferW *strings,
            dwgBufferW *handles) {
            oType = kDwgType;
            if (!encodeDwgCommon(v, body, strings))
                return false;

            dwgBufferW *stringBuffer = strings ? strings : body;
            body->putBitLong(m_classVersion);
            body->put3BitDouble(m_position);
            body->putBitDouble(m_radius);
            stringBuffer->putVariableText(v, m_notes);
            body->putBitDouble(m_landingGap);
            body->putBit(m_mtextVisible ? 1 : 0);
            body->putRawChar8(m_textAlignment);
            body->putBit(m_enableFrameText ? 1 : 0);

            dwgBufferW embeddedHandles;
            if (m_enableFrameText
                && !encodeEmbeddedMTextDwg(v, body, strings,
                                           &embeddedHandles, *mtext))
                return false;
            if (!encodeDwgEntHandle(v, body, handles))
                return false;

            dwgBufferW *resolvedHandles = handles ? handles : body;
            appendBitBuffer(resolvedHandles, embeddedHandles);
            return true;
        });
}

bool DRW_Attrib::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // Multi-line ATTRIB (R2018+, ODA spec §20.4.4): an embedded MTEXT object
    // is introduced by the DXF embedded-object marker `101 / Embedded Object`
    // (NOT `AcDbMText`).  Accept the historical `100 / Embedded Object`
    // spelling on input for compatibility. After the marker, standard MTEXT
    // group codes follow (10/20/30 insertion, 11/21/31 X-axis, 40 height, 41
    // rect width, 71 attachment point, 72 drawing direction, 1 formatted text),
    // then the ATTRIB-specific tail (tag=2, prompt=3 for ATTDEF, flags=70,
    // lock-position=280) which we must NOT route into the embedded MText.
    const auto resolveLegacyEmbeddedHeader = [this]() {
        auto& header = m_dxfLegacyAttributeHeader;
        if (!header.active)
            return true;
        if (header.typeSeen) {
            if (header.candidateType < 0
                || header.candidateType > std::numeric_limits<std::uint8_t>::max())
                return false;
            m_attributeType = static_cast<std::uint8_t>(header.candidateType);
            textgen = header.textgen;
        }
        if (header.horizontalSeen)
            alignH = static_cast<HAlign>(header.alignH);
        header = {};
        return true;
    };
    if (dxfInAttributeXrecord) {
        if (code != 280)
            return false;
        const int cloning = reader->getInt32();
        if (cloning < 0 || cloning > 1)
            return false;
        keepDuplicateRecords = static_cast<std::uint8_t>(cloning);
        hasDxfXrecord = true;
        dxfInAttributeXrecord = false;
        dxfAfterAttributeXrecord = true;
        return true;
    }
    if (dxfAfterAttributeXrecord && code != 102
        && (code < 1000 || code > 1071))
        return false;
    if (code == 101) {
        const std::string_view marker = reader->getStringView();
        if (marker == "Embedded Object") {
            // ATTRIB/ATTDEF has one embedded MTEXT object. Reusing the same
            // model for a second marker would overwrite or merge two nested
            // scopes without a bounded carrier for the extra payload.
            if (mtext || !resolveLegacyEmbeddedHeader())
                return false;
            mtext = std::make_unique<DRW_MText>();
            if (attVersion == 0) attVersion = 1;
            mtext->m_dxfOrientationScope.mode =
                DRW_MText::DxfOrientationScope::Mode::EmbeddedAttributeMText;
            dxfInAttributeSubclass = false;
        }
        return true;
    }
    if (code == 100) {
        const std::string_view sub = reader->getStringView();
        if (sub == "AcDbXrecord") {
            const DRW::Version sourceVersion = reader->getSourceVersion();
            if (!dxfInAttributeSubclass || dxfInAttributeXrecord
                || hasDxfXrecord || mtext
                || (sourceVersion != DRW::UNKNOWNV
                    && sourceVersion < DRW::AC1018))
                return false;
            dxfInAttributeSubclass = false;
            dxfInAttributeXrecord = true;
            return true;
        }
        if (sub == "Embedded Object") {
            // The legacy spelling has the same single-scope rule as 101.
            if (mtext || !resolveLegacyEmbeddedHeader())
                return false;
            mtext = std::make_unique<DRW_MText>();
            if (attVersion == 0) attVersion = 1;
            mtext->m_dxfOrientationScope.mode =
                DRW_MText::DxfOrientationScope::Mode::EmbeddedAttributeMText;
        }
        // The DWG R2018 attribute type is determined by the host subclass.
        // Group 71 inside the nested MTEXT scope is its attachment point, so
        // it cannot provide the parent ATTRIB/ATTDEF type used by the encoder.
        if (mtext && sub == "AcDbAttribute")
            m_attributeType = 2;
        else if (mtext && sub == "AcDbAttributeDefinition")
            m_attributeType = 4;
        dxfInAttributeSubclass = sub == "AcDbAttribute"
            || sub == "AcDbAttributeDefinition";
        if (dxfInAttributeSubclass && !mtext
            && reader->getSourceVersion() != DRW::UNKNOWNV
            && reader->getSourceVersion() < DRW::AC1032) {
            m_dxfLegacyAttributeHeader = {};
            m_dxfLegacyAttributeHeader.active = true;
            m_dxfLegacyAttributeHeader.textgen = textgen;
            m_dxfLegacyAttributeHeader.alignH = static_cast<int>(alignH);
        }
        return true;
    }
    // Earlier DXF ATTRIB/ATTDEF records can put the ordinary TEXT generation
    // and horizontal-justification fields in the attribute subclass. The
    // multiline attribute header is an R2018 profile; interpreting legacy
    // groups 71/72 as that header discards the host text properties.
    const DRW::Version sourceVersion = reader->getSourceVersion();
    const bool possibleMultilineHeader = sourceVersion == DRW::UNKNOWNV
        || sourceVersion >= DRW::AC1032;
    if (dxfInAttributeSubclass && !mtext && possibleMultilineHeader) {
        if (code == 71) {
            const int value = reader->getInt32();
            if (value < 0 || value > std::numeric_limits<std::uint8_t>::max())
                return false;
            m_attributeType = static_cast<std::uint8_t>(value);
            return true;
        }
        if (code == 72) {
            (void)reader->getInt32();
            return true;
        }
    }
    if (dxfInAttributeSubclass && !mtext && !possibleMultilineHeader) {
        if (code == 71) {
            m_dxfLegacyAttributeHeader.candidateType = reader->getInt32();
            m_dxfLegacyAttributeHeader.typeSeen = true;
        } else if (code == 72) {
            m_dxfLegacyAttributeHeader.horizontalSeen = true;
        }
    }
    // XDATA after the attribute subclass belongs to the host ATTRIB/ATTDEF,
    // not to the embedded MTEXT object. Keep it on the ordinary entity path
    // so APPID groups and their ordered values remain attached to the host.
    if (mtext && code >= 1000 && code <= 1071)
        return DRW_Entity::parseCode(code, reader);
    // Inside the embedded MText scope, route MText codes (including group 3
    // continuation chunks) to mtext until the AcDbAttribute subclass begins;
    // only then do codes 2/3/70/280 belong to ATTRIB / ATTDEF.
    if (mtext && !dxfInAttributeSubclass)
        return mtext->parseCode(code, reader);
    if (mtext && dxfInAttributeSubclass) {
        switch (code) {
        case 2:    // tag (ATTRIB-specific; group 1 in MText is text body)
        case 3:    // prompt (ATTDEF-specific)
        case 70:   // ATTRIB flags
        case 73:   // obsolete field length, not MTEXT line spacing
        case 74:   // host vertical alignment, not an MTEXT field
        case 280:  // ATTRIB lock-position
            break; // fall through to ATTRIB handling below
        default:
            return mtext->parseCode(code, reader);
        }
    }
    switch (code) {
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTagBytes, tag,
                reader->getUtf8String()))
            return false;
        break;
    case 70:
        attribFlags = reader->getInt32();
        break;
    case 73:
        // AcDbAttribute code 73 = field length (obsolete); NOT the vertical
        // alignment from AcDbText (which is code 73 in TEXT but 74 in ATTRIB).
        m_fieldLength = reader->getInt32();
        break;
    case 74:
        // AcDbAttribute vertical alignment (code 74); TEXT uses code 73 for
        // this but ATTRIB moves it here to free code 73 for field length.
        alignV = (VAlign)reader->getInt32();
        break;
    case 280:
        // Lock position flag (R2010+ DXF group code)
        lockPosition = reader->getInt32() != 0;
        break;
    default:
        return DRW_Text::parseCode(code, reader);
    }
    return true;
}

void DRW_Attrib::resetAttribDwgState() {
    resetDwgState();
    tag.clear();
    m_dxfRetainedTagBytes = 0u;
    attribFlags = 0;
    m_fieldLength = 0;
    lockPosition = false;
    attVersion = 0;
    m_attributeType = 1;
    keepDuplicateRecords = 0;
    hasDxfXrecord = false;
    m_r2018OuterAnnotativeData.clear();
    m_r2018OuterAnnotativeUnknown = 0;
    m_r2018OuterAnnotativeAppHandle = 0;
    m_r2018OuterAnnotativeAppIdName.clear();
    mtext.reset();
    dxfInAttributeSubclass = false;
    dxfInAttributeXrecord = false;
    dxfAfterAttributeXrecord = false;
    m_dxfLegacyAttributeHeader = {};
}

bool DRW_Attrib::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    resetAttribDwgState();
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        resetAttribDwgState();
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    buf = &bodyProbe;
    dwgBuffer sBuff = bodyProbe.forkIndependent();
    dwgBuffer *sBuf = &bodyProbe;
    if (version > DRW::AC1018) {//2007+
        sBuf = &sBuff; //separate buffer for strings
    }
    bool ret = DRW_Entity::parseDwg(version, buf, sBuf, bs);
    if (!ret)
        return fail();
    DRW_DBG("\n***************************** parsing attrib *********************************************\n");

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t stringStartBit = bodyEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1018
        && (!buf->getR2007StringStreamBounds(objSize, stringStartBit,
                                             stringEndBit)
            || currentDwgBit(sBuf) > stringEndBit))
        return fail();

    DwgTextBodyData parsedText;
    if (!readBoundedDwgTextBody(version, *buf, *sBuf, bodyEndBit,
                                stringStartBit, stringEndBit, parsedText))
        return fail();

    // R2010+ ATTRIB version follows the common TEXT data. R2018 adds the
    // attribute type immediately after it.
    std::uint8_t parsedAttVersion = 0;
    std::uint8_t parsedAttributeType = 1;
    if (version >= DRW::AC1024) {
        if (!readBoundedRawChar8(*buf, bodyEndBit, parsedAttVersion))
            return fail();
    }
    if (version >= DRW::AC1032) {
        if (!readBoundedRawChar8(*buf, bodyEndBit, parsedAttributeType))
            return fail();
        if (parsedAttributeType != 1 && parsedAttributeType != 2)
            return fail();
    }

    bool hasEmbeddedMText = false;
    EmbeddedMTextHandleInfo embeddedMTextHandles;
    std::unique_ptr<DRW_MText> parsedMText;
    if (version >= DRW::AC1032 && parsedAttributeType != 1) {
        parsedMText = std::make_unique<DRW_MText>();
        if (!parseEmbeddedMTextDwg(version, buf, sBuf, *parsedMText,
                                   embeddedMTextHandles, bodyEndBit,
                                   stringEndBit)) {
            DRW_DBG("R2018 multi-line ATTRIB payload failed\n");
            return fail();
        }
        hasEmbeddedMText = true;
    }

    std::vector<std::uint8_t> parsedOuterAnnotativeData;
    std::uint16_t parsedOuterAnnotativeUnknown = 0;
    if (hasEmbeddedMText) {
        dwgBuffer outerDataProbe = buf->forkIndependent();
        std::uint16_t annotativeSize = 0;
        if (!readBoundedBitShort(outerDataProbe, bodyEndBit, annotativeSize))
            return fail();
        const std::uint64_t outerDataStartBit = currentDwgBit(&outerDataProbe);
        const std::uint64_t remainingBodyBits =
            outerDataStartBit <= bodyEndBit ? bodyEndBit - outerDataStartBit : 0;
        constexpr std::uint64_t minimumParentTailBits = 13u;
        if (annotativeSize > 0
            && (remainingBodyBits < minimumParentTailBits
                || annotativeSize
                    > (remainingBodyBits - minimumParentTailBits) / 8u))
            return fail();
        if (!DRW::reserve(parsedOuterAnnotativeData, annotativeSize))
            return fail();
        for (std::uint16_t index = 0; index < annotativeSize; ++index) {
            std::uint8_t byte = 0;
            if (!readBoundedRawChar8(outerDataProbe, bodyEndBit, byte))
                return fail();
            parsedOuterAnnotativeData.push_back(byte);
        }
        if (annotativeSize > 0
            && !readBoundedBitShort(outerDataProbe, bodyEndBit,
                                     parsedOuterAnnotativeUnknown))
            return fail();
        *buf = outerDataProbe;
    }

    // ATTRIB-specific fields
    UTF8STRING parsedTag;
    if (version <= DRW::AC1018 || stringStartBit < stringEndBit) {
        if (!readBoundedVariableText(*sBuf, stringEndBit, version,
                                     parsedTag))
            return fail();
    }

    std::uint16_t parsedFieldLength = 0;
    std::uint8_t parsedAttribFlags = 0;
    bool parsedLockPosition = false;
    if (hasEmbeddedMText) {
        // Preserve the host BS as read. The ODA document describes it as an
        // unknown zero-valued field in the multiline branch, while existing
        // R2018 producers also emit nonzero values here.
        if (!readBoundedBitShort(*buf, bodyEndBit, parsedFieldLength)
            || !readBoundedRawChar8(*buf, bodyEndBit, parsedAttribFlags))
            return fail();
    } else if (!readBoundedBitShort(*buf, bodyEndBit, parsedFieldLength)
               || !readBoundedRawChar8(*buf, bodyEndBit,
                                       parsedAttribFlags)) {
        return fail();
    }

    // lockPosition (DXF 280) appears since R2007 (AC1021) per ODA §20.4.x /
    // ACadSharp.  Read gate lowered AC1024->AC1021 so R2007/8/9 imports keep
    // it.  The writer emits the matching bit for AC1021 and later;
    // parseDwgEntHandle repositions to objSize for version>AC1018 before
    // consuming the handle stream.
    if (version >= DRW::AC1021) {
        if (!readBoundedBit(*buf, bodyEndBit, parsedLockPosition))
            return fail();
    }

    if (!buf->isGood() || !sBuf->isGood())
        return fail();

    /* Common Entity Handle Data */
    // The parent ATTRIB handle stream starts at objSize. Embedded MTEXT
    // handles follow it, so parse the parent first and consume the embedded
    // stream from the resulting position.
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = buf->forkIndependent();
    ret = DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                        handleEndBit);
    if (!ret)
        return fail();

    if (hasEmbeddedMText) {
        if (!consumeEmbeddedMTextHandles(version, &handleProbe,
                                            embeddedMTextHandles,
                                            parsedMText.get(), handleEndBit))
            return fail();
    }

    dwgHandle parsedOuterAnnotativeApp;
    if (!parsedOuterAnnotativeData.empty()) {
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                                  parsedOuterAnnotativeApp)
            || parsedOuterAnnotativeApp.code != DRW::DwgHardPointer
            || parsedOuterAnnotativeApp.ref == 0)
            return fail();
    }

    dwgHandle parsedStyleH;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false, parsedStyleH)
        || !handleProbe.isGood() || !sBuf->isGood()
        || currentDwgBit(buf) > bodyEndBit
        || currentDwgBit(sBuf) > stringEndBit)
        return fail();

    *sourceBuf = handleProbe;
    basePoint = parsedText.basePoint;
    secPoint = parsedText.secPoint;
    extPoint = parsedText.extPoint;
    thickness = parsedText.thickness;
    oblique = parsedText.oblique;
    angle = parsedText.angle;
    height = parsedText.height;
    widthscale = parsedText.widthscale;
    text = std::move(parsedText.text);
    textgen = parsedText.textgen;
    alignH = parsedText.alignH;
    alignV = parsedText.alignV;
    attVersion = parsedAttVersion;
    m_attributeType = parsedAttributeType;
    m_r2018OuterAnnotativeData = std::move(parsedOuterAnnotativeData);
    m_r2018OuterAnnotativeUnknown = parsedOuterAnnotativeUnknown;
    m_r2018OuterAnnotativeAppHandle = parsedOuterAnnotativeApp.ref;
    mtext = std::move(parsedMText);
    tag = std::move(parsedTag);
    m_fieldLength = parsedFieldLength;
    attribFlags = parsedAttribFlags;
    lockPosition = parsedLockPosition;
    styleH = parsedStyleH;
    DRW_DBG("text style Handle: "); DRW_DBGHL(styleH.code, styleH.size, styleH.ref); DRW_DBG("\n");
    return true;
}

bool DRW_Attrib::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           std::uint32_t bs, dwgBufferW *strBuf,
                           dwgBufferW *handleBuf) {
  (void)bs;
  if (buf == nullptr || m_fieldLength < 0 ||
      m_fieldLength > std::numeric_limits<std::uint16_t>::max() ||
      (version >= DRW::AC1024 && version < DRW::AC1032 &&
       (attVersion != 0 || mtext || !m_r2018OuterAnnotativeData.empty() ||
        m_r2018OuterAnnotativeAppHandle != 0 ||
        !m_r2018OuterAnnotativeAppIdName.empty())))
    return false;
  const std::uint8_t attributeType =
      (m_attributeType == 0) ? 1 : m_attributeType;
  if (version >= DRW::AC1032 && attributeType != 1 && attributeType != 2)
    return false;
  const bool hasEmbeddedMText = version >= DRW::AC1032 && attributeType != 1;
  if (hasEmbeddedMText && !mtext)
    return false;
  if ((!hasEmbeddedMText && (!m_r2018OuterAnnotativeData.empty() ||
                             m_r2018OuterAnnotativeUnknown != 0 ||
                             m_r2018OuterAnnotativeAppHandle != 0 ||
                             !m_r2018OuterAnnotativeAppIdName.empty())) ||
      (hasEmbeddedMText && m_r2018OuterAnnotativeData.empty() &&
       (m_r2018OuterAnnotativeUnknown != 0 ||
        m_r2018OuterAnnotativeAppHandle != 0 ||
        !m_r2018OuterAnnotativeAppIdName.empty())) ||
      m_r2018OuterAnnotativeData.size() >
          std::numeric_limits<std::uint16_t>::max())
    return false;

  dwgBufferW *const bodyTarget = buf;
  dwgBufferW *const stringTarget = strBuf != nullptr ? strBuf : bodyTarget;
  dwgBufferW *const handleTarget =
      handleBuf != nullptr ? handleBuf : bodyTarget;
  try {
    dwgBufferW bodyStage = *bodyTarget;
    std::optional<dwgBufferW> stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (stringTarget != bodyTarget) {
      stringStageStorage.emplace(*stringTarget);
      stringStage = &*stringStageStorage;
    }
    std::optional<dwgBufferW> handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (handleTarget == bodyTarget) {
      handleStage = &bodyStage;
    } else if (handleTarget == stringTarget) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*handleTarget);
      handleStage = &*handleStageStorage;
    }

    ScopedDwgStagedLegacyEntityLinks legacyLinks(bodyTarget, handleTarget, &bodyStage, handleStage);
    if (!legacyLinks.valid()) return false;
    buf = &bodyStage;
    strBuf = strBuf != nullptr ? stringStage : nullptr;
    handleBuf = handleBuf != nullptr ? handleStage : nullptr;
    struct ObjectTypeRollback {
      decltype(oType) &value;
      decltype(oType) original;
      bool committed{false};
      ~ObjectTypeRollback() {
        if (!committed)
          value = original;
      }
    } typeRollback{oType, oType};
    oType = 2; // ATTRIB class id — see dwgreader.cpp:1148
    if (!encodeDwgCommon(version, buf))
      return false;

    // TEXT-body section — mirrors DRW_Attrib::parseDwg.
    // data_flags=0: emit every optional field unconditionally (same
    // strategy as DRW_Text::encodeDwg — simpler encoder, ~30 bytes larger).
    buf->putRawChar8(0);            // data_flags=0
    buf->putRawDouble(basePoint.z); // elevation RD
    buf->putRawDouble(basePoint.x); // insertion 2RD
    buf->putRawDouble(basePoint.y);
    buf->putDefaultDouble(basePoint.x, secPoint.x); // alignment 2DD
    buf->putDefaultDouble(basePoint.y, secPoint.y);
    buf->putExtrusion(extPoint, /*b_R2000_style=*/true);
    buf->putThickness(thickness, /*b_R2000_style=*/true);
    buf->putRawDouble(oblique / ARAD); // oblique radians RD
    buf->putRawDouble(angle / ARAD);   // angle in radians RD
    buf->putRawDouble(height);         // text height RD
    buf->putRawDouble(widthscale);     // width factor RD
    dwgBufferW *sb = strBuf ? strBuf : buf;
    sb->putVariableText(version, text); // text string TV
    buf->putBitShort(
        static_cast<std::uint16_t>(textgen));             // generation flags BS
    buf->putBitShort(static_cast<std::uint16_t>(alignH)); // horiz align BS
    buf->putBitShort(static_cast<std::uint16_t>(alignV)); // vert align BS

    if (version >= DRW::AC1024) {
      buf->putRawChar8(hasEmbeddedMText && attVersion == 0 ? 1 : attVersion);
    }
    if (version >= DRW::AC1032) {
      buf->putRawChar8(attributeType);
    }

    dwgBufferW embeddedHandles;
    if (hasEmbeddedMText) {
      if (!encodeEmbeddedMTextDwg(version, buf, strBuf, &embeddedHandles,
                                  *mtext))
        return false;
      buf->putBitShort(
          static_cast<std::uint16_t>(m_r2018OuterAnnotativeData.size()));
      for (std::uint8_t byte : m_r2018OuterAnnotativeData)
        buf->putRawChar8(byte);
      if (!m_r2018OuterAnnotativeData.empty())
        buf->putBitShort(m_r2018OuterAnnotativeUnknown);
    }

    // ATTRIB-specific tail
    sb->putVariableText(version, tag); // tag TV
    buf->putBitShort(static_cast<std::uint16_t>(m_fieldLength));
    buf->putRawChar8(attribFlags); // flags RC
    if (version >= DRW::AC1021) {
      buf->putBit(lockPosition ? 1 : 0); // lock position B (R2007a+)
    }

    if (!encodeDwgEntHandle(version, buf, handleBuf))
      return false;

    dwgHandle sH;
    std::uint32_t sref = (styleH.ref == 0) ? 0x13 : styleH.ref;
    sH.code = 5;
    sH.ref = sref;
    sH.size = 0;
    if (sref != 0) {
      std::uint32_t t = sref;
      while (t != 0) {
        t >>= 8;
        ++sH.size;
      }
    }
    dwgBufferW *hb = handleBuf ? handleBuf : buf;
    appendBitBuffer(hb, embeddedHandles);
    if (hasEmbeddedMText && !m_r2018OuterAnnotativeData.empty())
      putHardPointerHandle(hb, m_r2018OuterAnnotativeAppHandle == 0
                                   ? DRW::DwgAcadAppIdHandle
                                   : m_r2018OuterAnnotativeAppHandle);
    hb->putHandle(sH);
    if (!buf->isGood() || !sb->isGood() || !hb->isGood() ||
        !stringStage->isGood() || !handleStage->isGood())
      return false;
    bodyTarget->swap(bodyStage);
    if (stringTarget != bodyTarget)
      stringTarget->swap(*stringStageStorage);
    if (handleTarget != bodyTarget && handleTarget != stringTarget)
      handleTarget->swap(*handleStageStorage);
    typeRollback.committed = true;
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}

bool DRW_Attdef::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 3:
        // Before AcDbAttributeDefinition, group 3 is an embedded MTEXT
        // continuation when the nested text object has begun. Once the
        // attribute-definition subclass starts, group 3 is the ATTDEF prompt.
        if (mtext && !dxfInAttributeSubclass)
            return DRW_Attrib::parseCode(code, reader);
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedPromptBytes, prompt,
                reader->getUtf8String()))
            return false;
        break;
    default:
        return DRW_Attrib::parseCode(code, reader);
    }
    return true;
}

void DRW_Attdef::resetDwgState() {
    resetAttribDwgState();
    prompt.clear();
    m_dxfRetainedPromptBytes = 0u;
}

bool DRW_Attdef::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    // ATTDEF mirrors ATTRIB layout but adds a prompt string after the tag.
    // Implementation duplicates ATTRIB::parseDwg in order to inject the
    // prompt read at the correct offset; refactor opportunity if a third
    // sibling appears.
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
    dwgBuffer *sBuf = &bodyProbe;
    if (version > DRW::AC1018) {
        sBuf = &sBuff;
    }
    bool ret = DRW_Entity::parseDwg(version, buf, sBuf, bs);
    if (!ret)
        return fail();
    DRW_DBG("\n***************************** parsing attdef *********************************************\n");
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t stringStartBit = bodyEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1018
        && (!buf->getR2007StringStreamBounds(objSize, stringStartBit,
                                             stringEndBit)
            || currentDwgBit(sBuf) > stringEndBit))
        return fail();

    DwgTextBodyData parsedText;
    if (!readBoundedDwgTextBody(version, *buf, *sBuf, bodyEndBit,
                                stringStartBit, stringEndBit, parsedText))
        return fail();

    std::uint8_t parsedAttVersion = 0;
    std::uint8_t parsedAttributeType = 1;
    if (version >= DRW::AC1024) {
        if (!readBoundedRawChar8(*buf, bodyEndBit, parsedAttVersion))
            return fail();
    }
    if (version >= DRW::AC1032) {
        if (!readBoundedRawChar8(*buf, bodyEndBit, parsedAttributeType))
            return fail();
        if (parsedAttributeType != 1 && parsedAttributeType != 4)
            return fail();
    }

    bool hasEmbeddedMText = false;
    EmbeddedMTextHandleInfo embeddedMTextHandles;
    std::unique_ptr<DRW_MText> parsedMText;
    if (version >= DRW::AC1032 && parsedAttributeType != 1) {
        parsedMText = std::make_unique<DRW_MText>();
        if (!parseEmbeddedMTextDwg(version, buf, sBuf, *parsedMText,
                                   embeddedMTextHandles, bodyEndBit,
                                   stringEndBit)) {
            return fail();
        }
        hasEmbeddedMText = true;
    }

    std::vector<std::uint8_t> parsedOuterAnnotativeData;
    std::uint16_t parsedOuterAnnotativeUnknown = 0;
    if (hasEmbeddedMText) {
        dwgBuffer outerDataProbe = buf->forkIndependent();
        std::uint16_t annotativeSize = 0;
        if (!readBoundedBitShort(outerDataProbe, bodyEndBit, annotativeSize))
            return fail();
        const std::uint64_t outerDataStartBit = currentDwgBit(&outerDataProbe);
        const std::uint64_t remainingBodyBits =
            outerDataStartBit <= bodyEndBit ? bodyEndBit - outerDataStartBit : 0;
        constexpr std::uint64_t minimumParentTailBits = 13u;
        if (annotativeSize > 0
            && (remainingBodyBits < minimumParentTailBits
                || annotativeSize
                    > (remainingBodyBits - minimumParentTailBits) / 8u))
            return fail();
        if (!DRW::reserve(parsedOuterAnnotativeData, annotativeSize))
            return fail();
        for (std::uint16_t index = 0; index < annotativeSize; ++index) {
            std::uint8_t byte = 0;
            if (!readBoundedRawChar8(outerDataProbe, bodyEndBit, byte))
                return fail();
            parsedOuterAnnotativeData.push_back(byte);
        }
        if (annotativeSize > 0
            && !readBoundedBitShort(outerDataProbe, bodyEndBit,
                                     parsedOuterAnnotativeUnknown))
            return fail();
        *buf = outerDataProbe;
    }

    UTF8STRING parsedTag;
    if (version <= DRW::AC1018 || stringStartBit < stringEndBit) {
        if (!readBoundedVariableText(*sBuf, stringEndBit, version,
                                     parsedTag))
            return fail();
    }

    std::uint16_t parsedFieldLength = 0;
    std::uint8_t parsedAttribFlags = 0;
    bool parsedLockPosition = false;
    if (hasEmbeddedMText) {
        if (!readBoundedBitShort(*buf, bodyEndBit, parsedFieldLength)
            || !readBoundedRawChar8(*buf, bodyEndBit, parsedAttribFlags))
            return fail();
    } else if (!readBoundedBitShort(*buf, bodyEndBit, parsedFieldLength)
               || !readBoundedRawChar8(*buf, bodyEndBit,
                                       parsedAttribFlags)) {
        return fail();
    }

    // lockPosition (DXF 280) is a bit in R2007+ DWG data.
    if (version >= DRW::AC1021) {
        if (!readBoundedBit(*buf, bodyEndBit, parsedLockPosition))
            return fail();
    }

    // ATTDEF prompt follows attrib body
    UTF8STRING parsedPrompt;
    if (version <= DRW::AC1018 || stringStartBit < stringEndBit) {
        if (!readBoundedVariableText(*sBuf, stringEndBit, version,
                                     parsedPrompt))
            return fail();
    }

    if (!buf->isGood() || !sBuf->isGood())
        return fail();

    // The parent ATTDEF handle stream precedes the embedded MTEXT handles.
    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = buf->forkIndependent();
    ret = DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                        handleEndBit);
    if (!ret)
        return fail();

    if (hasEmbeddedMText) {
        if (!consumeEmbeddedMTextHandles(version, &handleProbe,
                                            embeddedMTextHandles,
                                            parsedMText.get(), handleEndBit))
            return fail();
    }

    dwgHandle parsedOuterAnnotativeApp;
    if (!parsedOuterAnnotativeData.empty()) {
        if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false,
                                  parsedOuterAnnotativeApp)
            || parsedOuterAnnotativeApp.code != DRW::DwgHardPointer
            || parsedOuterAnnotativeApp.ref == 0)
            return fail();
    }

    dwgHandle parsedStyleH;
    if (!readBoundedDwgHandle(handleProbe, handleEndBit, 0, false, parsedStyleH)
        || !handleProbe.isGood() || !sBuf->isGood()
        || currentDwgBit(buf) > bodyEndBit
        || currentDwgBit(sBuf) > stringEndBit)
        return fail();

    *sourceBuf = handleProbe;
    basePoint = parsedText.basePoint;
    secPoint = parsedText.secPoint;
    extPoint = parsedText.extPoint;
    thickness = parsedText.thickness;
    oblique = parsedText.oblique;
    angle = parsedText.angle;
    height = parsedText.height;
    widthscale = parsedText.widthscale;
    text = std::move(parsedText.text);
    textgen = parsedText.textgen;
    alignH = parsedText.alignH;
    alignV = parsedText.alignV;
    attVersion = parsedAttVersion;
    m_attributeType = parsedAttributeType;
    m_r2018OuterAnnotativeData = std::move(parsedOuterAnnotativeData);
    m_r2018OuterAnnotativeUnknown = parsedOuterAnnotativeUnknown;
    m_r2018OuterAnnotativeAppHandle = parsedOuterAnnotativeApp.ref;
    mtext = std::move(parsedMText);
    tag = std::move(parsedTag);
    m_fieldLength = parsedFieldLength;
    attribFlags = parsedAttribFlags;
    lockPosition = parsedLockPosition;
    prompt = std::move(parsedPrompt);
    styleH = parsedStyleH;
    return true;
}

bool DRW_Attdef::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           std::uint32_t bs, dwgBufferW *strBuf,
                           dwgBufferW *handleBuf) {
  (void)bs;
  if (buf == nullptr || m_fieldLength < 0 ||
      m_fieldLength > std::numeric_limits<std::uint16_t>::max() ||
      (version >= DRW::AC1024 && version < DRW::AC1032 &&
       (attVersion != 0 || mtext || !m_r2018OuterAnnotativeData.empty() ||
        m_r2018OuterAnnotativeAppHandle != 0 ||
        !m_r2018OuterAnnotativeAppIdName.empty())))
    return false;
  const std::uint8_t attributeType =
      (m_attributeType == 0) ? 1 : m_attributeType;
  if (version >= DRW::AC1032 && attributeType != 1 && attributeType != 4)
    return false;
  const bool hasEmbeddedMText = version >= DRW::AC1032 && attributeType != 1;
  if (hasEmbeddedMText && !mtext)
    return false;
  if ((!hasEmbeddedMText && (!m_r2018OuterAnnotativeData.empty() ||
                             m_r2018OuterAnnotativeUnknown != 0 ||
                             m_r2018OuterAnnotativeAppHandle != 0 ||
                             !m_r2018OuterAnnotativeAppIdName.empty())) ||
      (hasEmbeddedMText && m_r2018OuterAnnotativeData.empty() &&
       (m_r2018OuterAnnotativeUnknown != 0 ||
        m_r2018OuterAnnotativeAppHandle != 0 ||
        !m_r2018OuterAnnotativeAppIdName.empty())) ||
      m_r2018OuterAnnotativeData.size() >
          std::numeric_limits<std::uint16_t>::max())
    return false;

  dwgBufferW *const bodyTarget = buf;
  dwgBufferW *const stringTarget = strBuf != nullptr ? strBuf : bodyTarget;
  dwgBufferW *const handleTarget =
      handleBuf != nullptr ? handleBuf : bodyTarget;
  try {
    dwgBufferW bodyStage = *bodyTarget;
    std::optional<dwgBufferW> stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (stringTarget != bodyTarget) {
      stringStageStorage.emplace(*stringTarget);
      stringStage = &*stringStageStorage;
    }
    std::optional<dwgBufferW> handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (handleTarget == bodyTarget) {
      handleStage = &bodyStage;
    } else if (handleTarget == stringTarget) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*handleTarget);
      handleStage = &*handleStageStorage;
    }

    ScopedDwgStagedLegacyEntityLinks legacyLinks(bodyTarget, handleTarget, &bodyStage, handleStage);
    if (!legacyLinks.valid()) return false;
    buf = &bodyStage;
    strBuf = strBuf != nullptr ? stringStage : nullptr;
    handleBuf = handleBuf != nullptr ? handleStage : nullptr;
    struct ObjectTypeRollback {
      decltype(oType) &value;
      decltype(oType) original;
      bool committed{false};
      ~ObjectTypeRollback() {
        if (!committed)
          value = original;
      }
    } typeRollback{oType, oType};
    oType = 3; // ATTDEF class id — see dwgreader.cpp:1185
    if (!encodeDwgCommon(version, buf))
      return false;

    // TEXT-body section — identical layout to DRW_Attrib::encodeDwg.
    buf->putRawChar8(0);
    buf->putRawDouble(basePoint.z);
    buf->putRawDouble(basePoint.x);
    buf->putRawDouble(basePoint.y);
    buf->putDefaultDouble(basePoint.x, secPoint.x);
    buf->putDefaultDouble(basePoint.y, secPoint.y);
    buf->putExtrusion(extPoint, /*b_R2000_style=*/true);
    buf->putThickness(thickness, /*b_R2000_style=*/true);
    buf->putRawDouble(oblique / ARAD);
    buf->putRawDouble(angle / ARAD);
    buf->putRawDouble(height);
    buf->putRawDouble(widthscale);
    dwgBufferW *sb = strBuf ? strBuf : buf;
    sb->putVariableText(version, text);
    buf->putBitShort(static_cast<std::uint16_t>(textgen));
    buf->putBitShort(static_cast<std::uint16_t>(alignH));
    buf->putBitShort(static_cast<std::uint16_t>(alignV));

    if (version >= DRW::AC1024) {
      buf->putRawChar8(hasEmbeddedMText && attVersion == 0 ? 1 : attVersion);
    }
    if (version >= DRW::AC1032) {
      buf->putRawChar8(attributeType);
    }

    dwgBufferW embeddedHandles;
    if (hasEmbeddedMText) {
      if (!encodeEmbeddedMTextDwg(version, buf, strBuf, &embeddedHandles,
                                  *mtext))
        return false;
      buf->putBitShort(
          static_cast<std::uint16_t>(m_r2018OuterAnnotativeData.size()));
      for (std::uint8_t byte : m_r2018OuterAnnotativeData)
        buf->putRawChar8(byte);
      if (!m_r2018OuterAnnotativeData.empty())
        buf->putBitShort(m_r2018OuterAnnotativeUnknown);
    }

    sb->putVariableText(version, tag);
    buf->putBitShort(static_cast<std::uint16_t>(m_fieldLength));
    buf->putRawChar8(attribFlags);
    if (version >= DRW::AC1021) {
      buf->putBit(lockPosition ? 1 : 0);
    }

    // ATTDEF adds prompt between flags and handle stream
    sb->putVariableText(version, prompt);

    if (!encodeDwgEntHandle(version, buf, handleBuf))
      return false;

    dwgHandle sH;
    std::uint32_t sref = (styleH.ref == 0) ? 0x13 : styleH.ref;
    sH.code = 5;
    sH.ref = sref;
    sH.size = 0;
    if (sref != 0) {
      std::uint32_t t = sref;
      while (t != 0) {
        t >>= 8;
        ++sH.size;
      }
    }
    dwgBufferW *hb = handleBuf ? handleBuf : buf;
    appendBitBuffer(hb, embeddedHandles);
    if (hasEmbeddedMText && !m_r2018OuterAnnotativeData.empty())
      putHardPointerHandle(hb, m_r2018OuterAnnotativeAppHandle == 0
                                   ? DRW::DwgAcadAppIdHandle
                                   : m_r2018OuterAnnotativeAppHandle);
    hb->putHandle(sH);
    if (!buf->isGood() || !sb->isGood() || !hb->isGood() ||
        !stringStage->isGood() || !handleStage->isGood())
      return false;
    bodyTarget->swap(bodyStage);
    if (stringTarget != bodyTarget)
      stringTarget->swap(*stringStageStorage);
    if (handleTarget != bodyTarget && handleTarget != stringTarget)
      handleTarget->swap(*handleStageStorage);
    typeRollback.committed = true;
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}

bool DRW_MText::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    const auto appendMTextChunk = [this, &reader](bool decodeWholeText) {
        // The record owns strData only until the next readRec(). Append it
        // directly into the MTEXT owner instead of first allocating a
        // temporary string for every physical group-1/group-3 chunk.
        const std::string_view chunk = reader->getStringView();
        const auto& budget = reader->retainedByteBudget();
        const std::size_t maxSize =
            (std::numeric_limits<std::size_t>::max)();
        if (chunk.size() > maxSize - text.size()) {
            if (budget != nullptr)
                budget->reject();
            return false;
        }
        const std::size_t nextSize = text.size() + chunk.size();
        // Each code-1 conversion walks the accumulated prefix. Charge those
        // deterministic source-byte visits cumulatively before appending or
        // decoding; code-3 chunks are assembled once and are not charged here.
        if (decodeWholeText && !reader->chargeDecodeWork(nextSize))
            return false;
        if (budget == nullptr) {
            if (m_dxfRetainedTextLease
                && !m_dxfRetainedTextLease->bind(nullptr, text.size()))
                return false;
            text.append(chunk.data(), chunk.size());
            if (decodeWholeText)
                text = reader->toUtf8MTextString(text);
            return true;
        }

        if (!m_dxfRetainedTextLease) {
            m_dxfRetainedTextLease =
                std::make_shared<DxfReadRetainedLease>(budget);
        }
        if (!m_dxfRetainedTextLease->bind(budget, text.size()))
            return false;

        if (decodeWholeText && nextSize > maxSize / 5u) {
            budget->reject();
            return false;
        }

        // Keep the full assembled text charged to its owning MTEXT value
        // across physical record boundaries and through callback publication.
        // Code 1 also converts the entire accumulated prefix by value: reserve
        // one input copy plus the maximum four-byte-per-source-byte output
        // before the codec allocates either representation.
        const std::size_t previousSize = text.size();
        if (!m_dxfRetainedTextLease->resizeTo(nextSize))
            return false;
        const std::size_t decodeBytes = decodeWholeText ? nextSize * 5u : 0u;
        DxfReadRetainedReservation decodeReservation(budget, decodeBytes);
        if (decodeWholeText && !decodeReservation.reserved()) {
            (void)m_dxfRetainedTextLease->resizeTo(previousSize);
            return false;
        }

        try {
            text.append(chunk.data(), chunk.size());
        } catch (...) {
            (void)m_dxfRetainedTextLease->resizeTo(previousSize);
            throw;
        }
        if (!decodeWholeText)
            return true;

        std::string decoded;
        try {
            decoded = reader->toUtf8MTextString(text);
        } catch (...) {
            // The converter's by-value input and partial output are gone as
            // stack unwinds. The assembled raw text remains charged to this
            // entity until it is destroyed or successfully replaced.
            throw;
        }

        const std::size_t decodedOutputBound = nextSize * 4u;
        if (decoded.size() > decodedOutputBound) {
            budget->reject();
            return false;
        }
        if (!decodeReservation.resize(decoded.size())) {
            budget->reject();
            return false;
        }
        text.swap(decoded);
        decoded.clear(); // the replaced raw text is no longer logically live
        // Transfer the already-reserved output bytes to the entity's lifetime
        // lease while releasing the superseded raw assembly charge.
        return m_dxfRetainedTextLease->adopt(decodeReservation);
    };

    if (code == 101) {
        const std::string_view marker = reader->getStringView();
        if (marker == "Embedded Object") {
            // This marker has host-specific meaning. For a standalone MTEXT
            // it starts the R2018 column-object grammar; ATTRIB/ATTDEF set
            // their own embedded-MTEXT mode before forwarding any payload.
            m_dxfOrientationScope.mode =
                DxfOrientationScope::Mode::StandaloneColumnObject;
            m_r2018DxfColumnContextPresent = true;
        }
        return true;
    }
    if (m_dxfOrientationScope.mode
        == DxfOrientationScope::Mode::StandaloneColumnObject) {
        if (code >= 1000) {
            // XDATA follows the embedded object in some producer profiles;
            // it belongs to the outer MTEXT entity, not its column object.
            m_dxfOrientationScope.mode = DxfOrientationScope::Mode::Main;
        } else {
            const auto readFiniteDouble = [&reader](double& target) {
                target = reader->getDouble();
                return std::isfinite(target);
            };
            const auto readPointComponent = [&reader](double& target,
                                                       std::uint8_t& mask,
                                                       std::uint8_t bit) {
                if ((mask & bit) != 0)
                    return false;
                const double component = reader->getDouble();
                if (!std::isfinite(component))
                    return false;
                target = component;
                mask = static_cast<std::uint8_t>(mask | bit);
                return true;
            };
            int value = 0;
            switch (code) {
            case 70:
                if (m_dxfOrientationScope.attachmentSeen
                    || !readDxfIntInRange(reader, 1, 9, value))
                    return false;
                m_r2018Attachment = value;
                m_dxfOrientationScope.attachmentSeen = true;
                return true;
            case 10:
                return readPointComponent(m_r2018XAxisDir.x,
                    m_dxfOrientationScope.directionComponents, 1u);
            case 20:
                return readPointComponent(m_r2018XAxisDir.y,
                    m_dxfOrientationScope.directionComponents, 2u);
            case 30:
                return readPointComponent(m_r2018XAxisDir.z,
                    m_dxfOrientationScope.directionComponents, 4u);
            case 11:
                return readPointComponent(m_r2018InsertionPoint.x,
                    m_dxfOrientationScope.insertionComponents, 1u);
            case 21:
                return readPointComponent(m_r2018InsertionPoint.y,
                    m_dxfOrientationScope.insertionComponents, 2u);
            case 31:
                return readPointComponent(m_r2018InsertionPoint.z,
                    m_dxfOrientationScope.insertionComponents, 4u);
            case 40:
                if (m_dxfOrientationScope.rectangleWidthSeen
                    || !readFiniteDouble(m_r2018RectWidth))
                    return false;
                m_dxfOrientationScope.rectangleWidthSeen = true;
                return true;
            case 41:
                if (m_dxfOrientationScope.rectangleHeightSeen
                    || !readFiniteDouble(m_r2018RectHeight))
                    return false;
                m_dxfOrientationScope.rectangleHeightSeen = true;
                return true;
            case 42:
                if (m_dxfOrientationScope.totalWidthSeen
                    || !readFiniteDouble(m_r2018ExtentsWidth))
                    return false;
                m_dxfOrientationScope.totalWidthSeen = true;
                return true;
            case 43:
                if (m_dxfOrientationScope.totalHeightSeen
                    || !readFiniteDouble(m_r2018ExtentsHeight))
                    return false;
                m_dxfOrientationScope.totalHeightSeen = true;
                return true;
            case 44:
                if (m_dxfOrientationScope.columnWidthSeen
                    || !readFiniteDouble(m_r2018ColumnWidth))
                    return false;
                m_dxfOrientationScope.columnWidthSeen = true;
                return true;
            case 45:
                if (m_dxfOrientationScope.columnGutterSeen
                    || !readFiniteDouble(m_r2018ColumnGutter))
                    return false;
                m_dxfOrientationScope.columnGutterSeen = true;
                return true;
            case 46: {
                double heightValue = 0.0;
                if (m_r2018ColumnHeights.size()
                        >= static_cast<std::size_t>(kMaxMTextColumnHeights)
                    || (m_dxfOrientationScope.columnCountSeen
                        && m_r2018ColumnHeights.size()
                            >= static_cast<std::size_t>(m_r2018ColumnCount))
                    || !readFiniteDouble(heightValue))
                    return false;
                m_r2018ColumnHeights.push_back(heightValue);
                return true;
            }
            case 71:
                if (m_dxfOrientationScope.columnTypeSeen
                    || !readDxfIntInRange(reader, 1, 2, value))
                    return false;
                m_r2018ColumnType = static_cast<std::uint16_t>(value);
                m_dxfOrientationScope.columnTypeSeen = true;
                return true;
            case 72:
                if (m_dxfOrientationScope.columnCountSeen
                    || !readDxfIntInRange(reader, 0,
                        kMaxMTextColumnHeights, value))
                    return false;
                m_r2018ColumnCount = value;
                m_dxfOrientationScope.columnCountSeen = true;
                return m_r2018ColumnHeights.size()
                    <= static_cast<std::size_t>(m_r2018ColumnCount);
            case 73:
                if (m_dxfOrientationScope.autoHeightSeen
                    || !readDxfBool(reader, m_r2018ColumnAutoHeight))
                    return false;
                m_dxfOrientationScope.autoHeightSeen = true;
                return true;
            case 74:
                if (m_dxfOrientationScope.flowReversedSeen
                    || !readDxfBool(reader, m_r2018ColumnFlowReversed))
                    return false;
                m_dxfOrientationScope.flowReversedSeen = true;
                return true;
            default:
                // A marker-scoped whitelist is intentional: treating an
                // unknown nested field as a main MTEXT group can mutate the
                // entity while silently losing the column-object meaning.
                return false;
            }
        }
    }
    switch (code) {
    case 1:
        if (!appendMTextChunk(true))
            return false;
        break;
    case 11:
        hasXAxisVec = true;
        m_dxfOrientationSeen = true;
        m_dxfOrientationSnapshotValid = false;
        return DRW_Text::parseCode(code, reader);
    case 3:
        if (!appendMTextChunk(false))
            return false;
        break;
    case 44:
        interlin = reader->getDouble();
        break;
    case 50: // djm: per dxf docs, last of code 11 or code 50 prevails
        hasXAxisVec = false;
        m_dxfOrientationSeen = true;
        m_dxfOrientationSnapshotValid = false;
        angle = reader->getDouble();
        break;
    case 73: {
        const int value = reader->getInt32();
        if (value < 0 || value > std::numeric_limits<std::uint16_t>::max())
            return false;
        linespacingStyle = static_cast<std::uint16_t>(value);
        break;
    }
    // MTEXT groups 42 and 43 are read-only computed values in the main
    // entity context. The R2018 Embedded Object scope above has separate
    // meanings for these codes (column-object total extents) and retains
    // those values there; don't let optional main-context copies populate
    // the column-only fields.
    case 42:
    case 43:
        (void)reader->getDouble();
        break;
    // Defined height, R2007+. There was no case for it anywhere in the
    // MTEXT -> TEXT -> LINE -> POINT -> ENTITY chain, so it fell to the
    // default and the value was gone -- on the ATTRIB/ATTDEF embedded object
    // too, since DRW_Attrib::parseCode routes MTEXT codes through here.
    case 46:
        m_definedHeight = reader->getDouble();
        m_definedHeightPresent = true;
        break;
    case 45:
        m_backgroundScale = reader->getDouble();
        break;
    case 63:
        m_backgroundColor = reader->getInt32();
        m_backgroundColorDwgMethod = 0xFFu;
        m_backgroundColorDwgFlags = 0u;
        m_backgroundColorDwgIndex = 0u;
        m_backgroundColorDwgMetadataPresent = false;
        break;
    case 90:
        m_backgroundFlags = reader->getInt32();
        break;
    // 63 is an ACI index and 421 a 24-bit true colour: two groups a file can
    // carry at the same time, which the reference in fact calls for. Both used
    // to land in m_backgroundColor, so whichever came last won and was then
    // read back as the wrong kind of colour.
    case 421:
        m_backgroundColorTrue = reader->getInt32();
        m_backgroundTrueColor = m_backgroundColorTrue;
        m_backgroundColorDwgMethod = 0xFFu;
        m_backgroundColorDwgFlags = 0u;
        m_backgroundColorDwgIndex = 0u;
        m_backgroundColorDwgMetadataPresent = false;
        break;
    case 431:
        m_backgroundColorDwgMethod = 0xFFu;
        m_backgroundColorDwgFlags = 0u;
        m_backgroundColorDwgIndex = 0u;
        m_backgroundColorDwgMetadataPresent = false;
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedBackgroundColorNameBytes,
                m_backgroundColorName, reader->getUtf8String()))
            return false;
        break;
    case 441:
        m_backgroundTransparency = reader->getInt32();
        break;
    default:
        return DRW_Text::parseCode(code, reader);
    }

    return true;
}
