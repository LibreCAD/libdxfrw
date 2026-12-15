#ifndef DRW_ENTITIES_DETAIL_H
#define DRW_ENTITIES_DETAIL_H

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
#include <array>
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



#ifndef LIBDXFRW_FULL_COMMON_HEADER
#define LIBDXFRW_FULL_COMMON_HEADER 1
#endif


namespace drw_detail {

struct TableContentCandidateTrace {
    DwgTableContentAc1018Candidate::Result* result{nullptr};
    std::size_t textBytes{0u};
    std::uint32_t workUnits{0u};
    bool valid{true};
};

inline thread_local TableContentCandidateTrace* tableContentCandidateTrace=nullptr;

struct EmbeddedMTextHandleInfo {
    bool m_ownerHandle = false;
    int m_numReactors = 0;
    // AC1015 has no xdict bit; AC1018+ supplies it and uses 1 to suppress
    // the embedded xdictionary handle.
    std::uint8_t m_xDictFlag = 0;
    bool m_hasAcDbColorHandle = false;
    int m_ltFlags = 0;
    int m_plotFlags = 0;
    int m_materialFlag = 0;
    int m_shadowFlag = 0;
    bool m_hasFullVisualStyle = false;
    bool m_hasFaceVisualStyle = false;
    bool m_hasEdgeVisualStyle = false;
    bool m_hasStyleHandle = true;
    bool m_hasR2018AppIdHandle = false;
};

inline constexpr std::uint32_t kMaxTableRows = 10000;

inline constexpr std::uint32_t kMaxTableColumns = 1000;

inline constexpr std::uint32_t kMaxTableCells = 200000;

inline constexpr std::uint32_t kMaxTableItems = 100000;

inline constexpr std::uint32_t kMaxTableStringBytes = 16 * 1024 * 1024;

inline constexpr std::uint32_t kMaxTableCellAttributes = 10000;

inline constexpr std::int32_t kMaxLWPolylineVertices = 1000000;

inline constexpr std::int32_t kMaxSplineDegree = 1024;

inline constexpr std::int32_t kMaxHatchItems = DRW_Hatch::kMaxDxfItems;

inline constexpr std::int32_t kMaxMTextColumnHeights = 4096;

inline constexpr std::int32_t kMaxMLeaderItems = 5000;

inline constexpr std::int32_t kSplineFlagMethodFitPoints = 1;

inline constexpr std::int32_t kSplineFlagClosed = 4;

inline constexpr std::int32_t kSplineFlagUseKnotParameter = 8;

inline constexpr std::int32_t kSplineKnotParamCustom = 15;

enum class DwgHandleReferenceRole {
    SoftPointer,
    HardPointer,
    HardOwner
};

struct MTextBackgroundCmc {
  std::uint8_t method{0};
  std::uint8_t flags{0};
  bool preserveFlags{false};
  UTF8STRING colorName;
  UTF8STRING colorBookName;
};

bool takeTableCandidateWork(std::uint32_t units=1u) noexcept;
bool isFiniteDwgCoord(const DRW_Coord& point) noexcept;
bool hasRepresentableDwgCircleGeometry(const DRW_Circle& circle) noexcept;
std::shared_ptr<DRW_Coord> makeCoordNoThrow() noexcept;
bool isValidTableLineWeight(int value) noexcept;
DRW_Coord extrusionUnitVector(DRW_Coord direction);
void calculateOcsAxes(DRW_Coord direction, DRW_Coord& axisX,
                      DRW_Coord& axisY);
bool calculateStableOcsAxes(const DRW_Coord& direction, DRW_Coord& axisX,
                            DRW_Coord& axisY, DRW_Coord& axisZ) noexcept;
bool scaledCompensatedDot(const double* coefficients,
                          const DRW_Coord& coordinate,
                          double& result) noexcept;
bool transformOcsCoordinateStable(const DRW_Coord& normal,
                                  const DRW_Coord& coordinate,
                                  DRW_Coord& result) noexcept;
DRW_Coord transformOcsCoordinate(DRW_Coord normal,
                                 const DRW_Coord& coordinate);
bool parseEmbeddedMTextDwg(DRW::Version version, dwgBuffer *buf,
                                  dwgBuffer *sBuf, DRW_MText& mtext,
                                  EmbeddedMTextHandleInfo& info,
                                  std::uint64_t bodyEndBit =
                                      std::numeric_limits<std::uint64_t>::max(),
                                  std::uint64_t stringEndBit =
                                      std::numeric_limits<std::uint64_t>::max());
bool consumeEmbeddedMTextHandles(
    DRW::Version version, dwgBuffer *buf,
    const EmbeddedMTextHandleInfo& info, DRW_MText *mtext,
    std::uint64_t handleEndBit =
        std::numeric_limits<std::uint64_t>::max());
bool isValidCount(std::int32_t count, std::int32_t maxCount);
bool readDxfBool(const std::unique_ptr<dxfReader>& reader, bool& value);
int hexNibble(char c);

template <typename Container>
static inline bool appendHexBytesCheckedImpl(Container& destination,
                                             std::string_view hex,
                                             std::size_t maxSize) {
    using Value = typename Container::value_type;
    if ((hex.size() & 1u) != 0u || destination.size() > maxSize)
        return false;
    const std::size_t byteCount = hex.size() / 2u;
    if (byteCount > maxSize - destination.size())
        return false;

    const std::size_t originalSize = destination.size();
    const std::size_t newSize = originalSize + byteCount;
    if (newSize > static_cast<std::size_t>(std::numeric_limits<int>::max())
        || !DRW::reserve(destination, static_cast<int>(newSize)))
        return false;
    try {
        for (std::size_t i = 0; i < hex.size(); i += 2u) {
            const int hi = hexNibble(hex[i]);
            const int lo = hexNibble(hex[i + 1u]);
            if (hi < 0 || lo < 0) {
                destination.resize(originalSize);
                return false;
            }
            destination.push_back(static_cast<Value>((hi << 4) | lo));
        }
    } catch (...) {
        destination.resize(originalSize);
        return false;
    }
    return true;
}

bool appendHexBytesChecked(std::vector<std::uint8_t>& destination,
                           std::string_view hex, std::size_t maxSize);

static inline bool appendHexBytesChecked(std::string& destination,
                                         std::string_view hex,
                                         std::size_t maxSize) {
    return appendHexBytesCheckedImpl(destination, hex, maxSize);
}
std::uint64_t currentDwgBit(const dwgBuffer *buf);
bool leaderHasEndpointProjection(DRW::Version version);
bool leaderHasTextBox(DRW::Version version);
std::uint64_t tableBodyEndBit(DRW::Version version,
                              const dwgBuffer *stringBuf,
                              std::uint32_t objectSize);
bool readTableBodyCountImpl(DRW::Version version, dwgBuffer *buf,
                            std::uint64_t objectSize, std::uint32_t maximum,
                            std::uint32_t minimumBitsPerItem, bool bitShort,
                            std::uint32_t& value);
bool readTableBodyCount(DRW::Version version, dwgBuffer *buf,
                        std::uint64_t objectSize, std::uint32_t maximum,
                        std::uint32_t minimumBitsPerItem,
                        std::uint32_t& value);
std::uint64_t proxyEntityEndBit(const dwgBuffer& buffer,
                                std::uint32_t objectSize);
bool entityBodyDataEndBit(const dwgBuffer& stringBuffer,
                          DRW::Version version, std::uint32_t objectSize,
                          std::uint64_t& endBit,
                          std::uint64_t* stringEndBit = nullptr);
bool dwgHandleStreamEndBit(const dwgBuffer& buffer, DRW::Version version,
                           std::uint32_t objectSize, std::uint32_t handleBits,
                           std::uint64_t& endBit);
bool proxyEntityHasBits(const dwgBuffer& buffer, std::uint64_t endBit,
                        std::uint64_t count);
bool copyDwgBitRange(const dwgBuffer& source, std::uint64_t startBit,
                     std::uint64_t endBit,
                     std::vector<std::uint8_t>& data);
bool readBoundedBitShort(dwgBuffer& buffer, std::uint64_t endBit,
                         std::uint16_t& value);
bool readBoundedRawChar8(dwgBuffer& buffer, std::uint64_t endBit,
                         std::uint8_t& value);
bool readBounded2Bits(dwgBuffer& buffer, std::uint64_t endBit,
                      std::uint8_t& value);
bool readBoundedBit(dwgBuffer& buffer, std::uint64_t endBit, bool& value);
bool readBoundedBitLong(dwgBuffer& buffer, std::uint64_t endBit,
                        std::int32_t& value);
bool readBoundedBitDouble(dwgBuffer& buffer, std::uint64_t endBit,
                          double& value);
bool readBoundedBitCoord(dwgBuffer& buffer, std::uint64_t endBit,
                         DRW_Coord& value);
bool readBoundedEnColor(dwgBuffer& buffer, std::uint64_t endBit,
                        DRW::Version version, std::uint32_t& value);
bool readBounded3BitDouble(dwgBuffer& buffer, std::uint64_t endBit,
                           DRW_Coord& value);
bool readBoundedBytes(dwgBuffer& buffer, std::uint64_t endBit,
                      std::uint8_t *data, std::size_t size);
bool readBounded2RawDouble(dwgBuffer& buffer, std::uint64_t endBit,
                           DRW_Coord& value);
bool readBoundedRawDouble(dwgBuffer& buffer, std::uint64_t endBit,
                          double& value);
bool readBoundedDwgHandle(dwgBuffer& buffer, std::uint64_t endBit,
                          std::uint32_t baseHandle, bool offset,
                          dwgHandle& value);
bool isDwgSoftPointerHandleCode(std::uint8_t code);
bool isDwgHardPointerHandleCode(std::uint8_t code);
bool isDwgHardOwnerHandleCode(std::uint8_t code);
bool readBoundedDwgHandleWithRole(dwgBuffer& buffer,
                                  std::uint64_t endBit,
                                  std::uint32_t baseHandle,
                                  DwgHandleReferenceRole role,
                                  dwgHandle& value);
bool readBoundedVariableText(dwgBuffer& buffer, std::uint64_t endBit,
                             DRW::Version version, UTF8STRING& value);
bool readBoundedDefaultDouble(dwgBuffer& buffer, std::uint64_t endBit,
                              double defaultValue, double& value);
bool readBoundedThickness(dwgBuffer& buffer, std::uint64_t endBit,
                          bool modern, double& value);
bool readBoundedExtrusion(dwgBuffer& buffer, std::uint64_t endBit,
                          bool modern, DRW_Coord& value);
bool readBoundedCmColor(dwgBuffer& buffer, dwgBuffer *stringBuffer,
                        std::uint64_t endBit, DRW::Version version,
                        std::uint32_t& value, std::int32_t *rgb24 = nullptr,
                        bool *hasRgbColor = nullptr,
                        UTF8STRING *outName = nullptr,
                        UTF8STRING *outBookName = nullptr,
                        std::uint64_t stringEndBit =
                            std::numeric_limits<std::uint64_t>::max(),
                        std::uint8_t *outMethod = nullptr,
                        std::uint8_t *outFlags = nullptr,
                        std::uint16_t *outIndex = nullptr);
bool sameStoredDouble(double a, double b);
void putDwgReference(dwgBufferW *buf, std::uint8_t code,
                     std::uint32_t ref);
void putHardPointerHandle(dwgBufferW *buf, std::uint32_t ref);
void putNullableDwgReference(dwgBufferW *buf, std::uint8_t code, std::uint32_t ref);
bool hasDocumentedTableCadValueUnits(const DRW_CadValue& value);
bool prepareMTextBackgroundCmc(DRW::Version version, dwgBufferW *body,
                               dwgBufferW *stringBuffer, int colorIndex,
                               std::int32_t rgb24, double backgroundScale,
                               const UTF8STRING &combinedName,
                               std::uint8_t sourceMethod,
                               std::uint8_t sourceFlags,
                               std::uint16_t sourceIndex,
                               bool sourceMetadataPresent,
                               MTextBackgroundCmc &output);
void writeMTextBackgroundCmc(DRW::Version version, dwgBufferW *body,
                             dwgBufferW *stringBuffer, int colorIndex,
                             std::int32_t rgb24,
                             const MTextBackgroundCmc &color);
bool writeR2018MTextContext(dwgBufferW& body, const DRW_MText& mtext);
bool parseEmbeddedMTextEntityMode(DRW::Version version, dwgBuffer *buf,
                                         std::uint64_t bodyEndBit,
                                         EmbeddedMTextHandleInfo& info,
                                         DRW_MText& mtext);
bool parseEmbeddedMTextDwgFields(
    DRW::Version version, dwgBuffer *buf, dwgBuffer *sBuf,
    DRW_MText& mtext, EmbeddedMTextHandleInfo& info,
    std::uint64_t bodyEndBit, std::uint64_t stringEndBit);
bool parseEmbeddedMTextDwg(
    DRW::Version version, dwgBuffer *buf, dwgBuffer *sBuf,
    DRW_MText& mtext, EmbeddedMTextHandleInfo& info,
    std::uint64_t bodyEndBit, std::uint64_t stringEndBit);
bool consumeEmbeddedMTextHandles(
    DRW::Version version, dwgBuffer *buf,
    const EmbeddedMTextHandleInfo& info, DRW_MText *mtext,
    std::uint64_t handleEndBit);

template <typename Writer>
static inline bool encodeEntityDwgTransaction(std::int16_t &objectType, dwgBufferW *body,
                                dwgBufferW *strings, dwgBufferW *handles,
                                Writer &&writer){
    if (body == nullptr)
        return false;

    dwgBufferW *const bodyTarget = body;
    dwgBufferW *const stringTarget = strings != nullptr ? strings : bodyTarget;
    dwgBufferW *const handleTarget = handles != nullptr ? handles : bodyTarget;
    struct ObjectTypeRollback {
        std::int16_t &value;
        std::int16_t original;
        bool committed{false};
        ~ObjectTypeRollback() {
            if (!committed)
                value = original;
        }
    } typeRollback{objectType, objectType};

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
        if (!writer(&bodyStage, strings != nullptr ? stringStage : nullptr,
                    handles != nullptr ? handleStage : nullptr))
            return false;
        if (!bodyStage.isGood() || !stringStage->isGood() ||
            !handleStage->isGood())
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

static inline bool readDxfIntInRange(const std::unique_ptr<dxfReader>& reader,
                       int minimum, int maximum, int& value){
    value = reader->getInt32();
    return value >= minimum && value <= maximum;
}

} // namespace drw_detail

bool drwHasDwgSingleElevation(const DRW_Trace& entity) noexcept;
bool drwHasDwgTextAlignmentElevation(const DRW_Text& text) noexcept;
bool drwHasEncodableDwgHatchPatternAngles(const DRW_Hatch& hatch) noexcept;
bool validateDwgHatchData(const DRW_Hatch& hatch, DRW::Version version);
bool drwHasEncodableDwgViewportAngles(const DRW_Viewport& viewport) noexcept;

using drw_detail::DwgHandleReferenceRole;
using drw_detail::EmbeddedMTextHandleInfo;
using drw_detail::MTextBackgroundCmc;
using drw_detail::TableContentCandidateTrace;
using drw_detail::appendHexBytesChecked;
using drw_detail::calculateOcsAxes;
using drw_detail::calculateStableOcsAxes;
using drw_detail::consumeEmbeddedMTextHandles;
using drw_detail::copyDwgBitRange;
using drw_detail::currentDwgBit;
using drw_detail::dwgHandleStreamEndBit;
using drw_detail::encodeEntityDwgTransaction;
using drw_detail::entityBodyDataEndBit;
using drw_detail::extrusionUnitVector;
using drw_detail::hasDocumentedTableCadValueUnits;
using drw_detail::hasRepresentableDwgCircleGeometry;
using drw_detail::hexNibble;
using drw_detail::isDwgHardOwnerHandleCode;
using drw_detail::isDwgHardPointerHandleCode;
using drw_detail::isDwgSoftPointerHandleCode;
using drw_detail::isFiniteDwgCoord;
using drw_detail::isValidCount;
using drw_detail::isValidTableLineWeight;
using drw_detail::kMaxHatchItems;
using drw_detail::kMaxLWPolylineVertices;
using drw_detail::kMaxMLeaderItems;
using drw_detail::kMaxMTextColumnHeights;
using drw_detail::kMaxSplineDegree;
using drw_detail::kMaxTableCellAttributes;
using drw_detail::kMaxTableCells;
using drw_detail::kMaxTableColumns;
using drw_detail::kMaxTableItems;
using drw_detail::kMaxTableRows;
using drw_detail::kMaxTableStringBytes;
using drw_detail::kSplineFlagClosed;
using drw_detail::kSplineFlagMethodFitPoints;
using drw_detail::kSplineFlagUseKnotParameter;
using drw_detail::kSplineKnotParamCustom;
using drw_detail::leaderHasEndpointProjection;
using drw_detail::leaderHasTextBox;
using drw_detail::makeCoordNoThrow;
using drw_detail::parseEmbeddedMTextDwg;
using drw_detail::parseEmbeddedMTextDwgFields;
using drw_detail::parseEmbeddedMTextEntityMode;
using drw_detail::prepareMTextBackgroundCmc;
using drw_detail::proxyEntityEndBit;
using drw_detail::proxyEntityHasBits;
using drw_detail::putDwgReference;
using drw_detail::putHardPointerHandle;
using drw_detail::putNullableDwgReference;
using drw_detail::readBounded2Bits;
using drw_detail::readBounded2RawDouble;
using drw_detail::readBounded3BitDouble;
using drw_detail::readBoundedBit;
using drw_detail::readBoundedBitCoord;
using drw_detail::readBoundedBitDouble;
using drw_detail::readBoundedBitLong;
using drw_detail::readBoundedBitShort;
using drw_detail::readBoundedBytes;
using drw_detail::readBoundedCmColor;
using drw_detail::readBoundedDefaultDouble;
using drw_detail::readBoundedDwgHandle;
using drw_detail::readBoundedDwgHandleWithRole;
using drw_detail::readBoundedEnColor;
using drw_detail::readBoundedExtrusion;
using drw_detail::readBoundedRawChar8;
using drw_detail::readBoundedRawDouble;
using drw_detail::readBoundedThickness;
using drw_detail::readBoundedVariableText;
using drw_detail::readDxfBool;
using drw_detail::readDxfIntInRange;
using drw_detail::readTableBodyCount;
using drw_detail::readTableBodyCountImpl;
using drw_detail::sameStoredDouble;
using drw_detail::scaledCompensatedDot;
using drw_detail::tableBodyEndBit;
using drw_detail::tableContentCandidateTrace;
using drw_detail::takeTableCandidateWork;
using drw_detail::transformOcsCoordinate;
using drw_detail::transformOcsCoordinateStable;
using drw_detail::writeMTextBackgroundCmc;
using drw_detail::writeR2018MTextContext;

#endif // DRW_ENTITIES_DETAIL_H
