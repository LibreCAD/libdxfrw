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
#line 53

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
// TEXT, ATTRIB and ATTDEF share the same R2000+ text body (ODA 20.4.3–5).
void writeDwgTextBody(DRW::Version version, dwgBufferW& body,
                      dwgBufferW& strings, const DRW_Text& text) {
    body.putRawChar8(0); // Emit all optional fields.
    body.putRawDouble(text.basePoint.z);
    body.putRawDouble(text.basePoint.x);
    body.putRawDouble(text.basePoint.y);
    body.putDefaultDouble(text.basePoint.x, text.secPoint.x);
    body.putDefaultDouble(text.basePoint.y, text.secPoint.y);
    body.putExtrusion(text.extPoint, true);
    body.putThickness(text.thickness, true);
    body.putRawDouble(text.oblique / ARAD);
    body.putRawDouble(text.angle / ARAD);
    body.putRawDouble(text.height);
    body.putRawDouble(text.widthscale);
    strings.putVariableText(version, text.text);
    body.putBitShort(static_cast<std::uint16_t>(text.textgen));
    body.putBitShort(static_cast<std::uint16_t>(text.alignH));
    body.putBitShort(static_cast<std::uint16_t>(text.alignV));
}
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
    if (parsedAlignH > DRW_Text::HFit || parsedAlignV > DRW_Text::VTop)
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

  buf->putBitShort(mtext.linespacingStyle); // line spacing style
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
    // Both group 101 and the historical group 100 can introduce one
    // R2018 embedded MTEXT payload (ODA §20.4.4).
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
    const auto sourceVersion = reader->getSourceVersion();
    const bool legacy = sourceVersion != DRW::UNKNOWNV && sourceVersion < DRW::AC1032;
    if (code == 100 || code == 101) {
        const auto sub = reader->getStringView();
        if (sub == "Embedded Object") {
            if (mtext || !resolveLegacyEmbeddedHeader())
                return false;
            mtext = std::make_unique<DRW_MText>();
            if (attVersion == 0) attVersion = 1;
            mtext->m_dxfOrientationScope.mode =
                DRW_MText::DxfOrientationScope::Mode::EmbeddedAttributeMText;
            dxfInAttributeSubclass = false;
            return true;
        }
        if (code == 101)
            return true;
        if (sub == "AcDbXrecord") {
            if (!dxfInAttributeSubclass || dxfInAttributeXrecord
                || hasDxfXrecord || mtext
                || (sourceVersion != DRW::UNKNOWNV
                    && sourceVersion < DRW::AC1018))
                return false;
            dxfInAttributeSubclass = false;
            dxfInAttributeXrecord = true;
            return true;
        }
        // Group 71 within MTEXT is its attachment point. The host
        // subclass sets the multiline attribute type.
        dxfInAttributeSubclass = sub == "AcDbAttribute" || sub == "AcDbAttributeDefinition";
        if (dxfInAttributeSubclass && mtext)
            m_attributeType = sub == "AcDbAttribute" ? 2 : 4;
        if (dxfInAttributeSubclass && !mtext && legacy) {
            m_dxfLegacyAttributeHeader = {};
            m_dxfLegacyAttributeHeader.active = true;
            m_dxfLegacyAttributeHeader.textgen = textgen;
            m_dxfLegacyAttributeHeader.alignH = static_cast<int>(alignH);
        }
        return true;
    }
    if (dxfInAttributeSubclass && !mtext) {
        // Legacy TEXT alignment and generation remain live until a
        // subsequent marker confirms this was a multiline header.
        if (legacy) {
            if (code == 71) {
                m_dxfLegacyAttributeHeader.candidateType = reader->getInt32();
                m_dxfLegacyAttributeHeader.typeSeen = true;
            } else if (code == 72) {
                m_dxfLegacyAttributeHeader.horizontalSeen = true;
            }
        } else if (code == 71) {
            const int value = reader->getInt32();
            if (value < 0 || value > std::numeric_limits<std::uint8_t>::max())
                return false;
            m_attributeType = static_cast<std::uint8_t>(value);
            return true;
        } else if (code == 72) {
            (void)reader->getInt32();
            return true;
        }
    }
    if (mtext) {
        // Keep XDATA and the attribute tail on the host. Group 3
        // continues MTEXT until the attribute subclass begins.
        if (code >= 1000 && code <= 1071)
            return DRW_Entity::parseCode(code, reader);
        const bool hostField = code == 2 || code == 3 || code == 70
            || code == 73 || code == 74 || code == 280;
        if (!dxfInAttributeSubclass || !hostField)
            return mtext->parseCode(code, reader);
    }
    switch (code) {
    case 2:
        return replaceDxfRetainedStringField(reader, m_dxfRetainedTagBytes, tag,
                                             reader->getUtf8String());
    case 70:
        attribFlags = reader->getInt32();
        break;
    case 73:
        // AcDbAttribute code 73 = field length (obsolete); NOT the vertical
        // alignment from AcDbText (which is code 73 in TEXT but 74 in ATTRIB).
        m_fieldLength = reader->getInt32();
        break;
    case 74: {
        // AcDbAttribute vertical alignment (code 74); TEXT uses code 73 for
        // this but ATTRIB moves it here to free code 73 for field length.
        int value = 0;
        if (!readDxfIntInRange(reader, VBaseLine, VTop, value))
            return false;
        alignV = static_cast<VAlign>(value);
        break;
    }
    case 280:
        // Lock position flag (R2010+ DXF group code)
        lockPosition = reader->getInt32() != 0;
        break;
    default:
        return DRW_Text::parseCode(code, reader);
    }
    return true;
}

