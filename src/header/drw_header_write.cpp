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

#include "drw_header.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <limits>
#include <optional>
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "intern/dxfcode.h"
#include "intern/dxf_hex.h"
#include "intern/drw_dimvar_migration.h"
#include "intern/drw_dbg.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwg_header_time.h"
#include "intern/dwgsafety.h"
#include "intern/dwgheadersection.h"
#include "drw_header_detail.h"

using drw_detail::isCanonicalDxfHeaderVariable;
using drw_detail::kDxfCustomPropertyTag;
using drw_detail::kDxfCustomPropertyValue;
using drw_detail::kDxfPlotStyleId;
using drw_detail::kDxfRequiredVersions;

namespace {

constexpr std::uint32_t kDwgHeaderFlagsKnownMask = 0x00006fffu;

constexpr std::array<int, 32> kDwgLineweights{{
    0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50, 53, 60, 70, 80,
    90, 100, 106, 120, 140, 158, 200, 211, 0, 0, 0, 0, 0, -1, -2, -3
}};

bool dwgLineweightIndex(int lineweight, std::uint32_t& index) noexcept {
    for (std::size_t i = 0; i < kDwgLineweights.size(); ++i) {
        if (i >= 24u && i <= 28u)
            continue;
        if (kDwgLineweights[i] == lineweight) {
            index = static_cast<std::uint32_t>(i);
            return true;
        }
    }
    return false;
}

// Keep unknown-variable fallback separate from the canonical writer: names in
// this inventory are already emitted with field-specific defaults, aliases,
// version gates, and migrations. The list is generated from the group-9 names
// in DRW_Header::write plus its dynamic VisualStyle/property variables.
constexpr char kCanonicalDxfHeaderVariableNames[] =
    "3DDWFPREC ACADMAINTVER ACADVER ANGBASE ANGDIR ATTDIA ATTMODE ATTREQ "
    "AUNITS AUPREC BLIPMODE CAMERADISPLAY CAMERAHEIGHT CECOLOR CELTSCALE "
    "CELTYPE CELWEIGHT CEPSNID CEPSNTYPE CHAMFERA CHAMFERB CHAMFERC "
    "CHAMFERD CLAYER CMATERIAL CMLJUST CMLSCALE CMLSTYLE COORDS CSHADOW DGNFRAME "
    "DIMADEC DIMALT DIMALTD DIMALTF DIMALTMZF DIMALTMZS DIMALTRND "
    "DIMALTTD DIMALTTZ DIMALTU DIMALTZ DIMAPOST DIMARCSYM DIMASO "
    "DIMASSOC DIMASZ DIMATFIT DIMAUNIT DIMAZIN DIMBLK DIMBLK1 DIMBLK2 "
    "DIMCEN DIMCLRD DIMCLRE DIMCLRT DIMDEC DIMDLE DIMDLI DIMDSEP "
    "DIMEXE DIMEXO DIMFIT DIMFRAC DIMFXL DIMFXLON DIMGAP DIMJOGANG "
    "DIMJUST DIMLDRBLK DIMLFAC DIMLIM DIMLTEX1 DIMLTEX2 DIMLTYPE "
    "DIMLUNIT DIMLWD DIMLWE DIMMZF DIMMZS DIMPOST DIMRND DIMSAH "
    "DIMSCALE DIMSD1 DIMSD2 DIMSE1 DIMSE2 DIMSHO DIMSOXD DIMSTYLE "
    "DIMTAD DIMTDEC DIMTFAC DIMTFILL DIMTFILLCLR DIMTIH DIMTIX DIMTM "
    "DIMTMOVE DIMTOFL DIMTOH DIMTOL DIMTOLJ DIMTP DIMTSZ DIMTVP "
    "DIMTXSTY DIMTXT DIMTXTDIRECTION DIMTZIN DIMUNIT DIMUPT DIMZIN "
    "DISPSILH DRAGMODE DWFFRAME DWGCODEPAGE ELEVATION ENDCAPS EXTMAX "
    "EXTMIN EXTNAMES FACETRES FILLETRAD FILLMODE FINGERPRINTGUID GRIDMODE "
    "GRIDUNIT HALOGAP HANDLING HANDSEED HIDETEXT HYPERLINKBASE INDEXCTL "
    "INSBASE INSUNITS INTERFERECOLOR INTERSECTIONCOLOR INTERSECTIONDISPLAY "
    "ISOLINES JOINSTYLE LASTSAVEDBY LATITUDE LENSLENGTH LIGHTGLYPHDISPLAY "
    "LIMCHECK LIMMAX LIMMIN LOFTANG1 LOFTANG2 LOFTMAG1 LOFTMAG2 "
    "LOFTNORMALS LOFTPARAM LONGITUDE LTSCALE LUNITS LUPREC LWDISPLAY "
    "MAXACTVP MEASUREMENT MENU MIRRTEXT NORTHDIRECTION OBSCOLOR OBSLTYPE "
    "OLESTARTUP ORTHOMODE OSMODE PDMODE PDSIZE PELEVATION PELLIPSE "
    "PEXTMAX PEXTMIN PINSBASE PLIMCHECK PLIMMAX PLIMMIN PLINEGEN "
    "PLINEWID PROJECTNAME PROXYGRAPHICS PSLTSCALE PSOLHEIGHT PSOLWIDTH "
    "PSTYLEMODE PSVPSCALE PUCSBASE PUCSNAME PUCSORG PUCSORGBACK "
    "PUCSORGBOTTOM PUCSORGFRONT PUCSORGLEFT PUCSORGRIGHT PUCSORGTOP "
    "PUCSORTHOREF PUCSORTHOVIEW PUCSXDIR PUCSYDIR QTEXTMODE REALWORLDSCALE "
    "REGENMODE SHADEDGE SHADEDIF SHADOWPLANELOCATION SHOWHIST SKETCHINC "
    "SKPOLY SNAPSTYLE SOLIDHIST SORTENTS SPLFRAME SPLINESEGS SPLINETYPE "
    "STEPSIZE STEPSPERSEC STYLESHEET SURFTAB1 SURFTAB2 SURFTYPE SURFU "
    "SURFV TDCREATE TDINDWG TDUPDATE TDUSRTIMER TEXTQLTY TEXTSIZE "
    "TEXTSTYLE THICKNESS TILEMODE TILEMODELIGHTSYNCH TIMEZONE TRACEWID "
    "TREEDEPTH TSTACKALIGN TSTACKSIZE UCSBASE UCSNAME UCSORG UCSORGBACK "
    "UCSORGBOTTOM UCSORGFRONT UCSORGLEFT UCSORGRIGHT UCSORGTOP "
    "UCSORTHOREF UCSORTHOVIEW UCSXDIR UCSYDIR UNITMODE USERI1 USERI2 "
    "USERI3 USERI4 USERI5 USERR1 USERR2 USERR3 USERR4 USERR5 USRTIMER "
    "VERSIONGUID VIEWCTR VISRETAIN WORLDVIEW XCLIPFRAME XEDIT "
    "CUSTOMPROPERTY CUSTOMPROPERTYTAG REQUIREDVERSIONS INTERFEREOBJVS "
    "INTERFEREVPVS DRAGVS";

std::string_view canonicalDxfHeaderVariableName(std::string_view name) {
    if (!name.empty() && name.front() == '$')
        name.remove_prefix(1u);
    return name;
}

char foldHeaderNameByte(char value) noexcept {
    return value >= 'a' && value <= 'z'
        ? static_cast<char>(value - 'a' + 'A') : value;
}

bool headerNamesEqualIgnoringAsciiCase(std::string_view lhs,
                                       std::string_view rhs) noexcept {
    lhs = canonicalDxfHeaderVariableName(lhs);
    rhs = canonicalDxfHeaderVariableName(rhs);
    if (lhs.size() != rhs.size())
        return false;
    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (foldHeaderNameByte(lhs[index]) != foldHeaderNameByte(rhs[index]))
            return false;
    }
    return true;
}

bool isCanonicalDxfHeaderVariableIgnoringAsciiCase(
    std::string_view name) noexcept {
    name = canonicalDxfHeaderVariableName(name);
    std::string_view inventory(kCanonicalDxfHeaderVariableNames);
    while (!inventory.empty()) {
        const std::size_t separator = inventory.find(' ');
        const std::string_view candidate = inventory.substr(0, separator);
        if (headerNamesEqualIgnoringAsciiCase(candidate, name))
            return true;
        if (separator == std::string_view::npos)
            break;
        inventory.remove_prefix(separator + 1u);
    }
    return false;
}

bool unknownHeaderNameIsWritable(std::string_view name) noexcept {
    if (name.empty() || name.find('\0') != std::string_view::npos
        || name.find('\r') != std::string_view::npos
        || name.find('\n') != std::string_view::npos)
        return false;
    return !canonicalDxfHeaderVariableName(name).empty();
}

struct DxfHeaderVisualStyleReference {
    const char* name;
    int code;
};

constexpr std::array<DxfHeaderVisualStyleReference, 3>
    dxfHeaderVisualStyleReferences{{
        {"$INTERFEREOBJVS", 345},
        {"$INTERFEREVPVS", 346},
        {"$DRAGVS", 349}
    }};

