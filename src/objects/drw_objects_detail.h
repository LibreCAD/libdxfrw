/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2022 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#ifndef DRW_OBJECTS_DETAIL_H
#define DRW_OBJECTS_DETAIL_H

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <new>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <vector>
#include "drw_objects.h"
#include "drw_entities.h"
#include "intern/drw_dimvar_migration.h"
#include "intern/dxfreader.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfwriter.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dwg_default_material.h"
#include "intern/dx_raster_dwg_wire.h"
#include "intern/dwgsortentsdiagnostic.h"
#include "intern/drw_textcodec.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwgutil.h"
#include "intern/dwgreader.h"
#include "intern/dwgsafety.h"
#include "intern/dwgvaluekind.h"
#include "intern/dxfmleadercolor.h"

namespace drw_detail {

struct DictionaryWireLayout {
    bool hasCloning;
    bool hasHardOwner;
    bool inlineLegacyBody;
};

#if defined(DRW_DWG_MLINESTYLE_SPAN_TRACE)
inline void traceAc1021MLineStyleSpan(std::uint32_t handle, DRW::Version version,
                               const char *stream, const char *field,
                               std::uint64_t startBit,
                               std::uint64_t endBit,
                               int rawCode = -1,
                               std::uint32_t target = 0u) {
    if (version != DRW::AC1021 || handle != 0x18u)
        return;
    std::cerr << "DRW_MLINESTYLE_SPAN handle=24 version=AC1021 stream="
              << stream << " field=" << field << " start=" << startBit
              << " end=" << endBit;
    if (rawCode >= 0)
        std::cerr << " rawCode=" << rawCode << " target=" << target;
    std::cerr << '\n';
}

inline void traceAc1021MLineStyleState(std::uint32_t handle, DRW::Version version,
                                const char *field, std::uint32_t value) {
    if (version != DRW::AC1021 || handle != 0x18u)
        return;
    std::cerr << "DRW_MLINESTYLE_STATE handle=24 version=AC1021 field="
              << field << " value=" << value << '\n';
}
#define DRW_MLINESTYLE_TRACE_BEGIN(name, buffer) \
    const std::uint64_t name = currentObjectDwgBit(buffer)
#define DRW_MLINESTYLE_TRACE_SPAN(...) \
    traceAc1021MLineStyleSpan(__VA_ARGS__)
#define DRW_MLINESTYLE_TRACE_STATE(...) \
    traceAc1021MLineStyleState(__VA_ARGS__)
#elif defined(DRW_DWG_MLINESTYLE_AC1027_SPAN_TRACE)
inline void traceAc1027MLineStyleSpan(std::uint32_t handle, DRW::Version version,
                               const char *stream, const char *field,
                               std::uint64_t startBit,
                               std::uint64_t endBit,
                               int rawCode = -1,
                               std::uint32_t target = 0u) {
    if (version != DRW::AC1027 || handle != 0x18u)
        return;
    std::cerr << "DRW_MLINESTYLE_SPAN handle=24 version=AC1027 stream="
              << stream << " field=" << field << " start=" << startBit
              << " end=" << endBit;
    if (rawCode >= 0)
        std::cerr << " rawCode=" << rawCode << " target=" << target;
    std::cerr << '\n';
}

inline void traceAc1027MLineStyleState(std::uint32_t handle, DRW::Version version,
                                const char *field, std::uint32_t value) {
    if (version != DRW::AC1027 || handle != 0x18u)
        return;
    std::cerr << "DRW_MLINESTYLE_STATE handle=24 version=AC1027 field="
              << field << " value=" << value << '\n';
}
#define DRW_MLINESTYLE_TRACE_BEGIN(name, buffer) \
    const std::uint64_t name = currentObjectDwgBit(buffer)
#define DRW_MLINESTYLE_TRACE_SPAN(...) \
    traceAc1027MLineStyleSpan(__VA_ARGS__)
#define DRW_MLINESTYLE_TRACE_STATE(...) \
    traceAc1027MLineStyleState(__VA_ARGS__)
#else
#define DRW_MLINESTYLE_TRACE_BEGIN(name, buffer) ((void)0)
#define DRW_MLINESTYLE_TRACE_SPAN(...) ((void)0)
#define DRW_MLINESTYLE_TRACE_STATE(...) ((void)0)
#endif

inline constexpr std::uint32_t kMaxCadValueBytes = 16 * 1024 * 1024;

inline constexpr std::int32_t kMaxAssocItems = 100000;

inline constexpr std::int32_t kMaxAssocConstraintClassNameUnits = 256;

inline constexpr std::int32_t kMaxAssocValueParams = 10000;

// The seven alignment bits are included in the encoded string-data length.
// The footer locator therefore contains only RS + the presence bit (17 bits),
// or the extended high RS + low RS + presence bit (33 bits).
inline constexpr std::uint64_t kR2007StringFooterBits = 17;

inline constexpr std::uint64_t kR2007ExtendedStringFooterBits = 33;

inline constexpr std::uint64_t kR2007AbsentStringFooterBits = 24;

using drwDwgValue::Kind;

using drwDwgValue::resbufValueKind;

using drwDwgValue::associativeActionValueKind;

template <typename Enum>
static inline std::underlying_type_t<Enum> rawEnumValue(const Enum& value) noexcept {
    using Underlying = std::underlying_type_t<Enum>;
    static_assert(sizeof(Underlying) == sizeof(Enum));
    Underlying result{};
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

bool readDxfIntInRange(const std::unique_ptr<dxfReader>& reader,
                       int minimum, int maximum, int& value);

UTF8STRING colorBookEntryName(const UTF8STRING& bookName,
                              const UTF8STRING& colorName,
                              bool hasBookName);

template <typename Text>
static inline bool equalsAsciiCaseInsensitive(const Text& left, const char* right) {
    std::size_t i = 0;
    for (; i < left.size() && right[i] != '\0'; ++i) {
        char leftChar = left[i];
        char rightChar = right[i];
        if (leftChar >= 'a' && leftChar <= 'z')
            leftChar = static_cast<char>(leftChar - 'a' + 'A');
        if (rightChar >= 'a' && rightChar <= 'z')
            rightChar = static_cast<char>(rightChar - 'a' + 'A');
        if (leftChar != rightChar)
            return false;
    }
    return i == left.size() && right[i] == '\0';
}

template <typename Text>
static inline bool isPlainAssociativeGeometricalConstraint(const Text& className) {
    static constexpr std::array<const char*, 17> names = {
        "ACCENTERPOINTCONSTRAINT",
        "ACCOLINEARCONSTRAINT",
        "ACCONCENTRICCONSTRAINT",
        "ACEQUALCURVATURECONSTRAINT",
        "ACEQUALDISTANCECONSTRAINT",
        "ACEQUALHELPPARAMETERCONSTRAINT",
        "ACEQUALLENGTHCONSTRAINT",
        "ACEQUALRADIUSCONSTRAINT",
        "ACPARALLELCONSTRAINT",
        "ACFIXEDCONSTRAINT",
        "ACMIDPOINTCONSTRAINT",
        "ACNORMALCONSTRAINT",
        "ACPERPENDICULARCONSTRAINT",
        "ACPOINTCOINCIDENCECONSTRAINT",
        "ACPOINTCURVECONSTRAINT",
        "ACSYMMETRICCONSTRAINT",
        "ACTANGENTCONSTRAINT"
    };
    return std::any_of(names.begin(), names.end(),
        [&className](const char* name) {
            return equalsAsciiCaseInsensitive(className, name);
        });
}

template <typename Text>
static inline bool isAssociativeConstrainedImplicitPoint(const Text& className) {
    return equalsAsciiCaseInsensitive(className,
                                      "AcConstrainedImplicitPoint");
}

template <typename Text>
static inline bool isAssociativeConstrainedBoundedLine(const Text& className) {
    return equalsAsciiCaseInsensitive(className,
                                      "AcConstrainedBoundedLine");
}

template <typename Text>
static inline bool isAssociativeConstrainedCircle(const Text& className) {
    return equalsAsciiCaseInsensitive(className, "AcConstrainedCircle");
}

template <typename Text>
static inline bool isAssociativeHorizontalConstraint(const Text& className) {
    return equalsAsciiCaseInsensitive(className, "AcHorizontalConstraint");
}

template <typename Text>
static inline bool isAssociativeVerticalConstraint(const Text& className) {
    return equalsAsciiCaseInsensitive(className, "AcVerticalConstraint");
}

template <typename Text>
static inline bool isAssociativeRadiusDiameterConstraint(const Text& className) {
    return equalsAsciiCaseInsensitive(
        className, "AcRadiusDiameterConstraint");
}

template <typename Text>
static inline bool isAssociativeConstrainedDatumLine(const Text& className) {
    return equalsAsciiCaseInsensitive(
        className, "AcConstrainedDatumLine");
}

template <typename Text>
static inline bool isAssociativeConstrainedRigidSet(const Text& className) {
    return equalsAsciiCaseInsensitive(
        className, "AcConstrainedRigidSet");
}

template <typename Text>
static inline bool isAssociativeConstrainedArc(const Text& className) {
    return equalsAsciiCaseInsensitive(className, "AcConstrainedArc");
}

template <typename Text>
static inline bool isAssociativeDistanceConstraint(const Text& className) {
    return equalsAsciiCaseInsensitive(className, "AcDistanceConstraint");
}

bool splitColorBookEntryName(const UTF8STRING& value,
                             UTF8STRING& bookName,
                             UTF8STRING& colorName);

bool validR2007DwgCmcNamesAndFlags(
        const DRW_DwgCmcColorMetadata& metadata) noexcept;

bool validR2007DwgCmcMetadata(
        const DRW_DwgCmcColorMetadata& metadata) noexcept;

bool canonicalDwgCmcColor(std::uint32_t color, std::int32_t rgb24,
                          std::uint8_t& method,
                          std::uint16_t& colorIndex) noexcept;

bool prepareDwgCmcColor(
        const DRW_DwgCmcColorMetadata& metadata, std::uint32_t color,
        std::int32_t rgb24, const UTF8STRING& publicName,
        std::uint8_t& method, std::uint16_t& colorIndex,
        UTF8STRING& colorName, UTF8STRING& bookName,
        std::uint8_t& flags);

bool validAmbientColorDxfProjection(
        const DRW_DwgCmcColorMetadata& metadata, std::uint32_t color,
        std::int32_t rgb24) noexcept;

bool isDefaultAmbientColorProjection(
        const DRW_DwgCmcColorMetadata& metadata, std::uint32_t color,
        std::int32_t rgb24, const UTF8STRING& publicName) noexcept;

bool hasLegacyPlotViewName(DRW::Version version);

bool readDwgPlotSettingsPrefix(DRW_PlotSettings& plot, DRW::Version version,
                               dwgBuffer* body, dwgBuffer* strings,
                               std::uint32_t bodyEnd, std::uint32_t stringEnd);

bool hasGeoDataCivilTail(DRW::Version version) noexcept;

bool validUnsignedBitShort(int value);

bool validDictionaryHardOwner(int value);

bool dwgHandleRoleMatches(const dwgHandle& handle, std::uint8_t role,
                          bool offsetResolvedField) noexcept;

bool dwgHandleHasRole(const dwgHandle& handle, std::uint8_t role,
                      bool offsetResolvedField) noexcept;

bool isLegacyInlineObjectDataVersion(DRW::Version version) noexcept;

DictionaryWireLayout dictionaryWireLayout(DRW::Version version,
                                          bool withDefaultHandle) noexcept;

bool objectBodyFitsSize(std::uint64_t bodyBitOffset,
                        std::uint32_t objectSize);

bool resolveR2007StreamBounds(DRW::Version version, dwgBuffer& stringBuffer,
                              std::uint32_t objSize, std::uint32_t& bodyEnd,
                              std::uint32_t& stringEnd);

bool objectBodyIsEmpty(const dwgBuffer *buf, DRW::Version version,
                       std::uint32_t bodyEnd);

dwgHandle makeRefW(std::uint32_t ref, std::uint8_t code);

// Object writers can preserve the role of a null handle for ODA readers.
struct ObjectReferences {
    bool typedNulls;
    dwgHandle operator()(std::uint32_t ref, std::uint8_t role = DRW::DwgHardPointer) const {
        dwgHandle value = makeRefW(ref, role);
        if (typedNulls && ref == 0u)
            value.code = role;
        return value;
    }
};

// File writers can opt into typed nulls. Standalone codecs retain the
// original null spelling.
bool encodeViewportHeader(const DRW_ViewportEntityHeader& header, DRW::Version version,
                          dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles, bool file);
bool encodeSection(const DRW_Section& section, DRW::Version version, dwgBufferW* body,
                   dwgBufferW* strings, dwgBufferW* handles, bool file);
bool encodePlotSettings(const DRW_PlotSettings& plot, DRW::Version version,
                        dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles);
bool encodeLayout(const DRW_Layout& layout, DRW::Version version, dwgBufferW* body,
                  dwgBufferW* strings, dwgBufferW* handles, bool typedNulls);
bool encodeDictionaryVar(const DRW_DictionaryVar& variable, DRW::Version version,
                         dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles,
                         bool typedNullXdict);
bool encodeSortEntsTable(const DRW_SortEntsTable& order, DRW::Version version,
                         dwgBufferW* body, dwgBufferW* handles, bool typedNullXdict);
bool validRasterSettings(const DRW_RasterVariables& settings) noexcept;
bool encodeRasterVariables(const DRW_RasterVariables& settings, DRW::Version version,
                           dwgBufferW* body, dwgBufferW* handles, bool typedNullXdict);
bool encodeWipeoutVariables(const DRW_WipeoutVariables& settings, DRW::Version version,
                            dwgBufferW* body, dwgBufferW* handles, bool typedNullXdict);
bool encodeField(const DRW_Field& field, DRW::Version version, dwgBufferW* body,
                 dwgBufferW* strings, dwgBufferW* handles, bool typedNullXdict);
bool encodeFieldList(const DRW_FieldList& list, DRW::Version version,
                     dwgBufferW* body, dwgBufferW* handles, bool typedNullXdict);
bool encodeVisualStyle(const DRW_VisualStyle& style, DRW::Version version,
                       dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles,
                       bool typedNullXdict);
bool encodeIdBuffer(const DRW_IDBuffer& ids, DRW::Version version,
                    dwgBufferW* body, dwgBufferW* handles, bool typedNullXdict);
bool encodeLayerIndex(const DRW_LayerIndex& index, DRW::Version version,
                      dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles,
                      bool typedNullXdict);
bool encodeLinkedObject(const DRW_TvDeviceProperties& properties, DRW::Version version,
                        dwgBufferW* body, dwgBufferW* handles, bool file);
bool encodeLinkedObject(const DRW_VxControl& control, DRW::Version version,
                        dwgBufferW* body, dwgBufferW* handles, bool file);
bool encodeVxTableRecord(const DRW_VxTableRecord& record, DRW::Version version,
                         dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles, bool file);
bool encodeLinkedObject(const DRW_MotionPath& object, DRW::Version version,
                        dwgBufferW* body, dwgBufferW* handles, bool file);
bool encodeLinkedObject(const DRW_CurvePath& object, DRW::Version version,
                        dwgBufferW* body, dwgBufferW* handles, bool file);
bool encodeLinkedObject(const DRW_PointPath& object, DRW::Version version,
                        dwgBufferW* body, dwgBufferW* handles, bool file);
bool encodeLinkedObject(const DRW_ObjectPtr& object, DRW::Version version,
                        dwgBufferW* body, dwgBufferW* handles, bool file);
bool encodeLinkedObject(const DRW_PartialViewingIndex& object, DRW::Version version,
                        dwgBufferW* body, dwgBufferW* handles, bool file);
bool encodeBackground(const DRW_Background& bg, DRW::Version version, dwgBufferW* body,
                      dwgBufferW* strings, dwgBufferW* handles, bool file);
bool encodeSunStudy(const DRW_SunStudy& study, DRW::Version version, dwgBufferW* body,
                    dwgBufferW* strings, dwgBufferW* handles, bool typedNulls);
bool encodePointCloudDef(const DRW_PointCloudDef& item, DRW::Version version,
                         dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles,
                         bool typedNullXdict);
bool encodeNavisworksModelDef(const DRW_NavisworksModelDef& item, DRW::Version version,
                              dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles,
                              bool typedNullXdict);
bool encodePointCloudColorMap(const DRW_PointCloudColorMap& item, DRW::Version version,
                              dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles,
                              bool typedNullXdict);
bool encodeUnderlayDefinition(const DRW_UnderlayDefinition& definition, DRW::Version version,
                              dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles,
                              bool typedNullXdict);
bool encodeGeoData(const DRW_GeoData& geo, DRW::Version version, dwgBufferW* body,
                   dwgBufferW* strings, dwgBufferW* handles, bool framed);
bool encodeSpatialFilter(const DRW_SpatialFilter& filter, DRW::Version version,
                         dwgBufferW* body, dwgBufferW* handles, bool typedNullXdict);
bool encodeSpatialIndex(const DRW_SpatialIndex& index, DRW::Version version,
                        dwgBufferW* body, dwgBufferW* handles, bool framed,
                        const std::vector<std::uint8_t>* raw, std::uint32_t bits,
                        DRW::Version source);
bool encodeLightList(const DRW_LightList& list, DRW::Version version,
                     dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles,
                     bool typedNullXdict);
bool encodeMaterial(const DRW_Material& material, DRW::Version version,
                    dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles,
                    bool legacyFrame);
bool encodeTableStyle(const DRW_TableStyle& table, DRW::Version version,
                      dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles,
                      bool typedNullXdict);
bool encodeCellStyleMap(const DRW_CellStyleMap& map, DRW::Version version, dwgBufferW* body,
                        dwgBufferW* strings, dwgBufferW* handles, bool typedNulls);
bool encodeDbColor(const DRW_DbColor& color, DRW::Version version, dwgBufferW* body,
                   dwgBufferW* strings, dwgBufferW* handles, bool typedNullXdict);
bool encodeRenderSettings(const DRW_RenderSettings& settings, DRW::Version version,
                          dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles,
                          bool typedNullXdict);
bool encodeGroup(const DRW_Group& group, DRW::Version version, dwgBufferW* body,
                 dwgBufferW* strings, dwgBufferW* handles, bool typedNulls);
bool encodeMLeaderStyle(const DRW_MLeaderStyle& style, DRW::Version version,
                        dwgBufferW* body, dwgBufferW* strings, dwgBufferW* handles, bool typedNulls);
bool encodeMLineStyle(const DRW_MLineStyle& style, DRW::Version version, dwgBufferW* body,
                      dwgBufferW* strings, dwgBufferW* handles, bool typedNulls);
bool encodeXRecord(const DRW_XRecord& record, DRW::Version version,
                   dwgBufferW* body, dwgBufferW* handles, bool typedNullXdict);

void putCommonObjectHandlePrefix(dwgBufferW* hb, std::uint32_t ownerRef,
                                 std::int32_t numReactors, std::uint8_t xDictFlag,
                                 const std::vector<std::uint32_t>* reactors = nullptr,
                                 std::uint32_t xDictRef = 0,
                                 std::uint8_t ownerRole = DRW::DwgSoftPointer,
                                 bool typedNullOwner = false,
                                 bool typedNullXdict = false);


void seekObjectHandleStream(DRW::Version version, dwgBuffer *buf,
                            std::uint32_t objSize,
                            bool includeLegacyObjectSize = false);

bool objectHandleStreamEndBit(const dwgBuffer& buffer, DRW::Version version,
                              std::uint32_t objectSize,
                              std::uint32_t handleBits,
                              std::uint64_t& endBit);

bool objectCurrentBit(const dwgBuffer& buffer, std::uint64_t& value);

bool readBoundedObjectHandle(dwgBuffer& buffer, std::uint32_t baseHandle,
                             bool offset, dwgHandle& value,
                             std::uint64_t endBit =
                                 std::numeric_limits<std::uint64_t>::max());

bool readBoundedObjectId(dwgBuffer& buffer, std::uint64_t endBit,
                         std::uint32_t baseHandle, dwgHandle& raw,
                         dwgHandle& resolved);

bool readBoundedObjectHandleList(
    dwgBuffer& buffer, std::uint32_t baseHandle, std::int32_t count,
    bool offset, std::vector<std::uint32_t>* values,
    std::uint64_t endBit = std::numeric_limits<std::uint64_t>::max());

bool readObjectCommonHandles(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t baseHandle,
                             std::int32_t numReactors, std::uint8_t xDictFlag,
                             std::uint32_t *parentHandle = nullptr,
                             std::vector<std::uint32_t> *reactorHandles = nullptr,
                             std::uint32_t *xDictHandle = nullptr,
                             std::uint64_t handleEndBit =
                                 std::numeric_limits<std::uint64_t>::max(),
                             bool validateLegacyDictionaryGroupRoles = false,
                             bool imageDefParentHardOwner = false,
                             bool allowDimstyleNullSoftPointerXdict = false,
                             bool requireRepresentableHandles = false);

bool readEmptyTableEntryHandleTail(
    DRW::Version version, dwgBuffer *source, std::uint32_t objectSize,
    std::uint32_t handleStreamBitSize, std::uint32_t baseHandle,
    std::int32_t numReactors, std::uint8_t xDictFlag,
    std::uint32_t& parentHandle, std::vector<std::uint32_t>& reactorHandles,
    std::uint32_t& xDictHandle, dwgHandle *xrefBlockHandle = nullptr);

std::uint64_t currentObjectDwgBit(const dwgBuffer *buf);

bool hasOnlyByteAlignmentRemaining(const dwgBuffer *buf);

bool objectBodyDataEnd(DRW::Version version, const dwgBuffer *stringBuf,
                       std::uint32_t objSize, std::uint32_t& bodyEnd);

bool vxObjectBodyDataEnd(DRW::Version version, const dwgBuffer *stringBuf,
                         std::uint32_t objSize, std::uint32_t& bodyEnd);

bool hasOpaqueVxBodyTail(std::uint64_t startBit, std::uint32_t endBit);

bool dictionaryBitRangeAvailable(const dwgBuffer *buf, DRW::Version version,
                                 std::uint32_t objSize,
                                 std::uint64_t bitCount);

bool readBitLongWithinBody(dwgBuffer *buf, DRW::Version version,
                           std::uint32_t objSize, std::int32_t& value);

bool readBitShortWithinBody(dwgBuffer *buf, DRW::Version version,
                            std::uint32_t objSize, std::int32_t& value);

bool readSBitShortWithinBody(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t objSize, std::int32_t& value);

bool readBitWithinBody(dwgBuffer *buf, DRW::Version version,
                       std::uint32_t objSize, bool& value);

bool readRawCharWithinBody(dwgBuffer *buf, DRW::Version version,
                           std::uint32_t objSize, std::uint8_t& value);

bool readRawLong32WithinBody(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t objSize, std::uint32_t& value);

bool readBitDoubleWithinBody(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t objSize, double& value);

bool read3BitDoubleWithinBody(dwgBuffer *buf, DRW::Version version,
                              std::uint32_t objSize, DRW_Coord& value);

bool readRawDoubleWithinBody(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t objSize, double& value);

bool readRawLong64WithinBody(dwgBuffer *buf, DRW::Version version,
                             std::uint32_t objSize, std::uint64_t& value);

bool read2RawDoubleWithinBody(dwgBuffer *buf, DRW::Version version,
                              std::uint32_t objSize, DRW_Coord& value);

bool readRawBytesWithinBody(dwgBuffer *buf, DRW::Version version,
                            std::uint32_t objSize, std::uint8_t *value,
                            std::uint64_t byteCount);

bool readCmColorWithinBounds(dwgBuffer *buf, dwgBuffer *stringBuf,
                             DRW::Version version,
                             std::uint32_t bodySize,
                             std::uint32_t stringSize,
                             std::uint32_t& value,
                             std::int32_t *rgb24 = nullptr,
                             UTF8STRING *outName = nullptr,
                             UTF8STRING *outBookName = nullptr,
                             bool *hasRgbColor = nullptr,
                             std::uint8_t *outMethod = nullptr,
                             std::uint8_t *outFlags = nullptr,
                             std::uint16_t *outIndex = nullptr,
                             std::uint32_t *outPackedDwgColor = nullptr);

bool readHandleWithinBody(dwgBuffer *buf, DRW::Version version,
                          std::uint32_t objSize, std::uint32_t baseHandle,
                          bool offset, dwgHandle& value);

bool readTableEntryXrefFlagsWithinBody(dwgBuffer *buf, DRW::Version version,
                                       std::uint32_t objSize, int& flags);

bool countFitsObjectBody(const dwgBuffer *buf, DRW::Version version,
                         std::uint32_t objSize, std::int32_t count,
                         std::uint32_t minimumBitsPerItem);

bool readVariableTextWithinBounds(dwgBuffer *buf, dwgBuffer *stringBuf,
                                  DRW::Version version,
                                  std::uint32_t bodySize,
                                  std::uint32_t stringSize,
                                  UTF8STRING& value);

bool readAssocConstraintClassNameWithinBounds(
        dwgBuffer *buf, dwgBuffer *stringBuf, DRW::Version version,
        std::uint32_t bodyEnd, std::uint32_t stringEnd,
        UTF8STRING& value);

bool consumeZeroPaddingWithinBounds(dwgBuffer *buf, std::uint32_t endBit,
                                    std::uint8_t maxPaddingBits);

bool consumeObjectHandleAlignmentPaddingWithinBounds(
        dwgBuffer *buf, std::uint64_t endBit);

std::uint64_t remainingDwgBits(const dwgBuffer *buf);

std::uint64_t minimumObjectRecordBudget(const dwgBuffer *buf,
                                        std::uint32_t objSize);

std::uint64_t minimumHandleCountBudgetWithin(const dwgBuffer *buf,
                                             std::uint64_t endBit);

bool captureRawBits(dwgBuffer *buf, std::uint64_t beginBit,
                    std::uint64_t endBit, std::vector<std::uint8_t>& bytes);

bool appendRawBits(const std::vector<std::uint8_t>& bytes,
                   std::uint32_t bitCount, dwgBufferW *buf);

DRW_DwgSubrecordRange makeObjectSubrecordRange(const char *name, std::uint64_t startBit,
                                               std::uint64_t endBit, DRW::Version version,
                                               std::uint32_t count, bool parseComplete);

std::uint32_t readObjectHandleRef(
    dwgBuffer *hdlBuf,
    std::uint64_t endBit = std::numeric_limits<std::uint64_t>::max());

bool readObjectHandleRefTransactional(dwgBuffer *hdlBuf,
                                      std::uint32_t& value,
                                      std::uint64_t endBit =
                                          std::numeric_limits<std::uint64_t>::max(),
                                      bool requireRepresentable = false);

bool readRepresentableObjectHandleRefTransactional(
        dwgBuffer *buf, std::uint32_t& value, std::uint64_t endBit);

bool hasDwgHandleReferenceRole(const dwgHandle& handle,
                              std::uint8_t expectedRole) noexcept;

bool isValidAssocCount(std::int32_t count, std::int32_t maxCount = kMaxAssocItems);

DRW_AssociativePrefixStatus makeAssocPrefixStatus(
    DRW_AssociativePrefixStatus::Kind kind, std::uint64_t startBit,
    std::uint64_t endBit, DRW_AssociativePrefixStatus::ParseStatus status,
    std::uint16_t classVersion, size_t decodedHandleCount = 0,
    size_t decodedValueCount = 0, std::int32_t decodedCountValue = 0);

DRW_AssociativePrefixStatus::ParseStatus prefixStatusFromGood(bool complete);

bool skipAssocActionParamPrefix(DRW::Version version, dwgBuffer *buf,
                                dwgBuffer *sBuf, std::uint32_t bodySize,
                                std::uint32_t stringSize);

bool validTableStyleValueDataType(DRW::Version version,
                                  std::int32_t value) noexcept;

bool validTableStyleValueUnitType(DRW::Version version,
                                  std::int32_t value) noexcept;

bool hasSupportedCadValueFormatFlags(
    DRW::Version version, const DRW_CadValue& value,
    bool allowObservedRootProfile = false);

int mapDwgLtypeShapeFlagsToDxf(int flags) noexcept;

} // namespace drw_detail

bool drwHasEncodableDwgVportAngles(const DRW_Vport& entity) noexcept;
bool drwHasEncodableDwgViewTwist(const DRW_View& entity) noexcept;

#endif