bool DRW_Text::encodeDwg(DRW::Version version, dwgBufferW *buf,
                         std::uint32_t bs, dwgBufferW *strBuf,
                         dwgBufferW *handleBuf) {
  (void)bs;
  if (buf == nullptr || !drwHasDwgTextAlignmentElevation(*this))
    return false;

  drw_detail::DwgBodyWriter body(buf, strBuf, handleBuf, oType);
  if (!body.good())
    return false;
  buf = body.body();
  strBuf = body.strings();
  handleBuf = body.handles();
  dwgBufferW *const stringStage = strBuf != nullptr ? strBuf : buf;
  dwgBufferW *const handleStage = handleBuf != nullptr ? handleBuf : buf;
  try {
    oType = 1; // TEXT class id — see dwgreader.cpp:1208
    if (!encodeDwgCommon(version, buf))
      return false;

    writeDwgTextBody(version, *buf, *stringStage, *this);

    if (!encodeDwgEntHandle(version, buf, handleBuf))
      return false;

    // styleH — hard pointer to STYLE table record.  Default points at
    // the STANDARD textstyle (handle 0x13) if caller hasn't set one.
    dwgHandle sH;
    std::uint32_t sref = (styleH.ref == 0) ? 0x13 : styleH.ref;
    sH.code = 5; // hard pointer
    sH.ref = sref;
    sH.size = 0;
    if (sref != 0) {
      std::uint32_t t = sref;
      while (t != 0) {
        t >>= 8;
        ++sH.size;
      }
    }
    (handleBuf ? handleBuf : buf)->putHandle(sH);
    if (!buf->isGood() || !stringStage->isGood() || !handleStage->isGood())
      return false;

    return body.commit();
  } catch (const std::bad_alloc &) {
    return false;
  }
}