bool parseDxfHeaderVisualStyleReferenceValue(const DRW_Variant* value,
                                             int code,
                                             std::uint32_t& handle) {
    if (value == nullptr || value->type() != DRW_Variant::STRING
        || value->code() != code || value->c_str() == nullptr)
        return false;
    const std::string_view text(value->c_str());
    if (text.empty() || text.size() > 16u)
        return false;
    std::uint64_t parsedHandle = 0;
    const char* begin = text.data();
    const char* end = begin + text.size();
    if (!DxfHex::parse(begin, end, parsedHandle)
        || parsedHandle > (std::numeric_limits<std::uint32_t>::max)())
        return false;
    handle = static_cast<std::uint32_t>(parsedHandle);
    return true;
}

bool unknownHeaderHandleIsNull(int code, const DRW_Variant* value) noexcept {
    const DxfHandleRole role = dxfHandleRoleForCode(code);
    if (role == DxfHandleRole::None)
        return true;
    if (value == nullptr || value->type() != DRW_Variant::STRING
        || value->code() != code || value->c_str() == nullptr)
        return false;
    const std::string_view text(value->c_str());
    if (text.empty() || text.size() > 16u)
        return false;
    std::uint64_t handle = 0;
    const char* begin = text.data();
    const char* end = begin + text.size();
    if (!DxfHex::parse(begin, end, handle))
        return false;
    return role == DxfHandleRole::Arbitrary || role == DxfHandleRole::Self
        || handle == 0;
}

bool unknownHeaderVariantIsWritable(const DRW_Variant* value) noexcept {
    if (value == nullptr || value->type() == DRW_Variant::INVALID)
        return false;
    const int code = value->code();
    // Group 0 frames entities, group 9 opens the next HEADER variable, and
    // 10-39 are coordinate components rather than independent scalar fields.
    if (code == 0 || code == 9 || (code >= 10 && code <= 39))
        return false;
    const DxfValueKind kind = dxfValueKindForCode(code);
    switch (value->type()) {
    case DRW_Variant::STRING:
        if (kind != DxfValueKind::Str && kind != DxfValueKind::Bin)
            return false;
        if (value->content.s == nullptr)
            return false;
        {
            const std::string_view text(*value->content.s);
            if (text.find('\0') != std::string_view::npos
                || text.find('\r') != std::string_view::npos
                || text.find('\n') != std::string_view::npos)
                return false;
        }
        return unknownHeaderHandleIsNull(code, value);
    case DRW_Variant::INTEGER:
        if (kind == DxfValueKind::Bln)
            return (value->i_val() == 0 || value->i_val() == 1);
        if (kind == DxfValueKind::I16)
            return value->i_val()
                    >= (std::numeric_limits<std::int16_t>::min)()
                && value->i_val()
                    <= (std::numeric_limits<std::uint16_t>::max)();
        return kind == DxfValueKind::I32
            && value->i_val()
                >= (std::numeric_limits<std::int32_t>::min)()
            && value->i_val()
                <= (std::numeric_limits<std::int32_t>::max)();
    case DRW_Variant::INTEGER64:
        return kind == DxfValueKind::I64;
    case DRW_Variant::DOUBLE:
        return kind == DxfValueKind::Dbl && std::isfinite(value->d_val());
    case DRW_Variant::COORD:
    case DRW_Variant::BINARY:
    case DRW_Variant::INVALID:
        return false;
    }
    return false;
}

bool writeUnknownHeaderVariant(const std::unique_ptr<dxfWriter>& writer,
                              std::string_view name,
                              const DRW_Variant* value) {
    if (writer == nullptr || !unknownHeaderNameIsWritable(name)
        || !unknownHeaderVariantIsWritable(value))
        return false;
    std::string emittedName;
    if (name.front() == '$')
        emittedName.assign(name.data(), name.size());
    else {
        emittedName.reserve(name.size() + 1u);
        emittedName.push_back('$');
        emittedName.append(name.data(), name.size());
    }
    if (!writer->writeString(9, emittedName))
        return false;
    const int code = value->code();
    const DxfValueKind kind = dxfValueKindForCode(code);
    switch (value->type()) {
    case DRW_Variant::STRING:
        if (kind == DxfValueKind::Bin || isDxfHandleCode(code))
            return writer->writeString(code, value->c_str());
        return writer->writeUtf8String(code, value->c_str());
    case DRW_Variant::INTEGER:
        if (kind == DxfValueKind::I16)
            return writer->writeInt16(code, value->i_val());
        if (kind == DxfValueKind::I32)
            return writer->writeInt32(code, value->i_val());
        if (kind == DxfValueKind::Bln)
            return writer->writeBool(code, value->i_val() != 0);
        return false;
    case DRW_Variant::INTEGER64:
        return writer->writeInt64(code, value->i64_val());
    case DRW_Variant::DOUBLE:
        return writer->writeDouble(code, value->d_val());
    case DRW_Variant::COORD:
    case DRW_Variant::BINARY:
    case DRW_Variant::INVALID:
        return false;
    }
    return false;
}

} // namespace

bool drw_detail::isCanonicalDxfHeaderVariable(std::string_view name) {
    name = canonicalDxfHeaderVariableName(name);
    std::string_view inventory(kCanonicalDxfHeaderVariableNames);
    while (!inventory.empty()) {
        const std::size_t separator = inventory.find(' ');
        const std::string_view candidate = inventory.substr(0, separator);
        if (candidate == name)
            return true;
        if (separator == std::string_view::npos)
            break;
        inventory.remove_prefix(separator + 1u);
    }
    return false;
}

bool DRW_Header::canWriteDxfHeaderInitialPreflight(DRW::Version ver) const noexcept {
    // Packed DWG flags decode to group 70, while DXF R2000+ uses group 290.
    // Accept either source form and apply the target's representability check.
    const int headerBooleanGroupCode = 70;
    const int alternateHeaderBooleanGroupCode = 290;
    bool extnamesPresent = false, pstylemodePresent = false, olestartupPresent = false;
    bool lwdisplayPresent = false, xeditPresent = false;
    bool pellipsePresent = false;
    int pellipse = 0;
    const auto legacyVariableAbsent = [this, ver](const char* name) {
        if (ver > DRW::AC1014)
            return true;
        const auto contains = [name](const auto& values) {
            return std::any_of(values.begin(), values.end(), [name](const auto& item) {
                return headerNamesEqualIgnoringAsciiCase(item.first, name);
            });
        };
        return !contains(vars) && !contains(customVars);
    };
    static constexpr std::array<const char*, 18> modernOrthographicUcs{{
        "$UCSBASE", "$UCSORTHOREF", "$UCSORTHOVIEW", "$UCSORGTOP",
        "$UCSORGBOTTOM", "$UCSORGLEFT", "$UCSORGRIGHT", "$UCSORGFRONT", "$UCSORGBACK",
        "$PUCSBASE", "$PUCSORTHOREF", "$PUCSORTHOVIEW", "$PUCSORGTOP",
        "$PUCSORGBOTTOM", "$PUCSORGLEFT", "$PUCSORGRIGHT", "$PUCSORGFRONT", "$PUCSORGBACK"}};
    static constexpr std::array<const char*, 7> modernDimensionFields{{
        "$DIMADEC", "$DIMALTRND", "$DIMAZIN", "$DIMDSEP", "$DIMLDRBLK", "$DIMLWD", "$DIMLWE"}};
    return canWriteDxfHeaderStructure()
        && canWriteDxfUnknownHeaderVariables()
        && canWriteDxfLinetypeScale()
        && canWriteDxfCeltscale()
        && canWriteDxfPsltscale()
        && canWriteDxfMsltscale(ver)
        && canWriteDxfMeasurement()
        && canWriteDxfUcsBaseVariables()
        && canWriteDxfInsunits(ver)
        && canWriteDxfCelweight()
        && canWriteDxfEndcaps()
        && canWriteDxfJoinstyle()
        && legacyVariableAbsent("$CELWEIGHT")
        && legacyVariableAbsent("$ENDCAPS")
        && legacyVariableAbsent("$JOINSTYLE")
        && legacyVariableAbsent("$HYPERLINKBASE")
        && legacyVariableAbsent("$CEPSNTYPE")
        && legacyVariableAbsent("$PSVPSCALE")
        && legacyVariableAbsent("$STYLESHEET")
        && legacyVariableAbsent("$TSTACKALIGN")
        && legacyVariableAbsent("$TSTACKSIZE")
        && std::all_of(modernOrthographicUcs.begin(), modernOrthographicUcs.end(),
                       legacyVariableAbsent)
        && std::all_of(modernDimensionFields.begin(), modernDimensionFields.end(),
                       legacyVariableAbsent)
        // R12 has no output slot for this setting. Continue accepting the
        // existing zero/default path, but do not silently discard a nonzero value.
        && (ver > DRW::AC1009
            || (getDxfHeaderIntegerValue("$PELLIPSE", 70, pellipse, pellipsePresent)
                && (!pellipsePresent || pellipse == 0)))
        && canWriteDxfHeaderIntegerRange("$LWDISPLAY", 290, 0, 1, &lwdisplayPresent)
        && canWriteDxfHeaderIntegerRange("$XEDIT", 290, 0, 1, &xeditPresent)
        && canWriteDxfHeaderFlags()
        && canWriteDxfHeaderIntegerRange("$EXTNAMES", headerBooleanGroupCode, 0, 1,
                                         &extnamesPresent, alternateHeaderBooleanGroupCode)
        && canWriteDxfHeaderIntegerRange("$PSTYLEMODE", headerBooleanGroupCode, 0, 1,
                                         &pstylemodePresent, alternateHeaderBooleanGroupCode)
        && canWriteDxfHeaderIntegerRange("$OLESTARTUP", headerBooleanGroupCode, 0, 1,
                                         &olestartupPresent, alternateHeaderBooleanGroupCode)
        // These settings were added after R14; refuse rather than silently
        // discard any caller-supplied value for an older target.
        && (ver > DRW::AC1014
            || !(extnamesPresent || pstylemodePresent || olestartupPresent
                 || lwdisplayPresent || xeditPresent))
        && canWriteDxfHeaderIntegerRange("$ANGDIR", 70, 0, 1)
        && canWriteDxfHeaderIntegerRange("$ATTMODE", 70, 0, 2)
        && canWriteDxfHeaderIntegerRange("$MIRRTEXT", 70, 0, 1)
        && (ver >= DRW::AC1012
            || (canWriteDxfHeaderIntegerRange("$ATTDIA", 70, 0, 1)
                && canWriteDxfHeaderIntegerRange("$ATTREQ", 70, 0, 1)));
}

