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
class LightPreviewWriteScope final {
public:
    LightPreviewWriteScope(const dxfRW* writer, const DRW_Light* entity) noexcept
        : current{writer, entity, entity != nullptr
              && hasTypedProxyGraphics(*entity)
              && entity->proxyGraphicsProvenance().replayAuthorized,
              false, false, lightPreviewContext} { lightPreviewContext = &current; }
    ~LightPreviewWriteScope() noexcept { lightPreviewContext = current.previous; }
    LightPreviewWriteScope(const LightPreviewWriteScope&) = delete;
    LightPreviewWriteScope& operator=(const LightPreviewWriteScope&) = delete;
private:
    LightPreviewContext current;
};
}

namespace {
class WipeoutPreviewWriteScope final {
public:
    WipeoutPreviewWriteScope(const dxfRW* writer, const DRW_Wipeout* entity) noexcept
        : previous(wipeoutPreviewContext) { wipeoutPreviewContext = {writer, entity, true}; }
    ~WipeoutPreviewWriteScope() noexcept { wipeoutPreviewContext = previous; }
    WipeoutPreviewWriteScope(const WipeoutPreviewWriteScope&) = delete;
    WipeoutPreviewWriteScope& operator=(const WipeoutPreviewWriteScope&) = delete;
private:
    WipeoutPreviewContext previous;
};
}

namespace {
std::uint16_t dxfMTextLineSpacingStyle(std::uint16_t style) noexcept;
}
namespace {
bool embeddedMTextLegacyAngleWins(const DRW_MText& text) noexcept;
}
namespace {
bool isValidDxfRasterAdjustments(const DRW_Image& image) noexcept;
}
namespace {
bool hasR2018MTextColumns(const DRW_MText& mtext);
}
namespace {
bool isValidR2018MTextColumnState(const DRW_MText& mtext);
}
static bool arcAlignedDxfValue(const UTF8STRING& value, double fallback,
                               double& result);
namespace {
bool supportsUnderlayVersion(DRW::Version version, int kind) noexcept;
}

namespace {
std::uint16_t dxfMTextLineSpacingStyle(std::uint16_t style) noexcept{
    return style == 2u ? 2u : 1u;
}
}

namespace {
bool embeddedMTextLegacyAngleWins(const DRW_MText& text) noexcept{
    if (text.angle == 0.0 || text.secPoint.z != 0.0)
        return false;
    const double scale = std::max(std::abs(text.secPoint.x),
                                  std::abs(text.secPoint.y));
    if (scale == 0.0)
        return false;
    const double x = text.secPoint.x / scale;
    const double y = text.secPoint.y / scale;
    const double length = std::hypot(x, y);
    const double radians = std::remainder(text.angle, 360.0)
        * (std::acos(-1.0) / 180.0);
    constexpr double tolerance = 8.0 * std::numeric_limits<double>::epsilon();
    return std::abs(x / length - std::cos(radians)) > tolerance
        || std::abs(y / length - std::sin(radians)) > tolerance;
}
}

namespace {
bool isValidDxfRasterAdjustments(const DRW_Image& image) noexcept{
    return image.brightness >= 0 && image.brightness <= 100
        && image.contrast >= 0 && image.contrast <= 100
        && image.fade >= 0 && image.fade <= 100;
}
}

namespace {
bool hasR2018MTextColumns(const DRW_MText& mtext){
    return mtext.m_r2018DxfColumnContextPresent
        || mtext.m_r2018ColumnType != 0 || mtext.m_r2018ColumnCount != 0
        || mtext.m_r2018ColumnWidth != 0.0
        || mtext.m_r2018ColumnGutter != 0.0
        || mtext.m_r2018ColumnAutoHeight
        || mtext.m_r2018ColumnFlowReversed
        || !mtext.m_r2018ColumnHeights.empty();
}
}

namespace {
bool isValidR2018MTextColumnState(const DRW_MText& mtext){
    if (!hasR2018MTextColumns(mtext)
        || mtext.m_r2018ColumnType == 0
        || mtext.m_r2018ColumnType > 2
        || mtext.m_r2018ColumnCount < 0
        || mtext.m_r2018ColumnCount > 4096
        || mtext.m_r2018ColumnHeights.size() > 4096u
        || mtext.textgen < 1 || mtext.textgen > 9
        || !std::isfinite(mtext.basePoint.x)
        || !std::isfinite(mtext.basePoint.y)
        || !std::isfinite(mtext.basePoint.z)
        || !std::isfinite(mtext.secPoint.x)
        || !std::isfinite(mtext.secPoint.y)
        || !std::isfinite(mtext.secPoint.z)
        || !std::isfinite(mtext.angle)
        || !std::isfinite(mtext.m_r2018ColumnWidth)
        || !std::isfinite(mtext.m_r2018ColumnGutter)
        || !std::isfinite(mtext.m_r2018XAxisDir.x)
        || !std::isfinite(mtext.m_r2018XAxisDir.y)
        || !std::isfinite(mtext.m_r2018XAxisDir.z)
        || !std::isfinite(mtext.m_r2018InsertionPoint.x)
        || !std::isfinite(mtext.m_r2018InsertionPoint.y)
        || !std::isfinite(mtext.m_r2018InsertionPoint.z)
        || !std::isfinite(mtext.m_r2018RectWidth)
        || !std::isfinite(mtext.m_r2018RectHeight)
        || !std::isfinite(mtext.m_r2018ExtentsWidth)
        || !std::isfinite(mtext.m_r2018ExtentsHeight))
        return false;
    if ((mtext.m_r2018DxfColumnContextPresent
         || mtext.m_r2018IsNotAnnotative)
        && (mtext.m_r2018Attachment < 1 || mtext.m_r2018Attachment > 9
            || std::hypot(mtext.m_r2018XAxisDir.x,
                          mtext.m_r2018XAxisDir.y,
                          mtext.m_r2018XAxisDir.z) == 0.0))
        return false;
    for (const double height : mtext.m_r2018ColumnHeights) {
        if (!std::isfinite(height))
            return false;
    }
    if (mtext.m_r2018ColumnType == 1)
        return mtext.m_r2018ColumnCount > 0
            && !mtext.m_r2018ColumnAutoHeight
            && mtext.m_r2018ColumnHeights.empty();
    if (mtext.m_r2018ColumnAutoHeight)
        return mtext.m_r2018ColumnHeights.empty();
    return mtext.m_r2018ColumnCount > 0
        && mtext.m_r2018ColumnHeights.size()
            == static_cast<std::size_t>(mtext.m_r2018ColumnCount);
}
}

bool dxfRW::writeMTextBackground(DRW_MText *ent) {
    if (ent == nullptr || version < DRW::AC1021 || ent->m_backgroundFlags == 0)
        return true;

    const bool hasColourFill = (ent->m_backgroundFlags & 0x01) != 0;
    if (hasColourFill)
        writer->writeDouble(45, ent->m_backgroundScale);
    writer->writeInt32(90, ent->m_backgroundFlags);
    if (hasColourFill) {
        // 63 is required even when the colour is given as a true colour or by
        // name, so within this mode it goes out unconditionally.
        writer->writeInt16(63, ent->m_backgroundColor);
        if (ent->backgroundTrueColorForOutput() >= 0)
            writer->writeInt32(421, ent->backgroundTrueColorForOutput());
        if (!ent->m_backgroundColorName.empty())
            writer->writeUtf8String(431, ent->m_backgroundColorName);
    }
    if (ent->m_backgroundTransparency != 0)
        writer->writeInt32(441, ent->m_backgroundTransparency);
    return !writer->hasWriteError();
}