bool DRW_Text::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    dwgBuffer *sourceBuf = buf;
    const auto fail = drw_detail::beginDwgEntityRead(sourceBuf, [this]() { resetDwgState(); });
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    buf = &bodyProbe;
    dwgBuffer sBuff = bodyProbe.forkIndependent();
    dwgBuffer *sBuf = version > DRW::AC1018 ? &sBuff : buf;
    if (!DRW_Entity::parseDwg(version, buf, sBuf, bs))
        return fail();
    DRW_DBG("\nParsing TEXT body\n");

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::uint64_t stringEndBit = bodyEndBit;
    if (version > DRW::AC1021) {
        std::uint64_t ignoredBodyEndBit = 0;
        if (!entityBodyDataEndBit(*sBuf, version, objSize,
                                  ignoredBodyEndBit, &stringEndBit))
            return fail();
    }

    DwgTextBodyData parsed;
    if (!readBoundedDwgTextBody(version, *buf, *sBuf, bodyEndBit,
                                currentDwgBit(sBuf), stringEndBit, parsed)
        || currentDwgBit(buf) > bodyEndBit
        || currentDwgBit(sBuf) > stringEndBit)
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs, handleEndBit))
        return fail();
    dwgBuffer handleProbe = buf->forkIndependent();
    dwgHandle parsedStyleH;
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true, handleEndBit)
        || !readBoundedDwgHandle(handleProbe, handleEndBit, 0, false, parsedStyleH)
        || !handleProbe.isGood() || !sBuf->isGood())
        return fail();

    *sourceBuf = handleProbe;
    basePoint = parsed.basePoint;
    secPoint = parsed.secPoint;
    extPoint = parsed.extPoint;
    thickness = parsed.thickness;
    oblique = parsed.oblique;
    angle = parsed.angle;
    height = parsed.height;
    widthscale = parsed.widthscale;
    text = std::move(parsed.text);
    textgen = parsed.textgen;
    alignH = parsed.alignH;
    alignV = parsed.alignV;
    styleH = parsedStyleH;
    DRW_DBG("text style Handle: "); DRW_DBGHL(styleH.code, styleH.size, styleH.ref);
    DRW_DBG("\n");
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

bool DRW_Attrib::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    // ATTDEF uses the same body with a distinct multiline type and a prompt.
    auto* definition = dynamic_cast<DRW_Attdef*>(this);
    UTF8STRING* definitionPrompt = definition ? &definition->prompt : nullptr;
    if (definitionPrompt)
        definitionPrompt->clear();
    dwgBuffer *sourceBuf = buf;
    const auto fail = drw_detail::beginDwgEntityRead(sourceBuf, [this]() { resetAttribDwgState(); });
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
    if (definitionPrompt)
        DRW_DBG("\n***************************** parsing attdef *********************************************\n");
    else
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
        if (parsedAttributeType != 1
            && parsedAttributeType != (definitionPrompt ? 4 : 2))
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
            if (!definitionPrompt)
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
    if (!readBoundedBitShort(*buf, bodyEndBit, parsedFieldLength)
        || !readBoundedRawChar8(*buf, bodyEndBit, parsedAttribFlags))
        return fail();

    // lockPosition (DXF 280) appears since R2007 (AC1021) per ODA §20.4.x /
    // ACadSharp.  Read gate lowered AC1024->AC1021 so R2007/8/9 imports keep
    // it.  The writer emits the matching bit for AC1021 and later;
    // parseDwgEntHandle repositions to objSize for version>AC1018 before
    // consuming the handle stream.
    if (version >= DRW::AC1021) {
        if (!readBoundedBit(*buf, bodyEndBit, parsedLockPosition))
            return fail();
    }

    // ODA §20.4.5 adds a second RC after the inherited ATTRIB fields.
    // Older libdxfrw records have just 0–7 alignment bits before the strings.
    const bool nativeDefinition = definitionPrompt && version >= DRW::AC1024
        && currentDwgBit(buf) + 8u <= bodyEndBit;
    // ODA retains nonzero versions on resave. This class has no separate
    // field for that byte, so do not present them as version zero.
    std::uint8_t definitionVersion = 0;
    if (nativeDefinition
        && (!readBoundedRawChar8(*buf, bodyEndBit, definitionVersion)
            || definitionVersion != 0 || bodyEndBit - currentDwgBit(buf) >= 8u))
        return fail();

    UTF8STRING parsedPrompt;
    if (definitionPrompt
        && (version <= DRW::AC1018 || stringStartBit < stringEndBit)
        && !readBoundedVariableText(*sBuf, stringEndBit, version, parsedPrompt))
        return fail();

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

    // Native ATTDEF and multiline ATTRIB place the inherited TEXT style
    // before the embedded MTEXT handle stream.
    dwgHandle parsedStyleH;
    auto readStyle = [&] {
        return readBoundedDwgHandle(handleProbe, handleEndBit, 0, false, parsedStyleH);
    };
    const bool earlyStyle = nativeDefinition || (hasEmbeddedMText && !definitionPrompt);
    if (earlyStyle && !readStyle())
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

    if ((!earlyStyle && !readStyle())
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
    if (definitionPrompt)
        *definitionPrompt = std::move(parsedPrompt);
    styleH = parsedStyleH;
    if (!definitionPrompt) {
        DRW_DBG("text style Handle: "); DRW_DBGHL(styleH.code, styleH.size, styleH.ref); DRW_DBG("\n");
    }
    return true;
}