void DRW_Header::write(const std::unique_ptr<dxfWriter>& writer, DRW::Version ver){
/*RLZ: TODO complete all vars to AC1024*/
    if (!canWriteDxfHeaderInitialPreflight(ver)) {
        writer->markWriteError();
        return;
    }
    double varDouble;
    int varInt;
    std::string varStr;
    DRW_Coord varCoord;
    int legacyDimunit = 2;
    int legacyDimfit = 3;
    int dimlunit = 2;
    int dimfrac = 0;
    int dimatfit = 3;
    int dimtmove = 0;
    const auto writeHeaderDouble = [this, &writer](const char* name, double fallback, int code = 40) {
        double value;
        writer->writeString(9, name);
        writer->writeDouble(code, getDouble(name, &value) ? value : fallback);
    };
    const auto writeHeaderInt = [this, &writer](const char* name, int fallback, int code = 70) {
        int value;
        writer->writeString(9, name);
        writer->writeInt16(code, getInt(name, &value) ? value : fallback);
    };
    const auto writeHeaderCoord = [this, &writer](const char* name, DRW_Coord point,
                                                   bool includeZ = true) {
        writer->writeString(9, name);
        (void)getCoord(name, &point);
        writer->writeDouble(10, point.x);
        writer->writeDouble(20, point.y);
        if (includeZ)
            writer->writeDouble(30, point.z);
    };
    const auto writeHeaderText = [this, &writer](const char* name, int code,
                                                  std::string_view fallback) {
        std::string value;
        writer->writeString(9, name);
        if (getStr(name, &value))
            writer->writeUtf8String(code, value);
        else
            writer->writeString(code, fallback);
    };
    const auto writeModernBoolean = [&](const char* name, bool defaultValue) {
        if (ver <= DRW::AC1014)
            return;
        int value = 0;
        writer->writeString(9, name);
        writer->writeBool(290, getInt(name, &value) ? value != 0 : defaultValue);
    };
    if (!resolveDxfDimensionVariables(ver, legacyDimunit, legacyDimfit,
                                      dimlunit, dimfrac, dimatfit, dimtmove)
        || !canWriteDxfMaterialReference(ver)
        || !canWriteDxfVisualStyleReferences(ver)
        || !canWriteDxfCustomProperties(ver)
        || !canWriteDxfRequiredVersions(ver)
        || !canWriteDxfPlotStyleId(ver)) {
        writer->markWriteError();
        return;
    }
    writer->writeString(2, "HEADER");
    writer->writeString(9, "$ACADVER");
    switch (ver) {
    case DRW::AC1006: //unsupported version acad 10
    case DRW::AC1009: //acad 11 & 12
        varStr = "AC1009";
        break;
    case DRW::AC1012: //unsupported version acad 13
    case DRW::AC1014: //acad 14
        varStr = "AC1014";
        break;
    case DRW::AC1015: //acad 2000
        varStr = "AC1015";
        break;
    case DRW::AC1018: //acad 2004
        varStr = "AC1018";
        break;
/*    case DRW::AC1021: //acad 2007
        varStr = "AC1021";
        break;*/
    case DRW::AC1024: //acad 2010
        varStr = "AC1024";
        break;
    case DRW::AC1027: //acad 2013
        varStr = "AC1027";
        break;
    case DRW::AC1032: //acad 2018
        varStr = "AC1032";
        break;
    default: //acad 2007 default version
        varStr = "AC1021";
        break;
    }
    writer->writeString(1, varStr);
    writer->setVersion(varStr, true);

    getStr("$ACADVER", &varStr);
    // $ACADMAINTVER (R2000+) was read then discarded. Emit it; the group code
    // changed from 70 (Int16) to 90 (Int32) in R2018+ (ezdxf headervars.py).
    if (ver > DRW::AC1014) {
        writer->writeString(9, "$ACADMAINTVER");
        int maintVer = 0;
        getInt("$ACADMAINTVER", &maintVer);
        if (ver >= DRW::AC1032)
            writer->writeInt32(90, maintVer);
        else
            writer->writeInt16(70, maintVer);
    }

    // Preserve supported HEADER hard pointers as their own variables. These
    // are not VIEWPORT fields even where the numeric group codes overlap.
    for (const DxfHeaderVisualStyleReference& reference :
         dxfHeaderVisualStyleReferences) {
        const auto dollar = vars.find(reference.name);
        const auto bare = vars.find(reference.name + 1);
        const auto value = dollar != vars.end() ? dollar : bare;
        if (value == vars.end())
            continue;
        writer->writeString(9, reference.name);
        writer->writeString(reference.code, value->second->c_str());
    }

    // Preserve only supplied CMATERIAL values. Defaults are drawing-local
    // object IDs, so neither an absent value nor a null implies a new default.
    std::uint32_t materialHandle = 0u;
    bool hasMaterial = false;
    if (!getDxfMaterialReferenceHandle(materialHandle, hasMaterial)) {
        writer->markWriteError();
        return;
    }
    if (hasMaterial) {
        const auto dollar = vars.find("$CMATERIAL");
        const auto value = dollar != vars.end() ? dollar : vars.find("CMATERIAL");
        writer->writeString(9, "$CMATERIAL");
        writer->writeString(347, *value->second->content.s);
    }

    if (!getStr("$DWGCODEPAGE", &varStr)) {
        varStr = "ANSI_1252";
    }
    writer->writeString(9, "$DWGCODEPAGE");
    writer->setCodePage(varStr);
    writer->writeString(3, writer->getCodePage() );
    if (!customProperties.empty()) {
        // R2004+ drawing properties precede HANDSEED in the canonical header
        // order. Keep LASTSAVEDBY present because some readers only accept the
        // following custom-property pairs when this field is emitted.
        writer->writeString(9, "$LASTSAVEDBY");
        varStr.clear();
        getStr("$LASTSAVEDBY", &varStr);
        writer->writeUtf8String(1, varStr);
        for (const auto& property : customProperties) {
            writer->writeString(9, kDxfCustomPropertyTag);
            writer->writeUtf8String(1, property.first);
            writer->writeString(9, kDxfCustomPropertyValue);
            writer->writeUtf8String(1, property.second);
        }
    }
    const auto requiredVersions = vars.find(kDxfRequiredVersions);
    if (requiredVersions != vars.end()) {
        // Keep the signed 64-bit value intact; feature bits are deliberately
        // not interpreted so unrecognized requirements survive unchanged.
        writer->writeString(9, kDxfRequiredVersions);
        writer->writeInt64(160, requiredVersions->second->i64_val());
    }
    writeHeaderCoord("$INSBASE", {0.0, 0.0, 0.0});
    writeHeaderCoord("$EXTMIN", {1.0000000000000000E+020, 1.0000000000000000E+020, 1.0000000000000000E+020});
    writeHeaderCoord("$EXTMAX", {-1.0000000000000000E+020, -1.0000000000000000E+020, -1.0000000000000000E+020});
    writeHeaderCoord("$LIMMIN", {0.0, 0.0}, false);
    writeHeaderCoord("$LIMMAX", {420.0, 297.0}, false);
    writeHeaderInt("$ORTHOMODE", 0);
    writeHeaderInt("$REGENMODE", 1);
    writeHeaderInt("$FILLMODE", 1);
    writeHeaderInt("$QTEXTMODE", 0);
    writeHeaderInt("$MIRRTEXT", 0);
    if (ver == DRW::AC1009){
        writeHeaderInt("$DRAGMODE", 2);
    }
    writer->writeString(9, "$LTSCALE");
    if (getDouble("$LTSCALE", &varDouble)) {
        // Autodesk documents that LTSCALE cannot be zero. Preserve malformed
        // values on input, but do not emit an explicitly invalid scale.
        if (!std::isfinite(varDouble) || varDouble == 0.0)
            writer->markWriteError();
        else
            writer->writeDouble(40, varDouble);
    } else {
        writer->writeDouble(40, 1.0);
    }
    if (ver == DRW::AC1009){
        writeHeaderInt("$OSMODE", 0);
    }
    writeHeaderInt("$ATTMODE", 0);
    writeHeaderDouble("$TEXTSIZE", 2.5);
    writeHeaderDouble("$TRACEWID", 15.68);
    writer->writeString(9, "$TEXTSTYLE");
    if (getStr("$TEXTSTYLE", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(7, varStr);
        else
            writer->writeUtf8String(7, varStr);
    else
        writer->writeString(7, "STANDARD");
    writer->writeString(9, "$CLAYER");
    if (getStr("$CLAYER", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(8, varStr);
        else
            writer->writeUtf8String(8, varStr);
    else
        writer->writeString(8, "0");
    writer->writeString(9, "$CELTYPE");
    if (getStr("$CELTYPE", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(6, varStr);
        else
            writer->writeUtf8String(6, varStr);
    else
        writer->writeString(6, "BYLAYER");
    writeHeaderInt("$CECOLOR", 256, 62);
    if (ver > DRW::AC1009){
        writeHeaderDouble("$CELTSCALE", 1.0);
        writeHeaderInt("$DISPSILH", 0);
        writeHeaderInt("$PELLIPSE", 0);
    }

    writeHeaderDouble("$DIMSCALE", 2.5);
    writeHeaderDouble("$DIMASZ", 2.5);
    writeHeaderDouble("$DIMEXO", 0.625);
    writeHeaderDouble("$DIMDLI", 3.75);
    writeHeaderDouble("$DIMRND", 0.0);
    writeHeaderDouble("$DIMDLE", 0.0);
    writeHeaderDouble("$DIMEXE", 1.25);
    writeHeaderDouble("$DIMTP", 0.0);
    writeHeaderDouble("$DIMTM", 0.0);
    writeHeaderDouble("$DIMTXT", 2.5);
    writeHeaderDouble("$DIMCEN", 2.5);
    writeHeaderDouble("$DIMTSZ", 0.0);
    writeHeaderInt("$DIMTOL", 0);
    writeHeaderInt("$DIMLIM", 0);
    writeHeaderInt("$DIMTIH", 0);
    writeHeaderInt("$DIMTOH", 0);
    writeHeaderInt("$DIMSE1", 0);
    writeHeaderInt("$DIMSE2", 0);
    writeHeaderInt("$DIMTAD", 1);
    writeHeaderInt("$DIMZIN", 8);
    writer->writeString(9, "$DIMBLK");
    if (getStr("$DIMBLK", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(1, varStr);
        else
            writer->writeUtf8String(1, varStr);
    else
        writer->writeString(1, "");
    writeHeaderInt("$DIMASO", 1);
    writeHeaderInt("$DIMSHO", 1);
    writer->writeString(9, "$DIMPOST");
    if (getStr("$DIMPOST", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(1, varStr);
        else
            writer->writeUtf8String(1, varStr);
    else
        writer->writeString(1, "");
    writer->writeString(9, "$DIMAPOST");
    if (getStr("$DIMAPOST", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(1, varStr);
        else
            writer->writeUtf8String(1, varStr);
    else
        writer->writeString(1, "");
    writeHeaderInt("$DIMALT", 0);
    writeHeaderInt("$DIMALTD", 3);
    writeHeaderDouble("$DIMALTF", 0.03937);
    writeHeaderDouble("$DIMLFAC", 1.0);
    writeHeaderInt("$DIMTOFL", 1);
    writeHeaderDouble("$DIMTVP", 0.0);
    writeHeaderInt("$DIMTIX", 0);
    writeHeaderInt("$DIMSOXD", 0);
    writeHeaderInt("$DIMSAH", 0);
    writer->writeString(9, "$DIMBLK1");
    if (getStr("$DIMBLK1", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(1, varStr);
        else
            writer->writeUtf8String(1, varStr);
    else
        writer->writeString(1, "");
    writer->writeString(9, "$DIMBLK2");
    if (getStr("$DIMBLK2", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(1, varStr);
        else
            writer->writeUtf8String(1, varStr);
    else
        writer->writeString(1, "");
    writer->writeString(9, "$DIMSTYLE");
    if (getStr("$DIMSTYLE", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(2, varStr);
        else
            writer->writeUtf8String(2, varStr);
    else
        writer->writeString(2, "STANDARD");
    writeHeaderInt("$DIMCLRD", 0);
    writeHeaderInt("$DIMCLRE", 0);
    writeHeaderInt("$DIMCLRT", 0);
    writeHeaderDouble("$DIMTFAC", 1.0);
    writeHeaderDouble("$DIMGAP", 0.625);
    //post r12 dim vars
    if (ver > DRW::AC1009) {
        writeHeaderInt("$DIMJUST", 0);
        writeHeaderInt("$DIMSD1", 0);
        writeHeaderInt("$DIMSD2", 0);
        writeHeaderInt("$DIMTOLJ", 0);
        writeHeaderInt("$DIMTZIN", 8);
        writeHeaderInt("$DIMALTZ", 0);
        writeHeaderInt("$DIMALTTZ", 0);
        writeHeaderInt("$DIMUPT", 0);
        writeHeaderInt("$DIMDEC", 2);
        writeHeaderInt("$DIMTDEC", 2);
        writeHeaderInt("$DIMALTU", 2);
        writeHeaderInt("$DIMALTTD", 3);
        writeHeaderText("$DIMTXSTY", 7, "STANDARD");
        writeHeaderInt("$DIMAUNIT", 0);
        if (ver > DRW::AC1014) {
            writeHeaderInt("$DIMADEC", 0);
            writeHeaderDouble("$DIMALTRND", 0.0);
            writeHeaderInt("$DIMAZIN", 0);
            writeHeaderInt("$DIMDSEP", 44);
            writer->writeString(9, "$DIMATFIT");
            writer->writeInt16(70, dimatfit);
            writer->writeString(9, "$DIMFRAC");
            writer->writeInt16(70, dimfrac);
            writeHeaderText("$DIMLDRBLK", 1, "STANDARD");
            writer->writeString(9, "$DIMLUNIT");
            writer->writeInt16(70, dimlunit);
            writeHeaderInt("$DIMLWD", -2);
            writeHeaderInt("$DIMLWE", -2);
            writer->writeString(9, "$DIMTMOVE");
            writer->writeInt16(70, dimtmove);
        }

        if (ver > DRW::AC1018) {// and post v2004 dim vars
            writeHeaderDouble("$DIMFXL", 1.0);
            writeHeaderInt("$DIMFXLON", 0);
            writeHeaderDouble("$DIMJOGANG", 0.7854);
            writeHeaderInt("$DIMTFILL", 0);
            writeHeaderInt("$DIMTFILLCLR", 0);
            writeHeaderInt("$DIMARCSYM", 0);
            writeHeaderText("$DIMLTYPE", 6, "");
            writeHeaderText("$DIMLTEX1", 6, "");
            writeHeaderText("$DIMLTEX2", 6, "");
            if (ver > DRW::AC1021) {// and post v2007 dim vars
                writeHeaderInt("$DIMTXTDIRECTION", 0);
                writeHeaderDouble("$DIMALTMZF", 1.0);
                writeHeaderText("$DIMALTMZS", 1, "");
                writeHeaderDouble("$DIMMZF", 1.0);
                writeHeaderText("$DIMMZS", 1, "");
            }
        }// end post v2004 dim vars
    }//end post r12 dim vars

    writeHeaderInt("$LUNITS", 2);
    writeHeaderInt("$LUPREC", 4);
    writeHeaderDouble("$SKETCHINC", 1.0);
    writeHeaderDouble("$FILLETRAD", 0.0);
    writeHeaderInt("$AUNITS", 0);
    writeHeaderInt("$AUPREC", 2);
    writer->writeString(9, "$MENU");
    if (getStr("$MENU", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(1, varStr);
        else
            writer->writeUtf8String(1, varStr);
    else
        writer->writeString(1, ".");
    writeHeaderDouble("$TDCREATE", 0.0);
    writeHeaderDouble("$TDUPDATE", 0.0);
    writeHeaderDouble("$TDINDWG", 0.0);
    writeHeaderDouble("$TDUSRTIMER", 0.0);
    writeHeaderDouble("$ELEVATION", 0.0);
    writeHeaderDouble("$PELEVATION", 0.0);
    writeHeaderDouble("$THICKNESS", 0.0);
    writeHeaderInt("$LIMCHECK", 0);
    if (ver < DRW::AC1015) {
        if (ver > DRW::AC1009) {
            writer->writeString(9, "$DIMUNIT");
            writer->writeInt16(70, legacyDimunit);
            writer->writeString(9, "$DIMFIT");
            writer->writeInt16(70, legacyDimfit);
        }
        writeHeaderInt("$BLIPMODE", 0);
    }
    writeHeaderDouble("$CHAMFERA", 0.0);
    writeHeaderDouble("$CHAMFERB", 0.0);
    if (ver > DRW::AC1009) {
        writeHeaderDouble("$CHAMFERC", 0.0);
        writeHeaderDouble("$CHAMFERD", 0.0);
    }
    writer->writeString(9, "$SKPOLY");
    if (getInt("$SKPOLY", &varInt)) {
        writer->writeInt16(70, varInt);
    } else
        writer->writeInt16(70, 0);
    //rlz: todo, times
    writer->writeString(9, "$USRTIMER");
    if (getInt("$USRTIMER", &varInt)) {
        writer->writeInt16(70, varInt);
    } else
        writer->writeInt16(70, 1);
    writeHeaderDouble("$ANGBASE", 0.0, 50);
    writer->writeString(9, "$ANGDIR");
    if (getInt("$ANGDIR", &varInt)) {
        writer->writeInt16(70, varInt);
    } else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$PDMODE");
    if (getInt("$PDMODE", &varInt)) {
        writer->writeInt16(70, varInt);
    } else
        writer->writeInt16(70, 34);
    writeHeaderDouble("$PDSIZE", 0.0);
    writeHeaderDouble("$PLINEWID", 0.0);
    if (ver < DRW::AC1012) {
        writer->writeString(9, "$COORDS");
        if (getInt("$COORDS", &varInt)) {
            writer->writeInt16(70, varInt);
        } else
            writer->writeInt16(70, 2);
    }
    writer->writeString(9, "$SPLFRAME");
    if (getInt("$SPLFRAME", &varInt)) {
        writer->writeInt16(70, varInt);
    } else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$SPLINETYPE");
    if (getInt("$SPLINETYPE", &varInt)) {
        writer->writeInt16(70, varInt);
    } else
        writer->writeInt16(70, 2);
    writer->writeString(9, "$SPLINESEGS");
    if (getInt("$SPLINESEGS", &varInt)) {
        writer->writeInt16(70, varInt);
    } else
        writer->writeInt16(70, 8);
    if (ver < DRW::AC1012) {
        writer->writeString(9, "$ATTDIA");
        if (getInt("$ATTDIA", &varInt)) {
            writer->writeInt16(70, varInt);
        } else
            writer->writeInt16(70, 1);
        writer->writeString(9, "$ATTREQ");
        if (getInt("$ATTREQ", &varInt)) {
            writer->writeInt16(70, varInt);
        } else
            writer->writeInt16(70, 1);
        writer->writeString(9, "$HANDLING");
        if (getInt("$HANDLING", &varInt)) {
            writer->writeInt16(70, varInt);
        } else
            writer->writeInt16(70, 1);
    }
    writer->writeString(9, "$HANDSEED");
    //RLZ        dxfHex(5, 0xFFFF);
    // Emit $HANDSEED as a fixed-width zero-padded hex placeholder and record the
    // value-field offset so dxfRW can back-patch it with the final handle
    // high-water mark after the OBJECTS section (the header streams first, so the
    // true high-water is not yet known here). handSeed (if pre-set by a DWG-side
    // round-trip) seeds the placeholder; otherwise the legacy 0x20000 ceiling is
    // used and back-patched up if minted/raw handles exceed it.
    {
        std::uint32_t seed = (handSeed != 0) ? handSeed : 0x20000u;
        char buf[kHandseedFieldWidth + 1];
        snprintf(buf, sizeof(buf), "%0*llX", kHandseedFieldWidth,
                 static_cast<unsigned long long>(seed));
        std::ostream *os = writer->stream();
        std::streampos before = os ? os->tellp() : std::streampos(-1);
        writer->writeString(5, std::string(buf));
        if (os && before != std::streampos(-1)) {
            std::streampos after = os->tellp();
            // ASCII: "  5\n"+value+"\n"; binary: code(2)+value+'\0'. In both the
            // value field is the kHandseedFieldWidth bytes ending one byte before
            // `after`, so the field starts at after-(width+1).
            m_handseedValueOffset =
                after - static_cast<std::streamoff>(kHandseedFieldWidth + 1);
        }
    }
    writer->writeString(9, "$SURFTAB1");
    if (getInt("$SURFTAB1", &varInt)) {
        writer->writeInt16(70, varInt);
    } else
        writer->writeInt16(70, 6);
    writer->writeString(9, "$SURFTAB2");
    if (getInt("$SURFTAB2", &varInt)) {
        writer->writeInt16(70, varInt);
    } else
        writer->writeInt16(70, 6);
    writer->writeString(9, "$SURFTYPE");
    if (getInt("$SURFTYPE", &varInt)) {
        writer->writeInt16(70, varInt);
    } else
        writer->writeInt16(70, 6);
    writer->writeString(9, "$SURFU");
    if (getInt("$SURFU", &varInt)) {
        writer->writeInt16(70, varInt);
    } else
        writer->writeInt16(70, 6);
    writer->writeString(9, "$SURFV");
    if (getInt("$SURFV", &varInt)) {
        writer->writeInt16(70, varInt);
    } else
        writer->writeInt16(70, 6);
    if (ver > DRW::AC1014) {
        writeHeaderText("$UCSBASE", 2, "");
    }
    writer->writeString(9, "$UCSNAME");
    if (getStr("$UCSNAME", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(2, varStr);
        else
            writer->writeUtf8String(2, varStr);
    else
        writer->writeString(2, "");
    writeHeaderCoord("$UCSORG", {0.0, 0.0, 0.0});
    writeHeaderCoord("$UCSXDIR", {1.0, 0.0, 0.0});
    writeHeaderCoord("$UCSYDIR", {0.0, 1.0, 0.0});
    if (ver > DRW::AC1014) { // R2000+ orthographic UCS variables
        writeHeaderText("$UCSORTHOREF", 2, "");
        writeHeaderInt("$UCSORTHOVIEW", 0);
        writeHeaderCoord("$UCSORGTOP", {0.0, 0.0, 0.0});
        writeHeaderCoord("$UCSORGBOTTOM", {0.0, 0.0, 0.0});
        writeHeaderCoord("$UCSORGLEFT", {0.0, 0.0, 0.0});
        writeHeaderCoord("$UCSORGRIGHT", {0.0, 0.0, 0.0});
        writeHeaderCoord("$UCSORGFRONT", {0.0, 0.0, 0.0});
        writeHeaderCoord("$UCSORGBACK", {0.0, 0.0, 0.0});
        writeHeaderText("$PUCSBASE", 2, "");
    }
    writer->writeString(9, "$PUCSNAME");
    if (getStr("$PUCSNAME", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(2, varStr);
        else
            writer->writeUtf8String(2, varStr);
    else
        writer->writeString(2, "");
    writeHeaderCoord("$PUCSORG", {0.0, 0.0, 0.0});
    writeHeaderCoord("$PUCSXDIR", {1.0, 0.0, 0.0});
    writeHeaderCoord("$PUCSYDIR", {0.0, 1.0, 0.0});
    if (ver > DRW::AC1014) { // R2000+ orthographic paper-space UCS variables
        writeHeaderText("$PUCSORTHOREF", 2, "");
        writeHeaderInt("$PUCSORTHOVIEW", 0);
        writeHeaderCoord("$PUCSORGTOP", {0.0, 0.0, 0.0});
        writeHeaderCoord("$PUCSORGBOTTOM", {0.0, 0.0, 0.0});
        writeHeaderCoord("$PUCSORGLEFT", {0.0, 0.0, 0.0});
        writeHeaderCoord("$PUCSORGRIGHT", {0.0, 0.0, 0.0});
        writeHeaderCoord("$PUCSORGFRONT", {0.0, 0.0, 0.0});
        writeHeaderCoord("$PUCSORGBACK", {0.0, 0.0, 0.0});
    }

    writeHeaderInt("$USERI1", 0);
    writeHeaderInt("$USERI2", 0);
    writeHeaderInt("$USERI3", 0);
    writeHeaderInt("$USERI4", 0);
    writeHeaderInt("$USERI5", 0);
    writeHeaderDouble("$USERR1", 0.0);
    writeHeaderDouble("$USERR2", 0.0);
    writeHeaderDouble("$USERR3", 0.0);
    writeHeaderDouble("$USERR4", 0.0);
    writeHeaderDouble("$USERR5", 0.0);
    writeHeaderInt("$WORLDVIEW", 1);
    writeHeaderInt("$SHADEDGE", 3);
    writeHeaderInt("$SHADEDIF", 70);
    writeHeaderInt("$ISOLINES", 4);
    writeHeaderDouble("$FACETRES", 0.5);
    writeHeaderInt("$TEXTQLTY", 50);
    writeHeaderInt("$TILEMODE", 1);
    writeHeaderInt("$MAXACTVP", 64);
    if (ver > DRW::AC1009) { //begin post r12 PUCS vars
        writeHeaderCoord("$PINSBASE", {0.0, 0.0, 0.0});
    }
    writeHeaderInt("$PLIMCHECK", 0);
    writeHeaderCoord("$PEXTMIN", {0.0, 0.0, 0.0});
    writeHeaderCoord("$PEXTMAX", {0.0, 0.0, 0.0});

/* RLZ: moved to active VPORT, but can write in header if present*/
    if (getInt("$GRIDMODE", &varInt)) {
        writer->writeString(9, "$GRIDMODE");
        writer->writeInt16(70, varInt);
    }
    if (getInt("$SNAPSTYLE", &varInt)) {
        writer->writeString(9, "$SNAPSTYLE");
        writer->writeInt16(70, varInt);
    }
    if (getCoord("$GRIDUNIT", &varCoord)) {
        writer->writeString(9, "$GRIDUNIT");
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
    }
    if (getCoord("$VIEWCTR", &varCoord)) {
        writer->writeString(9, "$VIEWCTR");
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
    }
/* RLZ: moved to active VPORT, but can write in header if present*/

    writeHeaderCoord("$PLIMMIN", {0.0, 0.0}, false);
    writeHeaderCoord("$PLIMMAX", {297.0, 210.0}, false);
    writeHeaderInt("$UNITMODE", 0);
    writeHeaderInt("$VISRETAIN", 1);
    writeHeaderInt("$PLINEGEN", 0);
    writeHeaderInt("$PSLTSCALE", 1);
    if (ver > DRW::AC1009){//start port r12 vars
        writeHeaderInt("$TREEDEPTH", 3020);
        writeHeaderText("$CMLSTYLE", 2, "Standard");
        writeHeaderInt("$CMLJUST", 0);
        writeHeaderDouble("$CMLSCALE", 20.0);
        writer->writeString(9, "$PROXYGRAPHICS");
        if (getInt("$PROXYGRAPHICS", &varInt) || getInt("$PROXIGRAPHICS", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 1);
        int insunits {Units::None};
        const bool hasInsunits = getInt("$INSUNITS", &insunits);
        int measurementValue {0};
        if (getInt("$MEASUREMENT", &measurementValue)) {
            writer->writeString(9, "$MEASUREMENT");
            writer->writeInt16(70, measurementValue);
        }
        if (ver > DRW::AC1014) {
            writeHeaderInt("$CELWEIGHT", -1, 370);
            writeHeaderInt("$ENDCAPS", 0, 280);
            writeHeaderInt("$JOINSTYLE", 0, 280);
        }
        writeModernBoolean("$LWDISPLAY", false);
        if (ver > DRW::AC1014 && hasInsunits) {
            writer->writeString(9, "$INSUNITS");
            writer->writeInt16(70, insunits);
        }
        if (ver > DRW::AC1014) {
            writeHeaderText("$HYPERLINKBASE", 1, "");
        }
        if (ver > DRW::AC1014) {
            writeHeaderText("$STYLESHEET", 1, "");
        }
        writeModernBoolean("$XEDIT", true);
        if (ver > DRW::AC1014) {
            writeHeaderInt("$CEPSNTYPE", 0, 380);
        }
        bool hasPlotStyleHandle = false;
        std::uint64_t plotStyleHandle = 0;
        if (getDxfPlotStyleIdHandle(plotStyleHandle, hasPlotStyleHandle)
            && hasPlotStyleHandle) {
            const auto dollar = vars.find(kDxfPlotStyleId);
            const auto value = dollar != vars.end()
                ? dollar : vars.find("CEPSNID");
            writer->writeString(9, "$CEPSNID");
            writer->writeString(390, plotStyleHandle == 0
                ? "0" : value->second->c_str());
        }
        writeModernBoolean("$PSTYLEMODE", true);
        if (ver > DRW::AC1014) {
            static const std::string nullGuid = "{00000000-0000-0000-0000-000000000000}";
            writeHeaderText("$FINGERPRINTGUID", 2, nullGuid);
            writeHeaderText("$VERSIONGUID", 2, nullGuid);
        }
        writeModernBoolean("$EXTNAMES", true);
        if (ver > DRW::AC1014) {
            writeHeaderDouble("$PSVPSCALE", 0.0);
        }
        if (ver > DRW::AC1014) {
            writeHeaderInt("$TSTACKALIGN", 1);
            writeHeaderInt("$TSTACKSIZE", 70);
        }
        writeModernBoolean("$OLESTARTUP", false);
    }
    if (ver > DRW::AC1015) {// and post v2004 vars
        writeHeaderInt("$SORTENTS", 127, 280);
        writeHeaderInt("$INDEXCTL", 0, 280);
        writeHeaderInt("$HIDETEXT", 1, 280);
        writer->writeString(9, "$XCLIPFRAME"); //RLZ bool flag, verify in bin version
        if (ver > DRW::AC1021) {
            if (getInt("$XCLIPFRAME", &varInt))
                writer->writeInt16(280, varInt);
            else
                writer->writeInt16(280, 0);
        } else {
            if (getInt("$XCLIPFRAME", &varInt))
                writer->writeBool(290, varInt != 0);
            else
                writer->writeBool(290, false);
        }
        writeHeaderInt("$HALOGAP", 0, 280);
        writer->writeString(9, "$OBSCOLOR");
        if (getInt("$OBSCOLOR", &varInt) || getInt("$OBSCUREDCOLOR", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 257);
        writer->writeString(9, "$OBSLTYPE");
        if (getInt("$OBSLTYPE", &varInt) || getInt("$OBSCUREDLTYPE", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 0);
        writeHeaderInt("$INTERSECTIONDISPLAY", 0, 280);
        writeHeaderInt("$INTERSECTIONCOLOR", 257);
        writeHeaderInt("$DIMASSOC", 1, 280);
        writeHeaderText("$PROJECTNAME", 1, "");
    }
    if (ver > DRW::AC1018) {// and post v2007 vars
        writer->writeString(9, "$CAMERADISPLAY"); //RLZ bool flag, verify in bin version
        if (getInt("$CAMERADISPLAY", &varInt))
            writer->writeBool(290, varInt != 0);
        else
            writer->writeBool(290, false);
        writeHeaderDouble("$LENSLENGTH", 50.0);
        writeHeaderDouble("$CAMERAHEIGHT", 0.0);
        writeHeaderDouble("$STEPSPERSEC", 2.0);
        writeHeaderDouble("$STEPSIZE", 50.0);
        writeHeaderDouble("$3DDWFPREC", 2.0);
        writeHeaderDouble("$PSOLWIDTH", 5.0);
        writeHeaderDouble("$PSOLHEIGHT", 80.0);
        writeHeaderDouble("$LOFTANG1", M_PI_2);
        writeHeaderDouble("$LOFTANG2", M_PI_2);
        writeHeaderDouble("$LOFTMAG1", 0.0);
        writeHeaderDouble("$LOFTMAG2", 0.0);
        writeHeaderInt("$LOFTPARAM", 7);
        writeHeaderInt("$LOFTNORMALS", 1, 280);
        writeHeaderDouble("$LATITUDE", 1.0);
        writeHeaderDouble("$LONGITUDE", 1.0);
        writeHeaderDouble("$NORTHDIRECTION", 0.0);
        writeHeaderInt("$TIMEZONE", -8000);
        writeHeaderInt("$LIGHTGLYPHDISPLAY", 1, 280);
        writeHeaderInt("$TILEMODELIGHTSYNCH", 1, 280);
    //$CMATERIAL is a handle
        writeHeaderInt("$SOLIDHIST", 1, 280);
        writeHeaderInt("$SHOWHIST", 1, 280);
        writeHeaderInt("$DWFFRAME", 2, 280);
        writeHeaderInt("$DGNFRAME", 0, 280);
        writer->writeString(9, "$REALWORLDSCALE"); //RLZ bool flag, verify in bin version
        if (getInt("$REALWORLDSCALE", &varInt))
            writer->writeBool(290, varInt != 0);
        else
            writer->writeBool(290, true);
        writeHeaderInt("$INTERFERECOLOR", 1, 62);
        //$INTERFEREOBJVS is a handle
        //$INTERFEREVPVS is a handle
        writeHeaderInt("$CSHADOW", 0, 280);
        writeHeaderDouble("$SHADOWPLANELOCATION", 0.0);
    }

    std::vector<std::pair<std::string_view, const DRW_Variant*>>
        unknownVariables;
    unknownVariables.reserve(vars.size() + customVars.size());
    for (const auto& item : vars) {
        if (!isCanonicalDxfHeaderVariable(item.first))
            unknownVariables.emplace_back(item.first, item.second);
    }
    for (const auto& item : customVars)
        unknownVariables.emplace_back(item.first, item.second);
    std::sort(unknownVariables.begin(), unknownVariables.end(),
        [](const auto& lhs, const auto& rhs) {
            return lhs.first < rhs.first;
        });
    for (const auto& item : unknownVariables) {
        if (!writeUnknownHeaderVariant(writer, item.first, item.second)) {
            writer->markWriteError();
            return;
        }
    }

#ifdef DRW_DBG
    for ( auto it=vars.begin() ; it != vars.end(); ++it ){
        DRW_DBG((*it).first); DRW_DBG("\n");
    }
#endif
}

bool DRW_Header::getDxfMaterialReferenceHandle(
    std::uint32_t& handle, bool& present) const noexcept {
    handle = 0u;
    present = false;
    const DRW_Variant* value = nullptr;
    // Avoid allocating lookup keys in the noexcept query, including under a
    // caller's allocator failure. There is no new per-HEADER instance state.
    for (const auto& item : vars) {
        const std::string_view key(item.first);
        if (key != "$CMATERIAL" && key != "CMATERIAL")
            continue;
        if (present)
            return false;
        present = true;
        value = item.second;
    }
    if (!present)
        return true;
    if (!value || value->type() != DRW_Variant::STRING
        || value->code() != 347 || !value->content.s)
        return false;
    const std::string_view text(*value->content.s);
    if (text.empty() || text.size() > 16u)
        return false;
    const char* end = text.data() + text.size();
    return DxfHex::parsePrefix(text.data(), end, handle) == end;
}

bool DRW_Header::canWriteDxfMaterialReference(DRW::Version target) const noexcept {
    std::uint32_t handle = 0u;
    bool present = false;
    return getDxfMaterialReferenceHandle(handle, present)
        && (!present || target >= DRW::AC1021);
}

bool DRW_Header::canWriteDxfLinetypeScale() const noexcept {
    const DRW_Variant* value = nullptr;
    bool present = false;
    for (const auto& item : vars) {
        const std::string_view key(item.first);
        if (key != "$LTSCALE" && key != "LTSCALE")
            continue;
        if (present)
            return false;
        present = true;
        value = item.second;
    }
    return !present
        || (value != nullptr && value->type() == DRW_Variant::DOUBLE
            && value->code() == 40 && std::isfinite(value->content.d)
            && value->content.d != 0.0);
}

bool DRW_Header::canWriteDxfCeltscale() const noexcept {
    const DRW_Variant* value = nullptr;
    bool present = false;
    const auto accept = [&](std::string_view key,
                            const DRW_Variant* candidate) {
        if (key != "$CELTSCALE" && key != "CELTSCALE")
            return true;
        if (present)
            return false;
        present = true;
        value = candidate;
        return true;
    };
    for (const auto& item : vars) {
        if (!accept(item.first, item.second))
            return false;
    }
    for (const auto& item : customVars) {
        if (!accept(item.first, item.second))
            return false;
    }
    return !present
        || (value != nullptr && value->type() == DRW_Variant::DOUBLE
            && value->code() == 40 && std::isfinite(value->content.d));
}

bool DRW_Header::canWriteDxfZeroOrOneIntegerHeaderVariable(
        const char* dollarName, bool* foundValue) const noexcept {
    if (dollarName == nullptr || dollarName[0] != '$')
        return false;
    const std::string_view dollarKey(dollarName);
    const std::string_view bareKey = dollarKey.substr(1u);
    const DRW_Variant* value = nullptr;
    bool present = false;
    const auto accept = [&](std::string_view key,
                            const DRW_Variant* candidate) {
        if (!headerNamesEqualIgnoringAsciiCase(key, dollarKey)
            && !headerNamesEqualIgnoringAsciiCase(key, bareKey))
            return true;
        if ((key != dollarKey && key != bareKey) || present)
            return false;
        present = true;
        value = candidate;
        return true;
    };
    for (const auto& item : vars) {
        if (!accept(item.first, item.second))
            return false;
    }
    for (const auto& item : customVars) {
        if (!accept(item.first, item.second))
            return false;
    }
    if (foundValue != nullptr)
        *foundValue = present;
    if (!present)
        return true;
    return value != nullptr && value->type() == DRW_Variant::INTEGER
        && value->code() == 70
        && (value->content.i == 0 || value->content.i == 1);
}

bool DRW_Header::canWriteDxfPsltscale() const noexcept {
    return canWriteDxfZeroOrOneIntegerHeaderVariable("$PSLTSCALE");
}

bool DRW_Header::canWriteDxfMsltscale(DRW::Version target) const noexcept {
    bool present = false;
    if (!canWriteDxfZeroOrOneIntegerHeaderVariable("$MSLTSCALE", &present))
        return false;
    // MSLTSCALE was introduced in AutoCAD 2008. AC1021 spans multiple product
    // releases, so it is the earliest target format that can carry it; the
    // DXF version enum cannot distinguish AutoCAD 2007 from 2008/2009.
    return !present || target >= DRW::AC1021;
}

bool DRW_Header::canWriteDxfMeasurement() const noexcept {
    return canWriteDxfZeroOrOneIntegerHeaderVariable("$MEASUREMENT");
}

bool DRW_Header::canWriteDxfUcsBaseVariables() const noexcept {
    const auto valid = [this](const char* dollarName) noexcept {
        if (dollarName == nullptr || dollarName[0] != '$')
            return false;
        const std::string_view dollarKey(dollarName);
        const std::string_view bareKey = dollarKey.substr(1u);
        const DRW_Variant* value = nullptr;
        bool present = false;
        const auto inspect = [&](const auto& values) noexcept {
            for (const auto& item : values) {
                const std::string_view key(item.first);
                if (!headerNamesEqualIgnoringAsciiCase(key, dollarKey)
                    && !headerNamesEqualIgnoringAsciiCase(key, bareKey))
                    continue;
                // The writer looks up only the canonical dollar spelling. A
                // folded, duplicate, or custom-map alias would otherwise be
                // silently replaced by the empty default.
                if ((key != dollarKey && key != bareKey) || present
                    || item.second == nullptr)
                    return false;
                present = true;
                value = item.second;
            }
            return true;
        };
        return inspect(vars) && inspect(customVars)
            && (!present || (value->type() == DRW_Variant::STRING
                && value->code() == 2));
    };
    return valid("$UCSBASE") && valid("$PUCSBASE");
}

bool DRW_Header::getDxfHeaderIntegerValue(
        const char* dollarName, int groupCode, int& value,
        bool& present, int alternateGroupCode) const noexcept {
    if (dollarName == nullptr || dollarName[0] != '$')
        return false;
    const std::string_view dollarKey(dollarName);
    const std::string_view bareKey = dollarKey.substr(1u);
    value = 0;
    present = false;
    const auto inspect = [&](const auto& values) {
        for (const auto& item : values) {
            const std::string_view key(item.first);
            if (!headerNamesEqualIgnoringAsciiCase(key, dollarKey)
                && !headerNamesEqualIgnoringAsciiCase(key, bareKey))
                continue;
            if ((key != dollarKey && key != bareKey) || present
                || item.second == nullptr
                || item.second->type() != DRW_Variant::INTEGER
                || (item.second->code() != groupCode
                    && item.second->code() != alternateGroupCode))
                return false;
            value = item.second->content.i;
            present = true;
        }
        return true;
    };
    return inspect(vars) && inspect(customVars);
}

bool DRW_Header::canWriteDxfHeaderIntegerRange(
        const char* dollarName, int groupCode, int minimum, int maximum,
        bool* foundValue, int alternateGroupCode) const noexcept {
    if (minimum > maximum)
        return false;
    int value = 0;
    bool present = false;
    if (!getDxfHeaderIntegerValue(dollarName, groupCode, value, present,
                                  alternateGroupCode))
        return false;
    if (foundValue != nullptr)
        *foundValue = present;
    return !present || (value >= minimum && value <= maximum);
}

bool DRW_Header::canWriteDxfInsunits(DRW::Version target) const noexcept {
    bool present = false;
    if (!canWriteDxfHeaderIntegerRange(
            "$INSUNITS", 70, 0, static_cast<int>(UnitCount) - 1,
            &present))
        return false;
    return !present || target > DRW::AC1014;
}

bool DRW_Header::canWriteDwgInsunits() const noexcept {
    int value = 0;
    bool present = false;
    return getDxfHeaderIntegerValue("$INSUNITS", 70, value, present)
        && (!present || (value >= 0 && value < static_cast<int>(UnitCount)));
}

bool DRW_Header::canWriteDxfCelweight() const noexcept {
    int value = 0;
    bool present = false;
    if (!getDxfHeaderIntegerValue("$CELWEIGHT", 370, value, present))
        return false;
    if (!present)
        return true;
    constexpr std::array<int, 27> validLineweights{{
        -3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40,
        50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211
    }};
    return std::find(validLineweights.begin(), validLineweights.end(), value)
        != validLineweights.end();
}

bool DRW_Header::canWriteDxfEndcaps() const noexcept {
    return canWriteDxfHeaderIntegerRange("$ENDCAPS", 280, 0, 3);
}

bool DRW_Header::canWriteDxfJoinstyle() const noexcept {
    return canWriteDxfHeaderIntegerRange("$JOINSTYLE", 280, 0, 3);
}

bool DRW_Header::canWriteDxfLwdisplay() const noexcept {
    return canWriteDxfHeaderIntegerRange("$LWDISPLAY", 290, 0, 1);
}

bool DRW_Header::canWriteDxfXedit() const noexcept {
    return canWriteDxfHeaderIntegerRange("$XEDIT", 290, 0, 1);
}

bool DRW_Header::canWriteDxfHeaderFlags() const noexcept {
    const std::uint32_t unknownFlags =
        m_dwgHeaderFlags & ~kDwgHeaderFlagsKnownMask;
    const std::uint32_t lineweightIndex = m_dwgHeaderFlags & 0x001fu;
    // 24-28 are reserved in the five-bit DWG lineweight code. The DXF
    // projection cannot distinguish those codes from a true zero weight.
    return unknownFlags == 0u
        && !(lineweightIndex >= 24u && lineweightIndex <= 28u);
}

bool DRW_Header::encodeDwgHeaderFlags(std::uint32_t& flags) const noexcept {
    const auto read = [this](const char* name, int groupCode, int minimum,
                             int maximum, int& value, bool& present,
                             int alternateGroupCode = -1) {
        return getDxfHeaderIntegerValue(name, groupCode, value, present,
                                        alternateGroupCode)
            && (!present || (value >= minimum && value <= maximum));
    };
    flags = m_dwgHeaderFlags;
    int value = 0;
    bool present = false;
    if (!read("$CELWEIGHT", 370, -3, 211, value, present))
        return false;
    if (present) {
        std::uint32_t index = 0u;
        if (value == 0 && (flags & 0x001fu) >= 24u
            && (flags & 0x001fu) <= 28u) {
            // Retain an invalid/reserved source code until a caller changes
            // CELWEIGHT to a nonzero supported value.
        } else if (!dwgLineweightIndex(value, index)) {
            return false;
        } else {
            flags = (flags & ~0x001fu) | index;
        }
    }

    const auto update = [&](const char* name, int groupCode, int maximum,
                            std::uint32_t mask, unsigned shift,
                            bool inverted, int alternateGroupCode = -1) {
        int field = 0;
        bool found = false;
        if (!read(name, groupCode, 0, maximum, field, found,
                  alternateGroupCode))
            return false;
        if (found) {
            flags &= ~mask;
            if (maximum == 1) {
                const bool enabled = (field != 0) != inverted;
                if (enabled)
                    flags |= mask;
            } else {
                flags |= (static_cast<std::uint32_t>(field) << shift) & mask;
            }
        }
        return true;
    };
    if (!update("$ENDCAPS", 280, 3, 0x0060u, 5u, false)
        || !update("$JOINSTYLE", 280, 3, 0x0180u, 7u, false)
        || !update("$LWDISPLAY", 290, 1, 0x0200u, 9u, true)
        || !update("$XEDIT", 290, 1, 0x0400u, 10u, true)
        || !update("$EXTNAMES", 70, 1, 0x0800u, 11u, false, 290)
        || !update("$PSTYLEMODE", 70, 1, 0x2000u, 13u, false, 290)
        || !update("$OLESTARTUP", 70, 1, 0x4000u, 14u, false, 290))
        return false;
    return true;
}

void DRW_Header::decodeDwgHeaderFlags(std::uint32_t flags) {
    m_dwgHeaderFlags = flags;
    const std::uint32_t lineweightIndex = flags & 0x001fu;
    storeVar("$CELWEIGHT", new DRW_Variant(370,
        kDwgLineweights[lineweightIndex]));
    storeVar("$ENDCAPS", new DRW_Variant(280,
        static_cast<int>((flags & 0x0060u) >> 5u)));
    storeVar("$JOINSTYLE", new DRW_Variant(280,
        static_cast<int>((flags & 0x0180u) >> 7u)));
    storeVar("$LWDISPLAY", new DRW_Variant(290,
        (flags & 0x0200u) == 0u ? 1 : 0));
    storeVar("$XEDIT", new DRW_Variant(290,
        (flags & 0x0400u) == 0u ? 1 : 0));
    storeVar("$EXTNAMES", new DRW_Variant(70,
        (flags & 0x0800u) != 0u ? 1 : 0));
    storeVar("$PSTYLEMODE", new DRW_Variant(70,
        (flags & 0x2000u) != 0u ? 1 : 0));
    storeVar("$OLESTARTUP", new DRW_Variant(70,
        (flags & 0x4000u) != 0u ? 1 : 0));
}

bool DRW_Header::canWriteDxfVisualStyleReferences(DRW::Version target) const {
    for (const DxfHeaderVisualStyleReference& reference :
         dxfHeaderVisualStyleReferences) {
        std::uint32_t handle = 0;
        bool present = false;
        if (!getDxfVisualStyleReferenceHandle(reference.name, handle,
                                              present)
            || (present && target < DRW::AC1021))
            return false;
    }
    return true;
}

bool DRW_Header::canWriteDxfCustomProperties(DRW::Version target) const noexcept {
    if (!m_dxfCustomPropertiesWellFormed || m_pendingCustomPropertyTag)
        return false;
    return customProperties.empty() || target >= DRW::AC1018;
}

bool DRW_Header::canWriteDxfUnknownHeaderVariables() const noexcept {
    if (!m_dxfHeaderStructureWellFormed)
        return false;
    for (auto item = vars.begin(); item != vars.end(); ++item) {
        const std::string_view name(item->first);
        if (isCanonicalDxfHeaderVariable(name))
            continue;
        if (isCanonicalDxfHeaderVariableIgnoringAsciiCase(name)
            || !unknownHeaderNameIsWritable(name)
            || !unknownHeaderVariantIsWritable(item->second))
            return false;
        for (auto other = std::next(item); other != vars.end(); ++other) {
            if (headerNamesEqualIgnoringAsciiCase(name, other->first))
                return false;
        }
        for (const auto& custom : customVars) {
            if (headerNamesEqualIgnoringAsciiCase(name, custom.first))
                return false;
        }
    }
    for (const auto& item : customVars) {
        const std::string_view name(item.first);
        if (isCanonicalDxfHeaderVariable(name)
            || isCanonicalDxfHeaderVariableIgnoringAsciiCase(name)
            || !unknownHeaderNameIsWritable(name)
            || !unknownHeaderVariantIsWritable(item.second))
            return false;
        for (auto other = std::next(customVars.find(item.first));
             other != customVars.end(); ++other) {
            if (headerNamesEqualIgnoringAsciiCase(name, other->first))
                return false;
        }
    }
    return true;
}

bool DRW_Header::canWriteDxfRequiredVersions(
    DRW::Version target) const noexcept {
    if (!m_dxfRequiredVersionsWellFormed)
        return false;
    auto value = vars.end();
    for (auto it = vars.begin(); it != vars.end(); ++it)
        if (std::string_view(it->first) == kDxfRequiredVersions) {
            value = it;
            break;
        }
    if (value == vars.end())
        return true;
    return target >= DRW::AC1027 && value->second != nullptr
        && value->second->type() == DRW_Variant::INTEGER64
        && value->second->code() == 160;
}

void DRW_Header::clearDxfRequiredVersions() {
    const auto value = vars.find(kDxfRequiredVersions);
    if (value != vars.end()) {
        if (curr == value->second)
            curr = nullptr;
        delete value->second;
        vars.erase(value);
    }
    m_dxfRequiredVersionsWellFormed = true;
}

bool DRW_Header::getDxfPlotStyleIdHandle(std::uint64_t& handle,
                                         bool& present) const noexcept {
    handle = 0;
    present = false;
    auto dollar = vars.end();
    auto bare = vars.end();
    for (auto it = vars.begin(); it != vars.end(); ++it) {
        const std::string_view key(it->first);
        if (key == kDxfPlotStyleId) dollar = it;
        else if (key == "CEPSNID") bare = it;
    }
    if (dollar != vars.end() && bare != vars.end())
        return false;
    const auto value = dollar != vars.end() ? dollar : bare;
    if (value == vars.end())
        return true;
    const DRW_Variant* variant = value->second;
    if (variant == nullptr || variant->type() != DRW_Variant::STRING
        || variant->code() != 390 || variant->c_str() == nullptr)
        return false;
    const std::string_view text(variant->c_str());
    if (text.empty() || text.size() > 16u)
        return false;
    const char* end = text.data() + text.size();
    if (DxfHex::parsePrefix(text.data(), end, handle) != end)
        return false;
    present = true;
    return true;
}

bool DRW_Header::canWriteDxfPlotStyleId(DRW::Version target) const noexcept {
    if (!m_dxfPlotStyleIdWellFormed)
        return false;
    std::uint64_t handle = 0;
    bool present = false;
    return getDxfPlotStyleIdHandle(handle, present)
        && (!present || (target > DRW::AC1014
                         && handle <= (std::numeric_limits<std::uint32_t>::max)()));
}

void DRW_Header::clearDxfPlotStyleId() {
    for (const char* key : {kDxfPlotStyleId, "CEPSNID"}) {
        const auto value = vars.find(key);
        if (value == vars.end())
            continue;
        if (curr == value->second)
            curr = nullptr;
        delete value->second;
        vars.erase(value);
    }
    m_dxfPlotStyleIdWellFormed = true;
}

bool DRW_Header::getDxfVisualStyleReferenceHandle(
    const char* name, std::uint32_t& handle, bool& present) const {
    handle = 0;
    present = false;
    if (name == nullptr)
        return false;
    const auto reference = std::find_if(
        dxfHeaderVisualStyleReferences.begin(),
        dxfHeaderVisualStyleReferences.end(),
        [name](const DxfHeaderVisualStyleReference& candidate) {
            return std::string_view(candidate.name) == name;
        });
    if (reference == dxfHeaderVisualStyleReferences.end())
        return false;
    const auto dollar = vars.find(reference->name);
    const auto bare = vars.find(reference->name + 1);
    if (dollar != vars.end() && bare != vars.end())
        return false;
    const auto value = dollar != vars.end() ? dollar : bare;
    if (value == vars.end())
        return true;
    if (!parseDxfHeaderVisualStyleReferenceValue(
            value->second, reference->code, handle))
        return false;
    present = true;
    return true;
}
