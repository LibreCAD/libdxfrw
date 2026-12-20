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

#include "drw_header_preamble.h"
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

// Check both retained maps without allocating lookup keys. A null entry is
// present and must be rejected by the field's type check.
enum class HeaderNamePolicy { RejectFoldedAliases, ExactOnly };

bool findUniqueHeaderVariable(const DRW_Header& header, std::string_view dollarKey,
                              const DRW_Variant*& value, bool& present,
                              HeaderNamePolicy policy = HeaderNamePolicy::RejectFoldedAliases) noexcept {
    const auto bareKey = dollarKey.substr(1u);
    value = nullptr;
    present = false;
    const auto inspect = [&](const auto& values) {
        for (const auto& item : values) {
            const std::string_view key(item.first);
            if (key != dollarKey && key != bareKey) {
                if (policy == HeaderNamePolicy::RejectFoldedAliases
                    && headerNamesEqualIgnoringAsciiCase(key, dollarKey))
                    return false;
                continue;
            }
            if (present) return false;
            present = true;
            value = item.second;
        }
        return true;
    };
    return inspect(header.vars) && inspect(header.customVars);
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

namespace {

struct DxfHeaderDimensions {
    int legacyDimunit = 2;
    int legacyDimfit = 3;
    int dimlunit = 2;
    int dimfrac = 0;
    int dimatfit = 3;
    int dimtmove = 0;
};

const char* dxfHeaderVersion(DRW::Version ver) {
    switch (ver) {
    case DRW::AC1006:
    case DRW::AC1009: return "AC1009";
    case DRW::AC1012:
    case DRW::AC1014: return "AC1014";
    case DRW::AC1015: return "AC1015";
    case DRW::AC1018: return "AC1018";
    case DRW::AC1024: return "AC1024";
    case DRW::AC1027: return "AC1027";
    case DRW::AC1032: return "AC1032";
    default: return "AC1021";
    }
}

// The getters consume entries, including those with the wrong type. Keep the
// original field order and use the alternate spelling only if the first read fails.
template<class Values>
struct DxfHeaderOutput {
    Values values;
    const std::unique_ptr<dxfWriter>& writer;
    DRW::Version ver;
    std::string& scratch;

    void real(const char* name, double fallback, int code = 40) {
        writer->writeString(9, name);
        values.take(name, fallback);
        writer->writeDouble(code, fallback);
    }

    void integer(const char* name, int fallback, int code = 70, const char* alias = nullptr) {
        writer->writeString(9, name);
        if (!values.take(name, fallback) && alias)
            values.take(alias, fallback);
        writer->writeInt16(code, fallback);
    }

    void resolved(const char* name, int value) {
        writer->writeString(9, name);
        writer->writeInt16(70, value);
    }

    void point(const char* name, DRW_Coord value, bool includeZ = true) {
        writer->writeString(9, name);
        values.take(name, value);
        writer->writeDouble(10, value.x);
        writer->writeDouble(20, value.y);
        if (includeZ)
            writer->writeDouble(30, value.z);
    }

    void text(const char* name, int code, std::string_view fallback) {
        std::string value;
        writer->writeString(9, name);
        if (values.take(name, value))
            writer->writeUtf8String(code, value);
        else
            writer->writeString(code, fallback);
    }

    void symbol(const char* name, int code, std::string_view fallback) {
        writer->writeString(9, name);
        if (!values.take(name, scratch))
            writer->writeString(code, fallback);
        else if (ver == DRW::AC1009)
            writer->writeUtf8Caps(code, scratch);
        else
            writer->writeUtf8String(code, scratch);
    }

    void boolean(const char* name, bool fallback) {
        int value = fallback;
        writer->writeString(9, name);
        values.take(name, value);
        writer->writeBool(290, value != 0);
    }

    void drawing() {
        point("$INSBASE", {0.0, 0.0, 0.0});
        point("$EXTMIN", {1.0000000000000000E+020, 1.0000000000000000E+020, 1.0000000000000000E+020});
        point("$EXTMAX", {-1.0000000000000000E+020, -1.0000000000000000E+020, -1.0000000000000000E+020});
        point("$LIMMIN", {0.0, 0.0}, false);
        point("$LIMMAX", {420.0, 297.0}, false);
        integer("$ORTHOMODE", 0);
        integer("$REGENMODE", 1);
        integer("$FILLMODE", 1);
        integer("$QTEXTMODE", 0);
        integer("$MIRRTEXT", 0);
        if (ver == DRW::AC1009) {
            integer("$DRAGMODE", 2);
        }
        writer->writeString(9, "$LTSCALE");
        double scale = 1.0;
        values.take("$LTSCALE", scale);
        // Preserve malformed input, but never emit an invalid scale.
        if (!std::isfinite(scale) || scale == 0.0)
            writer->markWriteError();
        else
            writer->writeDouble(40, scale);
        if (ver == DRW::AC1009) {
            integer("$OSMODE", 0);
        }
        integer("$ATTMODE", 0);
        real("$TEXTSIZE", 2.5);
        real("$TRACEWID", 15.68);
        symbol("$TEXTSTYLE", 7, "STANDARD");
        symbol("$CLAYER", 8, "0");
        symbol("$CELTYPE", 6, "BYLAYER");
        integer("$CECOLOR", 256, 62);
        if (ver > DRW::AC1009) {
            real("$CELTSCALE", 1.0);
            integer("$DISPSILH", 0);
            integer("$PELLIPSE", 0);
        }
    }

    void dimensions(const DxfHeaderDimensions& dims) {
        real("$DIMSCALE", 2.5);
        real("$DIMASZ", 2.5);
        real("$DIMEXO", 0.625);
        real("$DIMDLI", 3.75);
        real("$DIMRND", 0.0);
        real("$DIMDLE", 0.0);
        real("$DIMEXE", 1.25);
        real("$DIMTP", 0.0);
        real("$DIMTM", 0.0);
        real("$DIMTXT", 2.5);
        real("$DIMCEN", 2.5);
        real("$DIMTSZ", 0.0);
        integer("$DIMTOL", 0);
        integer("$DIMLIM", 0);
        integer("$DIMTIH", 0);
        integer("$DIMTOH", 0);
        integer("$DIMSE1", 0);
        integer("$DIMSE2", 0);
        integer("$DIMTAD", 1);
        integer("$DIMZIN", 8);
        symbol("$DIMBLK", 1, "");
        integer("$DIMASO", 1);
        integer("$DIMSHO", 1);
        symbol("$DIMPOST", 1, "");
        symbol("$DIMAPOST", 1, "");
        integer("$DIMALT", 0);
        integer("$DIMALTD", 3);
        real("$DIMALTF", 0.03937);
        real("$DIMLFAC", 1.0);
        integer("$DIMTOFL", 1);
        real("$DIMTVP", 0.0);
        integer("$DIMTIX", 0);
        integer("$DIMSOXD", 0);
        integer("$DIMSAH", 0);
        symbol("$DIMBLK1", 1, "");
        symbol("$DIMBLK2", 1, "");
        symbol("$DIMSTYLE", 2, "STANDARD");
        integer("$DIMCLRD", 0);
        integer("$DIMCLRE", 0);
        integer("$DIMCLRT", 0);
        real("$DIMTFAC", 1.0);
        real("$DIMGAP", 0.625);
        if (ver > DRW::AC1009) {
            integer("$DIMJUST", 0);
            integer("$DIMSD1", 0);
            integer("$DIMSD2", 0);
            integer("$DIMTOLJ", 0);
            integer("$DIMTZIN", 8);
            integer("$DIMALTZ", 0);
            integer("$DIMALTTZ", 0);
            integer("$DIMUPT", 0);
            integer("$DIMDEC", 2);
            integer("$DIMTDEC", 2);
            integer("$DIMALTU", 2);
            integer("$DIMALTTD", 3);
            text("$DIMTXSTY", 7, "STANDARD");
            integer("$DIMAUNIT", 0);
            if (ver > DRW::AC1014) {
                integer("$DIMADEC", 0);
                real("$DIMALTRND", 0.0);
                integer("$DIMAZIN", 0);
                integer("$DIMDSEP", 44);
                resolved("$DIMATFIT", dims.dimatfit);
                resolved("$DIMFRAC", dims.dimfrac);
                text("$DIMLDRBLK", 1, "STANDARD");
                resolved("$DIMLUNIT", dims.dimlunit);
                integer("$DIMLWD", -2);
                integer("$DIMLWE", -2);
                resolved("$DIMTMOVE", dims.dimtmove);
            }

            if (ver > DRW::AC1018) {
                real("$DIMFXL", 1.0);
                integer("$DIMFXLON", 0);
                real("$DIMJOGANG", 0.7854);
                integer("$DIMTFILL", 0);
                integer("$DIMTFILLCLR", 0);
                integer("$DIMARCSYM", 0);
                text("$DIMLTYPE", 6, "");
                text("$DIMLTEX1", 6, "");
                text("$DIMLTEX2", 6, "");
                if (ver > DRW::AC1021) {
                    integer("$DIMTXTDIRECTION", 0);
                    real("$DIMALTMZF", 1.0);
                    text("$DIMALTMZS", 1, "");
                    real("$DIMMZF", 1.0);
                    text("$DIMMZS", 1, "");
                }
            }
        }
    }

    void unitsAndDrafting(const DxfHeaderDimensions& dims) {
        integer("$LUNITS", 2);
        integer("$LUPREC", 4);
        real("$SKETCHINC", 1.0);
        real("$FILLETRAD", 0.0);
        integer("$AUNITS", 0);
        integer("$AUPREC", 2);
        symbol("$MENU", 1, ".");
        real("$TDCREATE", 0.0);
        real("$TDUPDATE", 0.0);
        real("$TDINDWG", 0.0);
        real("$TDUSRTIMER", 0.0);
        real("$ELEVATION", 0.0);
        real("$PELEVATION", 0.0);
        real("$THICKNESS", 0.0);
        integer("$LIMCHECK", 0);
        if (ver < DRW::AC1015) {
            if (ver > DRW::AC1009) {
                resolved("$DIMUNIT", dims.legacyDimunit);
                resolved("$DIMFIT", dims.legacyDimfit);
            }
            integer("$BLIPMODE", 0);
        }
        real("$CHAMFERA", 0.0);
        real("$CHAMFERB", 0.0);
        if (ver > DRW::AC1009) {
            real("$CHAMFERC", 0.0);
            real("$CHAMFERD", 0.0);
        }
        integer("$SKPOLY", 0);
        integer("$USRTIMER", 1);
        real("$ANGBASE", 0.0, 50);
        integer("$ANGDIR", 0);
        integer("$PDMODE", 34);
        real("$PDSIZE", 0.0);
        real("$PLINEWID", 0.0);
        if (ver < DRW::AC1012) {
            integer("$COORDS", 2);
        }
        integer("$SPLFRAME", 0);
        integer("$SPLINETYPE", 2);
        integer("$SPLINESEGS", 8);
        if (ver < DRW::AC1012) {
            integer("$ATTDIA", 1);
            integer("$ATTREQ", 1);
            integer("$HANDLING", 1);
        }
    }

    void handseed() {
        constexpr int width = DRW_Header::kHandseedFieldWidth;
        writer->writeString(9, "$HANDSEED");
        // dxfRW back-patches the fixed-width placeholder after emitting OBJECTS.
        const auto seed = values.header.getHandSeed();
        char buf[width + 1];
        snprintf(buf, sizeof(buf), "%0*llX", width,
                 static_cast<unsigned long long>(seed ? seed : 0x20000u));
        std::ostream* os = writer->stream();
        const auto before = os ? os->tellp() : std::streampos(-1);
        writer->writeString(5, std::string(buf));
        if (os && before != std::streampos(-1)) {
            // Both the ASCII newline and the binary terminator occupy one byte.
            const auto after = os->tellp();
            values.header.m_handseedValueOffset = after - static_cast<std::streamoff>(width + 1);
        }
    }

    void surfacesAndCoordinates() {
        integer("$SURFTAB1", 6);
        integer("$SURFTAB2", 6);
        integer("$SURFTYPE", 6);
        integer("$SURFU", 6);
        integer("$SURFV", 6);
        if (ver > DRW::AC1014) {
            text("$UCSBASE", 2, "");
        }
        symbol("$UCSNAME", 2, "");
        point("$UCSORG", {0.0, 0.0, 0.0});
        point("$UCSXDIR", {1.0, 0.0, 0.0});
        point("$UCSYDIR", {0.0, 1.0, 0.0});
        if (ver > DRW::AC1014) { // R2000+ orthographic UCS variables
            text("$UCSORTHOREF", 2, "");
            integer("$UCSORTHOVIEW", 0);
            point("$UCSORGTOP", {0.0, 0.0, 0.0});
            point("$UCSORGBOTTOM", {0.0, 0.0, 0.0});
            point("$UCSORGLEFT", {0.0, 0.0, 0.0});
            point("$UCSORGRIGHT", {0.0, 0.0, 0.0});
            point("$UCSORGFRONT", {0.0, 0.0, 0.0});
            point("$UCSORGBACK", {0.0, 0.0, 0.0});
            text("$PUCSBASE", 2, "");
        }
        symbol("$PUCSNAME", 2, "");
        point("$PUCSORG", {0.0, 0.0, 0.0});
        point("$PUCSXDIR", {1.0, 0.0, 0.0});
        point("$PUCSYDIR", {0.0, 1.0, 0.0});
        if (ver > DRW::AC1014) { // R2000+ orthographic paper-space UCS variables
            text("$PUCSORTHOREF", 2, "");
            integer("$PUCSORTHOVIEW", 0);
            point("$PUCSORGTOP", {0.0, 0.0, 0.0});
            point("$PUCSORGBOTTOM", {0.0, 0.0, 0.0});
            point("$PUCSORGLEFT", {0.0, 0.0, 0.0});
            point("$PUCSORGRIGHT", {0.0, 0.0, 0.0});
            point("$PUCSORGFRONT", {0.0, 0.0, 0.0});
            point("$PUCSORGBACK", {0.0, 0.0, 0.0});
        }

        integer("$USERI1", 0);
        integer("$USERI2", 0);
        integer("$USERI3", 0);
        integer("$USERI4", 0);
        integer("$USERI5", 0);
        real("$USERR1", 0.0);
        real("$USERR2", 0.0);
        real("$USERR3", 0.0);
        real("$USERR4", 0.0);
        real("$USERR5", 0.0);
        integer("$WORLDVIEW", 1);
        integer("$SHADEDGE", 3);
        integer("$SHADEDIF", 70);
        integer("$ISOLINES", 4);
        real("$FACETRES", 0.5);
        integer("$TEXTQLTY", 50);
        integer("$TILEMODE", 1);
        integer("$MAXACTVP", 64);
        if (ver > DRW::AC1009) {
            point("$PINSBASE", {0.0, 0.0, 0.0});
        }
        integer("$PLIMCHECK", 0);
        point("$PEXTMIN", {0.0, 0.0, 0.0});
        point("$PEXTMAX", {0.0, 0.0, 0.0});

        // These active VPORT fields can also appear in HEADER. Emit only supplied values.
        for (const char* name : {"$GRIDMODE", "$SNAPSTYLE"}) {
            int value;
            if (values.take(name, value))
                resolved(name, value);
        }
        for (const char* name : {"$GRIDUNIT", "$VIEWCTR"}) {
            DRW_Coord value;
            if (values.take(name, value)) {
                writer->writeString(9, name);
                writer->writeDouble(10, value.x);
                writer->writeDouble(20, value.y);
            }
        }

        point("$PLIMMIN", {0.0, 0.0}, false);
        point("$PLIMMAX", {297.0, 210.0}, false);
        integer("$UNITMODE", 0);
        integer("$VISRETAIN", 1);
        integer("$PLINEGEN", 0);
        integer("$PSLTSCALE", 1);
    }

    void displayAndPlot() {
        if (ver <= DRW::AC1009) return;
        integer("$TREEDEPTH", 3020);
        text("$CMLSTYLE", 2, "Standard");
        integer("$CMLJUST", 0);
        real("$CMLSCALE", 20.0);
        integer("$PROXYGRAPHICS", 1, 70, "$PROXIGRAPHICS");
        int insunits = DRW_Header::Units::None;
        const bool hasInsunits = values.take("$INSUNITS", insunits);
        int measurement = 0;
        if (values.take("$MEASUREMENT", measurement))
            resolved("$MEASUREMENT", measurement);
        if (ver > DRW::AC1014) {
            integer("$CELWEIGHT", -1, 370);
            integer("$ENDCAPS", 0, 280);
            integer("$JOINSTYLE", 0, 280);
            boolean("$LWDISPLAY", false);
            if (hasInsunits)
                resolved("$INSUNITS", insunits);
            text("$HYPERLINKBASE", 1, "");
            text("$STYLESHEET", 1, "");
            boolean("$XEDIT", true);
            integer("$CEPSNTYPE", 0, 380);
        }
        bool present = false;
        std::uint64_t handle = 0;
        if (values.header.getDxfPlotStyleIdHandle(handle, present) && present) {
            const auto& vars = values.header.vars;
            const auto dollar = vars.find(kDxfPlotStyleId);
            const auto value = dollar != vars.end() ? dollar : vars.find("CEPSNID");
            writer->writeString(9, "$CEPSNID");
            writer->writeString(390, handle == 0 ? "0" : value->second->c_str());
        }
        if (ver > DRW::AC1014) {
            boolean("$PSTYLEMODE", true);
            static const std::string nullGuid = "{00000000-0000-0000-0000-000000000000}";
            text("$FINGERPRINTGUID", 2, nullGuid);
            text("$VERSIONGUID", 2, nullGuid);
            boolean("$EXTNAMES", true);
            real("$PSVPSCALE", 0.0);
            integer("$TSTACKALIGN", 1);
            integer("$TSTACKSIZE", 70);
            boolean("$OLESTARTUP", false);
        }
    }

    void modernSettings() {
        if (ver > DRW::AC1015) {
            integer("$SORTENTS", 127, 280);
            integer("$INDEXCTL", 0, 280);
            integer("$HIDETEXT", 1, 280);
            if (ver > DRW::AC1021)
                integer("$XCLIPFRAME", 0, 280);
            else
                boolean("$XCLIPFRAME", false);
            integer("$HALOGAP", 0, 280);
            integer("$OBSCOLOR", 257, 70, "$OBSCUREDCOLOR");
            integer("$OBSLTYPE", 0, 280, "$OBSCUREDLTYPE");
            integer("$INTERSECTIONDISPLAY", 0, 280);
            integer("$INTERSECTIONCOLOR", 257);
            integer("$DIMASSOC", 1, 280);
            text("$PROJECTNAME", 1, "");
        }
        if (ver > DRW::AC1018) {
            boolean("$CAMERADISPLAY", false);
            real("$LENSLENGTH", 50.0);
            real("$CAMERAHEIGHT", 0.0);
            real("$STEPSPERSEC", 2.0);
            real("$STEPSIZE", 50.0);
            real("$3DDWFPREC", 2.0);
            real("$PSOLWIDTH", 5.0);
            real("$PSOLHEIGHT", 80.0);
            real("$LOFTANG1", M_PI_2);
            real("$LOFTANG2", M_PI_2);
            real("$LOFTMAG1", 0.0);
            real("$LOFTMAG2", 0.0);
            integer("$LOFTPARAM", 7);
            integer("$LOFTNORMALS", 1, 280);
            real("$LATITUDE", 1.0);
            real("$LONGITUDE", 1.0);
            real("$NORTHDIRECTION", 0.0);
            integer("$TIMEZONE", -8000);
            integer("$LIGHTGLYPHDISPLAY", 1, 280);
            integer("$TILEMODELIGHTSYNCH", 1, 280);
            integer("$SOLIDHIST", 1, 280);
            integer("$SHOWHIST", 1, 280);
            integer("$DWFFRAME", 2, 280);
            integer("$DGNFRAME", 0, 280);
            boolean("$REALWORLDSCALE", true);
            integer("$INTERFERECOLOR", 1, 62);
            integer("$CSHADOW", 0, 280);
            real("$SHADOWPLANELOCATION", 0.0);
        }
    }
};

} // namespace

void DRW_Header::write(const std::unique_ptr<dxfWriter>& writer, DRW::Version ver) {
    DxfHeaderDimensions dims;
    if (!canWriteDxfHeaderInitialPreflight(ver)
        || !resolveDxfDimensionVariables(ver, dims.legacyDimunit, dims.legacyDimfit,
                                         dims.dimlunit, dims.dimfrac, dims.dimatfit, dims.dimtmove)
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
    std::string varStr = dxfHeaderVersion(ver);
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

    // Keep consuming access private to DRW_Header and share the scratch string
    // across the symbol fields whose R12 spelling requires uppercase.
    struct Values {
        DRW_Header& header;
        bool take(const char* name, int& value) { return header.getInt(name, &value); }
        bool take(const char* name, double& value) { return header.getDouble(name, &value); }
        bool take(const char* name, DRW_Coord& value) { return header.getCoord(name, &value); }
        bool take(const char* name, std::string& value) { return header.getStr(name, &value); }
    };
    DxfHeaderOutput<Values> output{{*this}, writer, ver, varStr};
    output.drawing();
    output.dimensions(dims);
    output.unitsAndDrafting(dims);
    output.handseed();
    output.surfacesAndCoordinates();
    output.displayAndPlot();
    output.modernSettings();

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
    if (!findUniqueHeaderVariable(*this, "$CELTSCALE", value, present, HeaderNamePolicy::ExactOnly))
        return false;
    return !present
        || (value != nullptr && value->type() == DRW_Variant::DOUBLE
            && value->code() == 40 && std::isfinite(value->content.d));
}

bool DRW_Header::canWriteDxfZeroOrOneIntegerHeaderVariable(
        const char* dollarName, bool* foundValue) const noexcept {
    if (dollarName == nullptr || dollarName[0] != '$')
        return false;
    const DRW_Variant* value = nullptr;
    bool present = false;
    if (!findUniqueHeaderVariable(*this, dollarName, value, present))
        return false;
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
    for (const char* key : {"$UCSBASE", "$PUCSBASE"}) {
        const DRW_Variant* value = nullptr;
        bool present = false;
        if (!findUniqueHeaderVariable(*this, key, value, present)
            || (present && (!value || value->type() != DRW_Variant::STRING || value->code() != 2)))
            return false;
    }
    return true;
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