bool DRW_Attrib::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           std::uint32_t bs, dwgBufferW *strBuf,
                           dwgBufferW *handleBuf) {
  (void)bs;
  const auto* definition = dynamic_cast<const DRW_Attdef*>(this);
  if (buf == nullptr || m_fieldLength < 0 ||
      m_fieldLength > std::numeric_limits<std::uint16_t>::max() ||
      (version >= DRW::AC1024 && version < DRW::AC1032 &&
       (attVersion != 0 || mtext || !m_r2018OuterAnnotativeData.empty() ||
        m_r2018OuterAnnotativeAppHandle != 0 ||
        !m_r2018OuterAnnotativeAppIdName.empty())))
    return false;
  const std::uint8_t attributeType =
      (m_attributeType == 0) ? 1 : m_attributeType;
  if (version >= DRW::AC1032 && attributeType != 1
      && attributeType != (definition ? 4 : 2))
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

  drw_detail::DwgBodyWriter body(buf, strBuf, handleBuf, oType);
  if (!body.good())
    return false;
  buf = body.body();
  strBuf = body.strings();
  handleBuf = body.handles();
  dwgBufferW *const stringStage = strBuf != nullptr ? strBuf : buf;
  dwgBufferW *const handleStage = handleBuf != nullptr ? handleBuf : buf;
  try {
    oType = definition ? 3 : 2; // ATTDEF / ATTRIB class id
    if (!encodeDwgCommon(version, buf))
      return false;

    writeDwgTextBody(version, *buf, *stringStage, *this);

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
    stringStage->putVariableText(version, tag); // tag TV
    buf->putBitShort(static_cast<std::uint16_t>(m_fieldLength));
    buf->putRawChar8(attribFlags); // flags RC
    if (version >= DRW::AC1021) {
      buf->putBit(lockPosition ? 1 : 0); // lock position B (R2007a+)
    }

    const bool nativeDefinition = definition && version >= DRW::AC1024
        && stringStage != buf && handleStage != buf && stringStage != handleStage;
    const bool earlyStyle = nativeDefinition || (hasEmbeddedMText && !definition);
    if (nativeDefinition)
      buf->putRawChar8(0); // ATTDEF version (ODA §20.4.5)
    if (definition)
      stringStage->putVariableText(version, definition->prompt);
    if (!encodeDwgEntHandle(version, buf, handleBuf))
      return false;

    const auto styleRef = styleH.ref ? styleH.ref : DRW::DwgStandardTextStyleHandle;
    if (earlyStyle)
      putHardPointerHandle(handleStage, styleRef);
    appendBitBuffer(handleStage, embeddedHandles);
    if (hasEmbeddedMText && !m_r2018OuterAnnotativeData.empty())
      putHardPointerHandle(handleStage, m_r2018OuterAnnotativeAppHandle == 0
                                   ? DRW::DwgAcadAppIdHandle
                                   : m_r2018OuterAnnotativeAppHandle);
    if (!earlyStyle)
      putHardPointerHandle(handleStage, styleRef);
    if (!buf->isGood() || !stringStage->isGood() || !handleStage->isGood())
      return false;
    return body.commit();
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

bool DRW_Attdef::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs) {
    prompt.clear();
    m_dxfRetainedPromptBytes = 0u;
    return DRW_Attrib::parseDwg(version, buf, bs);
}

bool DRW_Attdef::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           std::uint32_t bs, dwgBufferW *strBuf,
                           dwgBufferW *handleBuf) {
  return DRW_Attrib::encodeDwg(version, buf, bs, strBuf, handleBuf);
}

