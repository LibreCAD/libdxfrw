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
#include <charconv>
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
#include "intern/drw_dimvar_migration.h"
#include "intern/drw_dbg.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwg_header_time.h"
#include "intern/dwgsafety.h"
#include "intern/dwgheadersection.h"

namespace {

constexpr const char* kDxfCustomPropertyTag = "$CUSTOMPROPERTYTAG";
constexpr const char* kDxfCustomPropertyValue = "$CUSTOMPROPERTY";
constexpr const char* kDxfRequiredVersions = "$REQUIREDVERSIONS";
constexpr const char* kDxfPlotStyleId = "$CEPSNID";
constexpr std::uint32_t kDwgHeaderFlagsKnownMask = 0x00006fffu;
int signedDwgBitShort(dwgBuffer& buffer) {
    const int value = buffer.getBitShort();
    return value >= 0x8000 ? value - 0x10000 : value;
}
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

bool isDxfPlotStyleIdVariable(const std::string& name) {
    return name == kDxfPlotStyleId || name == "CEPSNID";
}

bool isDxfCustomPropertyVariable(const std::string& name) {
    return name == kDxfCustomPropertyTag
        || name == kDxfCustomPropertyValue;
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

bool isCanonicalDxfHeaderVariable(std::string_view name) {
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

bool hasDedicatedDxfHeaderRepeatGrammar(const std::string& name) {
    return isDxfCustomPropertyVariable(name)
        || name == kDxfRequiredVersions
        || isDxfPlotStyleIdVariable(name);
}

/// Resolve a $ACADVER spelling without touching the reader's state.
/// DRW::Version is ordered by release with UNKNOWNV lowest, so the result is
/// directly comparable.  The table is keyed by const char*, so it is scanned
/// rather than looked up -- setVersion() scans it the same way.
DRW::Version dxfVersionFromName(const std::string& name) {
    for (const auto& [spelling, identifier] : DRW::dwgVersionStrings) {
        if (name == spelling)
            return identifier;
    }
    return DRW::UNKNOWNV;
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
    const std::from_chars_result result =
        std::from_chars(begin, end, parsedHandle, 16);
    if (result.ec != std::errc{} || result.ptr != end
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
    const std::from_chars_result result =
        std::from_chars(begin, end, handle, 16);
    if (result.ec != std::errc{} || result.ptr != end)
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

bool DRW_Header::isDxfCanonicalVariableName(const std::string& name) noexcept {
    return isCanonicalDxfHeaderVariable(name);
}

struct DRW_Header::DxfCodePageSource final {
    DxfCodePageSource(const std::string& value,
                      const std::shared_ptr<DxfReadRetainedBudget>& budget)
        : lease(budget), declaration(value) {}

    DxfCodePageSource(const DxfCodePageSource&) = delete;
    DxfCodePageSource& operator=(const DxfCodePageSource&) = delete;

    // Destroy the string before releasing its logical byte charge. Sharing
    // this immutable object across header copies retains one physical value.
    DxfReadRetainedLease lease;
    std::string declaration;
};

const std::string& DRW_Header::dxfCodePageDeclaration() const noexcept {
    static const std::string empty;
    return m_dxfCodePageSource != nullptr ? m_dxfCodePageSource->declaration : empty;
}

bool DRW_Header::captureDxfCodePageDeclaration(
    const std::unique_ptr<dxfReader>& reader) {
    if (reader == nullptr)
        return false;
    const std::string& source = reader->getRawValue();
    const auto budget = reader->retainedByteBudget();
    DxfReadRetainedReservation reservation(budget, source.size());
    if (budget != nullptr && !reservation.reserved())
        return false;
    auto replacement = std::make_shared<DxfCodePageSource>(source, budget);
    if (budget != nullptr && !replacement->lease.adopt(reservation)) {
        budget->reject();
        return false;
    }
    m_dxfCodePageSource = std::move(replacement);
    return true;
}

DRW_Header::DRW_Header() {
    linetypeCtrl = layerCtrl = styleCtrl = dimstyleCtrl = appidCtrl = 0;
    blockCtrl = viewCtrl = ucsCtrl = vportCtrl = vpEntHeaderCtrl = 0;
    version = DRW::AC1021;
}

void DRW_Header::addComment(std::string c){
    appendComment(c);
}

void DRW_Header::appendComment(const std::string& c) {
    // Build beside the existing value so an allocation failure cannot leave a
    // dangling separator or a truncated comment in the header.
    std::string updated(comments);
    if (!updated.empty())
        updated += '\n';
    updated += c;
    comments.swap(updated);
}

bool DRW_Header::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    return parseCodeImpl(code, reader, false);
}

bool DRW_Header::parseCodeImpl(int code, const std::unique_ptr<dxfReader>& reader,
                               bool deferText) {
    DxfReadRetainedLeaseCheckpoint retainedCheckpoint(
        m_dxfUnknownHeaderLease);
    m_dwgNamedObjectDictionaryReference.reset();
    if (nullptr == curr && 9 != code) {
        DRW_DBG("invalid header code: ");
        DRW_DBG(code);
        DRW_DBG("\n");
        return false;
    }
    if (code == 9) {
        m_dxfHeaderCurrentGroupCodes.reset();
    } else if (code >= 0 && code < 1072) {
        if (m_dxfHeaderCurrentGroupCodes.any()
            && !isCanonicalDxfHeaderVariable(name)
            && !hasDedicatedDxfHeaderRepeatGrammar(name))
            m_dxfHeaderStructureWellFormed = false;
        if (m_dxfHeaderCurrentGroupCodes.test(
                static_cast<std::size_t>(code))
            && !hasDedicatedDxfHeaderRepeatGrammar(name))
            m_dxfHeaderStructureWellFormed = false;
        m_dxfHeaderCurrentGroupCodes.set(static_cast<std::size_t>(code));
    }
    if (code != 9 && (name == "$CMATERIAL" || name == "CMATERIAL")
        && code != 347)
        m_dxfHeaderStructureWellFormed = false;
    if (code != 9 && isDxfCustomPropertyVariable(name) && code != 1)
        m_dxfCustomPropertiesWellFormed = false;
    if (code != 9 && name == kDxfRequiredVersions && code != 160)
        m_dxfRequiredVersionsWellFormed = false;
    if (code != 9 && isDxfPlotStyleIdVariable(name) && code != 390)
        m_dxfPlotStyleIdWellFormed = false;

    if (code != 9 && !isCanonicalDxfHeaderVariable(name)) {
        const DxfValueKind kind = dxfValueKindForCode(code);
        if (code >= 10 && code <= 39)
            m_dxfHeaderStructureWellFormed = false;
        switch (kind) {
        case DxfValueKind::Str:
        case DxfValueKind::Bin: {
            std::string text;
            if (kind == DxfValueKind::Bin || isDxfHandleCode(code))
                text = reader->takeString();
            else if (deferText)
                text = reader->getRawValue();
            else
                text = reader->getUtf8String();
            if (!retainDxfReadBytes(m_dxfUnknownHeaderLease,
                                    reader->retainedByteBudget(),
                                    text.size()))
                return false;
            curr->addString(code, std::move(text));
            break;
        }
        case DxfValueKind::Dbl:
            curr->addDouble(code, reader->getDouble());
            break;
        case DxfValueKind::I16:
        case DxfValueKind::I32:
        case DxfValueKind::Bln:
            curr->addInt(code, reader->getInt32());
            break;
        case DxfValueKind::I64:
            curr->addInt64(code, reader->getInt64());
            break;
        case DxfValueKind::Unknown:
            m_dxfHeaderStructureWellFormed = false;
            break;
        }
        retainedCheckpoint.commit();
        return true;
    }

    switch (code) {
    case 9: {
        const std::string_view nextNameView = reader->getStringView();
        if (!isCanonicalDxfHeaderVariable(nextNameView)
            && !retainDxfReadBytes(m_dxfUnknownHeaderLease,
                                   reader->retainedByteBudget(),
                                   nextNameView.size()))
            return false;
        std::string nextName(nextNameView.data(), nextNameView.size());
        if (vars.find(nextName) != vars.end()
            && !hasDedicatedDxfHeaderRepeatGrammar(nextName))
            m_dxfHeaderStructureWellFormed = false;
        if (isDxfPlotStyleIdVariable(nextName)) {
            const char* alternate = nextName == kDxfPlotStyleId
                ? "CEPSNID" : kDxfPlotStyleId;
            if (vars.find(nextName) != vars.end()
                || vars.find(alternate) != vars.end()
                || (isDxfPlotStyleIdVariable(name) && curr != nullptr
                    && curr->type() == DRW_Variant::INVALID))
                m_dxfPlotStyleIdWellFormed = false;
        }
        if (nextName == kDxfRequiredVersions
            && vars.find(nextName) != vars.end())
            m_dxfRequiredVersionsWellFormed = false;
        if (isDxfCustomPropertyVariable(name)
            && !m_customPropertyFieldValueSeen)
            m_dxfCustomPropertiesWellFormed = false;
        if (m_pendingCustomPropertyTag
            && nextName != kDxfCustomPropertyValue) {
            m_dxfCustomPropertiesWellFormed = false;
            m_pendingCustomPropertyTag.reset();
        }
        if (nextName == kDxfCustomPropertyValue
            && !m_pendingCustomPropertyTag)
            m_dxfCustomPropertiesWellFormed = false;
        name = std::move(nextName);
        m_customPropertyFieldValueSeen = false;
        if (!reader->chargeTypedVariantNode())
            return false;
        storeVar(name, new DRW_Variant());
        break;
    }
    case 1:
        curr->addString(code, deferText && name != "$ACADVER"
            ? reader->getRawValue() : (name == "$ACADVER"
                ? reader->getMetadataUtf8String() : reader->getUtf8String()));
        if (isDxfCustomPropertyVariable(name)) {
            if (m_customPropertyFieldValueSeen) {
                m_dxfCustomPropertiesWellFormed = false;
            } else if (name == kDxfCustomPropertyTag) {
                if (m_pendingCustomPropertyTag)
                    m_dxfCustomPropertiesWellFormed = false;
                m_pendingCustomPropertyTag = *curr->content.s;
                m_customPropertyFieldValueSeen = true;
            } else {
                if (!m_pendingCustomPropertyTag) {
                    m_dxfCustomPropertiesWellFormed = false;
                } else {
                    customProperties.emplace_back(
                        std::move(*m_pendingCustomPropertyTag),
                        *curr->content.s);
                    m_pendingCustomPropertyTag.reset();
                }
                m_customPropertyFieldValueSeen = true;
            }
        }
        if (name =="$ACADVER") {
            // An unrecognised $ACADVER is reported, not fatal.  A file with NO
            // $ACADVER reads fine, so refusing one that merely names a revision
            // this build does not know was inconsistent -- and it discarded the
            // whole drawing, including the $ACADVER string itself, which is the
            // one piece of evidence a caller needs to decide what to do.
            // getVersion() still reports UNKNOWNV for the caller to act on.
            //
            // Not refusing the file must not open a way to weaken it.  A
            // revision decides how strictly the rest of the document is read:
            // dxfTableEntryComplete and requiresDxfSelfHandle both take
            // UNKNOWNV to mean "pre-R2000, no handle required".  So a second
            // $ACADVER may raise the revision but never lower it, and two
            // appended lines cannot turn the R2000+ structural checks off for
            // the remainder of the file.  Refusing the file used to hide that
            // path; not refusing it must not open it.
            //
            // Comparing before calling matters, because setVersion() clears
            // the recorded version before it looks the new spelling up -- an
            // unrecognised one would otherwise erase a recognised one on its
            // way to failing.  Both spellings of a repeat are covered: a bare
            // second group 1 continuing this record, and a whole second
            // 9/$ACADVER record, which re-assigns `name` and so cannot be
            // stopped by consuming it.
            // vars["$ACADVER"] still reports the last spelling the file
            // carried, which for such a file is not the one that decided the
            // version.  That is deliberate: the variable reports what was
            // read, getVersion() reports what was applied, and rewriting the
            // former would hide the malformation from a caller trying to
            // diagnose it.
            const DRW::Version candidate = dxfVersionFromName(*curr->content.s);
            if (!reader->hasSourceVersion()
                || candidate > reader->getSourceVersion()) {
                reader->setVersion(*curr->content.s, true);
                version = reader->getVersion();
            }
        }
        break;
    case 2:
        curr->addString(code, deferText ? reader->getRawValue() : reader->getUtf8String());
        break;
    case 3:
        curr->addString(code, deferText && name != "$DWGCODEPAGE"
            ? reader->getRawValue() : (name == "$DWGCODEPAGE"
                ? reader->getMetadataUtf8String() : reader->getUtf8String()));
        if (name =="$DWGCODEPAGE") {
            // Preserve the physical value independently of the established
            // normalized public HEADER entry and its semantic decoder.
            if (!captureDxfCodePageDeclaration(reader))
                return false;
            const auto selection = DRW_TextCodec::classifyCodePage(reader->getRawValue());
            const bool scopedUtf8 = reader->dxfCodePagePolicy() == DRW::DxfCodePagePolicy::DeclaredUtf8
                && selection.selectedName != nullptr
                && std::string_view(selection.selectedName) == "UTF-8";
            reader->setCodePage(reader->dxfCodePagePolicy() == DRW::DxfCodePagePolicy::ExactNamed || scopedUtf8
                ? reader->getRawValue() : *curr->content.s);
            curr->addString(code, reader->getCodePage());
        }
        break;
    case 6:
        curr->addString(code, deferText ? reader->getRawValue() : reader->getUtf8String());
        break;
    case 7:
        curr->addString(code, deferText ? reader->getRawValue() : reader->getUtf8String());
        break;
    case 8:
        curr->addString(code, deferText ? reader->getRawValue() : reader->getUtf8String());
        break;
    case 10:
        curr->addCoord(code, DRW_Coord(reader->getDouble(), 0.0, 0.0));
        break;
    case 20:
        curr->setCoordY(reader->getDouble());
        break;
    case 30:
        curr->setCoordZ(reader->getDouble());
        break;
    case 40:
        curr->addDouble(code, reader->getDouble());
        break;
    case 50:
        curr->addDouble(code, reader->getDouble());
        break;
    case 62:
        curr->addInt(code, reader->getInt32());
        break;
    case 70:
    case 90:
        curr->addInt(code, reader->getInt32());
        break;
    case 160:
        if (name == kDxfRequiredVersions
            && curr->type() != DRW_Variant::INVALID)
            m_dxfRequiredVersionsWellFormed = false;
        curr->addInt64(code, reader->getInt64());
        break;
    case 280:
        curr->addInt(code, reader->getInt32());
        break;
    case 290:
        curr->addInt(code, reader->getInt32());
        break;
    case 370:
        curr->addInt(code, reader->getInt32());
        break;
    case 380:
        curr->addInt(code, reader->getInt32());
        break;
    case 390:
        if (isDxfPlotStyleIdVariable(name)
            && curr->type() != DRW_Variant::INVALID)
            m_dxfPlotStyleIdWellFormed = false;
        curr->addString(code, reader->takeString());
        break;
    case 347:
        if (name != "$CMATERIAL" && name != "CMATERIAL")
            return false;
        curr->addString(code, reader->takeString());
        break;
    case 345:
    case 346:
    case 349: {
        const char* expectedName = code == 345 ? "$INTERFEREOBJVS"
            : code == 346 ? "$INTERFEREVPVS" : "$DRAGVS";
        if (name != expectedName)
            return false;
        curr->addString(code, reader->takeString());
        break;
    }
    default:
        // Known HEADER variables with an unimplemented group shape must not
        // be silently normalized away. HANDSEED is emitted from the writer's
        // current handle census, so its source value is intentionally rebuilt.
        if (isCanonicalDxfHeaderVariable(name) && name != "$HANDSEED")
            m_dxfHeaderStructureWellFormed = false;
        break;
    }

    retainedCheckpoint.commit();
    return true;
}

bool DRW_Header::matchesIntVar(
    const std::unordered_map<std::string, DRW_Variant*>& values,
    const char* key, int code, int value) {
    const auto found = values.find(key);
    return found != values.end() && found->second != nullptr
        && found->second->type() == DRW_Variant::INTEGER
        && found->second->code() == code && found->second->content.i == value;
}

DRW_Header::DxfDimunitAliasState DRW_Header::dxfDimunitAliasState() const {
    if (!m_hasDerivedDimunitAlias
        || !matchesIntVar(vars, "$DIMLUNIT", m_dimunitAliasCode, m_dimunitAliasValue))
        return DxfDimunitAliasState::None;
    return matchesIntVar(vars, "$DIMUNIT", m_dimunitSourceCode, m_dimunitSourceValue)
        ? DxfDimunitAliasState::Derived : DxfDimunitAliasState::StaleSource;
}

bool DRW_Header::resolveDxfDimensionVariables(
    DRW::Version target, int& legacyUnit, int& legacyFit,
    int& linearUnit, int& fraction, int& textArrowFit, int& textMove) const {
    const auto readInt = [this](const char* key, int& value, bool& present) {
        int source = 0;
        if (!getDxfHeaderIntegerValue(key, 70, source, present))
            return false;
        if (present)
            value = source;
        return true;
    };
    int sourceLegacyUnit = 2;
    int sourceLegacyFit = 3;
    int sourceLinearUnit = 2;
    int sourceFraction = 0;
    int sourceTextArrowFit = 3;
    int sourceTextMove = 0;
    bool hasLegacyUnit = false, hasLegacyFit = false, hasModernLinearUnit = false;
    bool hasModernFraction = false, hasModernTextArrowFit = false, hasModernTextMove = false;
    if (!readInt("$DIMUNIT", sourceLegacyUnit, hasLegacyUnit)
        || !readInt("$DIMFIT", sourceLegacyFit, hasLegacyFit)
        || !readInt("$DIMLUNIT", sourceLinearUnit, hasModernLinearUnit)
        || !readInt("$DIMFRAC", sourceFraction, hasModernFraction)
        || !readInt("$DIMATFIT", sourceTextArrowFit, hasModernTextArrowFit)
        || !readInt("$DIMTMOVE", sourceTextMove, hasModernTextMove))
        return false;
    const bool dimunitAlias = dxfDimunitAliasState()
        != DxfDimunitAliasState::None;
    hasModernLinearUnit = hasModernLinearUnit && !dimunitAlias;
    const bool hasModernUnitFamily =
        hasModernLinearUnit || hasModernFraction;
    const bool hasModernFitFamily =
        hasModernTextArrowFit || hasModernTextMove;

    if (!hasModernUnitFamily && hasLegacyUnit) {
        const drwDimvarMigration::ModernDimensionUnit mapped =
            drwDimvarMigration::fromLegacyUnit(sourceLegacyUnit);
        sourceLinearUnit = mapped.linearUnit;
        sourceFraction = mapped.fraction;
    } else {
        if (!hasModernLinearUnit)
            sourceLinearUnit = 2;
        if (!hasModernFraction)
            sourceFraction = 0;
    }
    if (!hasModernFitFamily && hasLegacyFit) {
        const drwDimvarMigration::ModernDimensionFit mapped =
            drwDimvarMigration::fromLegacyFit(sourceLegacyFit);
        sourceTextArrowFit = mapped.textArrowFit;
        sourceTextMove = mapped.textMove;
    } else {
        if (!hasModernTextArrowFit)
            sourceTextArrowFit = 3;
        if (!hasModernTextMove)
            sourceTextMove = 0;
    }

    if (target >= DRW::AC1015) {
        linearUnit = sourceLinearUnit;
        fraction = sourceFraction;
        textArrowFit = sourceTextArrowFit;
        textMove = sourceTextMove;
        legacyUnit = hasLegacyUnit ? sourceLegacyUnit : 2;
        legacyFit = hasLegacyFit ? sourceLegacyFit : 3;
        return true;
    }

    if (hasModernUnitFamily) {
        if (!drwDimvarMigration::toLegacyUnit(
                sourceLinearUnit, sourceFraction, legacyUnit))
            return false;
    } else if (hasLegacyUnit) {
        if (!drwDimvarMigration::isLegacyUnit(sourceLegacyUnit))
            return false;
        legacyUnit = sourceLegacyUnit;
    } else {
        legacyUnit = 2;
    }
    if (hasModernFitFamily) {
        if (!drwDimvarMigration::toLegacyFit(
                sourceTextArrowFit, sourceTextMove, legacyFit))
            return false;
    } else if (hasLegacyFit) {
        if (!drwDimvarMigration::isLegacyFit(sourceLegacyFit))
            return false;
        legacyFit = sourceLegacyFit;
    } else {
        legacyFit = 3;
    }
    linearUnit = sourceLinearUnit;
    fraction = sourceFraction;
    textArrowFit = sourceTextArrowFit;
    textMove = sourceTextMove;
    return true;
}

bool DRW_Header::canWriteDxfDimensionVariables(DRW::Version target) const {
    int legacyUnit = 0;
    int legacyFit = 0;
    int linearUnit = 0;
    int fraction = 0;
    int textArrowFit = 0;
    int textMove = 0;
    return resolveDxfDimensionVariables(target, legacyUnit, legacyFit,
                                        linearUnit, fraction,
                                        textArrowFit, textMove);
}

bool DRW_Header::finalizeDxfHeader(const std::unique_ptr<dxfReader>& reader) {
    m_dxfSourceVersion = reader->getSourceVersion();
    if (isDxfCustomPropertyVariable(name)
        && !m_customPropertyFieldValueSeen)
        m_dxfCustomPropertiesWellFormed = false;
    if (m_pendingCustomPropertyTag) {
        m_dxfCustomPropertiesWellFormed = false;
        m_pendingCustomPropertyTag.reset();
    }
    // Mark the just-finished variable boundary as consumed so a following
    // tolerated HEADER section does not mistake the previous section's last
    // custom-property variable for a missing group-1 value.
    m_customPropertyFieldValueSeen = true;
    // Repeated HEADER sections are invalid source but have historically been
    // tolerated. Their values keep the old eager interpretation; never decode
    // already-finalized strings again or fabricate a new source alias.
    if (m_dxfHeaderFinalized)
        return true;
    // A legacy version declaration resets the codec. Reapply the final page
    // after metadata discovery, then decode retained semantic HEADER strings
    // exactly once. R2007+ DXF still uses UTF-8 regardless of this legacy page.
    const auto page = vars.find("$DWGCODEPAGE");
    if (page != vars.end() && page->second != nullptr
        && page->second->type() == DRW_Variant::STRING)
        reader->reapplyCodePage(*page->second->content.s);
    for (auto& item : vars) {
        DRW_Variant* value = item.second;
        if (value == nullptr || value->type() != DRW_Variant::STRING
            || item.first == "$ACADVER" || item.first == "$DWGCODEPAGE")
            continue;
        const int code = value->code();
        const bool unknownVariable =
            !isCanonicalDxfHeaderVariable(item.first);
        const DxfValueKind kind = dxfValueKindForCode(code);
        const bool decodeCanonicalText = code == 1 || code == 2 || code == 3
            || code == 6 || code == 7 || code == 8;
        const bool decodeUnknownText = unknownVariable
            && kind == DxfValueKind::Str && !isDxfHandleCode(code);
        if (decodeCanonicalText || decodeUnknownText) {
            std::string decoded = reader->toUtf8String(
                *value->content.s, code);
            if (unknownVariable && m_dxfUnknownHeaderLease != nullptr) {
                const std::size_t oldSize = value->content.s->size();
                const std::size_t newSize = decoded.size();
                if (newSize > oldSize) {
                    if (!m_dxfUnknownHeaderLease->add(newSize - oldSize))
                        return false;
                } else if (newSize < oldSize) {
                    const std::size_t bytes =
                        m_dxfUnknownHeaderLease->bytes();
                    const std::size_t reduction = oldSize - newSize;
                    if (reduction > bytes
                        || !m_dxfUnknownHeaderLease->resizeTo(
                            bytes - reduction))
                        return false;
                }
            }
            value->addString(code, std::move(decoded));
        }
    }
    for (auto& property : customProperties) {
        property.first = reader->toUtf8String(property.first, 1);
        property.second = reader->toUtf8String(property.second, 1);
    }

    // Preserve physical legacy presence and expose the historical 2D alias
    // only after the final accepted source revision is known. An explicit
    // modern field wins even when it happens to equal a default or the alias.
    clearDxfDimunitAliasProvenance();
    const auto legacy = vars.find("$DIMUNIT");
    if (m_dxfSourceVersion != DRW::UNKNOWNV && m_dxfSourceVersion < DRW::AC1015
        && legacy != vars.end() && legacy->second != nullptr
        && legacy->second->type() == DRW_Variant::INTEGER
        && vars.find("$DIMLUNIT") == vars.end()) {
        if (!reader->chargeTypedVariantNode())
            return false;
        const DRW_Variant source(*legacy->second);
        storeVar("$DIMLUNIT", new DRW_Variant(source));
        m_dimunitSourceCode = source.code();
        m_dimunitSourceValue = source.content.i;
        m_dimunitAliasCode = curr->code();
        m_dimunitAliasValue = curr->content.i;
        m_hasDerivedDimunitAlias = true;
    }
    m_dxfHeaderFinalized = true;
    return true;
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
    writer->writeString(9, "$INSBASE");
    if (getCoord("$INSBASE", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
        writer->writeDouble(30, varCoord.z);
    } else {
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 0.0);
        writer->writeDouble(30, 0.0);
    }
    writer->writeString(9, "$EXTMIN");
    if (getCoord("$EXTMIN", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
        writer->writeDouble(30, varCoord.z);
    } else {
        writer->writeDouble(10, 1.0000000000000000E+020);
        writer->writeDouble(20, 1.0000000000000000E+020);
        writer->writeDouble(30, 1.0000000000000000E+020);
    }
    writer->writeString(9, "$EXTMAX");
    if (getCoord("$EXTMAX", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
        writer->writeDouble(30, varCoord.z);
    } else {
        writer->writeDouble(10, -1.0000000000000000E+020);
        writer->writeDouble(20, -1.0000000000000000E+020);
        writer->writeDouble(30, -1.0000000000000000E+020);
    }
    writer->writeString(9, "$LIMMIN");
    if (getCoord("$LIMMIN", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
    } else {
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 0.0);
    }
    writer->writeString(9, "$LIMMAX");
    if (getCoord("$LIMMAX", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
    } else {
        writer->writeDouble(10, 420.0);
        writer->writeDouble(20, 297.0);
    }
    writer->writeString(9, "$ORTHOMODE");
    if (getInt("$ORTHOMODE", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$REGENMODE");
    if (getInt("$REGENMODE", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 1);
    writer->writeString(9, "$FILLMODE");
    if (getInt("$FILLMODE", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 1);
    writer->writeString(9, "$QTEXTMODE");
    if (getInt("$QTEXTMODE", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$MIRRTEXT");
    if (getInt("$MIRRTEXT", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    if (ver == DRW::AC1009){
        writer->writeString(9, "$DRAGMODE");
        if (getInt("$DRAGMODE", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 2);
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
        writer->writeString(9, "$OSMODE");
        if (getInt("$OSMODE", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
    }
    writer->writeString(9, "$ATTMODE");
    if (getInt("$ATTMODE", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$TEXTSIZE");
    if (getDouble("$TEXTSIZE", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 2.5);
    writer->writeString(9, "$TRACEWID");
    if (getDouble("$TRACEWID", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 15.68);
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
    writer->writeString(9, "$CECOLOR");
    if (getInt("$CECOLOR", &varInt))
        writer->writeInt16(62, varInt);
    else
        writer->writeInt16(62, 256);
    if (ver > DRW::AC1009){
        writer->writeString(9, "$CELTSCALE");
        if (getDouble("$CELTSCALE", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 1.0);
        writer->writeString(9, "$DISPSILH");
        if (getInt("$DISPSILH", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
        writer->writeString(9, "$PELLIPSE");
        if (getInt("$PELLIPSE", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
    }

    writer->writeString(9, "$DIMSCALE");
    if (getDouble("$DIMSCALE", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 2.5);
    writer->writeString(9, "$DIMASZ");
    if (getDouble("$DIMASZ", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 2.5);
    writer->writeString(9, "$DIMEXO");
    if (getDouble("$DIMEXO", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.625);
    writer->writeString(9, "$DIMDLI");
    if (getDouble("$DIMDLI", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 3.75);
    writer->writeString(9, "$DIMRND");
    if (getDouble("$DIMRND", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$DIMDLE");
    if (getDouble("$DIMDLE", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$DIMEXE");
    if (getDouble("$DIMEXE", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 1.25);
    writer->writeString(9, "$DIMTP");
    if (getDouble("$DIMTP", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$DIMTM");
    if (getDouble("$DIMTM", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$DIMTXT");
    if (getDouble("$DIMTXT", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 2.5);
    writer->writeString(9, "$DIMCEN");
    if (getDouble("$DIMCEN", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 2.5);
    writer->writeString(9, "$DIMTSZ");
    if (getDouble("$DIMTSZ", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$DIMTOL");
    if (getInt("$DIMTOL", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$DIMLIM");
    if (getInt("$DIMLIM", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$DIMTIH");
    if (getInt("$DIMTIH", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$DIMTOH");
    if (getInt("$DIMTOH", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$DIMSE1");
    if (getInt("$DIMSE1", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$DIMSE2");
    if (getInt("$DIMSE2", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$DIMTAD");
    if (getInt("$DIMTAD", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 1);
    writer->writeString(9, "$DIMZIN");
    if (getInt("$DIMZIN", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 8);
    writer->writeString(9, "$DIMBLK");
    if (getStr("$DIMBLK", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(1, varStr);
        else
            writer->writeUtf8String(1, varStr);
    else
        writer->writeString(1, "");
    writer->writeString(9, "$DIMASO");
    if (getInt("$DIMASO", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 1);
    writer->writeString(9, "$DIMSHO");
    if (getInt("$DIMSHO", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 1);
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
    writer->writeString(9, "$DIMALT");
    if (getInt("$DIMALT", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$DIMALTD");
    if (getInt("$DIMALTD", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 3);
    writer->writeString(9, "$DIMALTF");
    if (getDouble("$DIMALTF", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.03937);
    writer->writeString(9, "$DIMLFAC");
    if (getDouble("$DIMLFAC", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 1.0);
    writer->writeString(9, "$DIMTOFL");
    if (getInt("$DIMTOFL", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 1);
    writer->writeString(9, "$DIMTVP");
    if (getDouble("$DIMTVP", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$DIMTIX");
    if (getInt("$DIMTIX", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$DIMSOXD");
    if (getInt("$DIMSOXD", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$DIMSAH");
    if (getInt("$DIMSAH", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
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
    writer->writeString(9, "$DIMCLRD");
    if (getInt("$DIMCLRD", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$DIMCLRE");
    if (getInt("$DIMCLRE", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$DIMCLRT");
    if (getInt("$DIMCLRT", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$DIMTFAC");
    if (getDouble("$DIMTFAC", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 1.0);
    writer->writeString(9, "$DIMGAP");
    if (getDouble("$DIMGAP", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.625);
    //post r12 dim vars
    if (ver > DRW::AC1009) {
        writer->writeString(9, "$DIMJUST");
        if (getInt("$DIMJUST", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
        writer->writeString(9, "$DIMSD1");
        if (getInt("$DIMSD1", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
        writer->writeString(9, "$DIMSD2");
        if (getInt("$DIMSD2", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
        writer->writeString(9, "$DIMTOLJ");
        if (getInt("$DIMTOLJ", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
        writer->writeString(9, "$DIMTZIN");
        if (getInt("$DIMTZIN", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 8);
        writer->writeString(9, "$DIMALTZ");
        if (getInt("$DIMALTZ", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
        writer->writeString(9, "$DIMALTTZ");
        if (getInt("$DIMALTTZ", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
        writer->writeString(9, "$DIMUPT");
        if (getInt("$DIMUPT", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
        writer->writeString(9, "$DIMDEC");
        if (getInt("$DIMDEC", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 2);
        writer->writeString(9, "$DIMTDEC");
        if (getInt("$DIMTDEC", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 2);
        writer->writeString(9, "$DIMALTU");
        if (getInt("$DIMALTU", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 2);
        writer->writeString(9, "$DIMALTTD");
        if (getInt("$DIMALTTD", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 3);
        writer->writeString(9, "$DIMTXSTY");
        if (getStr("$DIMTXSTY", &varStr))
            writer->writeUtf8String(7, varStr);
        else
            writer->writeString(7, "STANDARD");
        writer->writeString(9, "$DIMAUNIT");
        if (getInt("$DIMAUNIT", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
        if (ver > DRW::AC1014) {
            writer->writeString(9, "$DIMADEC");
            if (getInt("$DIMADEC", &varInt))
                writer->writeInt16(70, varInt);
            else
                writer->writeInt16(70, 0);
            writer->writeString(9, "$DIMALTRND");
            if (getDouble("$DIMALTRND", &varDouble))
                writer->writeDouble(40, varDouble);
            else
                writer->writeDouble(40, 0.0);
            writer->writeString(9, "$DIMAZIN");
            if (getInt("$DIMAZIN", &varInt))
                writer->writeInt16(70, varInt);
            else
                writer->writeInt16(70, 0);
            writer->writeString(9, "$DIMDSEP");
            if (getInt("$DIMDSEP", &varInt))
                writer->writeInt16(70, varInt);
            else
                writer->writeInt16(70, 44);
            writer->writeString(9, "$DIMATFIT");
            writer->writeInt16(70, dimatfit);
            writer->writeString(9, "$DIMFRAC");
            writer->writeInt16(70, dimfrac);
            writer->writeString(9, "$DIMLDRBLK");
            if (getStr("$DIMLDRBLK", &varStr))
                writer->writeUtf8String(1, varStr);
            else
                writer->writeString(1, "STANDARD");
            writer->writeString(9, "$DIMLUNIT");
            writer->writeInt16(70, dimlunit);
            writer->writeString(9, "$DIMLWD");
            if (getInt("$DIMLWD", &varInt))
                writer->writeInt16(70, varInt);
            else
                writer->writeInt16(70, -2);
            writer->writeString(9, "$DIMLWE");
            if (getInt("$DIMLWE", &varInt))
                writer->writeInt16(70, varInt);
            else
                writer->writeInt16(70, -2);
            writer->writeString(9, "$DIMTMOVE");
            writer->writeInt16(70, dimtmove);
        }

        if (ver > DRW::AC1018) {// and post v2004 dim vars
            writer->writeString(9, "$DIMFXL");
            if (getDouble("$DIMFXL", &varDouble))
                writer->writeDouble(40, varDouble);
            else
                writer->writeDouble(40, 1.0);
            writer->writeString(9, "$DIMFXLON");
            if (getInt("$DIMFXLON", &varInt))
                writer->writeInt16(70, varInt);
            else
                writer->writeInt16(70, 0);
            writer->writeString(9, "$DIMJOGANG");
            if (getDouble("$DIMJOGANG", &varDouble))
                writer->writeDouble(40, varDouble);
            else
                writer->writeDouble(40, 0.7854);
            writer->writeString(9, "$DIMTFILL");
            if (getInt("$DIMTFILL", &varInt))
                writer->writeInt16(70, varInt);
            else
                writer->writeInt16(70, 0);
            writer->writeString(9, "$DIMTFILLCLR");
            if (getInt("$DIMTFILLCLR", &varInt))
                writer->writeInt16(70, varInt);
            else
                writer->writeInt16(70, 0);
            writer->writeString(9, "$DIMARCSYM");
            if (getInt("$DIMARCSYM", &varInt))
                writer->writeInt16(70, varInt);
            else
                writer->writeInt16(70, 0);
            writer->writeString(9, "$DIMLTYPE");
            if (getStr("$DIMLTYPE", &varStr))
                writer->writeUtf8String(6, varStr);
            else
                writer->writeString(6, "");
            writer->writeString(9, "$DIMLTEX1");
            if (getStr("$DIMLTEX1", &varStr))
                writer->writeUtf8String(6, varStr);
            else
                writer->writeString(6, "");
            writer->writeString(9, "$DIMLTEX2");
            if (getStr("$DIMLTEX2", &varStr))
                writer->writeUtf8String(6, varStr);
            else
                writer->writeString(6, "");
            if (ver > DRW::AC1021) {// and post v2007 dim vars
                writer->writeString(9, "$DIMTXTDIRECTION");
                if (getInt("$DIMTXTDIRECTION", &varInt))
                    writer->writeInt16(70, varInt);
                else
                    writer->writeInt16(70, 0);
                writer->writeString(9, "$DIMALTMZF");
                if (getDouble("$DIMALTMZF", &varDouble))
                    writer->writeDouble(40, varDouble);
                else
                    writer->writeDouble(40, 1.0);
                writer->writeString(9, "$DIMALTMZS");
                if (getStr("$DIMALTMZS", &varStr))
                    writer->writeUtf8String(1, varStr);
                else
                    writer->writeString(1, "");
                writer->writeString(9, "$DIMMZF");
                if (getDouble("$DIMMZF", &varDouble))
                    writer->writeDouble(40, varDouble);
                else
                    writer->writeDouble(40, 1.0);
                writer->writeString(9, "$DIMMZS");
                if (getStr("$DIMMZS", &varStr))
                    writer->writeUtf8String(1, varStr);
                else
                    writer->writeString(1, "");
            }
        }// end post v2004 dim vars
    }//end post r12 dim vars

    writer->writeString(9, "$LUNITS");
    if (getInt("$LUNITS", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 2);
    writer->writeString(9, "$LUPREC");
    if (getInt("$LUPREC", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 4);
    writer->writeString(9, "$SKETCHINC");
    if (getDouble("$SKETCHINC", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 1.0);
    writer->writeString(9, "$FILLETRAD");
    if (getDouble("$FILLETRAD", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$AUNITS");
    if (getInt("$AUNITS", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$AUPREC");
    if (getInt("$AUPREC", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 2);
    writer->writeString(9, "$MENU");
    if (getStr("$MENU", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(1, varStr);
        else
            writer->writeUtf8String(1, varStr);
    else
        writer->writeString(1, ".");
    writer->writeString(9, "$TDCREATE");
    if (getDouble("$TDCREATE", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$TDUPDATE");
    if (getDouble("$TDUPDATE", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$TDINDWG");
    if (getDouble("$TDINDWG", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$TDUSRTIMER");
    if (getDouble("$TDUSRTIMER", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$ELEVATION");
    if (getDouble("$ELEVATION", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$PELEVATION");
    if (getDouble("$PELEVATION", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$THICKNESS");
    if (getDouble("$THICKNESS", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$LIMCHECK");
    if (getInt("$LIMCHECK", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    if (ver < DRW::AC1015) {
        if (ver > DRW::AC1009) {
            writer->writeString(9, "$DIMUNIT");
            writer->writeInt16(70, legacyDimunit);
            writer->writeString(9, "$DIMFIT");
            writer->writeInt16(70, legacyDimfit);
        }
        writer->writeString(9, "$BLIPMODE");
        if (getInt("$BLIPMODE", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
    }
    writer->writeString(9, "$CHAMFERA");
    if (getDouble("$CHAMFERA", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$CHAMFERB");
    if (getDouble("$CHAMFERB", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    if (ver > DRW::AC1009) {
        writer->writeString(9, "$CHAMFERC");
        if (getDouble("$CHAMFERC", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 0.0);
        writer->writeString(9, "$CHAMFERD");
        if (getDouble("$CHAMFERD", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 0.0);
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
    writer->writeString(9, "$ANGBASE");
    if (getDouble("$ANGBASE", &varDouble))
        writer->writeDouble(50, varDouble);
    else
        writer->writeDouble(50, 0.0);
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
    writer->writeString(9, "$PDSIZE");
    if (getDouble("$PDSIZE", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$PLINEWID");
    if (getDouble("$PLINEWID", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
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
        writer->writeString(9, "$UCSBASE");
        if (getStr("$UCSBASE", &varStr))
            writer->writeUtf8String(2, varStr);
        else
            writer->writeString(2, "");
    }
    writer->writeString(9, "$UCSNAME");
    if (getStr("$UCSNAME", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(2, varStr);
        else
            writer->writeUtf8String(2, varStr);
    else
        writer->writeString(2, "");
    writer->writeString(9, "$UCSORG");
    if (getCoord("$UCSORG", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
        writer->writeDouble(30, varCoord.z);
    } else {
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 0.0);
        writer->writeDouble(30, 0.0);
    }
    writer->writeString(9, "$UCSXDIR");
    if (getCoord("$UCSXDIR", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
        writer->writeDouble(30, varCoord.z);
    } else {
        writer->writeDouble(10, 1.0);
        writer->writeDouble(20, 0.0);
        writer->writeDouble(30, 0.0);
    }
    writer->writeString(9, "$UCSYDIR");
    if (getCoord("$UCSYDIR", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
        writer->writeDouble(30, varCoord.z);
    } else {
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 1.0);
        writer->writeDouble(30, 0.0);
    }
    if (ver > DRW::AC1014) { // R2000+ orthographic UCS variables
        writer->writeString(9, "$UCSORTHOREF");
        if (getStr("$UCSORTHOREF", &varStr))
            writer->writeUtf8String(2, varStr);
        else
            writer->writeString(2, "");
        writer->writeString(9, "$UCSORTHOVIEW");
        if (getInt("$UCSORTHOVIEW", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
        writer->writeString(9, "$UCSORGTOP");
        if (getCoord("$UCSORGTOP", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
        writer->writeString(9, "$UCSORGBOTTOM");
        if (getCoord("$UCSORGBOTTOM", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
        writer->writeString(9, "$UCSORGLEFT");
        if (getCoord("$UCSORGLEFT", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
        writer->writeString(9, "$UCSORGRIGHT");
        if (getCoord("$UCSORGRIGHT", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
        writer->writeString(9, "$UCSORGFRONT");
        if (getCoord("$UCSORGFRONT", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
        writer->writeString(9, "$UCSORGBACK");
        if (getCoord("$UCSORGBACK", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
        writer->writeString(9, "$PUCSBASE");
        if (getStr("$PUCSBASE", &varStr))
            writer->writeUtf8String(2, varStr);
        else
            writer->writeString(2, "");
    }
    writer->writeString(9, "$PUCSNAME");
    if (getStr("$PUCSNAME", &varStr))
        if (ver == DRW::AC1009)
            writer->writeUtf8Caps(2, varStr);
        else
            writer->writeUtf8String(2, varStr);
    else
        writer->writeString(2, "");
    writer->writeString(9, "$PUCSORG");
    if (getCoord("$PUCSORG", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
        writer->writeDouble(30, varCoord.z);
    } else {
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 0.0);
        writer->writeDouble(30, 0.0);
    }
    writer->writeString(9, "$PUCSXDIR");
    if (getCoord("$PUCSXDIR", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
        writer->writeDouble(30, varCoord.z);
    } else {
        writer->writeDouble(10, 1.0);
        writer->writeDouble(20, 0.0);
        writer->writeDouble(30, 0.0);
    }
    writer->writeString(9, "$PUCSYDIR");
    if (getCoord("$PUCSYDIR", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
        writer->writeDouble(30, varCoord.z);
    } else {
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 1.0);
        writer->writeDouble(30, 0.0);
    }
    if (ver > DRW::AC1014) { // R2000+ orthographic paper-space UCS variables
        writer->writeString(9, "$PUCSORTHOREF");
        if (getStr("$PUCSORTHOREF", &varStr))
            writer->writeUtf8String(2, varStr);
        else
            writer->writeString(2, "");
        writer->writeString(9, "$PUCSORTHOVIEW");
        if (getInt("$PUCSORTHOVIEW", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
        writer->writeString(9, "$PUCSORGTOP");
        if (getCoord("$PUCSORGTOP", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
        writer->writeString(9, "$PUCSORGBOTTOM");
        if (getCoord("$PUCSORGBOTTOM", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
        writer->writeString(9, "$PUCSORGLEFT");
        if (getCoord("$PUCSORGLEFT", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
        writer->writeString(9, "$PUCSORGRIGHT");
        if (getCoord("$PUCSORGRIGHT", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
        writer->writeString(9, "$PUCSORGFRONT");
        if (getCoord("$PUCSORGFRONT", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
        writer->writeString(9, "$PUCSORGBACK");
        if (getCoord("$PUCSORGBACK", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
    }

    writer->writeString(9, "$USERI1");
    if (getInt("$USERI1", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$USERI2");
    if (getInt("$USERI2", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$USERI3");
    if (getInt("$USERI3", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$USERI4");
    if (getInt("$USERI4", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$USERI5");
    if (getInt("$USERI5", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$USERR1");
    if (getDouble("$USERR1", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$USERR2");
    if (getDouble("$USERR2", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$USERR3");
    if (getDouble("$USERR3", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$USERR4");
    if (getDouble("$USERR4", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$USERR5");
    if (getDouble("$USERR5", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.0);
    writer->writeString(9, "$WORLDVIEW");
    if (getInt("$WORLDVIEW", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 1);
    writer->writeString(9, "$SHADEDGE");
    if (getInt("$SHADEDGE", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 3);
    writer->writeString(9, "$SHADEDIF");
    if (getInt("$SHADEDIF", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 70);
    writer->writeString(9, "$ISOLINES");
    if (getInt("$ISOLINES", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 4);
    writer->writeString(9, "$FACETRES");
    if (getDouble("$FACETRES", &varDouble))
        writer->writeDouble(40, varDouble);
    else
        writer->writeDouble(40, 0.5);
    writer->writeString(9, "$TEXTQLTY");
    if (getInt("$TEXTQLTY", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 50);
    writer->writeString(9, "$TILEMODE");
    if (getInt("$TILEMODE", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 1);
    writer->writeString(9, "$MAXACTVP");
    if (getInt("$MAXACTVP", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 64);
    if (ver > DRW::AC1009) { //begin post r12 PUCS vars
        writer->writeString(9, "$PINSBASE");
        if (getCoord("$PINSBASE", &varCoord)) {
            writer->writeDouble(10, varCoord.x);
            writer->writeDouble(20, varCoord.y);
            writer->writeDouble(30, varCoord.z);
        } else {
            writer->writeDouble(10, 0.0);
            writer->writeDouble(20, 0.0);
            writer->writeDouble(30, 0.0);
        }
    }
    writer->writeString(9, "$PLIMCHECK");
    if (getInt("$PLIMCHECK", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$PEXTMIN");
    if (getCoord("$PEXTMIN", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
        writer->writeDouble(30, varCoord.z);
    } else {
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 0.0);
        writer->writeDouble(30, 0.0);
    }
    writer->writeString(9, "$PEXTMAX");
    if (getCoord("$PEXTMAX", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
        writer->writeDouble(30, varCoord.z);
    } else {
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 0.0);
        writer->writeDouble(30, 0.0);
    }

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

    writer->writeString(9, "$PLIMMIN");
    if (getCoord("$PLIMMIN", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
    } else {
        writer->writeDouble(10, 0.0);
        writer->writeDouble(20, 0.0);
    }
    writer->writeString(9, "$PLIMMAX");
    if (getCoord("$PLIMMAX", &varCoord)) {
        writer->writeDouble(10, varCoord.x);
        writer->writeDouble(20, varCoord.y);
    } else {
        writer->writeDouble(10, 297.0);
        writer->writeDouble(20, 210.0);
    }
    writer->writeString(9, "$UNITMODE");
    if (getInt("$UNITMODE", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$VISRETAIN");
    if (getInt("$VISRETAIN", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 1);
    writer->writeString(9, "$PLINEGEN");
    if (getInt("$PLINEGEN", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 0);
    writer->writeString(9, "$PSLTSCALE");
    if (getInt("$PSLTSCALE", &varInt))
        writer->writeInt16(70, varInt);
    else
        writer->writeInt16(70, 1);
    if (ver > DRW::AC1009){//start port r12 vars
        writer->writeString(9, "$TREEDEPTH");
        if (getInt("$TREEDEPTH", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 3020);
        writer->writeString(9, "$CMLSTYLE");
        if (getStr("$CMLSTYLE", &varStr))
            writer->writeUtf8String(2, varStr);
        else
            writer->writeString(2, "Standard");
        writer->writeString(9, "$CMLJUST");
        if (getInt("$CMLJUST", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 0);
        writer->writeString(9, "$CMLSCALE");
        if (getDouble("$CMLSCALE", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 20.0);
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
            writer->writeString(9, "$CELWEIGHT");
            if (getInt("$CELWEIGHT", &varInt))
                writer->writeInt16(370, varInt);
            else
                writer->writeInt16(370, -1);
            writer->writeString(9, "$ENDCAPS");
            if (getInt("$ENDCAPS", &varInt))
                writer->writeInt16(280, varInt);
            else
                writer->writeInt16(280, 0);
            writer->writeString(9, "$JOINSTYLE");
            if (getInt("$JOINSTYLE", &varInt))
                writer->writeInt16(280, varInt);
            else
                writer->writeInt16(280, 0);
        }
        writeModernBoolean("$LWDISPLAY", false);
        if (ver > DRW::AC1014 && hasInsunits) {
            writer->writeString(9, "$INSUNITS");
            writer->writeInt16(70, insunits);
        }
        if (ver > DRW::AC1014) {
            writer->writeString(9, "$HYPERLINKBASE");
            if (getStr("$HYPERLINKBASE", &varStr))
                writer->writeUtf8String(1, varStr);
            else
                writer->writeString(1, "");
        }
        if (ver > DRW::AC1014) {
            writer->writeString(9, "$STYLESHEET");
            if (getStr("$STYLESHEET", &varStr))
                writer->writeUtf8String(1, varStr);
            else
                writer->writeString(1, "");
        }
        writeModernBoolean("$XEDIT", true);
        if (ver > DRW::AC1014) {
            writer->writeString(9, "$CEPSNTYPE");
            if (getInt("$CEPSNTYPE", &varInt))
                writer->writeInt16(380, varInt);
            else
                writer->writeInt16(380, 0);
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
            writer->writeString(9, "$FINGERPRINTGUID");
            if (getStr("$FINGERPRINTGUID", &varStr))
                writer->writeUtf8String(2, varStr);
            else
                writer->writeString(2, nullGuid);
            writer->writeString(9, "$VERSIONGUID");
            if (getStr("$VERSIONGUID", &varStr))
                writer->writeUtf8String(2, varStr);
            else
                writer->writeString(2, nullGuid);
        }
        writeModernBoolean("$EXTNAMES", true);
        if (ver > DRW::AC1014) {
            writer->writeString(9, "$PSVPSCALE");
            if (getDouble("$PSVPSCALE", &varDouble))
                writer->writeDouble(40, varDouble);
            else
                writer->writeDouble(40, 0.0);
        }
        if (ver > DRW::AC1014) {
            writer->writeString(9, "$TSTACKALIGN");
            if (getInt("$TSTACKALIGN", &varInt))
                writer->writeInt16(70, varInt);
            else
                writer->writeInt16(70, 1);
            writer->writeString(9, "$TSTACKSIZE");
            if (getInt("$TSTACKSIZE", &varInt))
                writer->writeInt16(70, varInt);
            else
                writer->writeInt16(70, 70);
        }
        writeModernBoolean("$OLESTARTUP", false);
    }
    if (ver > DRW::AC1015) {// and post v2004 vars
        writer->writeString(9, "$SORTENTS");
        if (getInt("$SORTENTS", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 127);
        writer->writeString(9, "$INDEXCTL");
        if (getInt("$INDEXCTL", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 0);
        writer->writeString(9, "$HIDETEXT");
        if (getInt("$HIDETEXT", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 1);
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
        writer->writeString(9, "$HALOGAP");
        if (getInt("$HALOGAP", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 0);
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
        writer->writeString(9, "$INTERSECTIONDISPLAY");
        if (getInt("$INTERSECTIONDISPLAY", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 0);
        writer->writeString(9, "$INTERSECTIONCOLOR");
        if (getInt("$INTERSECTIONCOLOR", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 257);
        writer->writeString(9, "$DIMASSOC");
        if (getInt("$DIMASSOC", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 1);
        writer->writeString(9, "$PROJECTNAME");
        if (getStr("$PROJECTNAME", &varStr))
            writer->writeUtf8String(1, varStr);
        else
            writer->writeString(1, "");
    }
    if (ver > DRW::AC1018) {// and post v2007 vars
        writer->writeString(9, "$CAMERADISPLAY"); //RLZ bool flag, verify in bin version
        if (getInt("$CAMERADISPLAY", &varInt))
            writer->writeBool(290, varInt != 0);
        else
            writer->writeBool(290, false);
        writer->writeString(9, "$LENSLENGTH");
        if (getDouble("$LENSLENGTH", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 50.0);
        writer->writeString(9, "$CAMERAHEIGHT");
        if (getDouble("$CAMERAHEIGHT", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 0.0);
        writer->writeString(9, "$STEPSPERSEC");
        if (getDouble("$STEPSPERSEC", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 2.0);
        writer->writeString(9, "$STEPSIZE");
        if (getDouble("$STEPSIZE", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 50.0);
        writer->writeString(9, "$3DDWFPREC");
        if (getDouble("$3DDWFPREC", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 2.0);
        writer->writeString(9, "$PSOLWIDTH");
        if (getDouble("$PSOLWIDTH", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 5.0);
        writer->writeString(9, "$PSOLHEIGHT");
        if (getDouble("$PSOLHEIGHT", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 80.0);
        writer->writeString(9, "$LOFTANG1");
        if (getDouble("$LOFTANG1", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, M_PI_2);
        writer->writeString(9, "$LOFTANG2");
        if (getDouble("$LOFTANG2", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, M_PI_2);
        writer->writeString(9, "$LOFTMAG1");
        if (getDouble("$LOFTMAG1", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 0.0);
        writer->writeString(9, "$LOFTMAG2");
        if (getDouble("$LOFTMAG2", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 0.0);
        writer->writeString(9, "$LOFTPARAM");
        if (getInt("$LOFTPARAM", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, 7);
        writer->writeString(9, "$LOFTNORMALS");
        if (getInt("$LOFTNORMALS", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 1);
        writer->writeString(9, "$LATITUDE");
        if (getDouble("$LATITUDE", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 1.0);
        writer->writeString(9, "$LONGITUDE");
        if (getDouble("$LONGITUDE", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 1.0);
        writer->writeString(9, "$NORTHDIRECTION");
        if (getDouble("$NORTHDIRECTION", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 0.0);
        writer->writeString(9, "$TIMEZONE");
        if (getInt("$TIMEZONE", &varInt))
            writer->writeInt16(70, varInt);
        else
            writer->writeInt16(70, -8000);
        writer->writeString(9, "$LIGHTGLYPHDISPLAY");
        if (getInt("$LIGHTGLYPHDISPLAY", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 1);
        writer->writeString(9, "$TILEMODELIGHTSYNCH");
        if (getInt("$TILEMODELIGHTSYNCH", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 1);
    //$CMATERIAL is a handle
        writer->writeString(9, "$SOLIDHIST");
        if (getInt("$SOLIDHIST", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 1);
        writer->writeString(9, "$SHOWHIST");
        if (getInt("$SHOWHIST", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 1);
        writer->writeString(9, "$DWFFRAME");
        if (getInt("$DWFFRAME", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 2);
        writer->writeString(9, "$DGNFRAME");
        if (getInt("$DGNFRAME", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 0);
        writer->writeString(9, "$REALWORLDSCALE"); //RLZ bool flag, verify in bin version
        if (getInt("$REALWORLDSCALE", &varInt))
            writer->writeBool(290, varInt != 0);
        else
            writer->writeBool(290, true);
        writer->writeString(9, "$INTERFERECOLOR");
        if (getInt("$INTERFERECOLOR", &varInt))
            writer->writeInt16(62, varInt);
        else
            writer->writeInt16(62, 1);
        //$INTERFEREOBJVS is a handle
        //$INTERFEREVPVS is a handle
        writer->writeString(9, "$CSHADOW");
        if (getInt("$CSHADOW", &varInt))
            writer->writeInt16(280, varInt);
        else
            writer->writeInt16(280, 0);
        writer->writeString(9, "$SHADOWPLANELOCATION");
        if (getDouble("$SHADOWPLANELOCATION", &varDouble))
            writer->writeDouble(40, varDouble);
        else
            writer->writeDouble(40, 0.0);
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

void DRW_Header::addDouble(std::string key, double value, int code){
    storeVar(key, new DRW_Variant(code, value));
}

void DRW_Header::addInt(std::string key, int value, int code){
    storeVar(key, new DRW_Variant(code, value));
}

void DRW_Header::addInt64(std::string key, std::int64_t value, int code){
    storeVar(key, new DRW_Variant(code, value));
}

void DRW_Header::addStr(std::string key, std::string value, int code){
    storeVar(key, new DRW_Variant(code, value));
}

void DRW_Header::addCoord(std::string key, DRW_Coord value, int code){
    storeVar(key, new DRW_Variant(code, value));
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
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(),
                                         handle, 16);
    return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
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
    const char* begin = text.data();
    const char* end = begin + text.size();
    const std::from_chars_result result =
        std::from_chars(begin, end, handle, 16);
    if (result.ec != std::errc{} || result.ptr != end)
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

// Mirror the DWG-encoder findVar() convention: DXF reader stores "$NAME" keys,
// DWG parser stores bare "NAME" keys.  Try the queried form first; if not
// found, try the alternate ($-stripped or $-added) form so both read paths
// can feed the DXF writer without key-convention mismatches.
static auto varFindAlternate(std::unordered_map<std::string, DRW_Variant*>& vars,
                             const std::string& key)
    -> std::unordered_map<std::string, DRW_Variant*>::iterator
{
    auto it = vars.find(key);
    if (it != vars.end())
        return it;
    std::string alt = (!key.empty() && key[0] == '$') ? key.substr(1) : ("$" + key);
    return vars.find(alt);
}

bool DRW_Header::getDouble(std::string key, double *varDouble){
    bool result = false;
    auto it = varFindAlternate(vars, key);
    if (it != vars.end()) {
        DRW_Variant *var = (*it).second;
        if (var != nullptr && var->type() == DRW_Variant::DOUBLE) {
            *varDouble = var->content.d;
            result = true;
        }
        delete var;
        vars.erase(it);
    }
    return result;
}

bool DRW_Header::getInt(std::string key, int *varInt){
    bool result = false;
    auto it = varFindAlternate(vars, key);
    if (it != vars.end()) {
        DRW_Variant *var = (*it).second;
        if (var != nullptr && var->type() == DRW_Variant::INTEGER) {
            *varInt = var->content.i;
            result = true;
        }
        delete var;
        vars.erase(it);
    }
    return result;
}

bool DRW_Header::getStr(std::string key, std::string *varStr){
    bool result = false;
    auto it = varFindAlternate(vars, key);
    if (it != vars.end()) {
        DRW_Variant *var = (*it).second;
        if (var != nullptr && var->type() == DRW_Variant::STRING) {
            *varStr = *var->content.s;
            result = true;
        }
        delete var;
        vars.erase(it);
    }
    return result;
}

bool DRW_Header::getCoord(std::string key, DRW_Coord *varCoord){
    bool result = false;
    auto it = varFindAlternate(vars, key);
    if (it != vars.end()) {
        DRW_Variant *var = (*it).second;
        if (var != nullptr && var->type() == DRW_Variant::COORD) {
            *varCoord = *var->content.v;
            result = true;
        }
        delete var;
        vars.erase(it);
    }
    return result;
}

bool DRW_Header::parseDwg(DRW::Version version, dwgBuffer *buf,
                          dwgBuffer *hBbuf,
                          std::uint8_t maintenanceVersion) {
    return parseDwgForReader(version, buf, hBbuf, maintenanceVersion, nullptr);
}

bool DRW_Header::parseDwgForReader(
        DRW::Version version, dwgBuffer *buf, dwgBuffer *hBbuf,
        std::uint8_t maintenanceVersion,
        std::array<dwgHandle, 20>* currentReferences) {
    m_dwgNamedObjectDictionaryReference.reset();
    if (buf == nullptr || hBbuf == nullptr)
        return false;

    // Header parsing fills owning raw-pointer maps through a legacy layout.
    // Publish none of that state when a malformed input or allocation
    // exception interrupts the implementation below.
    clearVars();
    curr = nullptr;
    name.clear();
    try {
        std::array<dwgHandle, 20> stagedReferences{};
        const bool parsed = parseDwgImplForReader(
            version, buf, hBbuf, maintenanceVersion, &stagedReferences);
        const bool valid = parsed && buf->isGood() && hBbuf->isGood();
        if (!valid) {
            clearVars();
            curr = nullptr;
            name.clear();
        }
        if (valid && currentReferences != nullptr)
            *currentReferences = stagedReferences;
        return valid;
    } catch (...) {
        clearVars();
        curr = nullptr;
        name.clear();
        buf->invalidate();
        if (hBbuf != buf)
            hBbuf->invalidate();
        return false;
    }
}

bool DRW_Header::parseDwgImpl(DRW::Version version, dwgBuffer *buf,
                              dwgBuffer *hBbuf,
                              std::uint8_t maintenanceVersion) {
    return parseDwgImplForReader(version, buf, hBbuf, maintenanceVersion, nullptr);
}

bool DRW_Header::parseDwgImplForReader(
        DRW::Version version, dwgBuffer *buf, dwgBuffer *hBbuf,
        std::uint8_t maintenanceVersion,
        std::array<dwgHandle, 20>* currentReferences) {
    // Preserve existing modern body-only callers. Full sections use the same
    // admitted envelope and upper ceilings on every version, not only R2000.
    if (version != DRW::AC1015 && buf->getPosition() == 0u)
        return parseDwgBodyForReader(version, buf, hBbuf, maintenanceVersion,
                                     true, currentReferences);
    const auto envelope = inspectDwgHeaderEnvelope(*buf, version,
                                                   maintenanceVersion);
    if (envelope.error != DwgHeaderEnvelopeError::None)
        return false;
    if (envelope.compact)
        return parseDwgBodyForReader(version, buf, hBbuf, maintenanceVersion,
                                     true, currentReferences);
    auto data = buf->forkBounded(envelope.payloadEnd);
    if (hBbuf == buf) {
        if (!parseDwgBodyForReader(version, &data, &data, maintenanceVersion,
                                    false, currentReferences)
            || !data.isGood())
            return false;
    } else {
        auto handles = hBbuf->forkBounded(envelope.payloadEnd);
        if (!parseDwgBodyForReader(version, &data, &handles, maintenanceVersion,
                                    false, currentReferences)
            || !data.isGood() || !handles.isGood()
            || !hBbuf->setPosition(handles.getPosition()))
            return false;
        hBbuf->setBitPos(handles.getBitPos());
    }
    return buf->setPosition(envelope.trailerEnd);
}

bool DRW_Header::parseDwgBody(DRW::Version version, dwgBuffer *buf,
                              dwgBuffer *hBbuf,
                              std::uint8_t maintenanceVersion,
                              bool consumeTrailer) {
    return parseDwgBodyForReader(version, buf, hBbuf, maintenanceVersion,
                                 consumeTrailer, nullptr);
}

bool DRW_Header::parseDwgBodyForReader(
        DRW::Version version, dwgBuffer *buf, dwgBuffer *hBbuf,
        std::uint8_t maintenanceVersion, bool consumeTrailer,
        std::array<dwgHandle, 20>* currentReferences) {
    bool result = true;
    const std::uint64_t headerStart = buf->getPosition();
    std::uint32_t size = buf->getRawLong32();
    std::uint32_t bitSize = 0;
    std::uint64_t stringStartBit = 0, stringEndBit = 0;
    const bool fullSection = headerStart == 16u && !consumeTrailer;
    std::optional<dwgBuffer> boundedStrings;
    dwgBuffer* strings = buf;
    std::uint64_t endBitPos = 160; //start bit: 16 sentinel + 4 size
    DRW_DBG("\nbyte size of data: "); DRW_DBG(size);
    if ((DRW::AC1024 <= version && 3 < maintenanceVersion)
        || DRW::AC1032 <= version) { //2010+ MV>3
        std::uint32_t hSize = buf->getRawLong32();
        endBitPos += 32; //start bit: + 4 height size
        DRW_DBG("\n2010+ & MV> 3, height 32b: "); DRW_DBG(hSize);
    }
//RLZ TODO add $ACADVER var & $DWGCODEPAGE & $MEASUREMENT
//RLZ TODO EN 2000 falta $CELWEIGHT, $ENDCAPS, $EXTNAMES $JOINSTYLE $LWDISPLAY $PSTYLEMODE $TDUCREATE  $TDUUPDATE $XEDIT

    //bit size of data needed to locate start of string stream in 2007+
    //and mark the start of handle stream
    //header is one object reads data and continue read strings ???
    if (version > DRW::AC1018) {//2007+
        bitSize = buf->getRawLong32();
        DRW_DBG("\nsize in bits: "); DRW_DBG(bitSize);
        endBitPos += bitSize;
        if (fullSection) {
            std::uint64_t bodyBits = 0;
            if (!buf->isGood()
                || !dwgSafety::multiply(buf->size(), 8u, bodyBits)
                || endBitPos > bodyBits
                || !buf->getR2007StringStreamBounds(
                    endBitPos, stringStartBit, stringEndBit)
                || stringStartBit < buf->getPosition() * 8u
                || stringEndBit < stringStartBit)
                return false;
        } else if (!buf->getR2007StringStreamBounds(
                       endBitPos, stringStartBit, stringEndBit)) {
            return false;
        }
        boundedStrings.emplace(buf->forkBounded((stringEndBit + 7u) / 8u));
        strings = &*boundedStrings;
        if (!strings->setPosition(stringStartBit >> 3u))
            return false;
        strings->setBitPos(static_cast<std::uint8_t>(stringStartBit & 7u));
        hBbuf->setPosition(endBitPos >>3);
        hBbuf->setBitPos(endBitPos&7);
    }

    const auto readHeaderCmColor = [&](const char* key, int code) {
        std::int32_t rgb24 = -1;
        bool hasRgbColor = false;
        std::uint8_t method = 0;
        std::uint8_t flags = 0;
        std::uint16_t index = 0;
        UTF8STRING colorName;
        UTF8STRING bookName;
        const std::uint32_t scalar = buf->getCmColor(
            version, &rgb24, strings, &colorName, &bookName, &hasRgbColor,
            &method, &flags, &index);
        if (!buf->isGood() || !strings->isGood()
            || (flags & static_cast<std::uint8_t>(~0x03u)) != 0
            || (version > DRW::AC1018
                && strings->getPosition() * 8u + strings->getBitPos()
                    > stringEndBit))
            return false;
        auto value = std::make_unique<DRW_Variant>(
            code, static_cast<std::int32_t>(scalar));
        DRW_DwgCmColor color;
        color.method = method;
        color.flags = flags;
        color.index = index;
        color.rgb24 = rgb24;
        color.hasRgbColor = hasRgbColor;
        color.colorName = std::move(colorName);
        color.bookName = std::move(bookName);
        color.sourceVersion = version;
        value->setDwgCmColor(std::move(color));
        storeVar(key, value.release());
        return true;
    };

    if (version > DRW::AC1024) {//2013+
        std::uint64_t requiredVersions = buf->getBitLongLong();
        DRW_DBG("\nREQUIREDVERSIONS var: "); DRW_DBG(requiredVersions);
    }
    DRW_DBG("\nUnknown1: "); DRW_DBG(buf->getBitDouble());
    DRW_DBG("\nUnknown2: "); DRW_DBG(buf->getBitDouble());
    DRW_DBG("\nUnknown3: "); DRW_DBG(buf->getBitDouble());
    DRW_DBG("\nUnknown4: "); DRW_DBG(buf->getBitDouble());
    if (version < DRW::AC1021) {//2007-
        DRW_DBG("\nUnknown text1: "); DRW_DBG(buf->getCP8Text());
        DRW_DBG("\nUnknown text2: "); DRW_DBG(buf->getCP8Text());
        DRW_DBG("\nUnknown text3: "); DRW_DBG(buf->getCP8Text());
        DRW_DBG("\nUnknown text4: "); DRW_DBG(buf->getCP8Text());
    }
    DRW_DBG("\nUnknown long1 (24L): "); DRW_DBG(buf->getBitLong());
    DRW_DBG("\nUnknown long2 (0L): "); DRW_DBG(buf->getBitLong());
    if (version < DRW::AC1015) {//pre 2000
        DRW_DBG("\nUnknown short (0): "); DRW_DBG(buf->getBitShort());
    }
    if (version < DRW::AC1018) {//pre 2004
        dwgHandle hcv = hBbuf->getHandle();
        DRW_DBG("\nhandle of current view: "); DRW_DBGHL(hcv.code, hcv.size, hcv.ref);
    }
    storeVar("DIMASO", new DRW_Variant(70, buf->getBit()));
    storeVar("DIMSHO", new DRW_Variant(70, buf->getBit()));
    if (version < DRW::AC1015) {//pre 2000
        storeVar("DIMSAV", new DRW_Variant(70, buf->getBit()));
    }
    storeVar("PLINEGEN", new DRW_Variant(70, buf->getBit()));
    storeVar("ORTHOMODE", new DRW_Variant(70, buf->getBit()));
    storeVar("REGENMODE", new DRW_Variant(70, buf->getBit()));
    storeVar("FILLMODE", new DRW_Variant(70, buf->getBit()));
    storeVar("QTEXTMODE", new DRW_Variant(70, buf->getBit()));
    storeVar("PSLTSCALE", new DRW_Variant(70, buf->getBit()));
    storeVar("LIMCHECK", new DRW_Variant(70, buf->getBit()));
    if (version < DRW::AC1015) {//pre 2000
        storeVar("BLIPMODE", new DRW_Variant(70, buf->getBit()));
    }
    if (version > DRW::AC1015) {//2004+
         DRW_DBG("\nUndocumented: "); DRW_DBG(buf->getBit());
    }
    storeVar("USRTIMER", new DRW_Variant(70, buf->getBit()));
    storeVar("SKPOLY", new DRW_Variant(70, buf->getBit()));
    storeVar("ANGDIR", new DRW_Variant(70, buf->getBit()));
    storeVar("SPLFRAME", new DRW_Variant(70, buf->getBit()));
    if (version < DRW::AC1015) {//pre 2000
        storeVar("ATTREQ", new DRW_Variant(70, buf->getBit()));
        storeVar("ATTDIA", new DRW_Variant(70, buf->getBit()));
    }
    storeVar("MIRRTEXT", new DRW_Variant(70, buf->getBit()));
    storeVar("WORLDVIEW", new DRW_Variant(70, buf->getBit()));
    if (version < DRW::AC1015) {//pre 2000
        storeVar("WIREFRAME", new DRW_Variant(70, buf->getBit()));
    }
    storeVar("TILEMODE", new DRW_Variant(70, buf->getBit()));
    storeVar("PLIMCHECK", new DRW_Variant(70, buf->getBit()));
    storeVar("VISRETAIN", new DRW_Variant(70, buf->getBit()));
    if (version < DRW::AC1015) {//pre 2000
        storeVar("DELOBJ", new DRW_Variant(70, buf->getBit()));
    }
    storeVar("DISPSILH", new DRW_Variant(70, buf->getBit()));
    storeVar("PELLIPSE", new DRW_Variant(70, buf->getBit()));
    storeVar("PROXIGRAPHICS", new DRW_Variant(70, buf->getBitShort()));//RLZ short or bit??
    if (version < DRW::AC1015) {//pre 2000
        storeVar("DRAGMODE", new DRW_Variant(70, buf->getBitShort()));//RLZ short or bit??
    }
    storeVar("TREEDEPTH", new DRW_Variant(70, buf->getBitShort()));//RLZ short or bit??
    storeVar("LUNITS", new DRW_Variant(70, buf->getBitShort()));
    storeVar("LUPREC", new DRW_Variant(70, buf->getBitShort()));
    storeVar("AUNITS", new DRW_Variant(70, buf->getBitShort()));
    storeVar("AUPREC", new DRW_Variant(70, buf->getBitShort()));
    if (version < DRW::AC1015) {//pre 2000
        storeVar("OSMODE", new DRW_Variant(70, buf->getBitShort()));
    }
    storeVar("ATTMODE", new DRW_Variant(70, buf->getBitShort()));
    if (version < DRW::AC1015) {//pre 2000
        storeVar("COORDS", new DRW_Variant(70, buf->getBitShort()));
    }
    storeVar("PDMODE", new DRW_Variant(70, buf->getBitShort()));
    if (version < DRW::AC1015) {//pre 2000
        storeVar("PICKSTYLE", new DRW_Variant(70, buf->getBitShort()));
    }
    if (version > DRW::AC1015) {//2004+
         DRW_DBG("\nUnknown long 1: "); DRW_DBG(buf->getBitLong());
         DRW_DBG("\nUnknown long 2: "); DRW_DBG(buf->getBitLong());
         DRW_DBG("\nUnknown long 3: "); DRW_DBG(buf->getBitLong());
    }
    storeVar("USERI1", new DRW_Variant(70, buf->getBitShort()));
    storeVar("USERI2", new DRW_Variant(70, buf->getBitShort()));
    storeVar("USERI3", new DRW_Variant(70, buf->getBitShort()));
    storeVar("USERI4", new DRW_Variant(70, buf->getBitShort()));
    storeVar("USERI5", new DRW_Variant(70, buf->getBitShort()));
    storeVar("SPLINESEGS", new DRW_Variant(70, buf->getBitShort()));
    storeVar("SURFU", new DRW_Variant(70, buf->getBitShort()));
    storeVar("SURFV", new DRW_Variant(70, buf->getBitShort()));
    storeVar("SURFTYPE", new DRW_Variant(70, buf->getBitShort()));
    storeVar("SURFTAB1", new DRW_Variant(70, buf->getBitShort()));
    storeVar("SURFTAB2", new DRW_Variant(70, buf->getBitShort()));
    storeVar("SPLINETYPE", new DRW_Variant(70, buf->getBitShort()));
    storeVar("SHADEDGE", new DRW_Variant(70, buf->getBitShort()));
    storeVar("SHADEDIF", new DRW_Variant(70, buf->getBitShort()));
    storeVar("UNITMODE", new DRW_Variant(70, buf->getBitShort()));
    storeVar("MAXACTVP", new DRW_Variant(70, buf->getBitShort()));
    storeVar("ISOLINES", new DRW_Variant(70, buf->getBitShort()));//////////////////
    storeVar("CMLJUST", new DRW_Variant(70, buf->getBitShort()));
    storeVar("TEXTQLTY", new DRW_Variant(70, buf->getBitShort()));/////////////////////
    storeVar("LTSCALE", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("TEXTSIZE", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("TRACEWID", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("SKETCHINC", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("FILLETRAD", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("THICKNESS", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("ANGBASE", new DRW_Variant(50, buf->getBitDouble()));
    storeVar("PDSIZE", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("PLINEWID", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("USERR1", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("USERR2", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("USERR3", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("USERR4", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("USERR5", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("CHAMFERA", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("CHAMFERB", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("CHAMFERC", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("CHAMFERD", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("FACETRES", new DRW_Variant(40, buf->getBitDouble()));/////////////////////////
    storeVar("CMLSCALE", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("CELTSCALE", new DRW_Variant(40, buf->getBitDouble()));
    if (version < DRW::AC1021) {//2004-
        storeVar("MENU", new DRW_Variant(1, buf->getCP8Text()));
    }
    // DWG header time variables are stored as two 32-bit ints: julian day +
    // milliseconds since midnight UTC.  DXF/DXF-API convention is the canonical
    // double `julianDay + msec/86_400_000.0`, so combine them with that ratio
    // (NOT the historic "divide by 10 until <1" loop, which produced lossy
    // and non-deterministic noise for any wall-clock time).
    // Keep kMsecPerDay inside the lambda: MSVC rejects uncaptured constexpr
    // locals in C++17 lambdas (error C3493).
    auto readJulianDate = [buf]() {
        constexpr double kMsecPerDay = 86400000.0;
        const std::int32_t day = buf->getBitLong();
        const std::int32_t msec = buf->getBitLong();
        return static_cast<double>(day) + static_cast<double>(msec) / kMsecPerDay;
    };
    storeVar("TDCREATE", new DRW_Variant(40, readJulianDate()));
    storeVar("TDUPDATE", new DRW_Variant(40, readJulianDate()));
    if (version > DRW::AC1015) {//2004+
         DRW_DBG("\nUnknown long 4: "); DRW_DBG(buf->getBitLong());
         DRW_DBG("\nUnknown long 5: "); DRW_DBG(buf->getBitLong());
         DRW_DBG("\nUnknown long 6: "); DRW_DBG(buf->getBitLong());
    }
    storeVar("TDINDWG", new DRW_Variant(40, readJulianDate()));
    storeVar("TDUSRTIMER", new DRW_Variant(40, readJulianDate()));
    if (!readHeaderCmColor("CECOLOR", 62))
        return false;
    dwgHandle HANDSEED = buf->getHandle();//always present in data stream
    DRW_DBG("\nHANDSEED: "); DRW_DBGHL(HANDSEED.code, HANDSEED.size, HANDSEED.ref);
    handSeed = HANDSEED.ref;
    dwgHandle CLAYER = hBbuf->getHandle();
    DRW_DBG("\nCLAYER: "); DRW_DBGHL(CLAYER.code, CLAYER.size, CLAYER.ref);
    dwgHandle TEXTSTYLE = hBbuf->getHandle();
    DRW_DBG("\nTEXTSTYLE: "); DRW_DBGHL(TEXTSTYLE.code, TEXTSTYLE.size, TEXTSTYLE.ref);
    dwgHandle CELTYPE = hBbuf->getHandle();
    DRW_DBG("\nCELTYPE: "); DRW_DBGHL(CELTYPE.code, CELTYPE.size, CELTYPE.ref);
    dwgHandle CMATERIAL;
    if (version > DRW::AC1018) {//2007+
        CMATERIAL = hBbuf->getHandle();
        DRW_DBG("\nCMATERIAL: "); DRW_DBGHL(CMATERIAL.code, CMATERIAL.size, CMATERIAL.ref);
    }
    dwgHandle DIMSTYLE = hBbuf->getHandle();
    DRW_DBG("\nDIMSTYLE: "); DRW_DBGHL(DIMSTYLE.code, DIMSTYLE.size, DIMSTYLE.ref);
    if (currentReferences != nullptr)
        *currentReferences = {{CLAYER, TEXTSTYLE, CELTYPE, DIMSTYLE, CMATERIAL,
                               dwgHandle{}, dwgHandle{}, dwgHandle{},
                               dwgHandle{}, dwgHandle{}}};
    dwgHandle CMLSTYLE = hBbuf->getHandle();
    DRW_DBG("\nCMLSTYLE: "); DRW_DBGHL(CMLSTYLE.code, CMLSTYLE.size, CMLSTYLE.ref);
    if (currentReferences != nullptr)
        (*currentReferences)[19] = CMLSTYLE;
    if (version > DRW::AC1014) {//2000+
        storeVar("PSVPSCALE", new DRW_Variant(40, buf->getBitDouble()));
    }
    storeVar("PINSBASE", new DRW_Variant(10, buf->get3BitDouble()));
    storeVar("PEXTMIN", new DRW_Variant(10, buf->get3BitDouble()));
    storeVar("PEXTMAX", new DRW_Variant(10, buf->get3BitDouble()));
    storeVar("PLIMMIN", new DRW_Variant(10, buf->get2RawDouble()));
    storeVar("PLIMMAX", new DRW_Variant(10, buf->get2RawDouble()));
    storeVar("PELEVATION", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("PUCSORG", new DRW_Variant(10, buf->get3BitDouble()));
    storeVar("PUCSXDIR", new DRW_Variant(10, buf->get3BitDouble()));
    storeVar("PUCSYDIR", new DRW_Variant(10, buf->get3BitDouble()));
    dwgHandle PUCSNAME = hBbuf->getHandle();
    DRW_DBG("\nPUCSNAME: "); DRW_DBGHL(PUCSNAME.code, PUCSNAME.size, PUCSNAME.ref);
    if (currentReferences != nullptr)
        (*currentReferences)[13] = PUCSNAME;
    if (version > DRW::AC1014) {//2000+
        dwgHandle PUCSORTHOREF = hBbuf->getHandle();
        DRW_DBG("\nPUCSORTHOREF: "); DRW_DBGHL(PUCSORTHOREF.code, PUCSORTHOREF.size, PUCSORTHOREF.ref);
        if (currentReferences != nullptr)
            (*currentReferences)[14] = PUCSORTHOREF;
        storeVar("PUCSORTHOVIEW", new DRW_Variant(70, buf->getBitShort()));
        dwgHandle PUCSBASE = hBbuf->getHandle();
        DRW_DBG("\nPUCSBASE: "); DRW_DBGHL(PUCSBASE.code, PUCSBASE.size, PUCSBASE.ref);
        if (currentReferences != nullptr)
            (*currentReferences)[15] = PUCSBASE;
        storeVar("PUCSORGTOP", new DRW_Variant(10, buf->get3BitDouble()));
        storeVar("PUCSORGBOTTOM", new DRW_Variant(10, buf->get3BitDouble()));
        storeVar("PUCSORGLEFT", new DRW_Variant(10, buf->get3BitDouble()));
        storeVar("PUCSORGRIGHT", new DRW_Variant(10, buf->get3BitDouble()));
        storeVar("PUCSORGFRONT", new DRW_Variant(10, buf->get3BitDouble()));
        storeVar("PUCSORGBACK", new DRW_Variant(10, buf->get3BitDouble()));
    }
    storeVar("INSBASE", new DRW_Variant(10, buf->get3BitDouble()));
    storeVar("EXTMIN", new DRW_Variant(10, buf->get3BitDouble()));
    storeVar("EXTMAX", new DRW_Variant(10, buf->get3BitDouble()));

    storeVar("LIMMIN", new DRW_Variant(10, buf->get2RawDouble()));
    storeVar("LIMMAX", new DRW_Variant(10, buf->get2RawDouble()));
    storeVar("ELEVATION", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("UCSORG", new DRW_Variant(10, buf->get3BitDouble()));
    storeVar("UCSXDIR", new DRW_Variant(10, buf->get3BitDouble()));
    storeVar("UCSYDIR", new DRW_Variant(10, buf->get3BitDouble()));
    dwgHandle UCSNAME = hBbuf->getHandle();
    DRW_DBG("\nUCSNAME: "); DRW_DBGHL(UCSNAME.code, UCSNAME.size, UCSNAME.ref);
    if (currentReferences != nullptr)
        (*currentReferences)[16] = UCSNAME;
    if (version > DRW::AC1014) {//2000+
        dwgHandle UCSORTHOREF = hBbuf->getHandle();
        DRW_DBG("\nUCSORTHOREF: "); DRW_DBGHL(UCSORTHOREF.code, UCSORTHOREF.size, UCSORTHOREF.ref);
        if (currentReferences != nullptr)
            (*currentReferences)[17] = UCSORTHOREF;
        storeVar("UCSORTHOVIEW", new DRW_Variant(70, buf->getBitShort()));
        dwgHandle UCSBASE = hBbuf->getHandle();
        DRW_DBG("\nUCSBASE: "); DRW_DBGHL(UCSBASE.code, UCSBASE.size, UCSBASE.ref);
        if (currentReferences != nullptr)
            (*currentReferences)[18] = UCSBASE;
        storeVar("UCSORGTOP", new DRW_Variant(10, buf->get3BitDouble()));
        storeVar("UCSORGBOTTOM", new DRW_Variant(10, buf->get3BitDouble()));
        storeVar("UCSORGLEFT", new DRW_Variant(10, buf->get3BitDouble()));
        storeVar("UCSORGRIGHT", new DRW_Variant(10, buf->get3BitDouble()));
        storeVar("UCSORGFRONT", new DRW_Variant(10, buf->get3BitDouble()));
        storeVar("UCSORGBACK", new DRW_Variant(10, buf->get3BitDouble()));
        if (version < DRW::AC1021) {//2004-
            storeVar("DIMPOST", new DRW_Variant(1, buf->getCP8Text()));
            storeVar("DIMAPOST", new DRW_Variant(1, buf->getCP8Text()));
        }
    }
    if (version < DRW::AC1015) {//r14-
        storeVar("DIMTOL", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMLIM", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMTIH", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMTOH", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMSE1", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMSE2", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMALT", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMTOFL", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMSAH", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMTIX", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMSOXD", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMALTD", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("DIMZIN", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("DIMSD1", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMSD2", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMTOLJ", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("DIMJUST", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("DIMFIT", new DRW_Variant(70, buf->getRawChar8()));///////////
        storeVar("DIMUPT", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMTZIN", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("DIMALTZ", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("DIMALTTZ", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("DIMTAD", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("DIMUNIT", new DRW_Variant(70, buf->getBitShort()));///////////
        storeVar("DIMAUNIT", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMDEC", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMTDEC", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMALTU", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMALTTD", new DRW_Variant(70, buf->getBitShort()));
        dwgHandle DIMTXSTY = hBbuf->getHandle();
        DRW_DBG("\nDIMTXSTY: "); DRW_DBGHL(DIMTXSTY.code, DIMTXSTY.size, DIMTXSTY.ref);
        if (currentReferences != nullptr)
            (*currentReferences)[5] = DIMTXSTY;
    }
    storeVar("DIMSCALE", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMASZ", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMEXO", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMDLI", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMEXE", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMRND", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMDLE", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMTP", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMTM", new DRW_Variant(40, buf->getBitDouble()));
    if (version > DRW::AC1018) {//2007+
        storeVar("DIMFXL", new DRW_Variant(40, buf->getBitDouble()));//////////////////
        storeVar("DIMJOGANG", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("DIMTFILL", new DRW_Variant(70, buf->getBitShort()));
        if (!readHeaderCmColor("DIMTFILLCLR", 62))
            return false;
    }
    if (version > DRW::AC1014) {//2000+
        storeVar("DIMTOL", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMLIM", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMTIH", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMTOH", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMSE1", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMSE2", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMTAD", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMZIN", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMAZIN", new DRW_Variant(70, buf->getBitShort()));
    }
    if (version > DRW::AC1018) {//2007+
        storeVar("DIMARCSYM", new DRW_Variant(70, buf->getBitShort()));
    }
    storeVar("DIMTXT", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMCEN", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMTSZ", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMALTF", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMLFAC", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMTVP", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMTFAC", new DRW_Variant(40, buf->getBitDouble()));
    storeVar("DIMGAP", new DRW_Variant(40, buf->getBitDouble()));
    if (version < DRW::AC1015) {//r14-
        storeVar("DIMPOST", new DRW_Variant(1, buf->getCP8Text()));
        storeVar("DIMAPOST", new DRW_Variant(1, buf->getCP8Text()));
        storeVar("DIMBLK", new DRW_Variant(1, buf->getCP8Text()));
        storeVar("DIMBLK1", new DRW_Variant(1, buf->getCP8Text()));
        storeVar("DIMBLK2", new DRW_Variant(1, buf->getCP8Text()));
    }
    if (version > DRW::AC1014) {//2000+
        storeVar("DIMALTRND", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("DIMALT", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMALTD", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMTOFL", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMSAH", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMTIX", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMSOXD", new DRW_Variant(70, buf->getBit()));
    }
    if (!readHeaderCmColor("DIMCLRD", 70)
        || !readHeaderCmColor("DIMCLRE", 70)
        || !readHeaderCmColor("DIMCLRT", 70))
        return false;
    if (version > DRW::AC1014) {//2000+
        storeVar("DIMADEC", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMDEC", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMTDEC", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMALTU", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMALTTD", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMAUNIT", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMFRAC", new DRW_Variant(70, buf->getBitShort()));// DIMFRAC (fraction format)
        storeVar("DIMLUNIT", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMDSEP", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMTMOVE", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMJUST", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMSD1", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMSD2", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMTOLJ", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMTZIN", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMALTZ", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMALTTZ", new DRW_Variant(70, buf->getBitShort()));
        storeVar("DIMUPT", new DRW_Variant(70, buf->getBit()));
        storeVar("DIMATFIT", new DRW_Variant(70, buf->getBitShort()));
    }
    if (version > DRW::AC1018) {//2007+
        storeVar("DIMFXLON", new DRW_Variant(70, buf->getBit()));////////////////
    }
    if (version > DRW::AC1021) {//2010+
        storeVar("DIMTXTDIRECTION", new DRW_Variant(70, buf->getBit()));////////////////
        storeVar("DIMALTMZF", new DRW_Variant(40, buf->getBitDouble()));////////////////
        storeVar("DIMMZF", new DRW_Variant(40, buf->getBitDouble()));////////////////
    }
    if (version > DRW::AC1014) {//2000+
        dwgHandle DIMTXSTY = hBbuf->getHandle();
        DRW_DBG("\nDIMTXSTY: "); DRW_DBGHL(DIMTXSTY.code, DIMTXSTY.size, DIMTXSTY.ref);
        if (currentReferences != nullptr)
            (*currentReferences)[5] = DIMTXSTY;
        dwgHandle DIMLDRBLK = hBbuf->getHandle();
        DRW_DBG("\nDIMLDRBLK: "); DRW_DBGHL(DIMLDRBLK.code, DIMLDRBLK.size, DIMLDRBLK.ref);
        dwgHandle DIMBLK = hBbuf->getHandle();
        DRW_DBG("\nDIMBLK: "); DRW_DBGHL(DIMBLK.code, DIMBLK.size, DIMBLK.ref);
        dwgHandle DIMBLK1 = hBbuf->getHandle();
        DRW_DBG("\nDIMBLK1: "); DRW_DBGHL(DIMBLK1.code, DIMBLK1.size, DIMBLK1.ref);
        dwgHandle DIMBLK2 = hBbuf->getHandle();
        DRW_DBG("\nDIMBLK2: "); DRW_DBGHL(DIMBLK2.code, DIMBLK2.size, DIMBLK2.ref);
        if (currentReferences != nullptr) {
            (*currentReferences)[6] = DIMBLK;
            (*currentReferences)[7] = DIMBLK1;
            (*currentReferences)[8] = DIMBLK2;
            (*currentReferences)[9] = DIMLDRBLK;
        }
    }
    if (version > DRW::AC1018) {//2007+
        dwgHandle DIMLTYPE = hBbuf->getHandle();
        DRW_DBG("\nDIMLTYPE: "); DRW_DBGHL(DIMLTYPE.code, DIMLTYPE.size, DIMLTYPE.ref);
        dwgHandle DIMLTEX1 = hBbuf->getHandle();
        DRW_DBG("\nDIMLTEX1: "); DRW_DBGHL(DIMLTEX1.code, DIMLTEX1.size, DIMLTEX1.ref);
        dwgHandle DIMLTEX2 = hBbuf->getHandle();
        DRW_DBG("\nDIMLTEX2: "); DRW_DBGHL(DIMLTEX2.code, DIMLTEX2.size, DIMLTEX2.ref);
        if (currentReferences != nullptr) {
            (*currentReferences)[10] = DIMLTYPE;
            (*currentReferences)[11] = DIMLTEX1;
            (*currentReferences)[12] = DIMLTEX2;
        }
    }
    if (version > DRW::AC1014) {//2000+
        storeVar("DIMLWD", new DRW_Variant(70, signedDwgBitShort(*buf)));
        storeVar("DIMLWE", new DRW_Variant(70, signedDwgBitShort(*buf)));
    }
    dwgHandle CONTROL = hBbuf->getHandle();
    DRW_DBG("\nBLOCK CONTROL: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    blockCtrl = CONTROL.ref;
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nLAYER CONTROL: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    layerCtrl = CONTROL.ref;
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nSTYLE CONTROL: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    styleCtrl = CONTROL.ref;
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nLINETYPE CONTROL: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    linetypeCtrl = CONTROL.ref;
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nVIEW CONTROL: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    viewCtrl = CONTROL.ref;
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nUCS CONTROL: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    ucsCtrl = CONTROL.ref;
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nVPORT CONTROL: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    vportCtrl = CONTROL.ref;
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nAPPID CONTROL: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    appidCtrl = CONTROL.ref;
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nDIMSTYLE CONTROL: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    dimstyleCtrl = CONTROL.ref;
    if (version < DRW::AC1018) {//r2000-
        CONTROL = hBbuf->getHandle();
        DRW_DBG("\nVIEWPORT ENTITY HEADER CONTROL: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
        vpEntHeaderCtrl = CONTROL.ref; //RLZ: only in R13-R15 ????
    }
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nDICT ACAD_GROUP: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nDICT ACAD_MLINESTYLE: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nDICT NAMED OBJS: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    m_dwgNamedObjectDictionaryReference = CONTROL;

    if (version > DRW::AC1014) {//2000+
        storeVar("TSTACKALIGN", new DRW_Variant(70, buf->getBitShort()));
        storeVar("TSTACKSIZE", new DRW_Variant(70, buf->getBitShort()));
        if (version < DRW::AC1021) {//2004-
            storeVar("HYPERLINKBASE", new DRW_Variant(1, buf->getCP8Text()));
            storeVar("STYLESHEET", new DRW_Variant(1, buf->getCP8Text()));
        }
        CONTROL = hBbuf->getHandle();
        DRW_DBG("\nDICT LAYOUTS: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
        CONTROL = hBbuf->getHandle();
        DRW_DBG("\nDICT PLOTSETTINGS: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
        CONTROL = hBbuf->getHandle();
        DRW_DBG("\nDICT PLOTSTYLES: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    }
    if (version > DRW::AC1015) {//2004+
        CONTROL = hBbuf->getHandle();
        DRW_DBG("\nDICT MATERIALS: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
        CONTROL = hBbuf->getHandle();
        DRW_DBG("\nDICT COLORS: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    }
    if (version > DRW::AC1018) {//2007+
        CONTROL = hBbuf->getHandle();
        DRW_DBG("\nDICT VISUALSTYLE: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    }
    if (version > DRW::AC1024) {//2013+
        CONTROL = hBbuf->getHandle();
        DRW_DBG("\nUNKNOWN HANDLE: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    }
    if (version > DRW::AC1014) {//2000+
        const std::uint32_t flags = buf->getBitLong();
        DRW_DBG("\nFlags: "); DRW_DBGH(flags);
        decodeDwgHeaderFlags(flags);
        storeVar("INSUNITS", new DRW_Variant(70, buf->getBitShort()));
        std::uint16_t cepsntype = buf->getBitShort();
        storeVar("CEPSNTYPE", new DRW_Variant(70, cepsntype));
        if (cepsntype == 3){
            CONTROL = hBbuf->getHandle();
            DRW_DBG("\nCPSNID HANDLE: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
        }
        if (version < DRW::AC1021) {//2004-
            storeVar("FINGERPRINTGUID", new DRW_Variant(1, buf->getCP8Text()));
            storeVar("VERSIONGUID", new DRW_Variant(1, buf->getCP8Text()));
        }
    }
    if (version > DRW::AC1015) {//2004+
        storeVar("SORTENTS", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("INDEXCTL", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("HIDETEXT", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("XCLIPFRAME", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("DIMASSOC", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("HALOGAP", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("OBSCUREDCOLOR", new DRW_Variant(70, buf->getBitShort()));
        storeVar("INTERSECTIONCOLOR", new DRW_Variant(70, buf->getBitShort()));
        storeVar("OBSCUREDLTYPE", new DRW_Variant(70, buf->getRawChar8()));
        storeVar("INTERSECTIONDISPLAY", new DRW_Variant(70, buf->getRawChar8()));
        if (version < DRW::AC1021) {//2004-
            storeVar("PROJECTNAME", new DRW_Variant(1, buf->getCP8Text()));
        }
    }
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nBLOCK PAPER_SPACE: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nBLOCK MODEL_SPACE: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nLTYPE BYLAYER: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nLTYPE BYBLOCK: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    CONTROL = hBbuf->getHandle();
    DRW_DBG("\nLTYPE CONTINUOUS: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
    if (version > DRW::AC1018) {//2007+
        storeVar("CAMERADISPLAY", new DRW_Variant(290, buf->getBit()));
        DRW_DBG("\nUnknown 2007+ long1: "); DRW_DBG(buf->getBitLong());
        DRW_DBG("\nUnknown 2007+ long2: "); DRW_DBG(buf->getBitLong());
        DRW_DBG("\nUnknown 2007+ double2: "); DRW_DBG(buf->getBitDouble());
        storeVar("STEPSPERSEC", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("STEPSIZE", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("3DDWFPREC", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("LENSLENGTH", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("CAMERAHEIGHT", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("SOLIDHIST", new DRW_Variant(280, buf->getRawChar8()));
        storeVar("SHOWHIST", new DRW_Variant(280, buf->getRawChar8()));
        storeVar("PSOLWIDTH", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("PSOLHEIGHT", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("LOFTANG1", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("LOFTANG2", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("LOFTMAG1", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("LOFTMAG2", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("LOFTPARAM", new DRW_Variant(70, buf->getBitShort()));
        storeVar("LOFTNORMALS", new DRW_Variant(280, buf->getRawChar8()));
        storeVar("LATITUDE", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("LONGITUDE", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("NORTHDIRECTION", new DRW_Variant(40, buf->getBitDouble()));
        storeVar("TIMEZONE", new DRW_Variant(70, buf->getBitLong()));
        storeVar("LIGHTGLYPHDISPLAY", new DRW_Variant(280, buf->getRawChar8()));
        storeVar("TILEMODELIGHTSYNCH", new DRW_Variant(280, buf->getRawChar8()));
        storeVar("DWFFRAME", new DRW_Variant(280, buf->getRawChar8()));
        storeVar("DGNFRAME", new DRW_Variant(280, buf->getRawChar8()));
        DRW_DBG("\nUnknown 2007+ BIT: "); DRW_DBG(buf->getBit());
        if (!readHeaderCmColor("INTERFERECOLOR", 62))
            return false;
        CONTROL = hBbuf->getHandle();
        DRW_DBG("\nINTERFEREOBJVS: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
        CONTROL = hBbuf->getHandle();
        DRW_DBG("\nINTERFEREVPVS: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
        CONTROL = hBbuf->getHandle();
        DRW_DBG("\nDRAGVS: "); DRW_DBGHL(CONTROL.code, CONTROL.size, CONTROL.ref);
        storeVar("CSHADOW", new DRW_Variant(280, buf->getRawChar8()));
        DRW_DBG("\nUnknown 2007+ double2: "); DRW_DBG(buf->getBitDouble());
    }
    // ODA section 9, p.83: the four trailing unknown shorts are optional
    // (type 5/6 only). In a full R2007+ section the string boundary is known;
    // leave the uninterpreted tail alone rather than reading TU bytes as
    // debug-only shorts. Legacy/compact callers retain their prior layout.
    if (version > DRW::AC1012 && !(fullSection && version > DRW::AC1018)) {//R14+
        DRW_DBG("\nUnknown R14+ short1: "); DRW_DBG(buf->getBitShort());
        DRW_DBG("\nUnknown R14+ short2: "); DRW_DBG(buf->getBitShort());
        DRW_DBG("\nUnknown R14+ short3: "); DRW_DBG(buf->getBitShort());
        DRW_DBG("\nUnknown R14+ short4: "); DRW_DBG(buf->getBitShort());
    }

    DRW_DBG("\nbuf position: "); DRW_DBG(buf->getPosition());
    DRW_DBG("  buf bit position: "); DRW_DBG(buf->getBitPos());


    /**** RLZ: disabled, pending to read all data ***/
    //Start reading string stream for 2007 and further
    if (version > DRW::AC1018) {//2007+
        if (fullSection) {
            const auto dataEndBit = buf->getPosition() * 8u + buf->getBitPos();
            if (!buf->isGood() || !hBbuf->isGood() || dataEndBit > stringStartBit)
                return false;
        }
        DRW_DBG("\nstring buf position: "); DRW_DBG(buf->getPosition());
        DRW_DBG("\nstring buf bit position: "); DRW_DBG(buf->getBitPos());
        DRW_DBG("\nUnknown text1: "); DRW_DBG(strings->getUCSText(false));
        DRW_DBG("\nUnknown text2: "); DRW_DBG(strings->getUCSText(false));
        DRW_DBG("\nUnknown text3: "); DRW_DBG(strings->getUCSText(false));
        DRW_DBG("\nUnknown text4: "); DRW_DBG(strings->getUCSText(false));
        storeVar("MENU", new DRW_Variant(1, strings->getUCSText(false)));
        storeVar("DIMPOST", new DRW_Variant(1, strings->getUCSText(false)));
        storeVar("DIMAPOST", new DRW_Variant(1, strings->getUCSText(false)));
        if (version > DRW::AC1021) {//2010+
            storeVar("DIMALTMZS", new DRW_Variant(70, strings->getUCSText(false)));//RLZ: pending to verify//////////////
            storeVar("DIMMZS", new DRW_Variant(70, strings->getUCSText(false)));//RLZ: pending to verify//////////////
        }
        storeVar("HYPERLINKBASE", new DRW_Variant(1, strings->getUCSText(false)));
        storeVar("STYLESHEET", new DRW_Variant(1, strings->getUCSText(false)));
        storeVar("FINGERPRINTGUID", new DRW_Variant(1, strings->getUCSText(false)));
        DRW_DBG("\nstring buf position: "); DRW_DBG(buf->getPosition());
        DRW_DBG("  string buf bit position: "); DRW_DBG(buf->getBitPos());
        storeVar("VERSIONGUID", new DRW_Variant(1, strings->getUCSText(false)));
        DRW_DBG("\nstring buf position: "); DRW_DBG(buf->getPosition());
        DRW_DBG("  string buf bit position: "); DRW_DBG(buf->getBitPos());
        storeVar("PROJECTNAME", new DRW_Variant(1, strings->getUCSText(false)));
        if (!strings->isGood()
            || strings->getPosition() * 8u + strings->getBitPos()
                > stringEndBit)
            return false;
    }
/***    ****/
    DRW_DBG("\nstring buf position: "); DRW_DBG(buf->getPosition());
    DRW_DBG("  string buf bit position: "); DRW_DBG(buf->getBitPos());

    // Header encode/decode unit tests and a few embedders pass the compact
    // standalone form: an RL size followed by exactly that many body bytes,
    // without the section's begin/end sentinels and CRC. Keep that form
    // bounded and skip only the trailer reads; real DWG section buffers start
    // after the 16-byte begin sentinel and still require the complete trailer.
    const bool standaloneBody = headerStart == 0
        && buf->size() >= sizeof(std::uint32_t)
        && size == buf->size() - sizeof(std::uint32_t);
    if (standaloneBody) {
        std::uint64_t cursorBit = 0;
        std::uint64_t bufferBits = 0;
        if (!dwgSafety::multiply(buf->getPosition(), 8, cursorBit)
            || !dwgSafety::add(cursorBit, buf->getBitPos(), cursorBit)
            || !dwgSafety::multiply(buf->size(), 8, bufferBits)
            || cursorBit > bufferBits)
            return false;
        return result;
    }
    if (!consumeTrailer)
        return result;

    if (DRW_DBGGL == DRW_dbg::Level::Debug){
        for (auto it=vars.begin(); it!=vars.end(); ++it){
            DRW_DBG("\n"); DRW_DBG(it->first); DRW_DBG(": ");
            switch (it->second->type()){
            case DRW_Variant::INTEGER:
                DRW_DBG(it->second->content.i);
                break;
            case DRW_Variant::DOUBLE:
                DRW_DBG(it->second->content.d);
                break;
            case DRW_Variant::STRING:
                DRW_DBG(it->second->content.s->c_str());
                break;
            case DRW_Variant::COORD:
                 DRW_DBG("x= "); DRW_DBG(it->second->content.v->x);
                 DRW_DBG(", y= "); DRW_DBG(it->second->content.v->y);
                 DRW_DBG(", z= "); DRW_DBG(it->second->content.v->z);
                break;
            default:
                break;
            }
             DRW_DBG(" code: ");DRW_DBG(it->second->code());
        }
    }

    // Full sections were admitted and bounded by parseDwgImpl; they do not
    // reach this historical body-only caller trailer path. Preserve its
    // RL-relative origin without inferring another producer's size profile.
    std::uint64_t crcOffset = 0;
    if (!dwgSafety::add(headerStart, 4u, crcOffset)
        || !dwgSafety::add(crcOffset, size, crcOffset)
        || !dwgSafety::range(crcOffset, 18u, buf->size())
        || !buf->setPosition(crcOffset))
        return false;
    DRW_DBG("\nsetting position to: "); DRW_DBG(buf->getPosition());
    DRW_DBG("\nHeader CRC: "); DRW_DBGH(buf->getRawShort16());
    DRW_DBG("\nbuf position: "); DRW_DBG(buf->getPosition());
    DRW_DBG("\ndwg header end sentinel= ");
    for (int i=0; i<16;i++) {
        DRW_DBGH(buf->getRawChar8()); DRW_DBG(" ");
    }

    //temporary code to show header end sentinel
    std::uint64_t sz= buf->size()-1;
    if (version < DRW::AC1018) {//pre 2004
        sz= buf->size()-16;
        buf->setPosition(sz);
        DRW_DBG("\nsetting position to: "); DRW_DBG(buf->getPosition());
        DRW_DBG("\ndwg header end sentinel= ");
        for (int i=0; i<16;i++) {
            DRW_DBGH(buf->getRawChar8()); DRW_DBG(" ");
        }
    } else if (version == DRW::AC1018) {//2004
//        sz= buf->size()-132;
//        buf->setPosition(sz);
        buf->moveBitPos(-128);
        DRW_DBG("\nsetting position to: "); DRW_DBG(buf->getPosition());
        DRW_DBG("\ndwg header end sentinel= ");
        for (int i=0; i<16;i++) {
            DRW_DBGH(buf->getRawChar8()); DRW_DBG(" ");
        }
    } else if (version == DRW::AC1021) {//2007
        sz= buf->size()-16;
        buf->setPosition(sz);
        DRW_DBG("\nsetting position to: "); DRW_DBG(buf->getPosition());
        DRW_DBG("\ndwg header end sentinel= ");
        for (int i=0; i<16;i++) {
            DRW_DBGH(buf->getRawChar8()); DRW_DBG(" ");
        }
    } else if (version == DRW::AC1024) {//2010
//        sz= buf->size()-93;
//        buf->setPosition(sz);
        buf->moveBitPos(-128);
        DRW_DBG("\nsetting position to: "); DRW_DBG(buf->getPosition());
        DRW_DBG("\ndwg header end sentinel= ");
        for (int i=0; i<16;i++) {
            DRW_DBGH(buf->getRawChar8()); DRW_DBG(" ");
        }
    } else if (version == DRW::AC1027 || version == DRW::AC1032) {//2013+
//        sz= buf->size()-76;
//        buf->setPosition(sz);
        buf->moveBitPos(-128);
        DRW_DBG("\nsetting position to: "); DRW_DBG(buf->getPosition());
        DRW_DBG("\ndwg header end sentinel= ");
        for (int i=0; i<16;i++) {
            DRW_DBGH(buf->getRawChar8()); DRW_DBG(" ");
        }
    }

    return result;
}

// ---------------------------------------------------------------------------
// DRW_Header::encodeDwg — Phase 3a (drafted 2026-05-14)
// ---------------------------------------------------------------------------
// Inverse of parseDwg.  Emits the bit-packed HEADER section body for R2000
// (AC1015).  The caller (dwgWriter15::writeDwgHeader) has already emitted
// the 16-byte begin sentinel + 4-byte RL section-size placeholder; this
// function appends the variable stream starting right after them.  The
// caller appends the 16-byte end sentinel + 2-byte CRC16 LE after we return
// and back-patches the size placeholder.
//
// For R2000 the handle stream is INLINE with the data stream — buf and
// hBbuf are the same accumulator.  Future versions will diverge.
//
// Order of emission must match parseDwg EXACTLY.  See deep-review notes
// in /Users/dli/.claude/plans/dwg-write-phase3-tables-objects.md for the
// 13-handle control-handle block and the conditional layout.

namespace {
    /// Look up a header var tolerant of either naming convention.
    /// DWG-side parseDwg stores bare keys ("LUPREC"); DXF-side parseCode and
    /// the app's writeHeader push $-prefixed keys ("$LUPREC").  This helper
    /// tries the caller-supplied key first (preserving bare-on-both DWG
    /// round-trip semantics), then falls back to the alternate form so the
    /// DXF -> DWG export path (where vars were filled with $NAME keys) finds
    /// the values instead of emitting encoder defaults.  Centralizing the
    /// fallback here keeps the DXF reader/writer surfaces untouched.
    auto findVar(const DRW_Header& hdr, const std::string& name) {
        auto it = hdr.vars.find(name);
        if (it != hdr.vars.end()) return it;
        if (!name.empty() && name.front() == '$') {
            return hdr.vars.find(name.substr(1));
        }
        return hdr.vars.find(std::string{"$"} + name);
    }
    /// Look up a 1-bit boolean var in DRW_Header::vars; default 0.
    std::uint8_t boolVar(const DRW_Header& hdr, const std::string& name) {
        auto it = findVar(hdr, name);
        if (it == hdr.vars.end() || !it->second) return 0;
        return static_cast<std::uint8_t>(it->second->i_val() & 1);
    }
    /// Look up a BS/BL int var; default 0 (or caller-supplied default).
    std::int32_t intVar(const DRW_Header& hdr, const std::string& name, std::int32_t def = 0) {
        auto it = findVar(hdr, name);
        if (it == hdr.vars.end() || !it->second) return def;
        return it->second->i_val();
    }
    bool validDwgHeaderCmColor(const DRW_Variant* value,
                               DRW::Version targetVersion) {
        if (value == nullptr || value->dwgCmColorValue() == nullptr)
            return true;
        if (value->type() != DRW_Variant::INTEGER)
            return false;
        const DRW_DwgCmColor& color = *value->dwgCmColorValue();
        const std::int32_t scalar = value->i_val();
        const bool namedFlagsMatch = color.flags == static_cast<std::uint8_t>(
            (color.colorName.empty() ? 0u : 1u)
            | (color.bookName.empty() ? 0u : 2u));
        if (!namedFlagsMatch || (color.flags & 0xFCu) != 0
            || color.index != 0)
            return false;

        bool supported = false;
        switch (color.method) {
        case 0xC0u:
            supported = scalar == 256 && !color.hasRgbColor
                && color.rgb24 == -1;
            break;
        case 0xC1u:
            supported = scalar == 0 && !color.hasRgbColor
                && color.rgb24 == -1;
            break;
        case 0xC2u:
            supported = scalar == 256 && color.hasRgbColor
                && color.rgb24 >= 0 && color.rgb24 <= 0x00FFFFFF;
            break;
        case 0xC3u:
            supported = scalar > 0 && scalar <= 255
                && !color.hasRgbColor && color.rgb24 == -1;
            break;
        default:
            break;
        }
        if (!supported)
            return false;
        if (targetVersion < DRW::AC1018
            && (color.method == 0xC2u || color.flags != 0))
            return false;
        return true;
    }
    /// Look up a BD float var; default 0.0 (or caller-supplied).
    double dblVar(const DRW_Header& hdr, const std::string& name, double def = 0.0) {
        auto it = findVar(hdr, name);
        if (it == hdr.vars.end() || !it->second) return def;
        return it->second->d_val();
    }
    /// Look up a 3BD coord var; default {0,0,0}.
    DRW_Coord coordVar(const DRW_Header& hdr, const std::string& name) {
        auto it = findVar(hdr, name);
        if (it == hdr.vars.end() || !it->second
            || it->second->type() != DRW_Variant::COORD
            || it->second->coord() == nullptr) {
            return {0.0, 0.0, 0.0};
        }
        return *it->second->coord();
    }
    /// Look up a TV string var; default empty.
    UTF8STRING strVar(const DRW_Header& hdr, const std::string& name) {
        auto it = findVar(hdr, name);
        if (it == hdr.vars.end() || !it->second
            || it->second->type() != DRW_Variant::STRING) {
            return {};
        }
        return UTF8STRING(it->second->c_str());
    }
    /// Build a hard-pointer handle (code 5), including a typed null when the
    /// referenced object is absent (ODA 2.13 and 9).
    dwgHandle makeHardPtr(std::uint32_t ref) {
        dwgHandle h;
        h.code = 5;
        h.ref  = ref;
        h.size = 0;
        if (ref != 0) {
            std::uint32_t t = ref;
            while (t != 0) { t >>= 8; ++h.size; }
        }
        return h;
    }
    /// Build the hard-owner root link used by HEADER's Named Objects field.
    dwgHandle makeHardOwner(std::uint32_t ref) {
        dwgHandle h;
        h.code = ref == 0 ? DRW::DwgNullReference : DRW::DwgHardOwnership;
        h.ref = ref;
        h.size = 0;
        for (std::uint32_t value = ref; value != 0; value >>= 8)
            ++h.size;
        return h;
    }
} // namespace

bool DRW_Header::encodeDwg(DRW::Version version, dwgBufferW *buf, dwgBufferW *hBbuf,
                           dwgBufferW *strBuf) {
    return encodeDwgForWriter(version, buf, hBbuf, strBuf, 0, 0);
}

bool DRW_Header::encodeDwgForWriter(
        DRW::Version version, dwgBufferW *buf, dwgBufferW *hBbuf,
        dwgBufferW *strBuf, std::uint32_t namedObjectDictionaryHandle,
        std::uint32_t plotSettingsDictionaryHandle,
        std::array<std::uint64_t, 19>* currentReferenceBits,
        std::uint32_t groupDictionaryHandle,
        std::uint32_t plotStyleDictionaryHandle) {
    return encodeDwgForWriterMaterial(version, buf, hBbuf, strBuf,
        namedObjectDictionaryHandle, plotSettingsDictionaryHandle, currentReferenceBits,
        groupDictionaryHandle, plotStyleDictionaryHandle, 0, 0);
}

bool DRW_Header::encodeDwgForWriterMaterial(
        DRW::Version version, dwgBufferW *buf, dwgBufferW *hBbuf,
        dwgBufferW *strBuf, std::uint32_t namedObjectDictionaryHandle,
        std::uint32_t plotSettingsDictionaryHandle,
        std::array<std::uint64_t, 19>* currentReferenceBits,
        std::uint32_t groupDictionaryHandle, std::uint32_t plotStyleDictionaryHandle,
        std::uint32_t materialDictionaryHandle, std::uint32_t currentMaterialHandle) {
    if (version != DRW::AC1015 && version != DRW::AC1018 &&
        version != DRW::AC1021 && version != DRW::AC1024 &&
        version != DRW::AC1027 &&
        version != DRW::AC1032) return false;
    std::uint32_t encodedHeaderFlags = 0u;
    if (buf == nullptr || !canWriteDwgInsunits()
        || !encodeDwgHeaderFlags(encodedHeaderFlags))
        return false;

    struct EncodedTime {
        std::int32_t day;
        std::int32_t milliseconds;
    };
    constexpr std::array<const char*, 4> timeKeys{{
        "TDCREATE", "TDUPDATE", "TDINDWG", "TDUSRTIMER"
    }};
    std::array<EncodedTime, 4> encodedTimes{};
    for (std::size_t index = 0; index < timeKeys.size(); ++index) {
        if (!dwgHeaderTime::split(
                dblVar(*this, timeKeys[index]),
                encodedTimes[index].day,
                encodedTimes[index].milliseconds))
            return false;
    }

    const std::array<std::pair<const char*, bool>, 6> headerColors{{
        {"CECOLOR", true}, {"DIMCLRD", true}, {"DIMCLRE", true},
        {"DIMCLRT", true}, {"DIMTFILLCLR", version > DRW::AC1018},
        {"INTERFERECOLOR", version > DRW::AC1018}
    }};
    for (const auto& entry : headerColors) {
        if (!entry.second)
            continue;
        const auto found = findVar(*this, entry.first);
        const DRW_Variant* value = found == vars.end() ? nullptr
            : found->second;
        if (!validDwgHeaderCmColor(value, version))
            return false;
        const DRW_DwgCmColor* color = value == nullptr ? nullptr
            : value->dwgCmColorValue();
        if (color != nullptr && version > DRW::AC1018
            && (!color->colorName.empty() || !color->bookName.empty())
            && strBuf == nullptr)
            return false;
    }

    const auto putHeaderCmColor = [&](const char* name,
                                      std::uint16_t fallback) {
        const auto found = findVar(*this, name);
        const DRW_Variant* value = found == vars.end() ? nullptr
            : found->second;
        const DRW_DwgCmColor* color = value == nullptr ? nullptr
            : value->dwgCmColorValue();
        if (color == nullptr || version < DRW::AC1018) {
            buf->putCmColor(version, static_cast<std::uint16_t>(
                value != nullptr && value->type() == DRW_Variant::INTEGER
                    ? value->i_val() : fallback));
        } else {
            const std::uint16_t scalar = static_cast<std::uint16_t>(
                value->i_val());
            buf->putCmColor(version, color->method, scalar, color->rgb24,
                            color->colorName, color->bookName, strBuf);
        }
        return buf->isGood() && (strBuf == nullptr || strBuf->isGood());
    };

    // All header times must be representable before either the output streams
    // or the HANDSEED patch locator are changed.
    const std::uint64_t encodeStartBit = buf->bitCount();
    m_dwgHandseedBitOffset = kInvalidDwgHandseedBitOffset;

    // -------- REQUIREDVERSIONS (parseDwg:1786-1789) -------------------------
    if (version > DRW::AC1024) {
        buf->putBitLongLong(0);  // REQUIREDVERSIONS (AC1027+)
    }

    // ODA v5.4.1 section 9 specifies these opening defaults. Keep the
    // existing legacy wire profile; R2013/R2018 producer controls use them.
    const bool useModernDefaults = version >= DRW::AC1027;
    buf->putBitDouble(useModernDefaults ? 412148564080.0 : 0.0);
    buf->putBitDouble(useModernDefaults ? 1.0 : 0.0);
    buf->putBitDouble(useModernDefaults ? 1.0 : 0.0);
    buf->putBitDouble(useModernDefaults ? 1.0 : 0.0);

    // -------- 4 CP8 string unknowns (parseDwg:1793-1798) --------------------
    // Gated on `version < AC1021` (2007-).  R2000/R2004 hits this branch.
    if (version < DRW::AC1021) {
        buf->putCP8Text(std::string());
        buf->putCP8Text(std::string());
        buf->putCP8Text(std::string());
        buf->putCP8Text(std::string());
    }

    // -------- Unknown longs (parseDwg:1799-1800) ----------------------------
    // parseDwg comments call these "Unknown long1 (24L)" and "(0L)".  Real
    // R2000 files have 24 and 0 respectively.
    buf->putBitLong(24);
    buf->putBitLong(0);

    // -------- Current-view handle (parseDwg:1804-1807) ----------------------
    // R2000 and earlier only (parseDwg skips this for AC1018+).
    if (version < DRW::AC1018) {
        hBbuf->putHandle(makeHardPtr(0));
    }

    // -------- 9 single-bit vars (parseDwg:1808-1819; R2000-relevant set) ----
    buf->putBit(boolVar(*this, "DIMASO"));
    buf->putBit(boolVar(*this, "DIMSHO"));
    buf->putBit(boolVar(*this, "PLINEGEN"));
    buf->putBit(boolVar(*this, "ORTHOMODE"));
    buf->putBit(boolVar(*this, "REGENMODE"));
    buf->putBit(boolVar(*this, "FILLMODE"));
    buf->putBit(boolVar(*this, "QTEXTMODE"));
    buf->putBit(boolVar(*this, "PSLTSCALE"));
    buf->putBit(boolVar(*this, "LIMCHECK"));
    if (version > DRW::AC1015) {   // R2004+: undocumented bit (parseDwg:1824-1826)
        buf->putBit(0);
    }

    // -------- 11 more single-bit vars (parseDwg:1827-1847) ------------------
    buf->putBit(boolVar(*this, "USRTIMER"));
    buf->putBit(boolVar(*this, "SKPOLY"));
    buf->putBit(boolVar(*this, "ANGDIR"));
    buf->putBit(boolVar(*this, "SPLFRAME"));
    buf->putBit(boolVar(*this, "MIRRTEXT"));
    buf->putBit(boolVar(*this, "WORLDVIEW"));
    buf->putBit(boolVar(*this, "TILEMODE"));
    buf->putBit(boolVar(*this, "PLIMCHECK"));
    buf->putBit(boolVar(*this, "VISRETAIN"));
    buf->putBit(boolVar(*this, "DISPSILH"));
    buf->putBit(boolVar(*this, "PELLIPSE"));

    // -------- PROXIGRAPHICS through PDMODE (parseDwg:1845-1861) -------------
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "PROXIGRAPHICS", 1)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "TREEDEPTH", 3020)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "LUNITS", 2)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "LUPREC", 4)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "AUNITS", 0)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "AUPREC", 0)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "ATTMODE", 1)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "PDMODE", 0)));
    if (version > DRW::AC1015) {  // R2004+: 3 unknown BLs (parseDwg:1868-1872)
        buf->putBitLong(0);
        buf->putBitLong(0);
        buf->putBitLong(0);
    }

    // -------- USERI1..5 + spline/surface family (parseDwg:1873-1888) --------
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "USERI1")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "USERI2")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "USERI3")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "USERI4")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "USERI5")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "SPLINESEGS", 8)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "SURFU", 6)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "SURFV", 6)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "SURFTYPE", 6)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "SURFTAB1", 6)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "SURFTAB2", 6)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "SPLINETYPE", 6)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "SHADEDGE", 3)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "SHADEDIF", 70)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "UNITMODE")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "MAXACTVP", 64)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "ISOLINES", 4)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "CMLJUST")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "TEXTQLTY", 50)));

    // -------- LTSCALE through CELTSCALE (parseDwg:1889-1909) ----------------
    buf->putBitDouble(dblVar(*this, "LTSCALE", 1.0));
    buf->putBitDouble(dblVar(*this, "TEXTSIZE", 2.5));
    buf->putBitDouble(dblVar(*this, "TRACEWID", 1.0));
    buf->putBitDouble(dblVar(*this, "SKETCHINC", 1.0));
    buf->putBitDouble(dblVar(*this, "FILLETRAD", 0.0));
    buf->putBitDouble(dblVar(*this, "THICKNESS", 0.0));
    buf->putBitDouble(dblVar(*this, "ANGBASE", 0.0));
    buf->putBitDouble(dblVar(*this, "PDSIZE", 0.0));
    buf->putBitDouble(dblVar(*this, "PLINEWID", 0.0));
    buf->putBitDouble(dblVar(*this, "USERR1", 0.0));
    buf->putBitDouble(dblVar(*this, "USERR2", 0.0));
    buf->putBitDouble(dblVar(*this, "USERR3", 0.0));
    buf->putBitDouble(dblVar(*this, "USERR4", 0.0));
    buf->putBitDouble(dblVar(*this, "USERR5", 0.0));
    buf->putBitDouble(dblVar(*this, "CHAMFERA", 0.0));
    buf->putBitDouble(dblVar(*this, "CHAMFERB", 0.0));
    buf->putBitDouble(dblVar(*this, "CHAMFERC", 0.0));
    buf->putBitDouble(dblVar(*this, "CHAMFERD", 0.0));
    buf->putBitDouble(dblVar(*this, "FACETRES", 0.5));
    buf->putBitDouble(dblVar(*this, "CMLSCALE", 1.0));
    buf->putBitDouble(dblVar(*this, "CELTSCALE", 1.0));

    // -------- MENU string (gated version < AC1021) --------------------------
    if (version < DRW::AC1021) {
        buf->putCP8Text(strVar(*this, "MENU"));
    }

    // -------- TDCREATE / TDUPDATE / TDINDWG / TDUSRTIMER (4 pairs of BLs) ---
    buf->putBitLong(encodedTimes[0].day);
    buf->putBitLong(encodedTimes[0].milliseconds);
    buf->putBitLong(encodedTimes[1].day);
    buf->putBitLong(encodedTimes[1].milliseconds);
    if (version > DRW::AC1015) {  // R2004+: 3 unknown BLs (parseDwg:1931-1935)
        buf->putBitLong(0);
        buf->putBitLong(0);
        buf->putBitLong(0);
    }
    buf->putBitLong(encodedTimes[2].day);
    buf->putBitLong(encodedTimes[2].milliseconds);
    buf->putBitLong(encodedTimes[3].day);
    buf->putBitLong(encodedTimes[3].milliseconds);

    // -------- CECOLOR + first handle block (parseDwg:1947-1963) -------------
    if (!putHeaderCmColor("CECOLOR", 256))
        return false;
    // HANDSEED — emitted into the DATA stream (`buf`), not hBbuf.
    // Stored in DRW_Header::handSeed (set by parseDwg on read; settable
    // by the writer caller from the HandleAllocator's high-water mark
    // for fresh documents).  A zero value emits as a null handle —
    // libdxfrw round-trip tolerates it, but AutoCAD will refresh
    // HANDSEED to `max(handle)+1` on first save and mark the file
    // modified.  See Risk 4j.
    // Keep a fixed-width payload so the writer can patch HANDSEED after every
    // object has received a handle, without shifting later section offsets.
    const std::uint64_t encodedBits = buf->bitCount();
    if (encodedBits < encodeStartBit
        || encodedBits - encodeStartBit
               > (std::numeric_limits<std::uint32_t>::max)() - 8u)
        return false;
    m_dwgHandseedBitOffset = static_cast<std::uint32_t>(
        encodedBits - encodeStartBit + 8u);
    buf->putFixedHandle(4, static_cast<std::uint8_t>(sizeof(handSeed)), handSeed);
    // The following 5 handles emit to the HANDLE stream.  For R2000 the
    // handle stream is inline (buf == hBbuf in our usage).
    const auto putCurrentReference = [&](std::size_t index) {
        if (currentReferenceBits == nullptr) {
            hBbuf->putHandle(makeHardPtr(0));
            return;
        }
        (*currentReferenceBits)[index] = hBbuf->bitCount() + 8u;
        hBbuf->putFixedHandle(DRW::DwgHardPointer, 4u, 0u);
    };
    // Preserve the established compact null when no value was supplied.
    // A supplied value reserves a patchable slot, even if it later fails
    // validation, so the caller can correct it and retry.
    const auto putOptionalReference = [&](std::size_t index, const char* name) {
        const bool supplied = std::any_of(vars.begin(), vars.end(), [name](const auto& item) {
            const auto& key = item.first;
            const std::size_t start = !key.empty() && key.front() == '$' ? 1u : 0u;
            return key.size() - start == std::strlen(name)
                && std::equal(key.begin() + start, key.end(), name, [](char a, char b) {
                    return std::toupper(static_cast<unsigned char>(a)) == b;
                });
        });
        if (currentReferenceBits != nullptr && supplied)
            putCurrentReference(index);
        else
            hBbuf->putHandle(makeHardPtr(0));
    };
    putCurrentReference(0);           // CLAYER
    putCurrentReference(1);           // TEXTSTYLE
    putCurrentReference(2);           // CELTYPE
    if (version > DRW::AC1018) {       // 2007+: CMATERIAL (parseDwg:1960-1963)
        hBbuf->putHandle(makeHardPtr(currentMaterialHandle));
    }
    putCurrentReference(3);           // DIMSTYLE
    putOptionalReference(18, "CMLSTYLE");

    // -------- Paper-space view block (parseDwg:1965-1989) -------------------
    buf->putBitDouble(dblVar(*this, "PSVPSCALE", 1.0));
    buf->put3BitDouble(coordVar(*this, "PINSBASE"));
    buf->put3BitDouble(coordVar(*this, "PEXTMIN"));
    buf->put3BitDouble(coordVar(*this, "PEXTMAX"));
    buf->put2RawDouble(coordVar(*this, "PLIMMIN"));
    buf->put2RawDouble(coordVar(*this, "PLIMMAX"));
    buf->putBitDouble(dblVar(*this, "PELEVATION"));
    buf->put3BitDouble(coordVar(*this, "PUCSORG"));
    buf->put3BitDouble(coordVar(*this, "PUCSXDIR"));
    buf->put3BitDouble(coordVar(*this, "PUCSYDIR"));
    putOptionalReference(12, "PUCSNAME");
    putOptionalReference(13, "PUCSORTHOREF");
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "PUCSORTHOVIEW")));
    putOptionalReference(14, "PUCSBASE");
    buf->put3BitDouble(coordVar(*this, "PUCSORGTOP"));
    buf->put3BitDouble(coordVar(*this, "PUCSORGBOTTOM"));
    buf->put3BitDouble(coordVar(*this, "PUCSORGLEFT"));
    buf->put3BitDouble(coordVar(*this, "PUCSORGRIGHT"));
    buf->put3BitDouble(coordVar(*this, "PUCSORGFRONT"));
    buf->put3BitDouble(coordVar(*this, "PUCSORGBACK"));

    // -------- Model-space view block (parseDwg:1991-2018) -------------------
    buf->put3BitDouble(coordVar(*this, "INSBASE"));
    buf->put3BitDouble(coordVar(*this, "EXTMIN"));
    buf->put3BitDouble(coordVar(*this, "EXTMAX"));
    buf->put2RawDouble(coordVar(*this, "LIMMIN"));
    buf->put2RawDouble(coordVar(*this, "LIMMAX"));
    buf->putBitDouble(dblVar(*this, "ELEVATION"));
    buf->put3BitDouble(coordVar(*this, "UCSORG"));
    buf->put3BitDouble(coordVar(*this, "UCSXDIR"));
    buf->put3BitDouble(coordVar(*this, "UCSYDIR"));
    putOptionalReference(15, "UCSNAME");
    putOptionalReference(16, "UCSORTHOREF");
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "UCSORTHOVIEW")));
    putOptionalReference(17, "UCSBASE");
    buf->put3BitDouble(coordVar(*this, "UCSORGTOP"));
    buf->put3BitDouble(coordVar(*this, "UCSORGBOTTOM"));
    buf->put3BitDouble(coordVar(*this, "UCSORGLEFT"));
    buf->put3BitDouble(coordVar(*this, "UCSORGRIGHT"));
    buf->put3BitDouble(coordVar(*this, "UCSORGFRONT"));
    buf->put3BitDouble(coordVar(*this, "UCSORGBACK"));
    if (version < DRW::AC1021) {  // gated: DIMPOST/DIMAPOST as CP8 strings (parseDwg:2019-2022)
        buf->putCP8Text(strVar(*this, "DIMPOST"));
        buf->putCP8Text(strVar(*this, "DIMAPOST"));
    }

    // -------- DIM* values for R2000 (parseDwg:2053-2129; R14 branch dropped)
    buf->putBitDouble(dblVar(*this, "DIMSCALE", 1.0));
    buf->putBitDouble(dblVar(*this, "DIMASZ", 0.18));
    buf->putBitDouble(dblVar(*this, "DIMEXO", 0.0625));
    buf->putBitDouble(dblVar(*this, "DIMDLI", 0.38));
    buf->putBitDouble(dblVar(*this, "DIMEXE", 0.18));
    buf->putBitDouble(dblVar(*this, "DIMRND", 0.0));
    buf->putBitDouble(dblVar(*this, "DIMDLE", 0.0));
    buf->putBitDouble(dblVar(*this, "DIMTP", 0.0));
    buf->putBitDouble(dblVar(*this, "DIMTM", 0.0));
    if (version > DRW::AC1018) {  // 2007+: DIMFXL, DIMJOGANG, DIMTFILL, DIMTFILLCLR (parseDwg:2066-2070)
        buf->putBitDouble(dblVar(*this, "DIMFXL", 1.0));
        buf->putBitDouble(dblVar(*this, "DIMJOGANG", 0.0));
        buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMTFILL")));
        if (!putHeaderCmColor("DIMTFILLCLR", 0))
            return false;
    }
    // R2000+: 6 bits then 3 BS
    buf->putBit(boolVar(*this, "DIMTOL"));
    buf->putBit(boolVar(*this, "DIMLIM"));
    buf->putBit(boolVar(*this, "DIMTIH"));
    buf->putBit(boolVar(*this, "DIMTOH"));
    buf->putBit(boolVar(*this, "DIMSE1"));
    buf->putBit(boolVar(*this, "DIMSE2"));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMTAD")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMZIN")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMAZIN")));
    if (version > DRW::AC1018) {  // 2007+: DIMARCSYM (parseDwg:2083-2085)
        buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMARCSYM")));
    }
    buf->putBitDouble(dblVar(*this, "DIMTXT", 0.18));
    buf->putBitDouble(dblVar(*this, "DIMCEN", 0.09));
    buf->putBitDouble(dblVar(*this, "DIMTSZ", 0.0));
    buf->putBitDouble(dblVar(*this, "DIMALTF", 25.4));
    buf->putBitDouble(dblVar(*this, "DIMLFAC", 1.0));
    buf->putBitDouble(dblVar(*this, "DIMTVP", 0.0));
    buf->putBitDouble(dblVar(*this, "DIMTFAC", 1.0));
    buf->putBitDouble(dblVar(*this, "DIMGAP", 0.09));
    // R2000+: DIMALTRND + 5 more DIM bits
    buf->putBitDouble(dblVar(*this, "DIMALTRND", 0.0));
    buf->putBit(boolVar(*this, "DIMALT"));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMALTD", 2)));
    buf->putBit(boolVar(*this, "DIMTOFL"));
    buf->putBit(boolVar(*this, "DIMSAH"));
    buf->putBit(boolVar(*this, "DIMTIX"));
    buf->putBit(boolVar(*this, "DIMSOXD"));
    // 3 CMC colors
    if (!putHeaderCmColor("DIMCLRD", 0)
        || !putHeaderCmColor("DIMCLRE", 0)
        || !putHeaderCmColor("DIMCLRT", 0))
        return false;
    // R2000+ DIM BS family
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMADEC")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMDEC", 4)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMTDEC", 4)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMALTU", 2)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMALTTD", 2)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMAUNIT")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMFRAC")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMLUNIT", 2)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMDSEP", '.')));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMTMOVE")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMJUST")));
    buf->putBit(boolVar(*this, "DIMSD1"));
    buf->putBit(boolVar(*this, "DIMSD2"));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMTOLJ", 1)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMTZIN")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMALTZ")));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMALTTZ")));
    buf->putBit(boolVar(*this, "DIMUPT"));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMATFIT", 3)));
    if (version > DRW::AC1018) {  // 2007+: DIMFXLON (parseDwg:2134-2136)
        buf->putBit(boolVar(*this, "DIMFXLON"));
    }
    if (version > DRW::AC1021) {  // 2010+: DIMTXTDIRECTION, DIMALTMZF, DIMMZF (parseDwg:2137-2141)
        buf->putBit(boolVar(*this, "DIMTXTDIRECTION"));
        buf->putBitDouble(dblVar(*this, "DIMALTMZF", 1.0));
        buf->putBitDouble(dblVar(*this, "DIMMZF", 1.0));
    }

    // -------- DIM handles (R2000+: 5 handles) (parseDwg:2139-2148) ----------
    putOptionalReference(4, "DIMTXSTY");
    putOptionalReference(5, "DIMLDRBLK");
    putOptionalReference(6, "DIMBLK");
    putOptionalReference(7, "DIMBLK1");
    putOptionalReference(8, "DIMBLK2");
    if (version > DRW::AC1018) {  // 2007+: DIMLTYPE, DIMLTEX1, DIMLTEX2 (parseDwg:2154-2160)
        putOptionalReference(9, "DIMLTYPE");
        putOptionalReference(10, "DIMLTEX1");
        putOptionalReference(11, "DIMLTEX2");
    }

    // -------- DIMLWD, DIMLWE (R2000+: 2 BS) (parseDwg:2159-2160) ------------
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMLWD", -2)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "DIMLWE", -2)));

    // -------- Control-handle block (parseDwg:2162-2199, 12 or 13 handles) ---------
    // vpEntHeaderCtrl is R2000 and earlier only (parseDwg skips it for AC1018+).
    hBbuf->putHandle(makeHardOwner(blockCtrl));           // BLOCK_CONTROL  (0x01)
    hBbuf->putHandle(makeHardOwner(layerCtrl));           // LAYER_CONTROL  (0x02)
    hBbuf->putHandle(makeHardOwner(styleCtrl));           // STYLE_CONTROL  (0x03)
    hBbuf->putHandle(makeHardOwner(linetypeCtrl));        // LTYPE_CONTROL  (0x05)
    hBbuf->putHandle(makeHardOwner(viewCtrl));            // VIEW_CONTROL   (0x06)
    hBbuf->putHandle(makeHardOwner(ucsCtrl));             // UCS_CONTROL    (0x07)
    hBbuf->putHandle(makeHardOwner(vportCtrl));           // VPORT_CONTROL  (0x08)
    hBbuf->putHandle(makeHardOwner(appidCtrl));           // APPID_CONTROL  (0x09)
    hBbuf->putHandle(makeHardOwner(dimstyleCtrl));        // DIMSTYLE_CONTROL (0x0A)
    if (version < DRW::AC1018) {                        // R2000 and earlier only
        hBbuf->putHandle(makeHardOwner(vpEntHeaderCtrl)); // VPORT_ENTITY_HEADER_CONTROL (0x0B)
    }
    hBbuf->putHandle(makeHardPtr(groupDictionaryHandle)); // DICT ACAD_GROUP
    hBbuf->putHandle(makeHardPtr(0));                   // DICT ACAD_MLINESTYLE
    hBbuf->putHandle(makeHardOwner(namedObjectDictionaryHandle)); // DICT NAMED OBJS

    // -------- Post-control TSTACKALIGN/TSTACKSIZE + 3 NOD-related dict handles
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "TSTACKALIGN", 1)));
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "TSTACKSIZE", 70)));
    if (version < DRW::AC1021) {  // gated (parseDwg:2208-2211)
        buf->putCP8Text(strVar(*this, "HYPERLINKBASE"));
        buf->putCP8Text(strVar(*this, "STYLESHEET"));
    }
    hBbuf->putHandle(makeHardPtr(0));    // DICT LAYOUTS
    hBbuf->putHandle(makeHardPtr(plotSettingsDictionaryHandle));
                                                     // DICT PLOTSETTINGS
    hBbuf->putHandle(makeHardPtr(plotStyleDictionaryHandle)); // DICT PLOTSTYLES
    if (version > DRW::AC1015) {         // R2004+: 2 extra dict handles (parseDwg:2219-2223)
        hBbuf->putHandle(makeHardPtr(materialDictionaryHandle)); // DICT MATERIALS
        hBbuf->putHandle(makeHardPtr(0)); // DICT COLORS
    }
    if (version > DRW::AC1018) {         // 2007+: DICT VISUALSTYLE (parseDwg:2225-2228)
        hBbuf->putHandle(makeHardPtr(0)); // DICT VISUALSTYLE
    }
    if (version > DRW::AC1024) {         // 2013+: unknown handle (parseDwg:2229-2232)
        hBbuf->putHandle(makeHardPtr(0));
    }

    // -------- Flags (BL) + INSUNITS (BS) + CEPSNTYPE (BS) -------------------
    std::int32_t signedHeaderFlags = 0;
    static_assert(sizeof(signedHeaderFlags) == sizeof(encodedHeaderFlags),
                  "DWG header flags require a 32-bit BL payload");
    std::memcpy(&signedHeaderFlags, &encodedHeaderFlags,
                sizeof(signedHeaderFlags));
    buf->putBitLong(signedHeaderFlags);
    buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "INSUNITS")));
    std::uint16_t cepsntype = static_cast<std::uint16_t>(intVar(*this, "CEPSNTYPE"));
    buf->putBitShort(cepsntype);
    if (cepsntype == 3) {
        hBbuf->putHandle(makeHardPtr(0));  // CPSNID
    }
    if (version < DRW::AC1021) {  // gated (parseDwg:2242-2245)
        buf->putCP8Text(strVar(*this, "FINGERPRINTGUID"));
        buf->putCP8Text(strVar(*this, "VERSIONGUID"));
    }

    // -------- R2004+ RC/BS vars (parseDwg:2247-2261, version > AC1015) -------
    if (version > DRW::AC1015) {
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "SORTENTS")));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "INDEXCTL")));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "HIDETEXT")));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "XCLIPFRAME")));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "DIMASSOC")));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "HALOGAP")));
        buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "OBSCUREDCOLOR")));
        buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "INTERSECTIONCOLOR")));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "OBSCUREDLTYPE")));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "INTERSECTIONDISPLAY")));
        if (version < DRW::AC1021) {  // R2004 only (not R2007+)
            buf->putCP8Text(strVar(*this, "PROJECTNAME"));
        }
    }

    // -------- 5 reserved-block handles (parseDwg:2262-2271) -----------------
    // PAPER_SPACE, MODEL_SPACE block headers + BYLAYER, BYBLOCK, CONTINUOUS
    // linetype records.  Reserved handles 0x18, 0x17, 0x10, 0x0F, 0x11.
    hBbuf->putHandle(makeHardPtr(0x18));  // BLOCK PAPER_SPACE
    hBbuf->putHandle(makeHardPtr(0x17));  // BLOCK MODEL_SPACE
    hBbuf->putHandle(makeHardPtr(0x10));  // LTYPE BYLAYER
    hBbuf->putHandle(makeHardPtr(0x0F));  // LTYPE BYBLOCK
    hBbuf->putHandle(makeHardPtr(0x11));  // LTYPE CONTINUOUS

    // -------- R2007+ extra vars (parseDwg:2272-2310, version > AC1018) -------
    if (version > DRW::AC1018) {
        buf->putBit(boolVar(*this, "CAMERADISPLAY"));
        buf->putBitLong(0);              // unknown BL 1
        buf->putBitLong(0);              // unknown BL 2
        buf->putBitDouble(0.0);          // unknown BD
        buf->putBitDouble(dblVar(*this, "STEPSPERSEC", 2.0));
        buf->putBitDouble(dblVar(*this, "STEPSIZE", 6.0));
        buf->putBitDouble(dblVar(*this, "3DDWFPREC", 2.0));
        buf->putBitDouble(dblVar(*this, "LENSLENGTH", 50.0));
        buf->putBitDouble(dblVar(*this, "CAMERAHEIGHT", 0.0));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "SOLIDHIST", 1)));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "SHOWHIST", 1)));
        buf->putBitDouble(dblVar(*this, "PSOLWIDTH", 5.0));
        buf->putBitDouble(dblVar(*this, "PSOLHEIGHT", 80.0));
        buf->putBitDouble(dblVar(*this, "LOFTANG1", 1.5707963));  // pi/2
        buf->putBitDouble(dblVar(*this, "LOFTANG2", 1.5707963));
        buf->putBitDouble(dblVar(*this, "LOFTMAG1", 0.0));
        buf->putBitDouble(dblVar(*this, "LOFTMAG2", 0.0));
        buf->putBitShort(static_cast<std::uint16_t>(intVar(*this, "LOFTPARAM", 7)));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "LOFTNORMALS", 1)));
        buf->putBitDouble(dblVar(*this, "LATITUDE", 37.7950));
        buf->putBitDouble(dblVar(*this, "LONGITUDE", -122.394));
        buf->putBitDouble(dblVar(*this, "NORTHDIRECTION", 0.0));
        buf->putBitLong(static_cast<std::int32_t>(intVar(*this, "TIMEZONE", -8000)));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "LIGHTGLYPHDISPLAY", 1)));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "TILEMODELIGHTSYNCH", 1)));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "DWFFRAME")));
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "DGNFRAME")));
        buf->putBit(0);                  // unknown B
        if (!putHeaderCmColor("INTERFERECOLOR", 1))
            return false;
        hBbuf->putHandle(makeHardPtr(0));  // INTERFEREOBJECT VS
        hBbuf->putHandle(makeHardPtr(0));  // INTERFEREVPVS
        hBbuf->putHandle(makeHardPtr(0));  // DRAGVS
        buf->putRawChar8(static_cast<std::uint8_t>(intVar(*this, "CSHADOW")));
        buf->putBitDouble(0.0);          // unknown BD
    }

    // -------- R14+ trailing 4 BS unknowns (parseDwg:2307-2312) --------------
    buf->putBitShort(0);
    buf->putBitShort(0);
    buf->putBitShort(0);
    buf->putBitShort(0);

    // -------- R2007+ string stream (inverse of parseDwg:2329-2372) ----------
    // For R2007+ every header TV/TU string lives in a separate string stream,
    // read consecutively in field-schema order. Collect them here in that
    // exact order; dwgWriter assembles the [data][strings][footer] layout and
    // back-patches bitSize so the reader's backward scan finds them. Pre-2007
    // versions emit these inline above (gated version < AC1021).
    if (version > DRW::AC1018 && strBuf != nullptr) {
        strBuf->putUCSText(std::string());   // unknown text 1
        strBuf->putUCSText(std::string());   // unknown text 2
        strBuf->putUCSText(std::string());   // unknown text 3
        strBuf->putUCSText(std::string());   // unknown text 4
        strBuf->putUCSText(strVar(*this, "MENU"));
        strBuf->putUCSText(strVar(*this, "DIMPOST"));
        strBuf->putUCSText(strVar(*this, "DIMAPOST"));
        if (version > DRW::AC1021) {          // 2010+
            strBuf->putUCSText(strVar(*this, "DIMALTMZS"));
            strBuf->putUCSText(strVar(*this, "DIMMZS"));
        }
        strBuf->putUCSText(strVar(*this, "HYPERLINKBASE"));
        strBuf->putUCSText(strVar(*this, "STYLESHEET"));
        strBuf->putUCSText(strVar(*this, "FINGERPRINTGUID"));
        strBuf->putUCSText(strVar(*this, "VERSIONGUID"));
        strBuf->putUCSText(strVar(*this, "PROJECTNAME"));
    }

    return true;
}

int DRW_Header::measurement(const int unit) {
    switch (unit) {
        case Units::Inch:
        case Units::Foot:
        case Units::Mile:
        case Units::Microinch:
        case Units::Mil:
        case Units::Yard:
        case Units::USSurveyFoot:
        case Units::USSurveyInch:
        case Units::USSurveyYard:
        case Units::USSurveyMile:
            return Units::English;

        default:
            break;
    }

    return Units::Metric;
}