bool dxfRW::writeEmbeddedMText(DRW_MText *ent) {
    if (ent == nullptr)
        return false;
    // ATTRIB/ATTDEF and GEOLOCATIONMARKER use an ordinary embedded-MTEXT
    // body, not the standalone R2018 MTEXT column-object schema.
    if (hasR2018MTextColumns(*ent))
        return rejectUnsupportedDxfWrite("embedded MTEXT columns");

    // ODA's canonical R2018 attribute grammar uses the embedded-object marker
    // (101), not a subclass marker (100). The reader still accepts legacy 100.
    writer->writeString(101, "Embedded Object");
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(40, ent->height);
    writer->writeDouble(41, ent->widthscale);
    // Main MTEXT group 46 is separate from the R2018 context's group 41.
    // The presence bit keeps a source-supplied zero distinct from absence;
    // nonzero direct assignments remain compatible with existing callers.
    if (ent->m_definedHeightPresent || ent->m_definedHeight != 0.0)
        writer->writeDouble(46, ent->m_definedHeight);
    writer->writeInt16(71, ent->textgen);
    writer->writeInt16(72, ent->alignH);
    if (!writer->writeUtf8MTextChunks(ent->text, 3, 1, 250u, 250u))
        return false;
    if (!ent->style.empty())
        writer->writeUtf8String(7, ent->style);
    if (ent->extPoint.x != 0.0 || ent->extPoint.y != 0.0
        || ent->extPoint.z != 1.0) {
        writer->writeDouble(210, ent->extPoint.x);
        writer->writeDouble(220, ent->extPoint.y);
        writer->writeDouble(230, ent->extPoint.z);
    }
    const auto orientation = ent->dxfOrientationForOutput();
    const bool legacyOrientation = orientation == DRW_MText::DxfOrientationMode::LegacyApi;
    const bool writeDirection =
        orientation == DRW_MText::DxfOrientationMode::Direction
        || (legacyOrientation
            && !embeddedMTextLegacyAngleWins(*ent)
            && (ent->secPoint.x != 0.0 || ent->secPoint.y != 0.0
                || ent->secPoint.z != 0.0));
    if (writeDirection) {
        writer->writeDouble(11, ent->secPoint.x);
        writer->writeDouble(21, ent->secPoint.y);
        writer->writeDouble(31, ent->secPoint.z);
    }
    if (ent->m_r2018ExtentsWidth != 0.0)
        writer->writeDouble(42, ent->m_r2018ExtentsWidth);
    if (ent->m_r2018ExtentsHeight != 0.0)
        writer->writeDouble(43, ent->m_r2018ExtentsHeight);
    if (!writeDirection
        && (orientation == DRW_MText::DxfOrientationMode::Rotation
            || (legacyOrientation && ent->angle != 0.0)))
        writer->writeDouble(50, ent->angle);
    writer->writeInt16(73, dxfMTextLineSpacingStyle(ent->linespacingStyle));
    writer->writeDouble(44, ent->interlin);
    if (!writeMTextBackground(ent))
        return false;
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeAttributeXrecord(const DRW_Attrib *ent) {
    if (ent == nullptr)
        return false;
    const bool emit = ent->hasDxfXrecord || ent->keepDuplicateRecords != 0;
    if (!emit)
        return true;
    if (version < DRW::AC1018)
        return rejectUnsupportedDxfWrite("attribute Xrecord before AC1018");
    if (ent->mtext != nullptr)
        return rejectUnsupportedDxfWrite("attribute Xrecord with embedded MTEXT");
    if (ent->keepDuplicateRecords > 1)
        return rejectUnsupportedDxfWrite("attribute Xrecord clone policy");
    writer->writeString(100, "AcDbXrecord");
    writer->writeInt16(280, ent->keepDuplicateRecords);
    return !writer->hasWriteError();
}

bool dxfRW::writeAttributeR2018Features(DRW_Attrib *ent) {
    if (ent == nullptr || !ent->mtext)
        return true;
    // ATTRIB/ATTDEF carry their multiline body in the R2018 embedded-object
    // profile. Earlier DXF versions would otherwise emit only the fallback
    // single-line value and silently discard the attached MTEXT semantics.
    if (version < DRW::AC1032)
        return rejectUnsupportedDxfWrite("multiline attribute");
    // DXF does not provide a qualified boundary here that distinguishes XDATA
    // owned by the embedded MTEXT from trailing XDATA owned by ATTRIB/ATTDEF.
    // Do not merge the nested payload into the host or silently lose its scope.
    if (!ent->mtext->extData.empty())
        return rejectDxfWriteWithReason(
            "embedded MTEXT XDATA", "scope not qualified");
    std::uint8_t attributeType = ent->m_attributeType;
    if (attributeType == 1)
        attributeType = ent->eType == DRW::ATTDEF ? 4 : 2;
    writer->writeInt16(71, attributeType);
    writer->writeInt16(72, 0); // R2018 keep-duplicate-records placeholder.
    // The host alignment is distinct from the nested MTEXT insertion point.
    writer->writeDouble(11, ent->secPoint.x);
    writer->writeDouble(21, ent->secPoint.y);
    writer->writeDouble(31, ent->secPoint.z);
    return writeEmbeddedMText(ent->mtext.get());
}

bool dxfRW::writeAttrib(DRW_Attrib *ent,
                        std::uint32_t ownerOverride){
    if (ent != nullptr && typeid(*ent) == typeid(DRW_Attdef)
        && ent->eType != DRW::ATTDEF)
        return rejectDxfWriteWithReason("ATTRIB", "runtime type and entity tag disagree");
    if (ent != nullptr && ent->eType == DRW::ATTDEF) {
        if (auto* attdef = dynamic_cast<DRW_Attdef*>(ent))
            return writeAttdef(attdef, ownerOverride);
    }
    if (ent != nullptr && ent->eType != DRW::ATTRIB)
        return rejectDxfWriteWithReason("ATTRIB", "runtime type and entity tag disagree or subtype is not supported");
    // ATTRIB is only meaningful as part of an owning INSERT/TABLE sequence.
    // Without an explicit owner the writer could previously publish a bare
    // ATTRIB record that the DXF reader correctly rejects at top level.
    const bool hasExplicitParentOwner = ent != nullptr
        && ownerOverride == DRW::NoHandle
        && ent->parentHandle != 0u
        && ent->parentHandle != DRW::NoHandle;
    if (ent != nullptr
        && (ownerOverride == 0u
            || (ownerOverride == DRW::NoHandle && !hasExplicitParentOwner)))
        return rejectDxfWriteWithReason(
            "ATTRIB", "explicit INSERT or TABLE owner context required");
    if (!preflightEntity(ent)
        || !isSafeDxfRecordText(ent->tag)
        || !ent->m_r2018OuterAnnotativeData.empty()
        || ent->m_r2018OuterAnnotativeUnknown != 0
        || ent->m_r2018OuterAnnotativeAppHandle != 0
        || !ent->m_r2018OuterAnnotativeAppIdName.empty()
        || ent->m_fieldLength < std::numeric_limits<std::int16_t>::min()
        || ent->m_fieldLength > std::numeric_limits<std::uint16_t>::max()
        || (ent->mtext != nullptr
            && (!isValidDxfEntityFields(*ent->mtext)
                || !isSafeDxfMTextContent(ent->mtext->text))))
    {
        m_writeError = true;
        return false;
    }
    // ATTRIB handles are retained with their owning INSERT's minted identity.
    EntityRecordScope scope(*this, ent, true);
    writer->writeString(0, "ATTRIB");
    if (!writeEntity(ent, true, ownerOverride))
        return false;
    if (version > DRW::AC1009)
        writer->writeString(100, "AcDbText");
    if (ent->thickness != 0)  // reader + DWG encoder preserve thickness(39)
        writer->writeDouble(39, ent->thickness);
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(40, ent->height);
    writer->writeUtf8SingleLineString(1, ent->text);
    writer->writeDouble(50, ent->angle);
    writer->writeDouble(41, ent->widthscale);
    writer->writeDouble(51, ent->oblique);
    if (version > DRW::AC1009)
        writer->writeUtf8String(7, ent->style);
    else
        writer->writeUtf8Caps(7, ent->style);
    writer->writeInt16(71, ent->textgen);
    if (ent->alignH != DRW_Text::HLeft)
        writer->writeInt16(72, ent->alignH);
    if (ent->alignH != DRW_Text::HLeft || ent->alignV != DRW_Text::VBaseLine) {
        writer->writeDouble(11, ent->secPoint.x);
        writer->writeDouble(21, ent->secPoint.y);
        writer->writeDouble(31, ent->secPoint.z);
    }
    writer->writeDouble(210, ent->extPoint.x);
    writer->writeDouble(220, ent->extPoint.y);
    writer->writeDouble(230, ent->extPoint.z);
    if (version > DRW::AC1009)
        writer->writeString(100, "AcDbAttribute");
    writer->writeUtf8String(2, ent->tag);
    writer->writeInt16(70, ent->attribFlags);
    writer->writeInt16(73, ent->m_fieldLength);
    if (ent->alignV != DRW_Text::VBaseLine)
        writer->writeInt16(74, ent->alignV);
    if (version > DRW::AC1014)
        writer->writeInt16(280, ent->lockPosition ? 1 : 0);
    if (!writeAttributeXrecord(ent))
        return false;
    if (!writeAttributeR2018Features(ent))
        return false;
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeAttdef(DRW_Attdef *ent,
                        std::uint32_t ownerOverride){
    if (!preflightEntity(ent)
        || !isSafeDxfRecordText(ent->tag)
        || !isSafeDxfRecordText(ent->prompt)
        || !ent->m_r2018OuterAnnotativeData.empty()
        || ent->m_r2018OuterAnnotativeUnknown != 0
        || ent->m_r2018OuterAnnotativeAppHandle != 0
        || !ent->m_r2018OuterAnnotativeAppIdName.empty()
        || ent->m_fieldLength < std::numeric_limits<std::int16_t>::min()
        || ent->m_fieldLength > std::numeric_limits<std::uint16_t>::max()
        || (ent->mtext != nullptr
            && (!isValidDxfEntityFields(*ent->mtext)
                || !isSafeDxfMTextContent(ent->mtext->text))))
    {
        m_writeError = true;
        return false;
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "ATTDEF");
    if (!writeEntity(ent, true, ownerOverride))
        return false;
    if (version > DRW::AC1009)
        writer->writeString(100, "AcDbText");
    if (ent->thickness != 0)
        writer->writeDouble(39, ent->thickness);
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(40, ent->height);
    writer->writeUtf8SingleLineString(1, ent->text);
    writer->writeDouble(50, ent->angle);
    writer->writeDouble(41, ent->widthscale);
    writer->writeDouble(51, ent->oblique);
    if (version > DRW::AC1009)
        writer->writeUtf8String(7, ent->style);
    else
        writer->writeUtf8Caps(7, ent->style);
    writer->writeInt16(71, ent->textgen);
    if (ent->alignH != DRW_Text::HLeft)
        writer->writeInt16(72, ent->alignH);
    if (ent->alignH != DRW_Text::HLeft || ent->alignV != DRW_Text::VBaseLine) {
        writer->writeDouble(11, ent->secPoint.x);
        writer->writeDouble(21, ent->secPoint.y);
        writer->writeDouble(31, ent->secPoint.z);
    }
    writer->writeDouble(210, ent->extPoint.x);
    writer->writeDouble(220, ent->extPoint.y);
    writer->writeDouble(230, ent->extPoint.z);
    if (version > DRW::AC1009)
        writer->writeString(100, "AcDbAttributeDefinition");
    writer->writeUtf8String(2, ent->tag);
    writer->writeUtf8String(3, ent->prompt);
    writer->writeInt16(70, ent->attribFlags);
    writer->writeInt16(73, ent->m_fieldLength);
    if (ent->alignV != DRW_Text::VBaseLine)
        writer->writeInt16(74, ent->alignV);
    if (version > DRW::AC1014)
        writer->writeInt16(280, ent->lockPosition ? 1 : 0);
    if (!writeAttributeXrecord(ent))
        return false;
    if (!writeAttributeR2018Features(ent))
        return false;
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeText(DRW_Text *ent) {
    if (ent != nullptr) {
        const auto& type = typeid(*ent);
        // These specialized classes deliberately carry the TEXT tag. A
        // further-derived type must not fall through as ordinary TEXT.
        if ((dynamic_cast<DRW_RText*>(ent) && type != typeid(DRW_RText))
            || (dynamic_cast<DRW_ArcAlignedText*>(ent)
                && type != typeid(DRW_ArcAlignedText)))
            return rejectDxfWriteWithReason("TEXT", "specialized text subtype is not supported");
        if (type == typeid(DRW_Attrib)) {
            if (ent->eType != DRW::ATTRIB)
                return rejectDxfWriteWithReason("ATTRIB", "runtime type and entity tag disagree");
            return rejectDxfWriteWithReason("ATTRIB", "INSERT owner and child sequence context required");
        }
        if (type == typeid(DRW_Attdef))
            return writeAttrib(static_cast<DRW_Attdef*>(ent));
        if (type == typeid(DRW_MText))
            return ent->eType == DRW::MTEXT
                ? writeMText(static_cast<DRW_MText*>(ent))
                : rejectDxfWriteWithReason("TEXT", "runtime type and entity tag disagree");
        if (type == typeid(DRW_RText))
            return ent->eType == DRW::TEXT
                ? writeRText(static_cast<DRW_RText*>(ent))
                : rejectDxfWriteWithReason("TEXT", "runtime type and entity tag disagree");
        if (type == typeid(DRW_ArcAlignedText))
            return ent->eType == DRW::TEXT
                ? writeArcAlignedText(static_cast<DRW_ArcAlignedText*>(ent))
                : rejectDxfWriteWithReason("TEXT", "runtime type and entity tag disagree");
        if (ent->eType != DRW::TEXT)
            return rejectDxfWriteWithReason("TEXT", "runtime type and entity tag disagree or subtype is not supported");
    }
    if (!preflightEntity(ent))
        return false;
    // This writer omits per-entity visibility in R12. Do not silently turn
    // a selected invisible TEXT record into a visible one.
    if (version == DRW::AC1009 && !ent->visible)
        return rejectDxfWriteWithReason("TEXT", "visibility is not preserved by this DXF writer");
    // The R12 output profile also omits the common entity linetype scale.
    if (version == DRW::AC1009 && ent->ltypeScale != 1.0)
        return rejectDxfWriteWithReason("TEXT", "linetype scale is not preserved by this DXF writer");
    if (version < DRW::AC1018 && !ent->colorName.empty())
        return rejectDxfWriteWithReason("TEXT", "color name is not preserved by this DXF writer");
    if (version < DRW::AC1018 && ent->color24 >= 0)
        return rejectDxfWriteWithReason("TEXT", "truecolor is not preserved by this DXF writer");
    std::uint32_t textTransparency = 0;
    if (version < DRW::AC1018
        && DRW_Transparency::toDxfGroup440(ent->transparency, textTransparency)
        && (textTransparency & DRW_Transparency::kTypeMask) == DRW_Transparency::kDxfAlphaType)
        return rejectDxfWriteWithReason("TEXT", "explicit transparency is not retained for this DXF target");
    if ((version == DRW::AC1009 || version == DRW::AC1014)
        && DRW_LW_Conv::lineWidth2dxfInt(ent->lWeight) >= 0)
        return rejectDxfWriteWithReason("TEXT", "lineweight is not preserved by this DXF writer");
    if (version < DRW::AC1021 && ent->shadowHandle == 0
        && (ent->shadow == DRW::CastShadows
            || ent->shadow == DRW::ReceiveShadows
            || ent->shadow == DRW::IgnoreShadows))
        return rejectDxfWriteWithReason("TEXT", "shadow mode is not retained for this DXF target");
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "TEXT");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbText");
    }
    if (ent->thickness != 0)  // reader + DWG encoder preserve thickness(39)
        writer->writeDouble(39, ent->thickness);
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(40, ent->height);
    writer->writeUtf8SingleLineString(1, ent->text);
    writer->writeDouble(50, ent->angle);
    writer->writeDouble(41, ent->widthscale);
    writer->writeDouble(51, ent->oblique);
    if (version > DRW::AC1009)
        writer->writeUtf8String(7, ent->style);
    else
        writer->writeUtf8Caps(7, ent->style);
    writer->writeInt16(71, ent->textgen);
    if (ent->alignH != DRW_Text::HLeft) {
        writer->writeInt16(72, ent->alignH);
    }
    if (ent->alignH != DRW_Text::HLeft || ent->alignV != DRW_Text::VBaseLine) {
        writer->writeDouble(11, ent->secPoint.x);
        writer->writeDouble(21, ent->secPoint.y);
        writer->writeDouble(31, ent->secPoint.z);
    }
    writer->writeDouble(210, ent->extPoint.x);
    writer->writeDouble(220, ent->extPoint.y);
    writer->writeDouble(230, ent->extPoint.z);
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbText");
    }
    if (ent->alignV != DRW_Text::VBaseLine) {
        writer->writeInt16(73, ent->alignV);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

static bool arcAlignedDxfValue(const UTF8STRING& value, double fallback,
                               double& result){
    if (value.empty()) {
        result = fallback;
        return std::isfinite(result);
    }
    return DxfNumeric::parseFiniteToken(value, result);
}

bool dxfRW::writeRText(DRW_RText *ent) {
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("RTEXT");
    if (!preflightEntity(ent))
        return false;
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "RTEXT");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "RText");
    writer->writeUtf8String(7, ent->style.empty() ? "Standard" : ent->style);
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(40, ent->height);
    writer->writeDouble(50, ent->angle);
    writer->writeInt16(70, ent->m_rTextFlags);
    writer->writeUtf8String(1, ent->text);
    writer->writeDouble(210, ent->extPoint.x);
    writer->writeDouble(220, ent->extPoint.y);
    writer->writeDouble(230, ent->extPoint.z);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeArcAlignedText(DRW_ArcAlignedText *ent) {
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("ARCALIGNEDTEXT");
    if (!preflightEntity(ent))
        return false;
    double xScale = 0.0;
    double textSize = 0.0;
    double charSpacing = 0.0;
    double offsetFromArc = 0.0;
    double rightOffset = 0.0;
    double leftOffset = 0.0;
    if (!arcAlignedDxfValue(ent->m_xScale,
                            ent->widthscale > 0.0 ? ent->widthscale : 1.0,
                            xScale)
        || !arcAlignedDxfValue(ent->m_textSize,
                               ent->height > 0.0 ? ent->height : 0.0,
                               textSize)
        || !arcAlignedDxfValue(ent->m_charSpacing, 1.0, charSpacing)
        || !arcAlignedDxfValue(ent->m_offsetFromArc, 0.0, offsetFromArc)
        || !arcAlignedDxfValue(ent->m_rightOffset, 0.0, rightOffset)
        || !arcAlignedDxfValue(ent->m_leftOffset, 0.0, leftOffset)) {
        return rejectDxfWriteWithReason(
            "ARCALIGNEDTEXT", "D2T parameters must be finite numeric values");
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "ARCALIGNEDTEXT");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbArcAlignedText");
    writer->writeUtf8String(1, ent->text);
    if (!ent->m_fontName.empty())
        writer->writeUtf8String(2, ent->m_fontName);
    if (!ent->m_bigFontName.empty())
        writer->writeUtf8String(3, ent->m_bigFontName);
    writer->writeUtf8String(7, ent->style.empty() ? "Standard" : ent->style);
    writer->writeDouble(10, ent->m_center.x);
    writer->writeDouble(20, ent->m_center.y);
    writer->writeDouble(30, ent->m_center.z);
    writer->writeDouble(40, ent->m_radius);
    writer->writeDouble(41, xScale);
    writer->writeDouble(42, textSize);
    writer->writeDouble(43, charSpacing);
    writer->writeDouble(44, offsetFromArc);
    writer->writeDouble(45, rightOffset);
    writer->writeDouble(46, leftOffset);
    writer->writeDouble(50, ent->m_startAngle * ARAD);
    writer->writeDouble(51, ent->m_endAngle * ARAD);
    writer->writeInt32(90, ent->m_rawColor);
    writer->writeInt16(77, ent->m_characterSet);
    writer->writeInt16(78, ent->m_pitchAndFamily);
    writer->writeInt16(79, ent->m_isShx);
    writer->writeInt16(74, ent->m_isBold);
    writer->writeInt16(75, ent->m_isItalic);
    writer->writeInt16(76, ent->m_isUnderlined);
    writer->writeInt16(72, ent->m_alignment);
    writer->writeInt16(70, ent->m_isReverse);
    writer->writeInt16(280, ent->m_wizardFlag);
    writer->writeInt16(73, ent->m_textPosition);
    writer->writeInt16(71, ent->m_textDirection);
    writer->writeDouble(210, ent->extPoint.x);
    writer->writeDouble(220, ent->extPoint.y);
    writer->writeDouble(230, ent->extPoint.z);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeTolerance(DRW_Tolerance *ent){
    if (!preflightEntity(ent))
        return false;
    if (ent->dimStyleName.empty()) {
        recordOperationDiagnostic(
            writingBlock ? DRW::OperationPhase::Blocks
                         : DRW::OperationPhase::Entities,
            DRW::OperationCause::ValidationFailure,
            "unresolved-tolerance-dimstyle",
            "TOLERANCE has no resolved DIMSTYLE name for DXF group 3",
            0, false, ent->handle, ent->handle != DRW::NoHandle);
        return rejectDxfWriteWithReason(
            "TOLERANCE", "dimension style name is unresolved");
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "TOLERANCE");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009)
        writer->writeString(100, "AcDbFcf");
    writer->writeUtf8String(3, ent->dimStyleName);
    writer->writeDouble(10, ent->insertionPoint.x);
    writer->writeDouble(20, ent->insertionPoint.y);
    writer->writeDouble(30, ent->insertionPoint.z);
    writer->writeUtf8String(1, ent->text);
    writer->writeDouble(210, ent->extPoint.x);
    writer->writeDouble(220, ent->extPoint.y);
    writer->writeDouble(230, ent->extPoint.z);
    writer->writeDouble(11, ent->xAxisDirectionVector.x);
    writer->writeDouble(21, ent->xAxisDirectionVector.y);
    writer->writeDouble(31, ent->xAxisDirectionVector.z);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeMLine(DRW_MLine *ent) {
    if (!preflightDxfWrite())
        return false;
    if (version <= DRW::AC1009) return rejectUnsupportedDxfWrite("MLINE");
    if (ent == nullptr || writer == nullptr || !ent->validatePayloadFields()) {
        m_writeError = true;
        return false;
    }
    std::uint32_t emittedStyleHandle = 0u;
    if (ent->styleHandle != 0u) {
        emittedStyleHandle = m_referenceResolver
            ? resolveReference(ent->styleHandle)
            : remapObjectHandle(ent->styleHandle);
    }
    if (ent->styleHandle == DRW::NoHandle
        || (ent->styleHandle != 0u
            && (emittedStyleHandle == 0u
                || emittedStyleHandle == DRW::NoHandle)))
        return failDxfWrite();
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "MLINE");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbMline");
    writer->writeUtf8String(2, ent->styleName);
    if (ent->styleHandle != 0) {
        writer->writeString(340, toHexStr(emittedStyleHandle));
    }
    writer->writeDouble(40, ent->scale);
    writer->writeInt16(70, ent->justification);
    writer->writeInt16(71, ent->openClosed);
    writer->writeInt16(72, static_cast<int>(ent->vertlist.size()));
    writer->writeInt16(73, static_cast<int>(ent->numLines));
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    if (ent->extPoint.x != 0.0 || ent->extPoint.y != 0.0 || ent->extPoint.z != 1.0) {
        writer->writeDouble(210, ent->extPoint.x);
        writer->writeDouble(220, ent->extPoint.y);
        writer->writeDouble(230, ent->extPoint.z);
    }
    for (const auto& v : ent->vertlist) {
        writer->writeDouble(11, v.position.x);
        writer->writeDouble(21, v.position.y);
        writer->writeDouble(31, v.position.z);
        writer->writeDouble(12, v.vertexDir.x);
        writer->writeDouble(22, v.vertexDir.y);
        writer->writeDouble(32, v.vertexDir.z);
        writer->writeDouble(13, v.miterDir.x);
        writer->writeDouble(23, v.miterDir.y);
        writer->writeDouble(33, v.miterDir.z);
        for (int li = 0; li < ent->numLines; ++li) {
            const auto& seg = (li < static_cast<int>(v.segParms.size()))
                                  ? v.segParms[li] : std::vector<double>{};
            const auto& fill = (li < static_cast<int>(v.areaFillParms.size()))
                                   ? v.areaFillParms[li] : std::vector<double>{};
            writer->writeInt16(74, static_cast<int>(seg.size()));
            for (double p : seg) writer->writeDouble(41, p);
            writer->writeInt16(75, static_cast<int>(fill.size()));
            for (double p : fill) writer->writeDouble(42, p);
        }
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

namespace {
bool supportsUnderlayVersion(DRW::Version version, int kind) noexcept{
    // AC1021 covers AutoCAD 2007 through 2009, so it cannot distinguish the
    // 2008 DGN introduction from 2007. Require AC1024 for DGN and PDF to avoid
    // emitting references that an AC1021-era target may not recognize.
    if (kind == DRW_Underlay::DWF)
        return version >= DRW::AC1021;
    if (kind == DRW_Underlay::DGN || kind == DRW_Underlay::PDF)
        return version >= DRW::AC1024;
    return false;
}
}

bool dxfRW::writeUnderlay(DRW_Underlay *ent) {
    if (!preflightDxfWrite())
        return false;
    if (ent == nullptr || writer == nullptr || !ent->validatePayloadFields()
        || ent->kind < DRW_Underlay::PDF || ent->kind > DRW_Underlay::DWF
        || ent->definitionHandle == 0u
        || ent->definitionHandle == DRW::NoHandle
        || ent->clipBoundary.size() > DRW_Underlay::kMaxClipVertices
        || ent->inverseClipBoundary.size() > DRW_Underlay::kMaxClipVertices) {
        m_writeError = true;
        return false;
    }
    if (!supportsUnderlayVersion(version, ent->kind))
        return rejectUnsupportedDxfWrite("UNDERLAY version profile");
    if (version <= DRW::AC1021
        && (!ent->inverseClipBoundary.empty() || (ent->flags & 0x10) != 0)) {
        m_writeError = true;
        return false;
    }
    const std::uint32_t definitionHandle = m_referenceResolver
        ? resolveReference(ent->definitionHandle)
        : remapObjectHandle(ent->definitionHandle);
    if (definitionHandle == 0u || definitionHandle == DRW::NoHandle
        || isDxfFixedOutputHandle(definitionHandle))
        return failDxfWrite();
    EntityRecordScope scope(*this, ent);
    const bool hasInverseClip = !ent->inverseClipBoundary.empty()
                                || (ent->flags & 0x10) != 0;
    const std::uint8_t wireFlags =
        hasInverseClip ? static_cast<std::uint8_t>(ent->flags | 0x10) : ent->flags;
    const char* tag = (ent->kind == DRW_Underlay::DGN) ? "DGNUNDERLAY"
                    : (ent->kind == DRW_Underlay::DWF) ? "DWFUNDERLAY"
                    : "PDFUNDERLAY";
    writer->writeString(0, tag);
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbUnderlayReference");
    writer->writeString(340, toHexStr(definitionHandle));
    writer->writeDouble(10, ent->position.x);
    writer->writeDouble(20, ent->position.y);
    writer->writeDouble(30, ent->position.z);
    if (ent->scale.x != 1.0 || ent->scale.y != 1.0 || ent->scale.z != 1.0) {
        writer->writeDouble(41, ent->scale.x);
        writer->writeDouble(42, ent->scale.y);
        writer->writeDouble(43, ent->scale.z);
    }
    writer->writeDouble(50, ent->rotation);
    if (ent->extPoint.x != 0.0 || ent->extPoint.y != 0.0 || ent->extPoint.z != 1.0) {
        writer->writeDouble(210, ent->extPoint.x);
        writer->writeDouble(220, ent->extPoint.y);
        writer->writeDouble(230, ent->extPoint.z);
    }
    writer->writeInt16(280, wireFlags);
    writer->writeInt16(281, ent->contrast);
    writer->writeInt16(282, ent->fade);
    for (const auto& v : ent->clipBoundary) {
        writer->writeDouble(11, v.x);
        writer->writeDouble(21, v.y);
    }
    if (hasInverseClip) {
        writer->writeInt16(170, static_cast<int>(ent->inverseClipBoundary.size()));
        for (const auto& v : ent->inverseClipBoundary) {
            writer->writeDouble(12, v.x);
            writer->writeDouble(22, v.y);
        }
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return scope.commit();
}

bool dxfRW::writeUnderlayDefinition(DRW_UnderlayDefinition *ent) {
    if (!preflightTableEntry(ent)
        || ent->kind < DRW_UnderlayDefinition::PDF
        || ent->kind > DRW_UnderlayDefinition::DWF
        || ent->handle == 0u || ent->handle == DRW::NoHandle
        || ent->parentHandle == 0u || ent->parentHandle == DRW::NoHandle
        || ent->filename.empty())
        return false;
    if (!supportsUnderlayVersion(version, ent->kind))
        return rejectUnsupportedDxfWrite("UNDERLAY definition version profile");
    const char* tag = (ent->kind == DRW_UnderlayDefinition::DGN) ? "DGNDEFINITION"
                    : (ent->kind == DRW_UnderlayDefinition::DWF) ? "DWFDEFINITION"
                    : "PDFDEFINITION";
    EntityRecordScope scope(*this, ent);
    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0u || handle == DRW::NoHandle
        || isDxfFixedOutputHandle(handle) || !reserveHandle(handle))
        return failDxfWrite();
    writer->writeString(0, tag);
    writer->writeString(5, toHexStr(handle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbUnderlayDefinition");
    writer->writeUtf8String(1, ent->filename);
    writer->writeUtf8String(2, ent->sheetName);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (writer->hasWriteError()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle))
        return failDxfWrite();
    return scope.commit();
}

bool dxfRW::writeMText(DRW_MText *ent){
    if (dynamic_cast<const DRW_MTextLegacyColumns*>(ent) != nullptr)
        return rejectDxfWriteWithReason("MTEXT", "legacy column source has no qualified serializer");
    if (version > DRW::AC1009) {
        if (!preflightEntity(ent))
            return false;
        if (ent->handle != 0u) {
            const std::uint32_t handle = remapObjectHandle(ent->handle);
            if (handle == 0u || handle == DRW::NoHandle
                || isDxfFixedOutputHandle(handle) || !reserveHandle(handle))
                return failDxfWrite();
        }
        const bool hasColumns = hasR2018MTextColumns(*ent);
        if (hasColumns
            && (version < DRW::AC1032
                || !isValidR2018MTextColumnState(*ent)))
            return rejectUnsupportedDxfWrite("MTEXT column profile");
        EntityRecordScope scope(*this, ent);
        writer->writeString(0, "MTEXT");
        if (!writeEntity(ent))
            return false;
        writer->writeString(100, "AcDbMText");
        writer->writeDouble(10, ent->basePoint.x);
        writer->writeDouble(20, ent->basePoint.y);
        writer->writeDouble(30, ent->basePoint.z);
        writer->writeDouble(40, ent->height);
        writer->writeDouble(41, ent->widthscale);
        // Defined height, R2007+. Read by DRW_MText and never written, so a
        // DXF-to-DXF pass dropped it.
        if (version >= DRW::AC1021
            && (ent->m_definedHeightPresent || ent->m_definedHeight != 0.0))
            writer->writeDouble(46, ent->m_definedHeight);
        writer->writeInt16(71, ent->textgen);
        writer->writeInt16(72, ent->alignH);
        // Keep the documented character chunk budget distinct from the
        // target-encoded byte ceiling. The shared helper preserves complete
        // encoded scalars and emits a short final group 1 when continuations
        // are required, for both the strict and compatibility writer paths.
        if (!writer->writeUtf8MTextChunks(ent->text, 3, 1, 250u, 250u))
            return false;
        writer->writeUtf8String(7, ent->style);
        writer->writeDouble(210, ent->extPoint.x);
        writer->writeDouble(220, ent->extPoint.y);
        writer->writeDouble(230, ent->extPoint.z);
        const auto orientation = ent->dxfOrientationForOutput();
        const bool legacyOrientation = orientation == DRW_MText::DxfOrientationMode::LegacyApi;
        const bool writeDirection =
            orientation == DRW_MText::DxfOrientationMode::Direction
            || (legacyOrientation
                && (ent->secPoint.x != 0.0 || ent->secPoint.y != 0.0
                    || ent->secPoint.z != 0.0));
        // When group 11 is present, group 50 is only an input convenience and
        // the direction vector takes precedence. Avoid emitting both: some
        // independent DXF readers reject group 50 on MTEXT even though the
        // documented vector carries the same orientation.
        if (!writeDirection)
            writer->writeDouble(50, ent->angle);
        // MTEXT may carry an explicit WCS x-axis direction (groups 11/21/31)
        // instead of deriving its rotation from group 50. Preserve it when
        // present; a zero vector means the optional field was absent.
        if (writeDirection) {
            writer->writeDouble(11, ent->secPoint.x);
            writer->writeDouble(21, ent->secPoint.y);
            writer->writeDouble(31, ent->secPoint.z);
        }
        writer->writeInt16(73, dxfMTextLineSpacingStyle(ent->linespacingStyle));
        writer->writeDouble(44, ent->interlin);
//RLZ ... 11, 21, 31 needed?
        // Background fill. DRW_MText has always read 45, 63, 90, 421 and 441
        // and this writer emitted none of them, so every MTEXT with a filled
        // background came out of a DXF-to-DXF pass with the fill gone --
        // silently, in a file that still held the text.
        //
        // 45, 90 and 63 travel together: the reference calls all three
        // required once any of them is used, and 63 required even when the
        // colour is given as a true colour or by name. The optional two are
        // written only when set, so a plain MTEXT's byte stream is unchanged.
        //
        // R2007 is where background fill arrives; writing it into an older
        // revision would produce groups that revision has no meaning for.
        if (!writeMTextBackground(ent))
            return false;
        if (hasColumns) {
            writer->writeString(101, "Embedded Object");
            const bool hasNestedContext =
                ent->m_r2018DxfColumnContextPresent
                || ent->m_r2018IsNotAnnotative;
            const DRW_Coord direction = hasNestedContext
                ? ent->m_r2018XAxisDir
                : (ent->secPoint.x != 0.0 || ent->secPoint.y != 0.0
                   || ent->secPoint.z != 0.0)
                    ? ent->secPoint
                    : DRW_Coord(
                        std::cos(ent->angle * std::acos(-1.0) / 180.0),
                        std::sin(ent->angle * std::acos(-1.0) / 180.0), 0.0);
            const DRW_Coord insertion = hasNestedContext
                ? ent->m_r2018InsertionPoint : ent->basePoint;
            const double referenceWidth = hasNestedContext
                ? ent->m_r2018RectWidth : ent->widthscale;
            const double definedHeight = hasNestedContext
                ? ent->m_r2018RectHeight : ent->m_definedHeight;
            const double totalWidth = hasNestedContext
                ? ent->m_r2018ExtentsWidth
                : ent->m_r2018ColumnCount > 0
                    ? ent->m_r2018ColumnCount * ent->m_r2018ColumnWidth
                        + (ent->m_r2018ColumnCount - 1)
                            * ent->m_r2018ColumnGutter
                    : 0.0;
            double totalHeight = hasNestedContext
                ? ent->m_r2018ExtentsHeight : definedHeight;
            if (!hasNestedContext
                && ent->m_r2018ColumnType == 2
                && !ent->m_r2018ColumnAutoHeight
                && !ent->m_r2018ColumnHeights.empty())
                totalHeight = *std::max_element(
                    ent->m_r2018ColumnHeights.begin(),
                    ent->m_r2018ColumnHeights.end());

            writer->writeInt16(70, hasNestedContext
                ? ent->m_r2018Attachment : ent->textgen);
            writer->writeDouble(10, direction.x);
            writer->writeDouble(20, direction.y);
            writer->writeDouble(30, direction.z);
            writer->writeDouble(11, insertion.x);
            writer->writeDouble(21, insertion.y);
            writer->writeDouble(31, insertion.z);
            writer->writeDouble(40, referenceWidth);
            writer->writeDouble(41, definedHeight);
            writer->writeDouble(42, totalWidth);
            writer->writeDouble(43, totalHeight);
            writer->writeInt16(71, ent->m_r2018ColumnType);
            const std::int32_t columnCount =
                ent->m_r2018ColumnType == 2
                    && ent->m_r2018ColumnAutoHeight
                ? 0 : ent->m_r2018ColumnCount;
            writer->writeInt16(72, static_cast<int>(columnCount));
            writer->writeDouble(44, ent->m_r2018ColumnWidth);
            writer->writeDouble(45, ent->m_r2018ColumnGutter);
            writer->writeInt16(73,
                ent->m_r2018ColumnAutoHeight ? 1 : 0);
            writer->writeInt16(74,
                ent->m_r2018ColumnFlowReversed ? 1 : 0);
            for (const double heightValue : ent->m_r2018ColumnHeights)
                writer->writeDouble(46, heightValue);
        }
        if (!ent->extData.empty() && !writeExtData(ent->extData))
            return false;
    } else {
        return rejectUnsupportedDxfWrite("MTEXT");
    }
    return !writer->hasWriteError();
}

bool dxfRW::writeLight(DRW_Light *ent) {
    // AcDbLight is an R2007+ (AC1021+) entity; pre-R2007 DXF has no LIGHT entity,
    // so skip rather than emit something AutoCAD/ezdxf would reject. Lights read
    // from a DWG are carried on LibreCAD's metadata shelf and would otherwise be
    // dropped on DWG->DXF export; this re-emits them (D4 write-path preservation).
    if (version < DRW::AC1021)
        return rejectUnsupportedDxfWrite("LIGHT");
    if (!preflightDxfWrite() || ent == nullptr) {
        m_writeError = true;
        return false;
    }
    if (!ent->validateDxf())
        return rejectDxfWriteWithReason(
            "LIGHT", "contains unsupported or unrepresented fields");
    LightPreviewWriteScope previewScope(this, ent);
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "LIGHT");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbLight");
    writer->writeInt32(90, static_cast<int>(ent->m_classVersion));
    writer->writeUtf8String(1, ent->m_name);
    writer->writeInt16(70, static_cast<int>(ent->m_type));
    writer->writeBool(290, ent->m_status);
    // Preserve the separately sourced ACI and DXF true-color values.
    writer->writeInt16(63, static_cast<int>(ent->m_color));
    if (ent->m_colorRgb >= 0)
        writer->writeInt32(421, ent->m_colorRgb);
    writer->writeBool(291, ent->m_plotGlyph);
    writer->writeDouble(40, ent->m_intensity);
    writer->writeDouble(10, ent->m_position.x);
    writer->writeDouble(20, ent->m_position.y);
    writer->writeDouble(30, ent->m_position.z);
    writer->writeDouble(11, ent->m_target.x);
    writer->writeDouble(21, ent->m_target.y);
    writer->writeDouble(31, ent->m_target.z);
    writer->writeInt16(72, static_cast<int>(ent->m_attenuationType));
    writer->writeBool(292, ent->m_useAttenuationLimits);
    writer->writeDouble(41, ent->m_attenuationStartLimit);
    writer->writeDouble(42, ent->m_attenuationEndLimit);
    writer->writeDouble(50, ent->m_hotspotAngle);
    writer->writeDouble(51, ent->m_falloffAngle);
    writer->writeBool(293, ent->m_castShadows);
    writer->writeInt16(73, static_cast<int>(ent->m_shadowType));
    writer->writeInt32(91, static_cast<int>(ent->m_shadowMapSize));
    writer->writeInt16(280, static_cast<int>(ent->m_shadowMapSoftness));
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeCamera(DRW_Camera *ent) {
    if (!preflightEntity(ent))
        return false;
    if (version < DRW::AC1015)
        return rejectUnsupportedDxfWrite("CAMERA");
    if (typeid(*ent) != typeid(DRW_Camera) || ent->eType != DRW::CAMERA)
        return rejectDxfWriteWithReason(
            "CAMERA", "runtime type or public entity tag is not exact");
    std::uint32_t emittedViewHandle = 0u;
    if (ent->m_viewHandle != 0u) {
        const auto view =
            m_writingContext.sourceHandleToWrittenTableMap.find(
                ent->m_viewHandle);
        const auto sourceTable = m_writtenDxfSourceTableHandles.find(
            ent->m_viewHandle);
        if (m_writtenDxfViewTableSources.count(ent->m_viewHandle) != 1u
            || view == m_writingContext.sourceHandleToWrittenTableMap.end()
            || view->second == 0u
            || sourceTable == m_writtenDxfSourceTableHandles.end()
            || sourceTable->second != view->second) {
            return rejectDxfWriteWithReason(
                "CAMERA", "VIEW target is missing or has the wrong record type");
        }
        emittedViewHandle = m_referenceResolver
            ? resolveReference(ent->m_viewHandle) : view->second;
        if (emittedViewHandle == 0u || emittedViewHandle != view->second)
            return rejectDxfWriteWithReason(
                "CAMERA", "VIEW reference does not match the emitted target");
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "CAMERA");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbCamera");
    if (emittedViewHandle != 0u)
        writer->writeString(340, toHexStr(emittedViewHandle));
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeGeoPositionMarker(DRW_GeoPositionMarker *ent) {
    if (!preflightEntity(ent))
        return false;
    if (version < DRW::AC1027)
        return rejectUnsupportedDxfWrite("GEOPOSITIONMARKER");
    if (ent->m_enableFrameText && ent->mtext == nullptr) {
        m_writeError = true;
        return false;
    }

    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "GEOPOSITIONMARKER");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbGeoPositionMarker");
    writer->writeInt32(90, static_cast<int>(ent->m_classVersion));
    writer->writeDouble(10, ent->m_position.x);
    writer->writeDouble(20, ent->m_position.y);
    writer->writeDouble(30, ent->m_position.z);
    writer->writeDouble(40, ent->m_radius);
    writer->writeUtf8String(1, ent->m_notes);
    writer->writeDouble(40, ent->m_landingGap);
    writer->writeBool(290, ent->m_mtextVisible);
    writer->writeInt16(280, ent->m_textAlignment);
    writer->writeBool(290, ent->m_enableFrameText);
    if (ent->m_enableFrameText) {
        // The DXF form stores the embedded object's insertion point separately
        // before the standard Embedded Object MTEXT subclass.
        writer->writeDouble(11, ent->m_position.x);
        writer->writeDouble(21, ent->m_position.y);
        writer->writeDouble(31, ent->m_position.z);
        DRW_MText embedded(*ent->mtext);
        embedded.extData.clear();
        if (!writeEmbeddedMText(&embedded))
            return false;
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeSectionObject(DRW_SectionObject *ent) {
    if (!preflightEntity(ent))
        return false;
    if (version < DRW::AC1021)
        return rejectUnsupportedDxfWrite("SECTIONOBJECT");
    if (ent->m_indicatorColorRgb != -1
        || !ent->m_indicatorColorName.empty()
        || !ent->m_indicatorColorBookName.empty()) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Entities,
            DRW::OperationCause::ValidationFailure,
            "unrepresentable-sectionobject-dxf-cmc-color",
            "SECTIONOBJECT DXF defines scalar indicator color group 63 only; retained RGB, color-name, or color-book CMC data cannot be preserved",
            0, false, ent->handle, ent->handle != DRW::NoHandle);
        return failDxfWrite();
    }
    if (ent->m_indicatorColor > std::numeric_limits<std::uint16_t>::max()
        || ent->m_verts.size() > DRW_SectionObject::kMaxVertices
        || ent->m_blVerts.size() > DRW_SectionObject::kMaxVertices) {
        m_writeError = true;
        return false;
    }
    const std::uint32_t sectionSettingsHandle =
        ent->m_sectionSettingsHandle == 0u
            ? 0u
            : (m_referenceResolver
                   ? resolveReference(ent->m_sectionSettingsHandle)
                   : remapObjectHandle(ent->m_sectionSettingsHandle));
    if (ent->m_sectionSettingsHandle != 0u
        && (sectionSettingsHandle == 0u
            || sectionSettingsHandle == DRW::NoHandle))
        return failDxfWrite();
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "SECTIONOBJECT");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbSection");
    writer->writeInt32(90, static_cast<int>(ent->m_state));
    writer->writeInt32(91, static_cast<int>(ent->m_flags));
    writer->writeUtf8String(1, ent->m_name);
    writer->writeDouble(10, ent->m_vertDir.x);
    writer->writeDouble(20, ent->m_vertDir.y);
    writer->writeDouble(30, ent->m_vertDir.z);
    writer->writeDouble(40, ent->m_topHeight);
    writer->writeDouble(41, ent->m_bottomHeight);
    writer->writeInt16(70, static_cast<int>(ent->m_indicatorAlpha));
    writer->writeInt16(63, static_cast<int>(ent->m_indicatorColor));
    writer->writeInt32(92, static_cast<int>(ent->m_verts.size()));
    for (const DRW_Coord& point : ent->m_verts) {
        writer->writeDouble(11, point.x);
        writer->writeDouble(21, point.y);
        writer->writeDouble(31, point.z);
    }
    writer->writeInt32(93, static_cast<int>(ent->m_blVerts.size()));
    for (const DRW_Coord& point : ent->m_blVerts) {
        writer->writeDouble(12, point.x);
        writer->writeDouble(22, point.y);
        writer->writeDouble(32, point.z);
    }
    if (ent->m_sectionSettingsHandle != 0)
        writer->writeString(360, toHexStr(sectionSettingsHandle));
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeMesh(DRW_Mesh *ent) {
    if (!preflightDxfWrite())
        return false;
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("MESH");
    const char* recordName = dxfMeshRecordNameForVersion(version);
    if (recordName == nullptr)
        return rejectUnsupportedDxfWrite("MESH");
    if (ent == nullptr || writer == nullptr
        || typeid(*ent) != typeid(DRW_Mesh)
        || ent->eType != DRW::MESH
        || !ent->validateDxfOutput()) {
        m_writeError = true;
        return false;
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, recordName);
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbSubDMesh");
    writer->writeInt16(71, static_cast<int>(ent->version));
    writer->writeInt16(72, ent->blendCrease ? 1 : 0);
    writer->writeInt32(91, ent->subdivisionLevel);
    writer->writeInt32(92, static_cast<int>(ent->vertices.size()));
    for (const DRW_Coord& vertex : ent->vertices) {
        writer->writeDouble(10, vertex.x);
        writer->writeDouble(20, vertex.y);
        writer->writeDouble(30, vertex.z);
    }

    std::int32_t faceStreamCount = 0;
    for (const auto& face : ent->faces)
        faceStreamCount += static_cast<std::int32_t>(face.size() + 1);
    writer->writeInt32(93, faceStreamCount);
    for (const auto& face : ent->faces) {
        writer->writeInt32(90, static_cast<int>(face.size()));
        for (std::int32_t index : face)
            writer->writeInt32(90, index);
    }

    writer->writeInt32(94, static_cast<int>(ent->edges.size()));
    for (const auto& edge : ent->edges) {
        writer->writeInt32(90, edge.first);
        writer->writeInt32(90, edge.second);
    }

    writer->writeInt32(95, static_cast<int>(ent->creases.size()));
    for (double crease : ent->creases)
        writer->writeDouble(140, crease);
    writer->writeInt32(90, static_cast<int>(ent->propertyOverrides.size()));
    for (const auto& overrideData : ent->propertyOverrides) {
        writer->writeInt32(91, overrideData.subEntityMarker);
        writer->writeInt32(92, static_cast<int>(overrideData.propertyTypes.size()));
        for (std::int32_t propertyType : overrideData.propertyTypes)
            writer->writeInt32(90, propertyType);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeShape(DRW_Shape *ent) {
    if (!preflightEntity(ent))
        return false;
    // DXF group 2 is the SHX shape name. A DWG SHAPE stores a glyph index and
    // SHAPEFILE reference instead; an adapter must not substitute the STYLE
    // table record name for the missing glyph name.
    // m_rotation/m_oblique are radians (DRW_Shape::parseDwg keeps them un-scaled,
    // unlike DRW_Text) -> convert to DXF degrees.
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
               && std::isfinite(point.z);
    };
    if (!finite(ent->m_insertionPoint) || !finite(ent->m_extrusion)
        || !std::isfinite(ent->m_scale) || !std::isfinite(ent->m_rotation)
        || !std::isfinite(ent->m_widthFactor) || !std::isfinite(ent->m_oblique)
        || !std::isfinite(ent->m_thickness) || ent->m_styleName.empty()) {
        m_writeError = true;
        return false;
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "SHAPE");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009)
        writer->writeString(100, "AcDbShape");
    if (ent->m_thickness != 0.0)
        writer->writeDouble(39, ent->m_thickness);
    writer->writeDouble(10, ent->m_insertionPoint.x);
    writer->writeDouble(20, ent->m_insertionPoint.y);
    writer->writeDouble(30, ent->m_insertionPoint.z);
    writer->writeDouble(40, ent->m_scale);            // size
    if (!ent->m_styleName.empty())
        writer->writeUtf8String(2, ent->m_styleName); // shape (style) name
    writer->writeDouble(50, ent->m_rotation * ARAD);  // radians -> degrees
    if (ent->m_widthFactor != 1.0)
        writer->writeDouble(41, ent->m_widthFactor);
    if (ent->m_oblique != 0.0)
        writer->writeDouble(51, ent->m_oblique * ARAD);
    if (ent->m_extrusion.x != 0.0 || ent->m_extrusion.y != 0.0 || ent->m_extrusion.z != 1.0) {
        writer->writeDouble(210, ent->m_extrusion.x);
        writer->writeDouble(220, ent->m_extrusion.y);
        writer->writeDouble(230, ent->m_extrusion.z);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeOle2Frame(DRW_Ole2Frame *ent) {
    if (!preflightEntity(ent))
        return false;
    // DXF OLE2FRAME (AcDbOle2Frame). Field order/codes per ACadSharp + dwgread:
    // 70 version, 3 client, 10/11 frame corners, 71 type, 72 mode, 73 lock
    // aspect, 90 length, 310 binary (hex chunks), 1 "OLE" trailer. pt1/pt2
    // were decoded from the OLE payload header on read; the payload is replayed
    // verbatim.
    if (ent->m_payloadTooLarge || ent->m_payloadTruncated
        || ent->m_payloadBytes.size() > DRW_Ole2Frame::kMaxOlePayloadBytes
        || (ent->m_payloadPresent
            && ent->m_declaredPayloadLength != ent->m_payloadBytes.size())) {
        m_writeError = true;
        return false;
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "OLE2FRAME");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009)
        writer->writeString(100, "AcDbOle2Frame");
    writer->writeInt16(70, static_cast<int>(ent->m_oleVersion));
    writer->writeUtf8String(3, ent->m_oleClient);
    writer->writeDouble(10, ent->m_pt1.x);
    writer->writeDouble(20, ent->m_pt1.y);
    writer->writeDouble(30, ent->m_pt1.z);
    writer->writeDouble(11, ent->m_pt2.x);
    writer->writeDouble(21, ent->m_pt2.y);
    writer->writeDouble(31, ent->m_pt2.z);
    writer->writeInt16(71, static_cast<int>(ent->m_flags));  // OLE object type
    writer->writeInt16(72, static_cast<int>(ent->m_mode));   // tile/paper-space mode
    writer->writeInt16(73, ent->m_lockAspect);                // lock aspect ratio
    writer->writeInt32(90, static_cast<int>(ent->m_payloadBytes.size()));
    // group 310: payload as hex, 127 bytes (254 hex chars) per record (AutoCAD/
    // dwgread convention; the binary-DXF writer hex-decodes and re-chunks).
    static const char hexd[] = "0123456789ABCDEF";
    const std::vector<std::uint8_t>& data = ent->m_payloadBytes;
    char chunk[254];
    for (std::size_t off = 0; off < data.size(); off += 127) {
        const std::size_t n = std::min<std::size_t>(127, data.size() - off);
        for (std::size_t i = 0; i < n; ++i) {
            const std::uint8_t b = data[off + i];
            chunk[2u * i] = hexd[b >> 4];
            chunk[2u * i + 1u] = hexd[b & 0x0F];
        }
        writer->writeString(310, std::string_view(chunk, n * 2u));
    }
    writer->writeString(1, "OLE");
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeOleFrame(DRW_OleFrame *ent) {
    if (!preflightEntity(ent))
        return false;
    // Legacy OLEFRAME has no OLE2 frame rectangle or DXF mode field. Its
    // interoperable DXF payload is the bounded 70/90/310 contract, followed
    // by the historical OLE trailer.
    if (ent->m_payloadTooLarge || ent->m_payloadTruncated
        || ent->m_payloadBytes.size() > DRW_OleFrame::kMaxOlePayloadBytes
        || (ent->m_payloadPresent
            && ent->m_declaredPayloadLength != ent->m_payloadBytes.size())) {
        m_writeError = true;
        return false;
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "OLEFRAME");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009)
        writer->writeString(100, "AcDbOleFrame");
    writer->writeInt16(70, static_cast<int>(ent->m_flags));
    writer->writeInt32(90, static_cast<int>(ent->m_payloadBytes.size()));
    static const char hexd[] = "0123456789ABCDEF";
    const std::vector<std::uint8_t>& data = ent->m_payloadBytes;
    char chunk[254];
    for (std::size_t off = 0; off < data.size(); off += 127) {
        const std::size_t n = std::min<std::size_t>(127, data.size() - off);
        for (std::size_t i = 0; i < n; ++i) {
            const std::uint8_t b = data[off + i];
            chunk[2u * i] = hexd[b >> 4];
            chunk[2u * i + 1u] = hexd[b & 0x0F];
        }
        writer->writeString(310, std::string_view(chunk, n * 2u));
    }
    writer->writeString(1, "OLE");
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeViewport(DRW_Viewport *ent) {
    if (!preflightDxfWrite())
        return false;
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    // The typed DXF facade has no graph context. Only references whose target
    // was registered by a validating adapter are safe to emit; direct codec
    // callers remain fail-closed by default.
    if (ent == nullptr || writer == nullptr || !ent->validateDxf()
        || (ent->backgroundHandle != 0
            && std::find(m_resolvedBackgroundHandles.begin(),
                         m_resolvedBackgroundHandles.end(),
                         ent->backgroundHandle)
                == m_resolvedBackgroundHandles.end())
        || (ent->m_sunHandle != 0
            && (version < DRW::AC1021
                || std::find(m_resolvedSunHandles.begin(),
                             m_resolvedSunHandles.end(), ent->m_sunHandle)
                    == m_resolvedSunHandles.end()))) {
        m_writeError = true;
        return false;
    }
    // Refuse a target revision when it has no DXF groups for caller-provided
    // viewport state. The previous code silently omitted these fields below,
    // turning an otherwise successful write into data loss.
    const DRW_Viewport r12Defaults;
    const auto sameCoord = [](const DRW_Coord& first,
                              const DRW_Coord& second) {
        return first.x == second.x && first.y == second.y
            && first.z == second.z;
    };
    const bool losesPostR12State = version <= DRW::AC1009
        && (ent->snapPX != r12Defaults.snapPX
            || ent->snapPY != r12Defaults.snapPY
            || ent->snapSpPX != r12Defaults.snapSpPX
            || ent->snapSpPY != r12Defaults.snapSpPY
            || ent->gridSpX != r12Defaults.gridSpX
            || ent->gridSpY != r12Defaults.gridSpY
            || !sameCoord(ent->viewDir, r12Defaults.viewDir)
            || !sameCoord(ent->viewTarget, r12Defaults.viewTarget)
            || ent->viewLength != r12Defaults.viewLength
            || ent->frontClip != r12Defaults.frontClip
            || ent->backClip != r12Defaults.backClip
            || ent->viewHeight != r12Defaults.viewHeight
            || ent->snapAngle != r12Defaults.snapAngle
            || ent->twistAngle != r12Defaults.twistAngle
            || ent->circleZoom != r12Defaults.circleZoom
            || ent->majorGridLines != r12Defaults.majorGridLines
            || ent->statusFlags != r12Defaults.statusFlags
            || ent->styleSheet != r12Defaults.styleSheet
            || ent->renderMode != r12Defaults.renderMode
            || ent->ucsPerViewport != r12Defaults.ucsPerViewport
            || ent->ucsAtOrigin != r12Defaults.ucsAtOrigin
            || !sameCoord(ent->ucsOrigin, r12Defaults.ucsOrigin)
            || !sameCoord(ent->ucsXAxis, r12Defaults.ucsXAxis)
            || !sameCoord(ent->ucsYAxis, r12Defaults.ucsYAxis)
            || ent->ucsElevation != r12Defaults.ucsElevation
            || ent->ucsOrthographicType != r12Defaults.ucsOrthographicType
            || ent->shadePlotMode != r12Defaults.shadePlotMode
            || ent->useDefaultLighting != r12Defaults.useDefaultLighting
            || ent->defaultLightingType != r12Defaults.defaultLightingType
            || ent->brightness != r12Defaults.brightness
            || ent->contrast != r12Defaults.contrast
            || ent->ambientColor != r12Defaults.ambientColor
            || ent->ambientColorRgb != r12Defaults.ambientColorRgb
            || ent->ambientColorName != r12Defaults.ambientColorName);
    const bool losesPreR2007State = version <= DRW::AC1018
        && (!ent->useDefaultLighting || ent->defaultLightingType != 1
            || ent->brightness != 0.0 || ent->contrast != 0.0
            || ent->ambientColor != 250u || ent->ambientColorRgb >= 0
            || !ent->ambientColorName.empty()
            || ent->backgroundHandle != 0u || ent->shadePlotHandle != 0u
            || ent->visualStyleHandle != 0u || ent->m_sunHandle != 0u);
    if (losesPostR12State
        || (version <= DRW::AC1018 && ent->majorGridLines != 0)
        || (version <= DRW::AC1015 && ent->shadePlotMode != 0)
        || losesPreR2007State
        || (version <= DRW::AC1014
            && (ent->clipBoundaryHandle != 0u
                || ent->namedUcsHandle != 0u || ent->baseUcsHandle != 0u))
        || (version <= DRW::AC1009 && !ent->frozenLayerHandles.empty())) {
        m_writeError = true;
        return false;
    }
    const std::uint32_t emittedBackgroundHandle =
        version > DRW::AC1018 && ent->backgroundHandle != 0u
            ? emittedReference(ent->backgroundHandle) : 0u;
    const std::uint32_t emittedShadePlotHandle =
        version > DRW::AC1018 && ent->shadePlotHandle != 0u
            ? emittedReference(ent->shadePlotHandle) : 0u;
    const std::uint32_t emittedClipBoundaryHandle =
        version > DRW::AC1014 && ent->clipBoundaryHandle != 0u
            ? emittedReference(ent->clipBoundaryHandle) : 0u;
    const std::uint32_t emittedNamedUcsHandle =
        version > DRW::AC1014 && ent->namedUcsHandle != 0u
            ? emittedReference(ent->namedUcsHandle) : 0u;
    const std::uint32_t emittedBaseUcsHandle =
        version > DRW::AC1014 && ent->baseUcsHandle != 0u
            ? emittedReference(ent->baseUcsHandle) : 0u;
    const std::uint32_t emittedVisualStyleHandle =
        version > DRW::AC1018 && ent->visualStyleHandle != 0u
            ? emittedReference(ent->visualStyleHandle) : 0u;
    const std::uint32_t emittedSunHandle =
        version > DRW::AC1018 && ent->m_sunHandle != 0u
            ? emittedReference(ent->m_sunHandle) : 0u;
    const auto isResolvedOptional = [](std::uint32_t source,
                                       std::uint32_t emitted) {
        return source == 0u
            || (source != DRW::NoHandle && emitted != 0u
                && emitted != DRW::NoHandle);
    };
    if ((version > DRW::AC1018
         && !isResolvedOptional(ent->backgroundHandle,
                                emittedBackgroundHandle))
        || (version > DRW::AC1018
            && !isResolvedOptional(ent->shadePlotHandle,
                                   emittedShadePlotHandle))
        || (version > DRW::AC1014
            && !isResolvedOptional(ent->clipBoundaryHandle,
                                   emittedClipBoundaryHandle))
        || (version > DRW::AC1014
            && !isResolvedOptional(ent->namedUcsHandle,
                                   emittedNamedUcsHandle))
        || (version > DRW::AC1014
            && !isResolvedOptional(ent->baseUcsHandle,
                                   emittedBaseUcsHandle))
        || (version > DRW::AC1018
            && !isResolvedOptional(ent->visualStyleHandle,
                                   emittedVisualStyleHandle))
        || (version > DRW::AC1018
            && !isResolvedOptional(ent->m_sunHandle, emittedSunHandle)))
        return failDxfWrite();
    std::vector<std::pair<int, std::uint32_t>>
        emittedLayerOverrideReferences;
    if (!ent->layerOverrideReferences.empty()) {
        if (version <= DRW::AC1009
            || !DRW::reserve(
                emittedLayerOverrideReferences,
                static_cast<int>(ent->layerOverrideReferences.size())))
            return failDxfWrite();
        for (const DRW_Viewport::LayerOverrideReference& reference :
                ent->layerOverrideReferences) {
            if ((reference.groupCode != 335 && reference.groupCode != 343
                 && reference.groupCode != 344)
                || reference.handle == 0u
                || reference.handle == DRW::NoHandle
                || reference.handle
                    > std::numeric_limits<std::uint32_t>::max())
                return failDxfWrite();
            const std::uint32_t sourceHandle =
                static_cast<std::uint32_t>(reference.handle);
            const std::uint32_t plannedEntityHandle =
                remapEntityHandle(sourceHandle);
            const std::uint32_t emittedHandle = m_referenceResolver
                ? resolveReference(sourceHandle)
                : (plannedEntityHandle != sourceHandle
                    ? plannedEntityHandle : emittedReference(sourceHandle));
            if (emittedHandle == 0u || emittedHandle == DRW::NoHandle)
                return failDxfWrite();
            emittedLayerOverrideReferences.emplace_back(
                reference.groupCode, emittedHandle);
        }
    }
    std::vector<std::uint32_t> emittedFrozenLayerHandles;
    if (version > DRW::AC1009) {
        if (!DRW::reserve(emittedFrozenLayerHandles,
                          static_cast<int>(ent->frozenLayerHandles.size())))
            return failDxfWrite();
        for (const std::uint32_t source : ent->frozenLayerHandles) {
            if (source == 0u)
                continue;
            const std::uint32_t emitted = emittedReference(source);
            if (source == DRW::NoHandle || emitted == 0u
                || emitted == DRW::NoHandle)
                return failDxfWrite();
            emittedFrozenLayerHandles.push_back(emitted);
        }
    }
    EntityRecordScope scope(*this, ent);
    if (!writer->writeString(0, "VIEWPORT")) {
        m_writeError = true;
        return false;
    }
    if (!writeEntity(ent, true))
        return false;
    bool result = true;
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbViewport");
    }
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    if (ent->basePoint.z != 0.0)
        writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(40, ent->pswidth);
    writer->writeDouble(41, ent->psheight);
    writer->writeInt16(68, ent->vpstatus);
    writer->writeInt16(69, ent->vpID);
    writer->writeDouble(12, ent->centerPX);
    writer->writeDouble(22, ent->centerPY);
    if (version > DRW::AC1009) {
        writer->writeDouble(13, ent->snapPX);
        writer->writeDouble(23, ent->snapPY);
        writer->writeDouble(14, ent->snapSpPX);
        writer->writeDouble(24, ent->snapSpPY);
        writer->writeDouble(15, ent->gridSpX);
        writer->writeDouble(25, ent->gridSpY);
        writer->writeDouble(16, ent->viewDir.x);
        writer->writeDouble(26, ent->viewDir.y);
        writer->writeDouble(36, ent->viewDir.z);
        writer->writeDouble(17, ent->viewTarget.x);
        writer->writeDouble(27, ent->viewTarget.y);
        writer->writeDouble(37, ent->viewTarget.z);
        writer->writeDouble(42, ent->viewLength);
        writer->writeDouble(43, ent->frontClip);
        writer->writeDouble(44, ent->backClip);
        writer->writeDouble(45, ent->viewHeight);
        writer->writeDouble(50, ent->snapAngle);
        writer->writeDouble(51, ent->twistAngle);
        writer->writeInt16(72, static_cast<int>(ent->circleZoom));
        if (version > DRW::AC1018)
            writer->writeInt16(61, ent->majorGridLines);
        writer->writeInt32(90, ent->statusFlags);
        writer->writeUtf8String(1, ent->styleSheet);
        writer->writeInt16(281, ent->renderMode);
        writer->writeInt16(71, ent->ucsPerViewport ? 1 : 0);
        writer->writeInt16(74, ent->ucsAtOrigin ? 1 : 0);
        writer->writeDouble(110, ent->ucsOrigin.x);
        writer->writeDouble(120, ent->ucsOrigin.y);
        writer->writeDouble(130, ent->ucsOrigin.z);
        writer->writeDouble(111, ent->ucsXAxis.x);
        writer->writeDouble(121, ent->ucsXAxis.y);
        writer->writeDouble(131, ent->ucsXAxis.z);
        writer->writeDouble(112, ent->ucsYAxis.x);
        writer->writeDouble(122, ent->ucsYAxis.y);
        writer->writeDouble(132, ent->ucsYAxis.z);
        writer->writeDouble(146, ent->ucsElevation);
        writer->writeInt16(79, ent->ucsOrthographicType);
        for (const std::uint32_t ref : emittedFrozenLayerHandles)
            writer->writeString(331, toHexStr(ref));
    }
    if (version > DRW::AC1015)
        writer->writeInt16(170, ent->shadePlotMode);
    if (version > DRW::AC1018) {
        writer->writeBool(292, ent->useDefaultLighting);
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
        if (ent->shadePlotHandle != 0)
            writer->writeString(333, toHexStr(emittedShadePlotHandle));
    }
    if (version > DRW::AC1014) {
        if (ent->clipBoundaryHandle != 0)
            writer->writeString(340, toHexStr(emittedClipBoundaryHandle));
        if (ent->namedUcsHandle != 0)
            writer->writeString(345, toHexStr(emittedNamedUcsHandle));
        if (ent->baseUcsHandle != 0)
            writer->writeString(346, toHexStr(emittedBaseUcsHandle));
    }
    if (version > DRW::AC1018) {
        if (ent->visualStyleHandle != 0)
            writer->writeString(348, toHexStr(emittedVisualStyleHandle));
        if (ent->m_sunHandle != 0)
            writer->writeString(361, toHexStr(emittedSunHandle));
    }
    for (const auto& reference : emittedLayerOverrideReferences)
        writer->writeString(reference.first, toHexStr(reference.second));
    if (!ent->extData.empty())
        result = writeExtData(ent->extData) && result;
    if (!result || writer->hasWriteError())
        m_writeError = true;
    return result && !writer->hasWriteError();
}

DRW_ImageDef* dxfRW::writeImage(DRW_Image *ent, std::string name) {
    return writeImageRecord(ent, std::move(name), nullptr);
}

DRW_ImageDef* dxfRW::writeImage(
        DRW_Image *ent, std::string name, std::uint64_t importGeneration,
        std::uint32_t sourceDefinitionHandle) {
    if (!preflightDxfWrite())
        return nullptr;
    const auto planned = m_plannedImageDefinitions.find(
        {importGeneration, sourceDefinitionHandle});
    if (sourceDefinitionHandle == 0
        || sourceDefinitionHandle == DRW::NoHandle
        || planned == m_plannedImageDefinitions.end()) {
        m_writeError = true;
        return nullptr;
    }
    return writeImageRecord(ent, std::move(name), planned->second);
}

DRW_ImageDef* dxfRW::writeImageRecord(
        DRW_Image *ent, std::string name,
        DRW_ImageDef *plannedDefinition) {
    if (dynamic_cast<DRW_Wipeout*>(ent) != nullptr) {
        rejectDxfWriteWithReason("IMAGE", "WIPEOUT requires the WIPEOUT entry point");
        return nullptr;
    }
    if (version <= DRW::AC1009) {
        rejectUnsupportedDxfWrite("IMAGE");
        return nullptr; // IMAGE is not available in ACAD R12 / earlier.
    }
    if (!preflightEntity(ent))
        return nullptr;
    if (ent == nullptr || writer == nullptr || !ent->validatePayloadFields()
        || !ent->hasValidDxfOutputClipBoundary()
        || !isValidDxfRasterAdjustments(*ent)) {
        m_writeError = true;
        return nullptr;
    }
    EntityRecordScope scope(*this, ent);
    // A DXF image definition is a named dictionary entry. Normalize an
    // unnamed source before lookup so repeated direct calls cannot create
    // duplicate empty or fallback names.
    if (plannedDefinition == nullptr && name.empty()) {
        if (ent->handle != 0) {
            name = std::string("librecad_image_") + toHexStr(ent->handle);
        } else {
            name = "librecad_image";
            const auto hasImageDefinition = [this](const std::string &candidate) {
                return std::any_of(
                    imageDef.cbegin(), imageDef.cend(),
                    [&candidate](const DRW_ImageDef *definition) {
                        return definition != nullptr
                               && definition->name == candidate;
                    });
            };
            for (std::size_t suffix = 1; hasImageDefinition(name); ++suffix)
                name = "librecad_image_" + std::to_string(suffix);
        }
    }
    //search if exist imagedef with this mane (image inserted more than 1 time)
    //RLZ: imagedef_reactor seem needed to read in acad
    DRW_ImageDef *id = plannedDefinition;
    std::unique_ptr<DRW_ImageDef> newId;
    if (id == nullptr) {
        for (unsigned int i=0; i<imageDef.size(); i++) {
            if (imageDef.at(i)->name == name ) {
                id = imageDef.at(i);
                continue;
            }
        }
    }
    if (id == NULL) {
        if (imageDef.size() >= DRW_Dictionary::kMaxEntries)
            return failDxfWrite(), nullptr;
        newId = std::make_unique<DRW_ImageDef>();
        id = newId.get();
        if (!allocateDxfHandle(id->handle))
            return nullptr;
    }
    if (id->reactorHandles.size() > dwgSafety::MaxReactorCount
        || id->reactors.size() >= dwgSafety::MaxReactorCount) {
        failDxfWrite();
        return nullptr;
    }
    if (plannedDefinition == nullptr)
        id->name = name;
    std::uint32_t reactorHandle = 0;
    const DRW_ImageDefinitionReactor* sourceReactor = nullptr;
    const auto sourcePlan = m_imagePlanReactorSources.find(plannedDefinition);
    if (sourcePlan != m_imagePlanReactorSources.end()) {
        const auto candidate = sourcePlan->second.find(ent->m_imageDefReactorHandle);
        if (candidate != sourcePlan->second.end()) {
            sourceReactor = candidate->second;
            if (sourceReactor->parentHandle != ent->handle) return failDxfWrite(), nullptr;
        }
    }
    const auto plannedReactor = sourceReactor == nullptr ? m_plannedImageSourceHandles.end()
        : m_plannedImageSourceHandles.find(sourceReactor->handle);
    if (plannedReactor != m_plannedImageSourceHandles.end()) {
        reactorHandle = plannedReactor->second;
        if (reactorHandle == 0u || isDxfFixedOutputHandle(reactorHandle))
            return failDxfWrite(), nullptr;
    } else if (!allocateDxfHandle(reactorHandle)) return nullptr;
    const std::string idReactor = toHexStr(reactorHandle);

    writer->writeString(0, "IMAGE");
    if (!writeEntity(ent)) {
        m_writeError = true;
        return nullptr;
    }
    writer->writeString(100, "AcDbRasterImage");
    writer->writeInt32(90, ent->m_classVersion);
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(11, ent->secPoint.x);
    writer->writeDouble(21, ent->secPoint.y);
    writer->writeDouble(31, ent->secPoint.z);
    writer->writeDouble(12, ent->vVector.x);
    writer->writeDouble(22, ent->vVector.y);
    writer->writeDouble(32, ent->vVector.z);
    writer->writeDouble(13, ent->sizeu);
    writer->writeDouble(23, ent->sizev);
    writer->writeString(340, toHexStr(id->handle));
    writer->writeInt16(70, ent->m_displayProps);
    writer->writeInt16(280, ent->clip);
    writer->writeInt16(281, ent->brightness);
    writer->writeInt16(282, ent->contrast);
    writer->writeInt16(283, ent->fade);
    writer->writeString(360, idReactor);
    // Clip boundary (ezdxf acdb_raster_image order): type 71, count 91,
    // then 14/24 vertices. A polygonal path (>=3 pts) is type 2; otherwise
    // emit the rectangular default (type 1, two opposite corners in
    // image-pixel coords) so consumers never see count=0.
    if (ent->clipPath.size() == 2) {
        writer->writeInt16(71, 1);
        writer->writeInt32(91, 2);
        for (const DRW_Coord& v : ent->clipPath) {
            writer->writeDouble(14, v.x);
            writer->writeDouble(24, v.y);
        }
    } else if (ent->clipPath.size() >= 3) {
        writer->writeInt16(71, 2);
        writer->writeInt32(91, static_cast<std::int32_t>(ent->clipPath.size()));
        for (const DRW_Coord& v : ent->clipPath) {
            writer->writeDouble(14, v.x);
            writer->writeDouble(24, v.y);
        }
    } else {
        writer->writeInt16(71, 1);
        writer->writeInt32(91, 2);
        writer->writeDouble(14, -0.5);
        writer->writeDouble(24, -0.5);
        writer->writeDouble(14, ent->sizeu - 0.5);
        writer->writeDouble(24, ent->sizev - 0.5);
    }
    if (version >= DRW::AC1024) {
        writer->writeBool(290, ent->clipMode);  // R2010+ clip mode
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData)) {
        return nullptr;
    }
    if (writer->hasWriteError()) {
        m_writeError = true;
        return nullptr;
    }
    try {
        if (newId) {
            // Transfer ownership only after vector insertion succeeds;
            // otherwise a bad_alloc would leak the definition.
            imageDef.push_back(newId.get());
            newId.release();
        }
        if (id->reactors.find(idReactor) != id->reactors.end()) {
            m_writeError = true;
            return nullptr;
        }
        if (m_recordStateScopeDepth != 0) {
            DxfWriteMutation mutation;
            mutation.kind = DxfWriteMutationKind::ImageReactorInsert;
            mutation.key = idReactor;
            mutation.imageDef = id;
            m_dxfWriteMutations.push_back(std::move(mutation));
        }
        const auto inserted = id->reactors.emplace(
            idReactor, toHexStr(ent->handle));
        if (!inserted.second) {
            m_writeError = true;
            return nullptr;
        }
        if (plannedDefinition != nullptr && ent->m_imageDefReactorHandle != 0u) {
            const auto replacements = m_regeneratedImageSourceReactors.find(id);
            if (replacements != m_regeneratedImageSourceReactors.end()
                && replacements->second.count(ent->m_imageDefReactorHandle) != 0u) {
                m_writeError = true; return nullptr;
            }
            if (m_recordStateScopeDepth != 0) {
                DxfWriteMutation mutation;
                mutation.kind = DxfWriteMutationKind::ImageSourceReactorInsert;
                mutation.imageDef = id; mutation.handle = ent->m_imageDefReactorHandle;
                m_dxfWriteMutations.push_back(std::move(mutation));
            }
            m_regeneratedImageSourceReactors[id].emplace(ent->m_imageDefReactorHandle, reactorHandle);
        }
    } catch (...) {
        m_writeError = true;
        return nullptr;
    }
    if (!scope.commit())
        return nullptr;
    return id;
}

bool dxfRW::writeMultiLeader(DRW_MLeader *ent){
    if (!preflightEntity(ent) || !ent->validateDxf()) {
        m_writeError = true;
        return false;
    }
    if (version < DRW::AC1021)
        return rejectUnsupportedDxfWrite("MULTILEADER");
    // The model has no typed TOLERANCE-content payload for a MULTILEADER.
    // Refuse that and unknown future content types instead of publishing a
    // content-type tag whose corresponding semantics cannot be serialized.
    if (ent->styleContentType > 2u)
        return failDxfWrite();
    // Autodesk's class-specific MLEADER DXF tables define scalar color
    // indices for these nested fields, but do not define per-field truecolor,
    // color-name, or color-book extensions.  Do not silently project DWG CMC
    // metadata into the scalar groups below.
    const auto hasUnrepresentedColor = [](
            int scalar, std::int32_t rgb24, const UTF8STRING& name,
            const UTF8STRING& bookName, std::uint8_t sourceMethod,
            std::uint8_t flags, std::uint16_t reservedIndex) {
        if (rgb24 != -1 || !name.empty() || !bookName.empty()
            || flags != 0u || reservedIndex != 0u)
            return true;
        if (sourceMethod == 0xFFu)
            return false;
        if (scalar < 0 || scalar > 256)
            return true;
        const std::uint8_t scalarMethod = scalar == 256 ? 0xC0u
            : scalar == 0 ? 0xC1u
            : scalar <= 255 ? 0xC3u : 0xFFu;
        return sourceMethod != scalarMethod;
    };
    bool hasUnrepresentedCmc =
        hasUnrepresentedColor(ent->leaderColor, ent->leaderColorRgb,
                              ent->leaderColorName, ent->leaderColorBookName,
                              ent->leaderColorDwgMethod,
                              ent->leaderColorDwgFlags,
                              ent->leaderColorDwgIndex)
        || hasUnrepresentedColor(ent->styleTextColor,
                                 ent->styleTextColorRgb,
                                 ent->styleTextColorName,
                                 ent->styleTextColorBookName,
                                 ent->styleTextColorDwgMethod,
                                 ent->styleTextColorDwgFlags,
                                 ent->styleTextColorDwgIndex)
        || hasUnrepresentedColor(ent->styleBlockColor,
                                 ent->styleBlockColorRgb,
                                 ent->styleBlockColorName,
                                 ent->styleBlockColorBookName,
                                 ent->styleBlockColorDwgMethod,
                                 ent->styleBlockColorDwgFlags,
                                 ent->styleBlockColorDwgIndex)
        || hasUnrepresentedColor(ent->context.textColor,
                                 ent->context.textColorRgb,
                                 ent->context.textColorName,
                                 ent->context.textColorBookName,
                                 ent->context.textColorDwgMethod,
                                 ent->context.textColorDwgFlags,
                                 ent->context.textColorDwgIndex)
        || hasUnrepresentedColor(ent->context.bgFillColor,
                                 ent->context.bgFillColorRgb,
                                 ent->context.bgFillColorName,
                                 ent->context.bgFillColorBookName,
                                 ent->context.bgFillColorDwgMethod,
                                 ent->context.bgFillColorDwgFlags,
                                 ent->context.bgFillColorDwgIndex)
        || hasUnrepresentedColor(ent->context.blockColor,
                                 ent->context.blockColorRgb,
                                 ent->context.blockColorName,
                                 ent->context.blockColorBookName,
                                 ent->context.blockColorDwgMethod,
                                 ent->context.blockColorDwgFlags,
                                 ent->context.blockColorDwgIndex);
    for (const DRW_MLeaderRoot& root : ent->context.roots) {
        for (const DRW_MLeaderLeaderLine& line : root.leaderLines) {
            hasUnrepresentedCmc = hasUnrepresentedCmc
                || hasUnrepresentedColor(line.color, line.colorRgb,
                                         line.colorName, line.colorBookName,
                                         line.colorDwgMethod,
                                         line.colorDwgFlags,
                                         line.colorDwgIndex);
        }
    }
    if (hasUnrepresentedCmc) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Entities,
            DRW::OperationCause::ValidationFailure,
            "unrepresentable-mleader-dxf-cmc-color",
            "MLEADER DXF class fields serialize scalar colors only; RGB, color-name, and color-book CMC data cannot be preserved",
            0, false, ent->handle, ent->handle != DRW::NoHandle);
        return failDxfWrite();
    }
    if (!ent->arrowHeads.empty()
        && (version > DRW::AC1021
            || std::any_of(ent->arrowHeads.begin(), ent->arrowHeads.end(),
                [](const DRW_MLeader::ArrowHeadEntry& entry) {
                    return !entry.hasDxfIndex;
                }))) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Entities,
            DRW::OperationCause::ValidationFailure,
            "unrepresentable-mleader-arrowhead-index",
            version > DRW::AC1021
                ? "legacy MULTILEADER arrowhead entries have no modern DXF representation"
                : "DWG default flags cannot be converted to DXF arrowhead indices",
            0, false, ent->handle, ent->handle != DRW::NoHandle);
        m_writeError = true;
        return false;
    }
    std::map<std::uint32_t, std::uint32_t> emittedReferences;
    const auto remappedReference = [this, &emittedReferences](
            const dwgHandle& reference) {
        if (reference.ref == 0)
            return std::uint32_t{0};
        const auto cached = emittedReferences.find(reference.ref);
        if (cached != emittedReferences.end())
            return cached->second;
        const std::uint32_t emitted = !m_dxfWriteAttemptActive
                && m_referenceResolver
            ? resolveReference(reference.ref)
            : remapObjectHandle(reference.ref);
        try {
            emittedReferences.emplace(reference.ref, emitted);
        } catch (const std::bad_alloc&) {
            m_writeError = true;
            return std::uint32_t{0};
        }
        return emitted;
    };
    const auto referenceCanBeWritten = [&remappedReference](
            const dwgHandle& reference) {
        if (reference.ref == 0)
            return true;
        const std::uint32_t emitted = remappedReference(reference);
        return emitted != 0 && emitted != DRW::NoHandle;
    };
    if (!referenceCanBeWritten(ent->styleHandle)
        || !referenceCanBeWritten(ent->leaderLineTypeHandle)
        || !referenceCanBeWritten(ent->arrowHeadHandle)
        || !referenceCanBeWritten(ent->styleTextStyleHandle)
        || !referenceCanBeWritten(ent->styleBlockHandle)
        || !referenceCanBeWritten(ent->context.textStyleHandle)
        || !referenceCanBeWritten(ent->context.blockTableRecordHandle))
        return failDxfWrite();
    for (const DRW_MLeaderRoot& root : ent->context.roots) {
        for (const DRW_MLeaderLeaderLine& line : root.leaderLines) {
            if (!referenceCanBeWritten(line.lineTypeHandle)
                || !referenceCanBeWritten(line.arrowHandle))
                return failDxfWrite();
        }
    }
    if (version <= DRW::AC1021) {
        for (const DRW_MLeader::ArrowHeadEntry& entry : ent->arrowHeads) {
            if (!referenceCanBeWritten(entry.handle))
                return failDxfWrite();
        }
        for (const DRW_MLeader::BlockLabelEntry& entry : ent->blockLabels) {
            if (!referenceCanBeWritten(entry.attDefHandle))
                return failDxfWrite();
        }
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "MULTILEADER");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbMLeader");

    const DRW_MLeaderAnnotContext &ctx = ent->context;
    const bool hasContext =
        ctx.hasTextContents || ctx.hasContentsBlock || !ctx.roots.empty()
        || ctx.flowDirection != 0;
    auto writeCoord = [&](int xCode, const DRW_Coord &coord) {
        writer->writeDouble(xCode, coord.x);
        writer->writeDouble(xCode + 10, coord.y);
        writer->writeDouble(xCode + 20, coord.z);
    };
    if (hasContext) {
        writer->writeString(300, "CONTEXT_DATA{");
        writer->writeDouble(40, ctx.overallScale);
        writeCoord(10, ctx.contentBasePoint);
        writer->writeDouble(41, ctx.textHeight);
        writer->writeDouble(140, ctx.arrowHeadSize);
        writer->writeDouble(145, ctx.landingGap);
        writer->writeInt16(174, ctx.styleLeftAttach);
        writer->writeInt16(175, ctx.styleRightAttach);
        writer->writeInt16(176, ctx.textAlignType);
        writer->writeInt16(177, ctx.attachmentType);
        writer->writeBool(290, ctx.hasTextContents);
        // Text flow direction is independently represented in CONTEXT_DATA.
        // Keep its established position for the MTEXT branch, but do not drop
        // a parsed non-default value merely because hasTextContents is false.
        if (!ctx.hasTextContents)
            writer->writeInt16(172, ctx.flowDirection);
        if (ctx.hasTextContents) {
            writer->writeUtf8String(304, ctx.textLabel);
            writeCoord(11, ctx.textNormal);
            if (ctx.textStyleHandle.ref != 0)
                writer->writeString(340, toHexStr(
                    remappedReference(ctx.textStyleHandle)));
            writeCoord(12, ctx.textLocation);
            writeCoord(13, ctx.textDirection);
            writer->writeDouble(42, ctx.textRotation);
            writer->writeDouble(43, ctx.boundaryWidth);
            writer->writeDouble(44, ctx.boundaryHeight);
            writer->writeDouble(45, ctx.lineSpacingFactor);
            writer->writeInt16(170, ctx.lineSpacingStyle);
            writer->writeInt32(90, ctx.textColor);
            writer->writeInt16(171, ctx.alignment);
            writer->writeInt16(172, ctx.flowDirection);
            writer->writeInt32(91, ctx.bgFillColor);
            writer->writeDouble(141, ctx.bgScaleFactor);
            writer->writeInt32(92, ctx.bgTransparency);
            writer->writeBool(291, ctx.bgFillEnabled);
            writer->writeBool(292, ctx.bgMaskFillOn);
            writer->writeInt16(173, ctx.columnType);
            writer->writeBool(293, ctx.textHeightAuto);
            writer->writeDouble(142, ctx.columnWidth);
            writer->writeDouble(143, ctx.columnGutter);
            writer->writeBool(294, ctx.columnFlowReversed);
            for (double columnSize : ctx.columnSizes)
                writer->writeDouble(144, columnSize);
            writer->writeBool(295, ctx.wordBreak);
        }
        writer->writeBool(296, ctx.hasContentsBlock);
        if (ctx.hasContentsBlock) {
            writeCoord(14, ctx.blockNormal);
            writeCoord(15, ctx.blockLocation);
            writeCoord(16, ctx.blockScale);
            writer->writeDouble(46, ctx.blockRotation);
            writer->writeInt32(93, ctx.blockColor);
            if (ctx.blockTableRecordHandle.ref != 0)
                writer->writeString(341,
                                    toHexStr(remappedReference(
                                        ctx.blockTableRecordHandle)));
            for (double value : ctx.blockTransform)
                writer->writeDouble(47, value);
        }

        for (const DRW_MLeaderRoot &root : ctx.roots) {
            writer->writeString(302, "LEADER{");
            writer->writeBool(290, root.isContentValid);
            writer->writeBool(291, root.unknown291);
            writeCoord(10, root.connectionPoint);
            writeCoord(11, root.direction);
            writer->writeInt32(90, root.leaderIndex);
            writer->writeDouble(40, root.landingDistance);
            for (const auto &breakPair : root.breaks) {
                writeCoord(12, breakPair.first);
                writeCoord(13, breakPair.second);
            }
            for (const DRW_MLeaderLeaderLine &line : root.leaderLines) {
                writer->writeString(304, "LEADER_LINE{");
                for (const DRW_Coord &point : line.points)
                    writeCoord(10, point);
                for (const auto &breakPair : line.breaks) {
                    writeCoord(11, breakPair.first);
                    writeCoord(12, breakPair.second);
                }
                writer->writeInt32(90, line.segmentIndex);
                writer->writeInt32(91, line.leaderLineIndex);
                writer->writeInt32(93, line.overrideFlags);
                writer->writeInt16(170, line.leaderType);
                writer->writeInt32(92, line.color);
                writer->writeInt16(171, line.lineWeight);
                writer->writeDouble(40, line.arrowSize);
                if (line.lineTypeHandle.ref != 0)
                    writer->writeString(340,
                                        toHexStr(remappedReference(
                                            line.lineTypeHandle)));
                if (line.arrowHandle.ref != 0)
                    writer->writeString(341, toHexStr(
                        remappedReference(line.arrowHandle)));
                writer->writeString(305, "}");
            }
            writer->writeInt16(271, root.attachmentDirection);
            writer->writeString(303, "}");
        }

        writeCoord(110, ctx.basePoint);
        writeCoord(111, ctx.baseDirection);
        writeCoord(112, ctx.baseVertical);
        writer->writeBool(297, ctx.isNormalReversed);
        writer->writeInt16(273, ctx.styleTopAttach);
        writer->writeInt16(272, ctx.styleBottomAttach);
        writer->writeString(301, "}");
    }

    writer->writeInt32(90, ent->overrideFlags);
    writer->writeInt16(170, ent->leaderType);
    writer->writeInt32(91, ent->leaderColor);
    writer->writeInt16(171, ent->leaderLineWeight);
    writer->writeBool(290, ent->landingEnabled);
    writer->writeBool(291, ent->doglegEnabled);
    writer->writeDouble(41, ent->landingDistance);
    writer->writeDouble(42, ent->defaultArrowHeadSize);
    writer->writeInt16(172, ent->styleContentType);
    if (ent->styleHandle.ref != 0)
        writer->writeString(340, toHexStr(remappedReference(ent->styleHandle)));
    if (ent->leaderLineTypeHandle.ref != 0)
        writer->writeString(341, toHexStr(
            remappedReference(ent->leaderLineTypeHandle)));
    if (ent->arrowHeadHandle.ref != 0)
        writer->writeString(342, toHexStr(remappedReference(ent->arrowHeadHandle)));
    if (ent->styleTextStyleHandle.ref != 0)
        writer->writeString(343, toHexStr(
            remappedReference(ent->styleTextStyleHandle)));
    if (ent->styleBlockHandle.ref != 0)
        writer->writeString(344, toHexStr(remappedReference(ent->styleBlockHandle)));
    writer->writeInt16(173, ent->styleLeftAttach);
    writer->writeInt32(95, ent->styleRightAttach);
    writer->writeInt16(174, ent->styleTextAngleType);
    writer->writeInt16(175, ent->unknown175);
    writer->writeInt32(92, ent->styleTextColor);
    writer->writeBool(292, ent->styleTextFrameEnabled);
    writer->writeInt32(93, ent->styleBlockColor);
    if (ent->styleContentType == 1 || ent->styleBlockScale.x != 1.0 ||
        ent->styleBlockScale.y != 1.0 || ent->styleBlockScale.z != 1.0) {
        writer->writeDouble(10, ent->styleBlockScale.x);
        writer->writeDouble(20, ent->styleBlockScale.y);
        writer->writeDouble(30, ent->styleBlockScale.z);
    }
    writer->writeDouble(43, ent->styleBlockRotation);
    writer->writeInt16(176, ent->styleAttachmentType);
    writer->writeBool(293, ent->isAnnotative);
    writer->writeBool(294, ent->isTextDirectionNegative);
    writer->writeInt16(178, ent->ipeAlign);
    writer->writeInt16(179, ent->justification);
    writer->writeDouble(45, ent->scaleFactor);
    writer->writeInt16(271, ent->attachmentDirection);
    writer->writeInt16(273, ent->styleTopAttach);
    writer->writeInt16(272, ent->styleBottomAttach);
    writer->writeBool(295, ent->leaderExtendedToText);
    if (version >= DRW::AC1024)
        writer->writeInt16(270, ent->classVersion);
    if (version <= DRW::AC1021) {
        for (const DRW_MLeader::ArrowHeadEntry &entry : ent->arrowHeads) {
            writer->writeInt32(94, entry.dxfIndex);
            if (entry.handle.ref != 0)
                writer->writeString(345, toHexStr(
                    remappedReference(entry.handle)));
        }
        for (const DRW_MLeader::BlockLabelEntry &entry : ent->blockLabels) {
            if (entry.attDefHandle.ref != 0)
                writer->writeString(330, toHexStr(
                    remappedReference(entry.attDefHandle)));
            writer->writeUtf8String(302, entry.labelText);
            writer->writeInt16(177, entry.uiIndex);
            writer->writeDouble(44, entry.width);
        }
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writeWipeout(DRW_Wipeout *ent) {
    if (!preflightDxfWrite())
        return false;
    // WIPEOUT has one complete raster payload, not a second subclass at the
    // clipping boundary. Autodesk's DXF table names AcDbRasterImage; the
    // interoperable writer layout used here follows the independent writers'
    // AcDbWipeout marker. The reader still tolerates either and old split input.
    // No AcDbRasterImageDef is written: WIPEOUT carries no actual raster.
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("WIPEOUT");
    if (ent == nullptr || writer == nullptr || !ent->validatePayloadFields()
        || !isValidDxfRasterAdjustments(*ent) || !ent->hasValidBoundary()) {
        m_writeError = true;
        return false;
    }
    // Our pre-R2010 output layout does not emit the inversion flag. Reject
    // rather than silently change the masking area: an output-support policy.
    if (ent->clipMode && version <= DRW::AC1021)
        return rejectUnsupportedDxfWrite("WIPEOUT");
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    const std::uint32_t definitionHandle = emittedReference(ent->ref);
    const std::uint32_t reactorHandle =
        emittedReference(ent->m_imageDefReactorHandle);
    WipeoutPreviewWriteScope previewScope(this, ent);
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "WIPEOUT");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbWipeout");
    writer->writeInt32(90, 0);             // existing class-version policy
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(11, ent->secPoint.x);
    writer->writeDouble(21, ent->secPoint.y);
    writer->writeDouble(31, ent->secPoint.z);
    writer->writeDouble(12, ent->vVector.x);
    writer->writeDouble(22, ent->vVector.y);
    writer->writeDouble(32, ent->vVector.z);
    writer->writeDouble(13, ent->sizeu);
    writer->writeDouble(23, ent->sizev);
    writer->writeString(340, toHexStr(definitionHandle));
    writer->writeInt16(70, ent->m_displayProps);
    writer->writeInt16(280, ent->clip);    // 1 = clipping enabled
    writer->writeInt16(281, ent->brightness);
    writer->writeInt16(282, ent->contrast);
    writer->writeInt16(283, ent->fade);
    writer->writeString(360, toHexStr(reactorHandle));
    writer->writeInt16(71, ent->m_clipBoundaryType);
    writer->writeInt32(91, static_cast<std::int32_t>(ent->clipPath.size()));
    for (const DRW_Coord& v : ent->clipPath) {
        writer->writeDouble(14, v.x);
        writer->writeDouble(24, v.y);
    }
    // Group 290 is the R2010+ Clip mode (0 = mask outside, 1 = mask inside);
    // this is shared with IMAGE and is NOT a frame-display flag.  WIPEOUTFRAME
    // (whether the polygon outline is drawn) is global, in WIPEOUTVARIABLES.
    if (version > DRW::AC1021)
        writer->writeBool(290, ent->clipMode);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writePointCloud(DRW_PointCloud *ent){
    if (!preflightEntity(ent))
        return false;
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (ent == nullptr || version <= DRW::AC1018
        || ent->classVersion > std::numeric_limits<std::uint16_t>::max()
        || ent->sourceFileCount < 0
        || ent->sourceFileCount > static_cast<int>(DRW_PointCloud::kMaxItems)
        || ent->sourceFiles.size() != static_cast<std::size_t>(ent->sourceFileCount)
        || ent->pointCount > static_cast<std::uint64_t>(
               std::numeric_limits<std::int32_t>::max())
        || ent->showIntensity || ent->showClipping
        || ent->clippingCount != 0 || !ent->clippings.empty()) {
        m_writeError = true;
        return false;
    }
    // These fields are emitted only by the later POINTCLOUD DXF profile.
    if (version <= DRW::AC1024
        && (ent->definitionHandle != 0u || ent->reactorHandle != 0u
            || ent->intensityScheme != 0
            || ent->intensityStyle.minIntensity != 0.0
            || ent->intensityStyle.maxIntensity != 0.0
            || ent->intensityStyle.lowThreshold != 0.0
            || ent->intensityStyle.highThreshold != 0.0)) {
        m_writeError = true;
        return false;
    }
    if (!finite(ent->origin) || !finite(ent->extentsMin)
        || !finite(ent->extentsMax) || !finite(ent->ucsOrigin)
        || !finite(ent->ucsXDirection) || !finite(ent->ucsYDirection)
        || !finite(ent->ucsZDirection)
        || !std::isfinite(ent->intensityStyle.minIntensity)
        || !std::isfinite(ent->intensityStyle.maxIntensity)
        || !std::isfinite(ent->intensityStyle.lowThreshold)
        || !std::isfinite(ent->intensityStyle.highThreshold)
        || ent->intensityScheme < 0
        || ent->intensityScheme > std::numeric_limits<std::uint16_t>::max()) {
        m_writeError = true;
        return false;
    }
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    std::uint32_t definitionHandle = 0u;
    std::uint32_t reactorHandle = 0u;
    if (version > DRW::AC1024) {
        definitionHandle = emittedReference(ent->definitionHandle);
        reactorHandle = emittedReference(ent->reactorHandle);
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "POINTCLOUD");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbPointCloud");
    writer->writeInt16(70, ent->classVersion);
    writer->writeDouble(10, ent->origin.x);
    writer->writeDouble(20, ent->origin.y);
    writer->writeDouble(30, ent->origin.z);
    writer->writeUtf8String(1, ent->savedFilename);
    writer->writeInt32(90, ent->sourceFileCount);
    for (const UTF8STRING& srcFile : ent->sourceFiles) {
        writer->writeUtf8String(2, srcFile);
    }
    // DXF carries the geometry/reference fields for both source-file forms.
    // The source-count conditional applies to the DWG bit stream only.
    writer->writeDouble(11, ent->extentsMin.x);
    writer->writeDouble(21, ent->extentsMin.y);
    writer->writeDouble(31, ent->extentsMin.z);
    writer->writeDouble(12, ent->extentsMax.x);
    writer->writeDouble(22, ent->extentsMax.y);
    writer->writeDouble(32, ent->extentsMax.z);
    writer->writeInt32(92, static_cast<int>(ent->pointCount));
    writer->writeUtf8String(3, ent->ucsName);
    writer->writeDouble(13, ent->ucsOrigin.x);
    writer->writeDouble(23, ent->ucsOrigin.y);
    writer->writeDouble(33, ent->ucsOrigin.z);
    writer->writeDouble(210, ent->ucsXDirection.x);
    writer->writeDouble(220, ent->ucsXDirection.y);
    writer->writeDouble(230, ent->ucsXDirection.z);
    writer->writeDouble(211, ent->ucsYDirection.x);
    writer->writeDouble(221, ent->ucsYDirection.y);
    writer->writeDouble(231, ent->ucsYDirection.z);
    writer->writeDouble(212, ent->ucsZDirection.x);
    writer->writeDouble(222, ent->ucsZDirection.y);
    writer->writeDouble(232, ent->ucsZDirection.z);
    if (version > DRW::AC1024) {
        writer->writeString(330, toHexStr(definitionHandle));
        writer->writeString(360, toHexStr(reactorHandle));
        writer->writeInt16(71, ent->intensityScheme);
        writer->writeDouble(40, ent->intensityStyle.minIntensity);
        writer->writeDouble(41, ent->intensityStyle.maxIntensity);
        writer->writeDouble(42, ent->intensityStyle.lowThreshold);
        writer->writeDouble(43, ent->intensityStyle.highThreshold);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writePointCloudEx(DRW_PointCloudEx *ent){
    if (!preflightEntity(ent))
        return false;
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto fitsUint16 = [](int value) {
        return value >= 0
            && value <= std::numeric_limits<std::uint16_t>::max();
    };
    const auto integral32 = [](double value) {
        return std::isfinite(value)
            && value >= static_cast<double>(std::numeric_limits<std::int32_t>::min())
            && value <= static_cast<double>(std::numeric_limits<std::int32_t>::max())
            && std::floor(value) == value;
    };
    if (ent == nullptr || version <= DRW::AC1024
        || ent->classVersion > std::numeric_limits<std::uint16_t>::max()
        || ent->croppingCount < 0
        || ent->croppingCount > static_cast<int>(DRW_PointCloudEx::kMaxItems)
        || ent->croppings.size() != static_cast<std::size_t>(ent->croppingCount)
        || (ent->croppingCount != 0
            && (ent->unknownInt0 != 0 || ent->unknownInt1 != 0))) {
        m_writeError = true;
        return false;
    }
    if (!finite(ent->extentsMin) || !finite(ent->extentsMax)
        || !finite(ent->ucsOrigin) || !finite(ent->ucsXDirection)
        || !finite(ent->ucsYDirection) || !finite(ent->ucsZDirection)
        || !std::isfinite(ent->elevationMin)
        || !std::isfinite(ent->elevationMax)
        || !integral32(ent->intensityMin) || !integral32(ent->intensityMax)
        || !fitsUint16(ent->stylizationType)
        || !fitsUint16(ent->intensityOutOfRangeBehavior)
        || !fitsUint16(ent->elevationOutOfRangeBehavior)) {
        m_writeError = true;
        return false;
    }
    for (const DRW_PointCloudExCropping& cropping : ent->croppings) {
        if (cropping.type < 0 || cropping.type > 0xffff
            || cropping.pointCount < 0
            || cropping.pointCount > static_cast<int>(DRW_PointCloudEx::kMaxItems)
            || cropping.points.size() != static_cast<std::size_t>(cropping.pointCount)
            || !finite(cropping.cropPlane)
            || !finite(cropping.cropXDirection)
            || !finite(cropping.cropYDirection)) {
            m_writeError = true;
            return false;
        }
        for (const DRW_Coord& point : cropping.points) {
            if (!finite(point)) {
                m_writeError = true;
                return false;
            }
        }
    }
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    const std::uint32_t definitionHandle =
        emittedReference(ent->definitionHandle);
    const std::uint32_t reactorHandle = emittedReference(ent->reactorHandle);
    // AutoCAD's PointCloudEx contract requires both a definition object and
    // its reactor. A caller-supplied resolver may intentionally omit optional
    // references elsewhere, but serializing either required PointCloudEx edge
    // as handle zero would leave an unusable entity in the drawing.
    if (ent->definitionHandle == 0u || ent->reactorHandle == 0u
        || definitionHandle == 0u || reactorHandle == 0u) {
        m_writeError = true;
        return false;
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "POINTCLOUDEX");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbPointCloud");
    writer->writeInt16(70, ent->classVersion);
    writer->writeDouble(10, ent->extentsMin.x);
    writer->writeDouble(20, ent->extentsMin.y);
    writer->writeDouble(30, ent->extentsMin.z);
    writer->writeDouble(11, ent->extentsMax.x);
    writer->writeDouble(21, ent->extentsMax.y);
    writer->writeDouble(31, ent->extentsMax.z);
    writer->writeDouble(12, ent->ucsOrigin.x);
    writer->writeDouble(22, ent->ucsOrigin.y);
    writer->writeDouble(32, ent->ucsOrigin.z);
    writer->writeDouble(210, ent->ucsXDirection.x);
    writer->writeDouble(220, ent->ucsXDirection.y);
    writer->writeDouble(230, ent->ucsXDirection.z);
    writer->writeDouble(211, ent->ucsYDirection.x);
    writer->writeDouble(221, ent->ucsYDirection.y);
    writer->writeDouble(231, ent->ucsYDirection.z);
    writer->writeDouble(212, ent->ucsZDirection.x);
    writer->writeDouble(222, ent->ucsZDirection.y);
    writer->writeDouble(232, ent->ucsZDirection.z);
    writer->writeBool(290, ent->isLocked);
    writer->writeString(330, toHexStr(definitionHandle));
    writer->writeString(360, toHexStr(reactorHandle));
    writer->writeUtf8String(1, ent->name);
    writer->writeBool(291, ent->showIntensity);
    writer->writeInt16(71, ent->stylizationType);
    writer->writeUtf8String(1, ent->intensityColorScheme);
    writer->writeUtf8String(1, ent->currentColorScheme);
    writer->writeUtf8String(1, ent->classificationColorScheme);
    writer->writeDouble(40, ent->elevationMin);
    writer->writeDouble(41, ent->elevationMax);
    writer->writeInt32(90, static_cast<std::int32_t>(ent->intensityMin));
    writer->writeInt32(91, static_cast<std::int32_t>(ent->intensityMax));
    writer->writeInt16(71, ent->intensityOutOfRangeBehavior);
    writer->writeInt16(72, ent->elevationOutOfRangeBehavior);
    writer->writeBool(292, ent->elevationApplyToFixedRange);
    writer->writeBool(293, ent->intensityAsGradient);
    writer->writeBool(294, ent->elevationAsGradient);
    writer->writeBool(295, ent->showCropping);
    writer->writeInt32(92, ent->croppingCount);
    if (ent->croppingCount == 0) {
        writer->writeInt32(93, ent->unknownInt0);
    writer->writeInt32(93, ent->unknownInt1);
    }
    for (const DRW_PointCloudExCropping& cropping : ent->croppings) {
        writer->writeInt16(280, cropping.type);
        writer->writeBool(290, cropping.isInside);
        writer->writeBool(290, cropping.isInverted);
        writer->writeDouble(13, cropping.cropPlane.x);
        writer->writeDouble(23, cropping.cropPlane.y);
        writer->writeDouble(33, cropping.cropPlane.z);
        writer->writeDouble(213, cropping.cropXDirection.x);
        writer->writeDouble(223, cropping.cropXDirection.y);
        writer->writeDouble(233, cropping.cropXDirection.z);
        writer->writeDouble(213, cropping.cropYDirection.x);
        writer->writeDouble(223, cropping.cropYDirection.y);
        writer->writeDouble(233, cropping.cropYDirection.z);
        writer->writeInt32(93, cropping.pointCount);
        for (const DRW_Coord& point : cropping.points) {
            writer->writeDouble(13, point.x);
            writer->writeDouble(23, point.y);
            writer->writeDouble(33, point.z);
        }
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writePointCloudDef(DRW_PointCloudDef *ent) {
    if (!preflightTableEntry(ent))
        return false;
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("POINTCLOUDDEFINITION");

    const char *recordName = "POINTCLOUDDEFINITION";
    const char *subclassName = "AcDbPointCloudDef";
    switch (ent->m_kind) {
    case DRW_PointCloudDef::Definition:
        break;
    case DRW_PointCloudDef::DefinitionEx:
        recordName = "POINTCLOUDDEFINITIONEX";
        subclassName = "AcDbPointCloudDefEx";
        break;
    case DRW_PointCloudDef::Reactor:
        recordName = "POINTCLOUDDEFREACTOR";
        subclassName = "AcDbPointCloudDefReactor";
        break;
    case DRW_PointCloudDef::ReactorEx:
        recordName = "POINTCLOUDDEFREACTOREX";
        subclassName = "AcDbPointCloudDefReactorEx";
        break;
    default:
        m_writeError = true;
        return false;
    }
    if (ent->m_classVersion < 0
        || ent->m_classVersion > DRW_PointCloudDef::kMaxClassVersion
        || ent->m_pointCount > DRW_PointCloudDef::kMaxPointCount) {
        m_writeError = true;
        return false;
    }

    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (sourceHandle != 0u
        && (emittedHandle == 0u || emittedHandle == DRW::NoHandle
            || isDxfFixedOutputHandle(emittedHandle)))
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    if (sourceHandle == 0u) {
        if (!allocateDxfHandle(emittedHandle))
            return false;
    } else if (!reserveHandle(emittedHandle)) {
        return failDxfWrite();
    }

    DxfWriterRecordScope record(*writer);
    writer->writeString(0, recordName);
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, subclassName);
    writer->writeInt32(90, ent->m_classVersion);
    if (ent->m_kind == DRW_PointCloudDef::Definition
        || ent->m_kind == DRW_PointCloudDef::DefinitionEx) {
        writer->writeUtf8String(1, ent->m_sourceFilename);
        writer->writeInt16(280, ent->m_isLoaded ? 1 : 0);
        writer->writeInt64(160, static_cast<std::int64_t>(ent->m_pointCount));
        writer->writeDouble(10, ent->m_extentsMin.x);
        writer->writeDouble(20, ent->m_extentsMin.y);
        writer->writeDouble(30, ent->m_extentsMin.z);
        writer->writeDouble(11, ent->m_extentsMax.x);
        writer->writeDouble(21, ent->m_extentsMax.y);
        writer->writeDouble(31, ent->m_extentsMax.z);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (writer->hasWriteError() || !preflightDxfWrite()
        || (sourceHandle != 0u
            && !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writeNavisworksModelDef(DRW_NavisworksModelDef *ent) {
    if (!preflightTableEntry(ent))
        return false;
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("NAVISWORKSMODELDEF");
    if (ent->m_flags < 0 || ent->m_flags > DRW_NavisworksModelDef::kMaxFlags
        || ent->m_path.size() > DRW_NavisworksModelDef::kMaxPathLength) {
        m_writeError = true;
        return false;
    }
    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (sourceHandle != 0u
        && (emittedHandle == 0u || emittedHandle == DRW::NoHandle
            || isDxfFixedOutputHandle(emittedHandle)))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (sourceHandle == 0u) {
        if (!allocateDxfHandle(emittedHandle))
            return false;
    } else if (!reserveHandle(emittedHandle)) {
        return failDxfWrite();
    }
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "NAVISWORKSMODELDEF");
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbNavisworksModelDef");
    writer->writeInt16(70, static_cast<std::int16_t>(ent->m_flags));
    writer->writeUtf8String(1, ent->m_path);
    writer->writeBool(290, ent->m_status);
    writer->writeDouble(10, ent->m_minExtent.x);
    writer->writeDouble(20, ent->m_minExtent.y);
    writer->writeDouble(30, ent->m_minExtent.z);
    writer->writeDouble(11, ent->m_maxExtent.x);
    writer->writeDouble(21, ent->m_maxExtent.y);
    writer->writeDouble(31, ent->m_maxExtent.z);
    writer->writeBool(291, ent->m_hostDrawingVisibility);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (writer->hasWriteError() || !preflightDxfWrite()
        || (sourceHandle != 0u
            && !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writePointCloudColorMap(DRW_PointCloudColorMap *ent) {
    if (!preflightTableEntry(ent))
        return false;
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("POINTCLOUDCOLORMAP");
    if (ent->m_classVersion < 0
        || ent->m_classVersion > DRW_PointCloudColorMap::kMaxClassVersion
        || ent->m_colorRamps.size() > DRW_PointCloudColorMap::kMaxRamps
        || ent->m_classificationColorRamps.size() > DRW_PointCloudColorMap::kMaxRamps
        || ent->m_colorRampCount != ent->m_colorRamps.size()
        || ent->m_classificationColorRampCount
               != ent->m_classificationColorRamps.size())
    {
        m_writeError = true;
        return false;
    }
    const auto validScheme = [](const UTF8STRING& scheme) {
        return scheme.size() <= DRW_PointCloudColorMap::kMaxColorSchemeLength;
    };
    if (!validScheme(ent->m_defaultIntensityColorScheme)
        || !validScheme(ent->m_defaultElevationColorScheme)
        || !validScheme(ent->m_defaultClassificationColorScheme)) {
        m_writeError = true;
        return false;
    }

    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (sourceHandle != 0u
        && (emittedHandle == 0u || emittedHandle == DRW::NoHandle
            || isDxfFixedOutputHandle(emittedHandle)))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (sourceHandle == 0u) {
        if (!allocateDxfHandle(emittedHandle))
            return false;
    } else if (!reserveHandle(emittedHandle)) {
        return failDxfWrite();
    }
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "POINTCLOUDCOLORMAP");
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbPointCloudColorMap");
    writer->writeInt32(90, ent->m_classVersion);
    writer->writeUtf8String(1, ent->m_defaultIntensityColorScheme);
    writer->writeUtf8String(1, ent->m_defaultElevationColorScheme);
    writer->writeUtf8String(1, ent->m_defaultClassificationColorScheme);
    const auto writeRamps = [&](const std::vector<DRW_PointCloudColorMapRamp>& ramps) {
        for (const auto& ramp : ramps) {
            if (ramp.m_classVersion < 0
                || ramp.m_classVersion > DRW_PointCloudColorMap::kMaxClassVersion
                || ramp.m_rampCount < ramp.m_colorSchemes.size()
                || ramp.m_rampCount > DRW_PointCloudColorMap::kMaxColorsPerRamp)
            {
                m_writeError = true;
                return false;
            }
            writer->writeInt32(91, static_cast<std::int32_t>(ramp.m_rampCount));
            writer->writeInt32(90, ramp.m_classVersion);
            for (const UTF8STRING& scheme : ramp.m_colorSchemes) {
                if (!validScheme(scheme)) {
                    m_writeError = true;
                    return false;
                }
                writer->writeUtf8String(1, scheme);
            }
        }
        return true;
    };
    if (!writeRamps(ent->m_colorRamps))
        return false;
    if (!ent->m_classificationColorRamps.empty()) {
        writer->writeInt16(70, 1);
        if (!writeRamps(ent->m_classificationColorRamps))
            return false;
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (writer->hasWriteError() || !preflightDxfWrite()
        || (sourceHandle != 0u
            && !bindDxfWriteSourceObjectHandle(sourceHandle, emittedHandle))
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writeNavisworksModel(DRW_NavisworksModel *ent) {
    if (!preflightEntity(ent))
        return false;
    if (version < DRW::AC1015)
        return rejectUnsupportedDxfWrite("NAVISWORKSMODEL");
    if (!std::isfinite(ent->unitFactor)
        || !std::all_of(ent->transform.begin(), ent->transform.end(),
                        [](double value) { return std::isfinite(value); })) {
        m_writeError = true;
        return false;
    }
    std::uint32_t definitionHandle = 0u;
    if (ent->definitionHandle != 0u) {
        definitionHandle = m_referenceResolver
            ? resolveReference(ent->definitionHandle)
            : remapObjectHandle(ent->definitionHandle);
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "NAVISWORKSMODEL");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbNavisworksModel");
    writer->writeInt16(70, ent->flags);
    if (definitionHandle != 0u)
        writer->writeString(340, toHexStr(definitionHandle));
    for (double value : ent->transform)
        writer->writeDouble(40, value);
    writer->writeDouble(40, ent->unitFactor);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}