namespace {
bool appendMTextChunk(dxfReader& reader, std::string& text,
                      std::shared_ptr<DxfReadRetainedLease>& lease, bool decodeWholeText) {
    // The record owns strData only until the next readRec(). Append it
    // directly into the MTEXT owner instead of first allocating a
    // temporary string for every physical group-1/group-3 chunk.
    const std::string_view chunk = reader.getStringView();
    const auto& budget = reader.retainedByteBudget();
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
    if (decodeWholeText && !reader.chargeDecodeWork(nextSize))
        return false;
    if (budget == nullptr) {
        if (lease
            && !lease->bind(nullptr, text.size()))
            return false;
        text.append(chunk.data(), chunk.size());
        if (decodeWholeText)
            text = reader.toUtf8MTextString(text);
        return true;
    }

    if (!lease) {
        lease =
            std::make_shared<DxfReadRetainedLease>(budget);
    }
    if (!lease->bind(budget, text.size()))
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
    if (!lease->resizeTo(nextSize))
        return false;
    const std::size_t decodeBytes = decodeWholeText ? nextSize * 5u : 0u;
    DxfReadRetainedReservation decodeReservation(budget, decodeBytes);
    if (decodeWholeText && !decodeReservation.reserved()) {
        (void)lease->resizeTo(previousSize);
        return false;
    }

    try {
        text.append(chunk.data(), chunk.size());
    } catch (...) {
        (void)lease->resizeTo(previousSize);
        throw;
    }
    if (!decodeWholeText)
        return true;

    // A conversion exception leaves the raw text charged to its owner.
    auto decoded = reader.toUtf8MTextString(text);
    if (decoded.size() > nextSize * 4u || !decodeReservation.resize(decoded.size())) {
        budget->reject();
        return false;
    }
    text.swap(decoded);
    decoded.clear();
    return lease->adopt(decodeReservation);
}

// Standalone R2018 columns reuse main MTEXT group codes. Each scalar
// and point component has its own presence bit within this scope.
template<class Scope>
bool readMTextColumn(DRW_MText& m, Scope& scope, int code,
                     const std::unique_ptr<dxfReader>& reader) {
    const auto scalar = [&](bool& seen, double& field) {
        if (seen)
            return false;
        field = reader->getDouble();
        seen = std::isfinite(field);
        return seen;
    };
    const auto flag = [&](bool& seen, bool& field) {
        if (seen || !readDxfBool(reader, field))
            return false;
        seen = true;
        return true;
    };
    int value = 0;
    switch (code) {
    case 10: case 20: case 30:
    case 11: case 21: case 31: {
        const bool axis = code % 10 == 0;
        auto& mask = axis ? scope.directionComponents : scope.insertionComponents;
        auto& point = axis ? m.m_r2018XAxisDir : m.m_r2018InsertionPoint;
        const unsigned bit = 1u << (code / 10 - 1);
        if (mask & bit)
            return false;
        const auto component = reader->getDouble();
        if (!std::isfinite(component))
            return false;
        if (code < 20)
            point.x = component;
        else if (code < 30)
            point.y = component;
        else
            point.z = component;
        mask = static_cast<std::uint8_t>(mask | bit);
        return true;
    }
    case 40: return scalar(scope.rectangleWidthSeen, m.m_r2018RectWidth);
    case 41: return scalar(scope.rectangleHeightSeen, m.m_r2018RectHeight);
    case 42: return scalar(scope.totalWidthSeen, m.m_r2018ExtentsWidth);
    case 43: return scalar(scope.totalHeightSeen, m.m_r2018ExtentsHeight);
    case 44: return scalar(scope.columnWidthSeen, m.m_r2018ColumnWidth);
    case 45: return scalar(scope.columnGutterSeen, m.m_r2018ColumnGutter);
    case 46: {
        auto& heights = m.m_r2018ColumnHeights;
        if (heights.size() >= kMaxMTextColumnHeights
            || (scope.columnCountSeen && heights.size() >= static_cast<std::size_t>(m.m_r2018ColumnCount)))
            return false;
        const double height = reader->getDouble();
        if (!std::isfinite(height))
            return false;
        heights.push_back(height);
        return true;
    }
    case 70:
        if (scope.attachmentSeen
            || !readDxfIntInRange(reader, 1, 9, value))
            return false;
        m.m_r2018Attachment = value;
        scope.attachmentSeen = true;
        return true;
    case 71:
        if (scope.columnTypeSeen
            || !readDxfIntInRange(reader, 1, 2, value))
            return false;
        m.m_r2018ColumnType = static_cast<std::uint16_t>(value);
        scope.columnTypeSeen = true;
        return true;
    case 72:
        if (scope.columnCountSeen
            || !readDxfIntInRange(reader, 0,
                kMaxMTextColumnHeights, value))
            return false;
        m.m_r2018ColumnCount = value;
        scope.columnCountSeen = true;
        return m.m_r2018ColumnHeights.size()
            <= static_cast<std::size_t>(m.m_r2018ColumnCount);
    case 73: return flag(scope.autoHeightSeen, m.m_r2018ColumnAutoHeight);
    case 74: return flag(scope.flowReversedSeen, m.m_r2018ColumnFlowReversed);
    default: return false;
    }
}
} // namespace

bool DRW_MText::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    if (code == 101) {
        if (reader->getStringView() == "Embedded Object") {
            m_dxfOrientationScope.mode = DxfOrientationScope::Mode::StandaloneColumnObject;
            m_r2018DxfColumnContextPresent = true;
        }
        return true;
    }
    if (m_dxfOrientationScope.mode == DxfOrientationScope::Mode::StandaloneColumnObject) {
        if (code < 1000)
            return readMTextColumn(*this, m_dxfOrientationScope, code, reader);
        // XDATA following the column object belongs to the outer entity.
        m_dxfOrientationScope.mode = DxfOrientationScope::Mode::Main;
    }
    switch (code) {
    case 1: case 3:
        return appendMTextChunk(*reader, text, m_dxfRetainedTextLease, code == 1);
    case 11: case 50:
        // The last direction or rotation tag wins.
        hasXAxisVec = code == 11;
        m_dxfOrientationSeen = true;
        m_dxfOrientationSnapshotValid = false;
        if (code == 11)
            return DRW_Text::parseCode(code, reader);
        // Embedded attribute MTEXT exposes only the winning orientation.
        // Standalone MTEXT retains the original vector for source inspection.
        if (m_dxfOrientationScope.mode == DxfOrientationScope::Mode::EmbeddedAttributeMText)
            secPoint = DRW_Coord(0, 0, 0);
        angle = reader->getDouble();
        break;
    case 44:
        interlin = reader->getDouble();
        break;
    case 73: {
        const int value = reader->getInt32();
        if (value < 0 || value > std::numeric_limits<std::uint16_t>::max())
            return false;
        linespacingStyle = static_cast<std::uint16_t>(value);
        break;
    }
    case 42: case 43:
        // Main-context extents are computed. Only columns retain them.
        (void)reader->getDouble();
        break;
    case 46:
        m_definedHeight = reader->getDouble();
        m_definedHeightPresent = true;
        break;
    case 45:
        m_backgroundScale = reader->getDouble();
        break;
    case 90:
        m_backgroundFlags = reader->getInt32();
        break;
    case 63: case 421: case 431:
        // ACI, true colour and name can coexist. Each replaces DWG provenance.
        if (code == 63)
            m_backgroundColor = reader->getInt32();
        else if (code == 421)
            m_backgroundTrueColor = m_backgroundColorTrue = reader->getInt32();
        m_backgroundColorDwgMethod = 0xFFu;
        m_backgroundColorDwgFlags = 0u;
        m_backgroundColorDwgIndex = 0u;
        m_backgroundColorDwgMetadataPresent = false;
        return code != 431 || replaceDxfRetainedStringField(
            reader, m_dxfRetainedBackgroundColorNameBytes, m_backgroundColorName,
            reader->getUtf8String());
    case 441:
        m_backgroundTransparency = reader->getInt32();
        break;
    default:
        return DRW_Text::parseCode(code, reader);
    }

    return true;
}
