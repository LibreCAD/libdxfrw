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
constexpr std::size_t kMaxDwgSatV1Blocks = 65536;
}

namespace {
static_assert(std::is_nothrow_move_assignable<DRW_Circle>::value,
              "conversion publication must not throw");
}

namespace {
static_assert(std::is_nothrow_move_assignable<DRW_Arc>::value,
              "conversion publication must not throw");
}

namespace {
static_assert(std::is_nothrow_move_assignable<DRW_Trace>::value,
              "conversion publication must not throw");
}

namespace {
static_assert(std::is_nothrow_move_assignable<DRW_Solid>::value,
              "conversion publication must not throw");
}

namespace {
static_assert(std::is_nothrow_move_assignable<DRW_Text>::value,
              "conversion publication must not throw");
}

namespace {
static_assert(std::is_nothrow_move_assignable<DRW_Insert>::value,
              "conversion publication must not throw");
}

namespace {
bool hasRepresentableDwgEllipseGeometry(const DRW_Ellipse& ellipse) noexcept;
}
namespace {
bool hasStableOcsBasis(const DRW_Coord& direction) noexcept;
}
namespace {
bool inverseTransformOcsCoordinateStable(const DRW_Coord& normal,
                                         const DRW_Coord& coordinate,
                                         DRW_Coord& result) noexcept;
}
namespace {
bool findUniqueDwgBytePattern(const dwgBuffer& source,
                              std::uint64_t startBit,
                              std::uint64_t endBit,
                              const std::uint8_t* pattern,
                              std::size_t patternSize,
                              std::size_t& matchCount,
                              std::uint64_t& matchStartBit);
}
namespace {
bool matchesDwgBytePatternAt(const dwgBuffer& source,
                             std::uint64_t startBit,
                             std::uint64_t endBit,
                             const std::uint8_t* pattern,
                             std::size_t patternSize);
}
namespace {
bool validLegacyDxfExtrusion(const DRW_Circle& value) noexcept;
}
namespace {
bool restoreLegacyDxfCenter(DRW_Circle& value) noexcept;
}
namespace {
bool restoreLegacyDxfTrace(DRW_Trace& value) noexcept;
}

namespace {
bool hasRepresentableDwgEllipseGeometry(const DRW_Ellipse& ellipse) noexcept{
    if (!isFiniteDwgCoord(ellipse.basePoint)
        || !isFiniteDwgCoord(ellipse.secPoint)
        || !isFiniteDwgCoord(ellipse.extPoint) || !std::isfinite(ellipse.ratio)
        || ellipse.ratio < 1.0e-6 || ellipse.ratio > 1.0
        || !std::isfinite(ellipse.staparam)
        || !std::isfinite(ellipse.endparam))
        return false;

    // Scale before normalizing so large finite WCS vectors do not overflow
    // and subnormal vectors do not collapse while checking the plane axes.
    const auto unitVector = [](const DRW_Coord& value,
                               DRW_Coord& unit) {
        const double scale = std::max({std::abs(value.x), std::abs(value.y),
                                       std::abs(value.z)});
        if (!std::isfinite(scale) || scale == 0.0)
            return false;
        const double x = value.x / scale;
        const double y = value.y / scale;
        const double z = value.z / scale;
        const double length = std::hypot(std::hypot(x, y), z);
        if (!std::isfinite(length) || length == 0.0
            || scale <= 1.0e-6 / length)
            return false;
        unit = DRW_Coord(x / length, y / length, z / length);
        return true;
    };
    DRW_Coord majorUnit;
    DRW_Coord normalUnit;
    if (!unitVector(ellipse.secPoint, majorUnit)
        || !unitVector(ellipse.extPoint, normalUnit))
        return false;
    const double alignment = majorUnit.x * normalUnit.x
        + majorUnit.y * normalUnit.y + majorUnit.z * normalUnit.z;
    return std::isfinite(alignment) && std::abs(alignment) <= 1.0e-6;
}
}

namespace {
bool hasStableOcsBasis(const DRW_Coord& direction) noexcept{
    DRW_Coord axisX, axisY, axisZ;
    return calculateStableOcsAxes(direction, axisX, axisY, axisZ);
}
}

namespace {
bool inverseTransformOcsCoordinateStable(const DRW_Coord& normal,
                                         const DRW_Coord& coordinate,
                                         DRW_Coord& result) noexcept{
    if (!std::isfinite(coordinate.x) || !std::isfinite(coordinate.y)
        || !std::isfinite(coordinate.z)) return false;
    DRW_Coord axisX, axisY, axisZ;
    if (!calculateStableOcsAxes(normal, axisX, axisY, axisZ)) return false;

    const double scale = std::max({std::fabs(coordinate.x),
                                   std::fabs(coordinate.y),
                                   std::fabs(coordinate.z)});
    if (scale == 0.0) {
        result = DRW_Coord();
        return true;
    }
    const double values[] = {coordinate.x / scale,
                             coordinate.y / scale,
                             coordinate.z / scale};
    const auto dot = [&](double x, double y, double z, double& output) {
        const double coefficients[] = {x, y, z};
        double sum = 0.0;
        double correction = 0.0;
        const auto add = [&](double value) {
            const double next = sum + value;
            if (std::fabs(sum) >= std::fabs(value))
                correction += (sum - next) + value;
            else
                correction += (value - next) + sum;
            sum = next;
        };
        for (std::size_t i = 0; i < 3u; ++i) {
            const double product = coefficients[i] * values[i];
            add(product);
            add(std::fma(coefficients[i], values[i], -product));
        }
        const double normalized = sum + correction;
        output = normalized * scale;
        return std::isfinite(normalized) && std::isfinite(output);
    };

    DRW_Coord candidate;
    if (!dot(axisX.x, axisX.y, axisX.z, candidate.x)
        || !dot(axisY.x, axisY.y, axisY.z, candidate.y)
        || !dot(axisZ.x, axisZ.y, axisZ.z, candidate.z)) return false;
    result = candidate;
    return true;
}
}

namespace {
bool findUniqueDwgBytePattern(const dwgBuffer& source,
                              std::uint64_t startBit,
                              std::uint64_t endBit,
                              const std::uint8_t* pattern,
                              std::size_t patternSize,
                              std::size_t& matchCount,
                              std::uint64_t& matchStartBit){
    matchCount = 0;
    matchStartBit = 0;
    if (pattern == nullptr || patternSize == 0 || startBit > endBit
        || patternSize > std::numeric_limits<std::uint64_t>::max() / 8u
        || patternSize > 64)
        return false;
    const std::uint64_t patternBits =
        static_cast<std::uint64_t>(patternSize) * 8u;
    const std::uint64_t searchableBytes = (endBit - startBit) / 8u;
    if (patternBits > endBit - startBit || searchableBytes < patternSize)
        return true;

    dwgBuffer cursor = source.forkIndependent();
    if (!cursor.setPosition(startBit >> 3))
        return false;
    cursor.setBitPos(static_cast<std::uint8_t>(startBit & 7u));
    if (!cursor.isGood())
        return false;

    // KMP keeps the scan linear in the body size and avoids a seek/fork for
    // each candidate byte. DWG object frames can carry multi-megabyte SABs.
    std::array<std::size_t, 64> prefix{};
    for (std::size_t i = 1, matched = 0; i < patternSize; ++i) {
        while (matched != 0 && pattern[i] != pattern[matched])
            matched = prefix[matched - 1];
        if (pattern[i] == pattern[matched])
            ++matched;
        prefix[i] = matched;
    }
    std::size_t matched = 0;
    for (std::uint64_t byteIndex = 0; byteIndex < searchableBytes;
         ++byteIndex) {
        const std::uint8_t byte = cursor.getRawChar8();
        if (!cursor.isGood())
            return false;
        while (matched != 0 && byte != pattern[matched])
            matched = prefix[matched - 1];
        if (byte == pattern[matched])
            ++matched;
        if (matched == patternSize) {
            if (matchCount == std::numeric_limits<std::size_t>::max())
                return false;
            ++matchCount;
            matchStartBit = startBit
                + (byteIndex + 1u - patternSize) * 8u;
            if (matchCount > 1)
                return true;
            matched = prefix[matched - 1];
        }
    }
    return true;
}
}

namespace {
bool matchesDwgBytePatternAt(const dwgBuffer& source,
                             std::uint64_t startBit,
                             std::uint64_t endBit,
                             const std::uint8_t* pattern,
                             std::size_t patternSize){
    if (pattern == nullptr || patternSize == 0
        || patternSize > std::numeric_limits<std::uint64_t>::max() / 8u)
        return false;
    const std::uint64_t patternBits =
        static_cast<std::uint64_t>(patternSize) * 8u;
    if (startBit > endBit || patternBits > endBit - startBit)
        return false;
    dwgBuffer probe = source.forkIndependent();
    if (!probe.setPosition(startBit >> 3))
        return false;
    probe.setBitPos(static_cast<std::uint8_t>(startBit & 7u));
    if (!probe.isGood())
        return false;
    for (std::size_t i = 0; i < patternSize; ++i) {
        if (probe.getRawChar8() != pattern[i] || !probe.isGood())
            return false;
    }
    return true;
}
}

bool DRW_3Dface::encodeDwg(DRW::Version version, dwgBufferW *buf,
                           std::uint32_t bs, dwgBufferW *strBuf,
                           dwgBufferW *handleBuf) {
  (void)bs;
  (void)strBuf;
  if (buf == nullptr || !isFiniteDwgCoord(basePoint)
      || !isFiniteDwgCoord(secPoint) || !isFiniteDwgCoord(thirdPoint)
      || !isFiniteDwgCoord(fourPoint) || invisibleflag < NoEdge
      || invisibleflag > AllEdges || thickness != 0.0
      || extPoint.x != 0.0 || extPoint.y != 0.0 || extPoint.z != 1.0)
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
    oType = 28; // 3DFACE class id — see dwgreader.cpp:1237
    if (!encodeDwgCommon(version, buf))
      return false;

    // R2000+ 3DFACE body — mirror of parseDwg's z_is_zero / has_no_flag
    // optimization. Reader checks `invisibleflag != NoEdge`; if NoEdge,
    // emit has_no_flag=1 to suppress the BS read.
    const bool hasNoFlag = (invisibleflag == /*NoEdge*/ 0);
    const bool zIsZero = (basePoint.z == 0.0);
    buf->putBit(hasNoFlag ? 1 : 0);
    buf->putBit(zIsZero ? 1 : 0);
    buf->putRawDouble(basePoint.x);
    buf->putRawDouble(basePoint.y);
    if (!zIsZero)
      buf->putRawDouble(basePoint.z);
    buf->putDefaultDouble(basePoint.x, secPoint.x);
    buf->putDefaultDouble(basePoint.y, secPoint.y);
    buf->putDefaultDouble(basePoint.z, secPoint.z);
    buf->putDefaultDouble(secPoint.x, thirdPoint.x);
    buf->putDefaultDouble(secPoint.y, thirdPoint.y);
    buf->putDefaultDouble(secPoint.z, thirdPoint.z);
    buf->putDefaultDouble(thirdPoint.x, fourPoint.x);
    buf->putDefaultDouble(thirdPoint.y, fourPoint.y);
    buf->putDefaultDouble(thirdPoint.z, fourPoint.z);
    if (!hasNoFlag)
      buf->putBitShort(static_cast<std::uint16_t>(invisibleflag));

    if (!encodeDwgEntHandle(version, buf, handleBuf) || !buf->isGood() ||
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

bool DRW_Solid::encodeDwg(DRW::Version version, dwgBufferW *buf,
                          std::uint32_t bs, dwgBufferW *strBuf,
                          dwgBufferW *handleBuf) {
  if (!drwHasDwgSingleElevation(*this) || buf == nullptr)
    return false;
  (void)bs;
  (void)strBuf;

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
    oType = 31; // SOLID class id — see dwgreader.cpp:1305
    if (!encodeDwgCommon(version, buf))
      return false;

    // Same body layout as TRACE (4 corners + extrusion).  Duplicated
    // here rather than delegating to DRW_Trace::encodeDwg because that
    // hardcodes oType=32.
    buf->putThickness(thickness, /*b_R2000_style=*/true);
    buf->putBitDouble(basePoint.z);
    buf->putRawDouble(basePoint.x);
    buf->putRawDouble(basePoint.y);
    buf->putRawDouble(secPoint.x);
    buf->putRawDouble(secPoint.y);
    buf->putRawDouble(thirdPoint.x);
    buf->putRawDouble(thirdPoint.y);
    buf->putRawDouble(fourPoint.x);
    buf->putRawDouble(fourPoint.y);
    buf->putExtrusion(extPoint, /*b_R2000_style=*/true);

    if (!encodeDwgEntHandle(version, buf, handleBuf) || !buf->isGood() ||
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

bool DRW_LWPolyline::encodeDwg(DRW::Version version, dwgBufferW *buf,
                               std::uint32_t bs, dwgBufferW *strBuf,
                               dwgBufferW *handleBuf) {
  (void)bs;
  (void)strBuf;
  if (buf == nullptr || !validatePayloadFields())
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
    oType = 77; // LWPOLYLINE class id — see dwgreader.cpp:1202
    if (!encodeDwgCommon(version, buf))
      return false;

    // DRW_LWPolyline::flags carries DXF-side bits (1=closed, 128=plinegen).
    // DWG-side flags are different: they signal which optional fields are
    // present.  Per parseDwg, bit 9 (0x200) = closed, bit 8 (0x100) =
    // plinegen.  Build the DWG flags from the DXF flags plus the data.
    std::uint16_t dwgFlags = 0;
    if (flags & 1)
      dwgFlags |= 0x200; // closed
    if (flags & 128)
      dwgFlags |= 0x100; // plinegen
    if (thickness != 0.0)
      dwgFlags |= 0x2;
    if (width != 0.0)
      dwgFlags |= 0x4;
    if (elevation != 0.0)
      dwgFlags |= 0x8;
    bool defaultExt =
        (extPoint.x == 0.0 && extPoint.y == 0.0 && extPoint.z == 1.0);
    if (!defaultExt)
      dwgFlags |= 0x1;
    // Detect per-vertex bulge / width data.
    bool anyBulge = false;
    bool anyWidth = false;
    bool anyVertexId = false;
    for (const auto &v : vertlist) {
      if (v && v->bulge != 0.0)
        anyBulge = true;
      if (v && (v->stawidth != 0.0 || v->endwidth != 0.0))
        anyWidth = true;
      if (v && v->identifier != 0)
        anyVertexId = true;
    }
    if (anyBulge)
      dwgFlags |= 0x10;
    if (anyWidth)
      dwgFlags |= 0x20;
    if (version > DRW::AC1021 && anyVertexId)
      dwgFlags |= 0x400;

    buf->putBitShort(dwgFlags);
    if (dwgFlags & 0x4)
      buf->putBitDouble(width);
    if (dwgFlags & 0x8)
      buf->putBitDouble(elevation);
    if (dwgFlags & 0x2)
      buf->putBitDouble(thickness);
    if (dwgFlags & 0x1)
      buf->putExtrusion(extPoint, /*b_R2000_style=*/false);

    const std::int32_t numVerts = static_cast<std::int32_t>(vertlist.size());
    buf->putBitLong(numVerts);
    if (dwgFlags & 0x10)
      buf->putBitLong(numVerts); // bulgesnum
    if (version > DRW::AC1021 && (dwgFlags & 0x400)) {
      buf->putBitLong(numVerts); // vertexIdCount
    }
    if (dwgFlags & 0x20)
      buf->putBitLong(numVerts); // widthsnum

    if (numVerts > 0) {
      // First vertex as 2RD.  Subsequent vertices as 2DD relative to
      // the previous, with putDefaultDouble always emitting code 0b11
      // (full RD); the reader's getDefaultDouble returns the raw value.
      buf->putRawDouble(vertlist[0]->x);
      buf->putRawDouble(vertlist[0]->y);
      for (size_t i = 1; i < vertlist.size(); ++i) {
        buf->putDefaultDouble(vertlist[i - 1]->x, vertlist[i]->x);
        buf->putDefaultDouble(vertlist[i - 1]->y, vertlist[i]->y);
      }
      if (dwgFlags & 0x10) {
        for (const auto &v : vertlist)
          buf->putBitDouble(v->bulge);
      }
      if (version > DRW::AC1021 && (dwgFlags & 0x400)) {
        for (const auto &v : vertlist)
          buf->putBitLong(static_cast<std::int32_t>(v->identifier));
      }
      if (dwgFlags & 0x20) {
        for (const auto &v : vertlist) {
          buf->putBitDouble(v->stawidth);
          buf->putBitDouble(v->endwidth);
        }
      }
    }

    if (!encodeDwgEntHandle(version, buf, handleBuf) || !buf->isGood() ||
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

bool DRW_Block::encodeDwg(DRW::Version version, dwgBufferW *buf,
                          std::uint32_t bs, dwgBufferW *strBuf,
                          dwgBufferW *handleBuf) {
  (void)bs;
  if (buf == nullptr)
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
    // BLOCK = 4, ENDBLK = 5 per DWG spec. isEnd controls which.
    oType = isEnd ? 5 : 4;
    if (!encodeDwgCommon(version, buf))
      return false;
    if (!isEnd)
      (strBuf ? strBuf : buf)->putVariableText(version, name);
    if (version > DRW::AC1018)
      buf->putBit(0); // unknown bit (R2007+: always 0 for our output)

    if (!encodeDwgEntHandle(version, buf, handleBuf) || !buf->isGood() ||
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

bool drwHasDwgTextAlignmentElevation(const DRW_Text& text) noexcept {
    if (text.alignH == DRW_Text::HLeft && text.alignV == DRW_Text::VBaseLine)
        return true; // The alignment point does not determine placement.
    const double elevation = text.basePoint.z;
    const double alignment = text.secPoint.z;
    return std::isfinite(elevation) && std::isfinite(alignment)
        && (alignment == 0.0 || alignment == elevation);
}

bool DRW_Text::encodeDwg(DRW::Version version, dwgBufferW *buf,
                         std::uint32_t bs, dwgBufferW *strBuf,
                         dwgBufferW *handleBuf) {
  (void)bs;
  if (buf == nullptr || !drwHasDwgTextAlignmentElevation(*this))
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
    oType = 1; // TEXT class id — see dwgreader.cpp:1208
    if (!encodeDwgCommon(version, buf))
      return false;

    // R2000+ TEXT body — mirror of DRW_Text::parseDwg.  We emit
    // data_flags=0 so the reader sees every optional field rather than
    // substituting defaults — keeps the encoder simple, costs ~30 bytes
    // per TEXT versus the most compressed form.
    buf->putRawChar8(0);            // data_flags=0
    buf->putRawDouble(basePoint.z); // elevation RD
    buf->putRawDouble(basePoint.x); // insertion 2RD
    buf->putRawDouble(basePoint.y);
    buf->putDefaultDouble(basePoint.x, secPoint.x); // alignment 2DD
    buf->putDefaultDouble(basePoint.y, secPoint.y);
    buf->putExtrusion(extPoint, /*b_R2000_style=*/true);
    buf->putThickness(thickness, /*b_R2000_style=*/true);
    buf->putRawDouble(oblique / ARAD); // oblique radians
    // Angle: struct holds degrees; on-disk format is radians.  Reader
    // does `angle *= ARAD` (180/π) after read.  Inverse: divide here.
    buf->putRawDouble(angle / ARAD);
    buf->putRawDouble(height);                               // text height
    buf->putRawDouble(widthscale);                           // width factor
    (strBuf ? strBuf : buf)->putVariableText(version, text); // text string
    buf->putBitShort(static_cast<std::uint16_t>(textgen));
    buf->putBitShort(static_cast<std::uint16_t>(alignH));
    buf->putBitShort(static_cast<std::uint16_t>(alignV));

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

bool DRW_Ellipse::encodeDwg(DRW::Version version, dwgBufferW *buf,
                            std::uint32_t bs, dwgBufferW *strBuf,
                            dwgBufferW *handleBuf) {
  (void)bs;
  (void)strBuf;
  if (buf == nullptr || !hasRepresentableDwgEllipseGeometry(*this))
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
    oType = 35; // ELLIPSE class id — see dwgreader.cpp:1117
    if (!encodeDwgCommon(version, buf))
      return false;

    // Ellipse body — mirror of DRW_Ellipse::parseDwg.
    buf->put3BitDouble(basePoint); // center
    buf->put3BitDouble(secPoint);  // major axis vector
    buf->put3BitDouble(extPoint);  // extrusion
    buf->putBitDouble(ratio);      // minor/major ratio
    buf->putBitDouble(staparam);   // start parameter
    buf->putBitDouble(endparam);   // end parameter

    if (!encodeDwgEntHandle(version, buf, handleBuf) || !buf->isGood() ||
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

bool DRW_Arc::encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs,
                        dwgBufferW *strBuf, dwgBufferW *handleBuf) {
  (void)bs;
  (void)strBuf;
  // AcDbArc shares CIRCLE's center, radius, thickness and normal constraints.
  // Its two BD angular parameters must also remain finite on the wire.
  if (buf == nullptr || !hasRepresentableDwgCircleGeometry(*this)
      || !std::isfinite(staangle) || !std::isfinite(endangle))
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
    oType = 17; // ARC class id — see dwgreader.cpp:1093
    if (!encodeDwgCommon(version, buf))
      return false;

    // Arc body — Circle body + 2 BD angles.
    buf->putBitDouble(basePoint.x);
    buf->putBitDouble(basePoint.y);
    buf->putBitDouble(basePoint.z);
    buf->putBitDouble(radious);
    buf->putThickness(thickness, /*b_R2000_style=*/true);
    buf->putExtrusion(extPoint, /*b_R2000_style=*/true);
    buf->putBitDouble(staangle);
    buf->putBitDouble(endangle);

    if (!encodeDwgEntHandle(version, buf, handleBuf) || !buf->isGood() ||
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

bool DRW_Line::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    if (!DRW_Entity::parseDwgCommon(version, &bodyProbe, bs)
        || !bodyProbe.isGood())
        return fail();
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedBasePoint;
    DRW_Coord parsedSecPoint;
    DRW_Coord parsedExtrusion;
    double parsedThickness = 0.0;
    if (version < DRW::AC1015) {
        if (!readBoundedBitCoord(bodyProbe, bodyEndBit, parsedBasePoint)
            || !readBoundedBitCoord(bodyProbe, bodyEndBit, parsedSecPoint))
            return fail();
    } else {
        if (!proxyEntityHasBits(bodyProbe, bodyEndBit, 1))
            return fail();
        const bool zIsZero = bodyProbe.getBit() != 0;
        if (!bodyProbe.isGood()
            || !readBoundedRawDouble(bodyProbe, bodyEndBit,
                                     parsedBasePoint.x)
            || !readBoundedDefaultDouble(bodyProbe, bodyEndBit,
                                         parsedBasePoint.x,
                                         parsedSecPoint.x)
            || !readBoundedRawDouble(bodyProbe, bodyEndBit,
                                     parsedBasePoint.y)
            || !readBoundedDefaultDouble(bodyProbe, bodyEndBit,
                                         parsedBasePoint.y,
                                         parsedSecPoint.y))
            return fail();
        if (zIsZero) {
            parsedBasePoint.z = 0.0;
            parsedSecPoint.z = 0.0;
        } else if (!readBoundedRawDouble(bodyProbe, bodyEndBit,
                                         parsedBasePoint.z)
                   || !readBoundedDefaultDouble(bodyProbe, bodyEndBit,
                                                parsedBasePoint.z,
                                                parsedSecPoint.z))
            return fail();
    }
    if (!readBoundedThickness(bodyProbe, bodyEndBit,
                              version > DRW::AC1014, parsedThickness)
        || !readBoundedExtrusion(bodyProbe, bodyEndBit,
                                 version > DRW::AC1014, parsedExtrusion)
        || !std::isfinite(parsedBasePoint.x)
        || !std::isfinite(parsedBasePoint.y)
        || !std::isfinite(parsedBasePoint.z)
        || !std::isfinite(parsedSecPoint.x)
        || !std::isfinite(parsedSecPoint.y)
        || !std::isfinite(parsedSecPoint.z)
        || !std::isfinite(parsedThickness)
        || !std::isfinite(parsedExtrusion.x)
        || !std::isfinite(parsedExtrusion.y)
        || !std::isfinite(parsedExtrusion.z))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();

    basePoint = parsedBasePoint;
    secPoint = parsedSecPoint;
    thickness = parsedThickness;
    extPoint = parsedExtrusion;
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_Ray::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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
    if (!DRW_Entity::parseDwgCommon(version, &bodyProbe, bs)
        || !bodyProbe.isGood())
        return fail();
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedBasePoint;
    DRW_Coord parsedDirection;
    if (!readBoundedBitCoord(bodyProbe, bodyEndBit, parsedBasePoint)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit, parsedDirection)
        || !std::isfinite(parsedBasePoint.x)
        || !std::isfinite(parsedBasePoint.y)
        || !std::isfinite(parsedBasePoint.z)
        || !std::isfinite(parsedDirection.x)
        || !std::isfinite(parsedDirection.y)
        || !std::isfinite(parsedDirection.z))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();

    basePoint = parsedBasePoint;
    secPoint = parsedDirection;
    *sourceBuf = handleProbe;
    return true;
}

namespace {
bool validLegacyDxfExtrusion(const DRW_Circle& value) noexcept{
    const DRW_Coord& normal = value.extPoint;
    const DRW_Coord& center = value.basePoint;
    return std::isfinite(normal.x) && std::isfinite(normal.y)
        && std::isfinite(normal.z)
        && (normal.x != 0.0 || normal.y != 0.0 || normal.z != 0.0)
        && std::isfinite(center.x) && std::isfinite(center.y)
        && std::isfinite(center.z) && std::isfinite(value.radious)
        && std::isfinite(value.thickness);
}
}

namespace {
bool restoreLegacyDxfCenter(DRW_Circle& value) noexcept{
    if (!value.haveExtrusion) return true;
    DRW_Coord center;
    if (!inverseTransformOcsCoordinateStable(value.extPoint, value.basePoint,
                                              center)) return false;
    value.basePoint = center;
    return true;
}
}

namespace {
bool restoreLegacyDxfTrace(DRW_Trace& value) noexcept{
    const auto finite = [](const DRW_Coord& p) noexcept {
        return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    };
    if (!finite(value.extPoint) || !finite(value.basePoint)
        || !finite(value.secPoint) || !finite(value.thirdPoint)
        || !finite(value.fourPoint) || !std::isfinite(value.thickness)
        || (value.extPoint.x == 0.0 && value.extPoint.y == 0.0
            && value.extPoint.z == 0.0)) return false;
    if (!value.haveExtrusion) return true;
    if (!hasStableOcsBasis(value.extPoint)) return false;
    DRW_Coord* const points[] = {&value.basePoint, &value.secPoint,
                                 &value.thirdPoint, &value.fourPoint};
    for (DRW_Coord* point : points) {
        DRW_Coord restored;
        if (!inverseTransformOcsCoordinateStable(value.extPoint, *point,
                                                 restored)) return false;
        *point = restored;
    }
    return true;
}
}

bool DRW_DxfLegacyExtrusion::toNativeOcs(const DRW_Circle& input,
                                         DRW_Circle& output) noexcept {
    if (typeid(input) != typeid(DRW_Circle) || typeid(output) != typeid(DRW_Circle)
        || input.eType != DRW::CIRCLE
        || !validLegacyDxfExtrusion(input)) return false;
    try {
        DRW_Circle candidate(input);
        if (!restoreLegacyDxfCenter(candidate)) return false;
        output = std::move(candidate);
        return true;
    } catch (...) { return false; }
}

bool DRW_DxfLegacyExtrusion::toNativeOcs(const DRW_Arc& input,
                                         DRW_Arc& output) noexcept {
    if (typeid(input) != typeid(DRW_Arc) || typeid(output) != typeid(DRW_Arc)
        || input.eType != DRW::ARC
        || !validLegacyDxfExtrusion(input) || !std::isfinite(input.staangle)
        || !std::isfinite(input.endangle)) return false;
    try {
        DRW_Arc candidate(input);
        if (!restoreLegacyDxfCenter(candidate)) return false;
        if (candidate.haveExtrusion) {
            const DRW_Coord normal = extrusionUnitVector(candidate.extPoint);
            if (std::fabs(normal.x) < 0.015625
                && std::fabs(normal.y) < 0.015625 && normal.z < 0.0) {
                const double start = M_PI - candidate.endangle;
                const double end = M_PI - candidate.staangle;
                if (!std::isfinite(start) || !std::isfinite(end)) return false;
                candidate.staangle = start;
                candidate.endangle = end;
            }
        }
        output = std::move(candidate);
        return true;
    } catch (...) { return false; }
}

bool DRW_DxfLegacyExtrusion::toNativeOcs(const DRW_Trace& input,
                                         DRW_Trace& output) noexcept {
    if (typeid(input) != typeid(DRW_Trace) || typeid(output) != typeid(DRW_Trace)
        || input.eType != DRW::DXF_TRACE) return false;
    try {
        DRW_Trace candidate(input);
        if (!restoreLegacyDxfTrace(candidate)) return false;
        output = std::move(candidate);
        return true;
    } catch (...) { return false; }
}

bool DRW_DxfLegacyExtrusion::toNativeOcs(const DRW_Solid& input,
                                         DRW_Solid& output) noexcept {
    if (typeid(input) != typeid(DRW_Solid) || typeid(output) != typeid(DRW_Solid)
        || input.eType != DRW::SOLID) return false;
    try {
        DRW_Solid candidate(input);
        if (!restoreLegacyDxfTrace(candidate)) return false;
        output = std::move(candidate);
        return true;
    } catch (...) { return false; }
}

bool DRW_DxfLegacyExtrusion::toNativeOcs(const DRW_Text& input,
                                         DRW_Text& output) noexcept {
    if (typeid(input) != typeid(DRW_Text) || typeid(output) != typeid(DRW_Text)
        || input.eType != DRW::TEXT) return false;
    const auto finite = [](const DRW_Coord& p) noexcept {
        return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    };
    if (!finite(input.basePoint) || !finite(input.secPoint)
        || !finite(input.extPoint) || !std::isfinite(input.thickness)
        || !std::isfinite(input.height) || !std::isfinite(input.angle)
        || !std::isfinite(input.widthscale) || !std::isfinite(input.oblique)
        || (input.extPoint.x == 0.0 && input.extPoint.y == 0.0
            && input.extPoint.z == 0.0)) return false;
    try {
        DRW_Text candidate(input);
        if (candidate.haveExtrusion) {
            DRW_Coord basePoint, secPoint;
            if (!inverseTransformOcsCoordinateStable(candidate.extPoint,
                    candidate.basePoint, basePoint)
                || !inverseTransformOcsCoordinateStable(candidate.extPoint,
                    candidate.secPoint, secPoint)) return false;
            candidate.basePoint = basePoint;
            candidate.secPoint = secPoint;
        }
        output = std::move(candidate);
        return true;
    } catch (...) { return false; }
}

bool DRW_DxfLegacyExtrusion::toNativeOcs(const DRW_Insert& input,
                                         DRW_Insert& output) noexcept {
    if (typeid(input) != typeid(DRW_Insert) || typeid(output) != typeid(DRW_Insert)
        || input.eType != DRW::INSERT || !input.attlist.empty()
        || input.seqEndEntity || !input.attribHandles.empty()
        || input.seqendH.code != 0 || input.seqendH.size != 0
        || input.seqendH.ref != 0 || input.seqendH.ref64 != 0) return false;
    const auto finite = [](const DRW_Coord& p) noexcept {
        return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    };
    if (!finite(input.basePoint) || !finite(input.extPoint)
        || !std::isfinite(input.xscale) || !std::isfinite(input.yscale)
        || !std::isfinite(input.zscale) || !std::isfinite(input.angle)
        || !std::isfinite(input.colspace) || !std::isfinite(input.rowspace)
        || (input.extPoint.x == 0.0 && input.extPoint.y == 0.0
            && input.extPoint.z == 0.0)) return false;
    try {
        DRW_Insert candidate(input);
        if (candidate.haveExtrusion) {
            DRW_Coord basePoint;
            if (!inverseTransformOcsCoordinateStable(candidate.extPoint,
                    candidate.basePoint, basePoint)) return false;
            candidate.basePoint = basePoint;
        }
        output = std::move(candidate);
        return true;
    } catch (...) { return false; }
}

void DRW_Circle::applyExtrusion(){
    if (haveExtrusion) {
        //NOTE: Commenting these out causes the the arcs being tested to be located
        //on the other side of the y axis (all x dimensions are negated).
        calculateAxis(extPoint);
        extrudePoint(extPoint, &basePoint);
    }
}

bool DRW_Circle::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 40:
        radious = reader->getDouble();
        break;
    default:
        return DRW_Point::parseCode(code, reader);
    }

    return true;
}

void DRW_Circle::resetDwgState() {
    DRW_Point::resetDwgState();
    radious = 0.0;
}

bool DRW_Circle::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    resetDwgState();
    radious = 0.0;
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
    if (!DRW_Entity::parseDwgCommon(version, &bodyProbe, bs)
        || !bodyProbe.isGood())
        return fail();
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedCenter;
    DRW_Coord parsedExtrusion;
    double parsedRadius = 0.0;
    double parsedThickness = 0.0;
    if (!readBoundedBitCoord(bodyProbe, bodyEndBit, parsedCenter)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedRadius)
        || !readBoundedThickness(bodyProbe, bodyEndBit,
                                  version > DRW::AC1014, parsedThickness)
        || !readBoundedExtrusion(bodyProbe, bodyEndBit,
                                 version > DRW::AC1014, parsedExtrusion)
        || !std::isfinite(parsedCenter.x)
        || !std::isfinite(parsedCenter.y)
        || !std::isfinite(parsedCenter.z)
        || !std::isfinite(parsedRadius)
        || parsedRadius <= 0.0
        || !std::isfinite(parsedThickness)
        || !std::isfinite(parsedExtrusion.x)
        || !std::isfinite(parsedExtrusion.y)
        || !std::isfinite(parsedExtrusion.z))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();

    basePoint = parsedCenter;
    radious = parsedRadius;
    thickness = parsedThickness;
    extPoint = parsedExtrusion;
    *sourceBuf = handleProbe;
    return true;
}

void DRW_Arc::applyExtrusion(){
    DRW_Circle::applyExtrusion();

    if(haveExtrusion){
        // If the extrusion vector has a z value less than 0, the angles for the arc
        // have to be mirrored since DXF files use the right hand rule.
        // Note that the following code only handles the special case where there is a 2D
        // drawing with the z axis heading into the paper (or rather screen). An arbitrary
        // extrusion axis (with x and y values greater than 1/64) may still have issues.
        const DRW_Coord normal = extrusionUnitVector(extPoint);
        if (fabs(normal.x) < 0.015625 && fabs(normal.y) < 0.015625 && normal.z < 0.0) {
            staangle=M_PI-staangle;
            endangle=M_PI-endangle;

            double temp = staangle;
            staangle=endangle;
            endangle=temp;
        }
    }
}

bool DRW_Arc::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 50:
        staangle = reader->getDouble()/ ARAD;
        break;
    case 51:
        endangle = reader->getDouble()/ ARAD;
        break;
    default:
        return DRW_Circle::parseCode(code, reader);
    }

    return true;
}

bool DRW_Arc::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    DRW_Circle::resetDwgState();
    radious = 0.0;
    staangle = 0.0;
    endangle = 0.0;
    isccw = 1;
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        DRW_Circle::resetDwgState();
        staangle = 0.0;
        endangle = 0.0;
        isccw = 1;
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    if (!DRW_Entity::parseDwgCommon(version, &bodyProbe, bs)
        || !bodyProbe.isGood())
        return fail();
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedCenter;
    DRW_Coord parsedExtrusion;
    double parsedRadius = 0.0;
    double parsedThickness = 0.0;
    double parsedStartAngle = 0.0;
    double parsedEndAngle = 0.0;
    if (!readBoundedBitCoord(bodyProbe, bodyEndBit, parsedCenter)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedRadius)
        || !readBoundedThickness(bodyProbe, bodyEndBit,
                                  version > DRW::AC1014, parsedThickness)
        || !readBoundedExtrusion(bodyProbe, bodyEndBit,
                                 version > DRW::AC1014, parsedExtrusion)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedStartAngle)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedEndAngle)
        || !std::isfinite(parsedCenter.x)
        || !std::isfinite(parsedCenter.y)
        || !std::isfinite(parsedCenter.z)
        || !std::isfinite(parsedRadius)
        || parsedRadius <= 0.0
        || !std::isfinite(parsedThickness)
        || !std::isfinite(parsedExtrusion.x)
        || !std::isfinite(parsedExtrusion.y)
        || !std::isfinite(parsedExtrusion.z)
        || !std::isfinite(parsedStartAngle)
        || !std::isfinite(parsedEndAngle))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();

    basePoint = parsedCenter;
    radious = parsedRadius;
    thickness = parsedThickness;
    extPoint = parsedExtrusion;
    staangle = parsedStartAngle;
    endangle = parsedEndAngle;
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_Ellipse::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 40:
        ratio = reader->getDouble();
        break;
    case 41:
        staparam = reader->getDouble();
        break;
    case 42:
        endparam = reader->getDouble();
        break;
    default:
        return DRW_Line::parseCode(code, reader);
    }

    return true;
}

void DRW_Ellipse::applyExtrusion(){
    if (haveExtrusion) {
        calculateAxis(extPoint);
        extrudePoint(extPoint, &basePoint);
        extrudePoint(extPoint, &secPoint);
        double intialparam = staparam;
        if (extPoint.z < 0.){
            staparam = M_PIx2 - endparam;
            endparam = M_PIx2 - intialparam;
        }
    }
}

void DRW_Ellipse::correctAxis(){
    const bool full = staparam == endparam;
    const double start = full ? 0.0 : staparam;
    const double sweep = full ? M_PIx2 : endparam - staparam;
    if (ratio > 1){
        const double normalScale = std::max({std::abs(extPoint.x),
            std::abs(extPoint.y), std::abs(extPoint.z)});
        const double majorScale = std::max({std::abs(secPoint.x),
            std::abs(secPoint.y), std::abs(secPoint.z)});
        if (!std::isfinite(ratio) || !std::isfinite(normalScale)
            || normalScale <= 0.0 || !std::isfinite(majorScale)
            || majorScale <= 0.0 || !std::isfinite(sweep))
            return;

        const double normalX = extPoint.x / normalScale;
        const double normalY = extPoint.y / normalScale;
        const double normalZ = extPoint.z / normalScale;
        const double majorX = secPoint.x / majorScale;
        const double majorY = secPoint.y / majorScale;
        const double majorZ = secPoint.z / majorScale;
        if ((extPoint.x != 0.0 && normalX == 0.0)
            || (extPoint.y != 0.0 && normalY == 0.0)
            || (extPoint.z != 0.0 && normalZ == 0.0)
            || (secPoint.x != 0.0 && majorX == 0.0)
            || (secPoint.y != 0.0 && majorY == 0.0)
            || (secPoint.z != 0.0 && majorZ == 0.0))
            return;
        const double normalLength =
            std::hypot(std::hypot(normalX, normalY), normalZ);
        const double majorLength =
            std::hypot(std::hypot(majorX, majorY), majorZ);
        if (!std::isfinite(normalLength) || normalLength <= 0.0
            || !std::isfinite(majorLength) || majorLength <= 0.0)
            return;
        const double nx = normalX / normalLength;
        const double ny = normalY / normalLength;
        const double nz = normalZ / normalLength;
        const double ax = majorX / majorLength;
        const double ay = majorY / majorLength;
        const double az = majorZ / majorLength;
        const double minorX = ny * az - nz * ay, minorY = nz * ax - nx * az, minorZ = nx * ay - ny * ax;
        const double minorLength = std::hypot(std::hypot(minorX, minorY), minorZ);
        if (!std::isfinite(minorLength) || minorLength <= 0.0)
            return;
        const double ellipseRatio = ratio;
        const auto scaledProduct = [majorScale, majorLength,
                                    ellipseRatio](double component) {
            if (component == 0.0)
                return 0.0;
            int componentExponent = 0, scaleExponent = 0;
            int lengthExponent = 0, ratioExponent = 0;
            const double componentMantissa = std::frexp(component,
                                                          &componentExponent);
            const double scaleMantissa = std::frexp(majorScale,
                                                     &scaleExponent);
            const double lengthMantissa = std::frexp(majorLength,
                                                      &lengthExponent);
            const double ratioMantissa = std::frexp(ellipseRatio,
                                                     &ratioExponent);
            double mantissa = (((componentMantissa * scaleMantissa)
                                * lengthMantissa) * ratioMantissa);
            int adjustment = 0;
            mantissa = std::frexp(mantissa, &adjustment);
            return std::ldexp(mantissa, componentExponent + scaleExponent
                + lengthExponent + ratioExponent + adjustment);
        };
        const DRW_Coord axis{scaledProduct(minorX / minorLength),
                             scaledProduct(minorY / minorLength),
                             scaledProduct(minorZ / minorLength)};
        // Swapping the major/minor axes changes the parameter origin by
        // -PI/2. Normalize only the start and preserve the signed sweep; the
        // end may legitimately wrap past 2PI (or be less than the start for
        // a clockwise partial ellipse).
        double normalizedStart = std::fmod(start - M_PI_2, M_PIx2);
        if (normalizedStart < 0.0)
            normalizedStart += M_PIx2;
        const double normalizedEnd = normalizedStart + sweep;
        if (!std::isfinite(axis.x) || !std::isfinite(axis.y) || !std::isfinite(axis.z)
            || (minorX != 0.0 && axis.x == 0.0)
            || (minorY != 0.0 && axis.y == 0.0)
            || (minorZ != 0.0 && axis.z == 0.0)
            || !std::isfinite(normalizedStart) || !std::isfinite(normalizedEnd))
            return;
        secPoint = axis;
        ratio = 1/ratio;
        staparam = normalizedStart;
        endparam = normalizedEnd;
    } else if (full) {
        staparam = 0.0;
        endparam = M_PIx2;
    }
}

bool DRW_Ellipse::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    resetDwgState();
    ratio = 1.0;
    staparam = 0.0;
    endparam = 0.0;
    isccw = 1;
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        resetDwgState();
        ratio = 1.0;
        staparam = 0.0;
        endparam = 0.0;
        isccw = 1;
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    if (!DRW_Entity::parseDwgCommon(version, &bodyProbe, bs)
        || !bodyProbe.isGood())
        return fail();
    const std::uint64_t bodyEndBit = dwgDataEndBit;
    DRW_Coord parsedCenter;
    DRW_Coord parsedAxis;
    DRW_Coord parsedExtrusion;
    double parsedRatio = 1.0;
    double parsedStart = 0.0;
    double parsedEnd = 0.0;
    if (!readBoundedBitCoord(bodyProbe, bodyEndBit, parsedCenter)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit, parsedAxis)
        || !readBoundedBitCoord(bodyProbe, bodyEndBit, parsedExtrusion)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedRatio)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedStart)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedEnd)
        || !std::isfinite(parsedCenter.x)
        || !std::isfinite(parsedCenter.y)
        || !std::isfinite(parsedCenter.z)
        || !std::isfinite(parsedAxis.x)
        || !std::isfinite(parsedAxis.y)
        || !std::isfinite(parsedAxis.z)
        || !std::isfinite(parsedExtrusion.x)
        || !std::isfinite(parsedExtrusion.y)
        || !std::isfinite(parsedExtrusion.z)
        || !std::isfinite(parsedRatio)
        || !std::isfinite(parsedStart)
        || !std::isfinite(parsedEnd))
        return fail();

    // The DWG fields define a geometric ellipse, not arbitrary finite vectors.
    // Match the documented AutoCAD ratio and axis domain before publishing the
    // parsed record so malformed geometry cannot escape through typed readback.
    DRW_Ellipse parsedEllipse;
    parsedEllipse.basePoint = parsedCenter;
    parsedEllipse.secPoint = parsedAxis;
    parsedEllipse.extPoint = parsedExtrusion;
    parsedEllipse.ratio = parsedRatio;
    parsedEllipse.staparam = parsedStart;
    parsedEllipse.endparam = parsedEnd;
    if (!hasRepresentableDwgEllipseGeometry(parsedEllipse))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();

    basePoint = parsedCenter;
    secPoint = parsedAxis;
    extPoint = parsedExtrusion;
    ratio = parsedRatio;
    staparam = parsedStart;
    endparam = parsedEnd;
    *sourceBuf = handleProbe;
    return true;
}

void DRW_Ellipse::toPolyline(DRW_Polyline *pol, int parts){
    if (pol == nullptr)
        return;
    pol->vertlist.clear();
    pol->vertexcount = 0;
    pol->flags = 0;
    pol->basePoint = DRW_Coord(0.0, 0.0, 0.0);
    pol->extPoint = DRW_Coord(0.0, 0.0, 1.0);

    const double fullTurn = M_PIx2;
    const double sweep = endparam - staparam;
    // Keep the established equal-parameter full-ellipse convention. A
    // distinct endpoint represents a partial arc unless it is exactly the
    // representable one-turn endpoint; tolerances here can turn a short arc
    // into a complete ellipse. Comparing the endpoints also preserves a full
    // turn after adding it to a nonzero normalized start parameter.
    const bool fullEllipse = endparam == staparam
        || endparam == staparam + fullTurn
        || endparam == staparam - fullTurn;
    if (parts <= 0 || !std::isfinite(basePoint.x)
        || !std::isfinite(basePoint.y) || !std::isfinite(basePoint.z)
        || !std::isfinite(secPoint.x) || !std::isfinite(secPoint.y)
        || !std::isfinite(secPoint.z) || !std::isfinite(ratio)
        || !std::isfinite(extPoint.x) || !std::isfinite(extPoint.y)
        || !std::isfinite(extPoint.z)
        || ratio <= 0.0 || !std::isfinite(staparam)
        || !std::isfinite(endparam) || !std::isfinite(sweep)
        || (!fullEllipse && std::abs(sweep) > fullTurn))
        return;

    // Normalize after scaling by the largest component. The mathematical norm
    // may exceed DBL_MAX even when the direction and each coordinate are
    // finite; subnormal vectors likewise must not collapse during squaring.
    const double normalScale = std::max({std::abs(extPoint.x), std::abs(extPoint.y), std::abs(extPoint.z)});
    const double majorScale = std::max({std::abs(secPoint.x), std::abs(secPoint.y), std::abs(secPoint.z)});
    if (normalScale == 0.0 || majorScale == 0.0) return;
    const double normalX = extPoint.x / normalScale, normalY = extPoint.y / normalScale, normalZ = extPoint.z / normalScale;
    const double majorX = secPoint.x / majorScale, majorY = secPoint.y / majorScale, majorZ = secPoint.z / majorScale;
    // A component that vanishes while normalizing can still contribute a
    // representable coordinate after multiplication by a very large axis.
    // Refuse that unqualified mixed-scale profile instead of dropping it.
    if ((extPoint.x != 0.0 && normalX == 0.0) || (extPoint.y != 0.0 && normalY == 0.0)
        || (extPoint.z != 0.0 && normalZ == 0.0) || (secPoint.x != 0.0 && majorX == 0.0)
        || (secPoint.y != 0.0 && majorY == 0.0) || (secPoint.z != 0.0 && majorZ == 0.0))
        return;
    const double normalLength = std::hypot(std::hypot(normalX, normalY), normalZ);
    const double majorLength = std::hypot(std::hypot(majorX, majorY), majorZ);
    const double nx = normalX / normalLength, ny = normalY / normalLength, nz = normalZ / normalLength;
    const double ax = majorX / majorLength, ay = majorY / majorLength, az = majorZ / majorLength;
    const double normalMajorDot = nx * ax + ny * ay + nz * az;
    if (!std::isfinite(normalMajorDot) || std::abs(normalMajorDot) > 1.0e-8)
        return;

    double minorX = ny * az - nz * ay;
    double minorY = nz * ax - nx * az;
    double minorZ = nx * ay - ny * ax;
    const double minorLength = std::hypot(std::hypot(minorX, minorY), minorZ);
    if (!std::isfinite(minorLength) || minorLength <= 0.0)
        return;
    // Keep products as a mantissa and exponent until all three WCS terms have
    // been added. A sampled minor-axis term can exceed DBL_MAX while its sum
    // with a finite center remains representable.
    struct ScaledValue { double mantissa; int exponent; };
    const auto scaledProduct = [](double component, double scale, double norm,
                                  double factor, double sine) {
        if (component == 0.0 || sine == 0.0)
            return ScaledValue{0.0, 0};
        int e0 = 0, e1 = 0, e2 = 0, e3 = 0, e4 = 0;
        const double m0 = std::frexp(component, &e0);
        const double m1 = std::frexp(scale, &e1);
        const double m2 = std::frexp(norm, &e2);
        const double m3 = std::frexp(factor, &e3);
        const double m4 = std::frexp(sine, &e4);
        double mantissa = ((((m0 * m1) * m2) * m3) * m4);
        int adjustment = 0;
        mantissa = std::frexp(mantissa, &adjustment);
        return ScaledValue{mantissa, e0 + e1 + e2 + e3 + e4 + adjustment};
    };
    const auto scaledCoordinate = [&scaledProduct](double center, double major,
            double minorComponent, double scale, double norm, double factor,
            double cosine, double sine) {
        ScaledValue terms[3]{};
        int count = 0;
        const auto append = [&terms, &count](ScaledValue value) {
            if (value.mantissa != 0.0) terms[count++] = value;
        };
        if (center != 0.0) {
            int exponent = 0;
            append({std::frexp(center, &exponent), exponent});
        }
        if (major != 0.0 && cosine != 0.0) {
            int majorExponent = 0, cosineExponent = 0, adjustment = 0;
            double mantissa = std::frexp(major, &majorExponent)
                * std::frexp(cosine, &cosineExponent);
            mantissa = std::frexp(mantissa, &adjustment);
            append({mantissa, majorExponent + cosineExponent + adjustment});
        }
        append(scaledProduct(minorComponent, scale, norm, factor, sine));
        if (count == 0) return 0.0;

        int commonExponent = terms[0].exponent;
        for (int i = 1; i < count; ++i)
            commonExponent = std::max(commonExponent, terms[i].exponent);
        double sum = 0.0;
        double correction = 0.0;
        for (int i = 0; i < count; ++i) {
            const double value = std::ldexp(terms[i].mantissa,
                                             terms[i].exponent - commonExponent);
            const double next = sum + value;
            correction += std::abs(sum) >= std::abs(value)
                ? (sum - next) + value : (value - next) + sum;
            sum = next;
        }
        return std::ldexp(sum + correction, commonExponent);
    };
    minorX /= minorLength;
    minorY /= minorLength;
    minorZ /= minorLength;
    if (scaledProduct(minorX, majorScale, majorLength, ratio, 1.0).mantissa == 0.0
        && scaledProduct(minorY, majorScale, majorLength, ratio, 1.0).mantissa == 0.0
        && scaledProduct(minorZ, majorScale, majorLength, ratio, 1.0).mantissa == 0.0)
        return;

    double start = staparam;
    double actualSweep = sweep;
    bool closed = false;
    if (endparam == staparam) {
        start = 0.0;
        actualSweep = fullTurn;
        closed = true;
    } else if (fullEllipse) {
        actualSweep = std::copysign(fullTurn, actualSweep);
        closed = true;
    }

    // A tolerance on the direction alone can conceal a very large WCS Z
    // displacement when the axis is large. Ordinary exact XY input keeps the
    // legacy 2D route; any retained tilt/elevation requires 3D vertices.
    const bool planarDefaultXY = extPoint.x == 0.0 && extPoint.y == 0.0
        && extPoint.z > 0.0 && basePoint.z == 0.0 && secPoint.z == 0.0;
    const bool is3d = !planarDefaultXY;
    pol->flags = (closed ? 1 : 0) | (is3d ? 8 : 0);

    const double scaledSegments = static_cast<double>(parts)
        * std::abs(actualSweep) / fullTurn;
    // Bound work before converting to int or adding the open-curve endpoint.
    // This is an internal resource limit, not a DXF format maximum.
    const double requiredSegments = closed
        ? static_cast<double>(std::max(3, parts))
        : std::max(1.0, std::ceil(scaledSegments));
    const int maxSegments = kMaxLWPolylineVertices - (closed ? 0 : 1);
    if (!std::isfinite(requiredSegments) || requiredSegments > maxSegments) {
        pol->flags = 0;
        return;
    }
    const int segments = static_cast<int>(requiredSegments);
    const int vertexCount = closed ? segments : segments + 1;
    for (int i = 0; i < vertexCount; ++i) {
        const double fraction = static_cast<double>(i) / segments;
        const double parameter = start + actualSweep * fraction;
        const double cosine = std::cos(parameter);
        const double sine = std::sin(parameter);
        // Include sine before restoring the exponent: a partial arc can have
        // representable vertices even when the full minor axis is too large.
        const double x = scaledCoordinate(basePoint.x, secPoint.x, minorX,
            majorScale, majorLength, ratio, cosine, sine);
        const double y = scaledCoordinate(basePoint.y, secPoint.y, minorY,
            majorScale, majorLength, ratio, cosine, sine);
        const double z = scaledCoordinate(basePoint.z, secPoint.z, minorZ,
            majorScale, majorLength, ratio, cosine, sine);
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) {
            pol->vertlist.clear();
            pol->vertexcount = 0;
            pol->flags = 0;
            return;
        }
        DRW_Vertex vertex(x, y, z, 0.0);
        if (is3d)
            vertex.flags = 32;
        pol->addVertex(vertex);
    }
    pol->vertexcount = static_cast<int>(pol->vertlist.size());
    pol->layer = this->layer;
    pol->lineType = this->lineType;
    pol->color = this->color;
    pol->lWeight = this->lWeight;
}

void DRW_Trace::applyExtrusion(){
    if (haveExtrusion) {
        calculateAxis(extPoint);
        extrudePoint(extPoint, &basePoint);
        extrudePoint(extPoint, &secPoint);
        extrudePoint(extPoint, &thirdPoint);
        extrudePoint(extPoint, &fourPoint);
    }
}

bool DRW_Trace::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 12:
        thirdPoint.x = reader->getDouble();
        break;
    case 22:
        thirdPoint.y = reader->getDouble();
        break;
    case 32:
        thirdPoint.z = reader->getDouble();
        break;
    case 13:
        fourPoint.x = reader->getDouble();
        break;
    case 23:
        fourPoint.y = reader->getDouble();
        break;
    case 33:
        fourPoint.z = reader->getDouble();
        break;
    default:
        return DRW_Line::parseCode(code, reader);
    }

    return true;
}

void DRW_Trace::resetDwgState() {
    DRW_Line::resetDwgState();
    thirdPoint = DRW_Coord{0.0, 0.0, 0.0};
    fourPoint = DRW_Coord{0.0, 0.0, 0.0};
}

bool DRW_Trace::parseDwg(DRW::Version version, dwgBuffer *buf,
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
    if (!DRW_Entity::parseDwgCommon(version, &bodyProbe, bs)
        || !bodyProbe.isGood())
        return fail();

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    double parsedThickness = 0.0;
    double parsedElevation = 0.0;
    std::array<double, 8> coordinates{};
    DRW_Coord parsedExtrusion{0.0, 0.0, 1.0};
    if (!readBoundedThickness(bodyProbe, bodyEndBit,
                              version > DRW::AC1014, parsedThickness)
        || !readBoundedBitDouble(bodyProbe, bodyEndBit, parsedElevation))
        return fail();
    for (double& coordinate : coordinates) {
        if (!readBoundedRawDouble(bodyProbe, bodyEndBit, coordinate)
            || !std::isfinite(coordinate))
            return fail();
    }
    if (!std::isfinite(parsedThickness)
        || !std::isfinite(parsedElevation)
        || !readBoundedExtrusion(bodyProbe, bodyEndBit,
                                 version > DRW::AC1014, parsedExtrusion)
        || !std::isfinite(parsedExtrusion.x)
        || !std::isfinite(parsedExtrusion.y)
        || !std::isfinite(parsedExtrusion.z))
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, version, objSize, bs,
                               handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(version, &handleProbe, true,
                                       handleEndBit)
        || !handleProbe.isGood())
        return fail();

    thickness = parsedThickness;
    basePoint = DRW_Coord{coordinates[0], coordinates[1], parsedElevation};
    secPoint = DRW_Coord{coordinates[2], coordinates[3], parsedElevation};
    thirdPoint = DRW_Coord{coordinates[4], coordinates[5], parsedElevation};
    fourPoint = DRW_Coord{coordinates[6], coordinates[7], parsedElevation};
    extPoint = parsedExtrusion;
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_Solid::parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs){
    DRW_DBG("\n***************************** parsing Solid *********************************************\n");
    return DRW_Trace::parseDwg(v, buf, bs);
}

bool DRW_3Dface::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 70: {
        const int parsedFlag = reader->getInt32();
        if (parsedFlag < NoEdge || parsedFlag > AllEdges)
            return false;
        invisibleflag = parsedFlag;
        return true;
    }
    default:
        return DRW_Trace::parseCode(code, reader);
    }
}

bool DRW_3Dface::parseDwg(DRW::Version v, dwgBuffer *buf,
                          std::uint32_t bs) {
    DRW_Trace::resetDwgState();
    invisibleflag = 0;
    dwgBuffer *sourceBuf = buf;
    auto fail = [this, sourceBuf]() {
        if (sourceBuf != nullptr)
            sourceBuf->invalidate();
        DRW_Trace::resetDwgState();
        invisibleflag = 0;
        return false;
    };
    if (sourceBuf == nullptr)
        return fail();

    dwgBuffer bodyProbe = sourceBuf->forkIndependent();
    if (!DRW_Entity::parseDwgCommon(v, &bodyProbe, bs)
        || !bodyProbe.isGood())
        return fail();

    const std::uint64_t bodyEndBit = dwgDataEndBit;
    std::array<DRW_Coord, 4> points{};
    std::uint16_t parsedInvisibleFlag = 0;
    if (v < DRW::AC1015) {
        for (DRW_Coord& point : points) {
            if (!readBoundedBitDouble(bodyProbe, bodyEndBit, point.x)
                || !readBoundedBitDouble(bodyProbe, bodyEndBit, point.y)
                || !readBoundedBitDouble(bodyProbe, bodyEndBit, point.z))
                return fail();
        }
        if (!readBoundedBitShort(bodyProbe, bodyEndBit,
                                 parsedInvisibleFlag))
            return fail();
    } else {
        if (!proxyEntityHasBits(bodyProbe, bodyEndBit, 2))
            return fail();
        const bool hasNoFlag = bodyProbe.getBit() != 0;
        const bool zIsZero = bodyProbe.getBit() != 0;
        if (!bodyProbe.isGood()
            || !readBoundedRawDouble(bodyProbe, bodyEndBit, points[0].x)
            || !readBoundedRawDouble(bodyProbe, bodyEndBit, points[0].y))
            return fail();
        if (zIsZero) {
            points[0].z = 0.0;
        } else if (!readBoundedRawDouble(bodyProbe, bodyEndBit,
                                         points[0].z)) {
            return fail();
        }

        if (!readBoundedDefaultDouble(bodyProbe, bodyEndBit, points[0].x,
                                     points[1].x)
            || !readBoundedDefaultDouble(bodyProbe, bodyEndBit, points[0].y,
                                         points[1].y)
            || !readBoundedDefaultDouble(bodyProbe, bodyEndBit, points[0].z,
                                         points[1].z)
            || !readBoundedDefaultDouble(bodyProbe, bodyEndBit, points[1].x,
                                         points[2].x)
            || !readBoundedDefaultDouble(bodyProbe, bodyEndBit, points[1].y,
                                         points[2].y)
            || !readBoundedDefaultDouble(bodyProbe, bodyEndBit, points[1].z,
                                         points[2].z)
            || !readBoundedDefaultDouble(bodyProbe, bodyEndBit, points[2].x,
                                         points[3].x)
            || !readBoundedDefaultDouble(bodyProbe, bodyEndBit, points[2].y,
                                         points[3].y)
            || !readBoundedDefaultDouble(bodyProbe, bodyEndBit, points[2].z,
                                         points[3].z))
            return fail();
        if (hasNoFlag) {
            parsedInvisibleFlag = NoEdge;
        } else if (!readBoundedBitShort(bodyProbe, bodyEndBit,
                                        parsedInvisibleFlag)) {
            return fail();
        }
    }

    for (const DRW_Coord& point : points) {
        if (!std::isfinite(point.x) || !std::isfinite(point.y)
            || !std::isfinite(point.z))
            return fail();
    }
    if (parsedInvisibleFlag > AllEdges)
        return fail();

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, v, objSize, bs, handleEndBit))
        return fail();
    dwgBuffer handleProbe = bodyProbe.forkIndependent();
    if (!DRW_Entity::parseDwgEntHandle(v, &handleProbe, true, handleEndBit)
        || !handleProbe.isGood())
        return fail();

    basePoint = points[0];
    secPoint = points[1];
    thirdPoint = points[2];
    fourPoint = points[3];
    invisibleflag = static_cast<int>(parsedInvisibleFlag);
    *sourceBuf = handleProbe;
    return true;
}

bool DRW_ModelerGeometry::parseDwgHistoryHandleField(
    DRW::Version version, dwgBuffer& buffer, std::uint64_t endBit,
    bool& present, dwgHandle& field,
    DRW_DwgSubrecordRange& fieldSpan) {
    present = false;
    field = dwgHandle{};
    fieldSpan = DRW_DwgSubrecordRange{};
    fieldSpan.m_parseComplete = false;
    if (!buffer.isGood())
        return false;
    const std::uint64_t startBit = currentDwgBit(&buffer);
    if (startBit > endBit)
        return false;
    const std::uint64_t remainingBits = endBit - startBit;
    if (remainingBits == 0u)
        return true;
    if (remainingBits < 8u)
        return false;

    dwgBuffer probe = buffer.forkIndependent();
    dwgHandle parsed;
    // The exposed history identity is 32-bit; do not alias a wider H to
    // an unrelated target (or to null) when publishing the typed entity.
    if (!readBoundedDwgHandle(probe, endBit, 0u, false, parsed)
        || parsed.ref64 > std::numeric_limits<std::uint32_t>::max())
        return false;
    // The history slot's relative origin is not yet qualified. Publishing
    // the encoded offset as an absolute identity can turn 0x60/0x80 into a
    // false null (or associate another object's history). Code 0xE is a
    // project-specific self reference, so it is unqualified here as well.
    if (parsed.code == 0x06u || parsed.code == 0x08u
        || parsed.code == 0x0Au || parsed.code == 0x0Cu
        || parsed.code == 0x0Eu)
        return false;
    const std::uint64_t finishBit = currentDwgBit(&probe);
    if (finishBit < startBit || finishBit > endBit)
        return false;

    DRW_DwgSubrecordRange parsedSpan;
    parsedSpan.m_name = "3dsolid-history-id-handle";
    parsedSpan.m_startBit = startBit;
    parsedSpan.m_bitSize = finishBit - startBit;
    parsedSpan.m_version = version;
    parsedSpan.m_count = 1u;
    parsedSpan.m_parseComplete = true;
    buffer = probe;
    field = parsed;
    fieldSpan = std::move(parsedSpan);
    present = true;
    return true;
}

void DRW_ModelerGeometry::resetDwgState() {
    DRW_Entity::reset();
    m_modelerVersion = 0;
    m_hasDxfModelerFlag = false;
    m_dxfModelerFlag = false;
    m_hasDxfModelerUid = false;
    m_dxfModelerUid.clear();
    m_dxfRetainedModelerUidBytes = 0u;
    m_dwgSourceVersion = DRW::UNKNOWNV;
    m_bodyBitSize = 0;
    m_objectSize = 0;
    m_isEmpty = false;
    m_hasModelerData = false;
    m_modelerDataUnknownBit = false;
    m_hasWireframe = false;
    m_historyHandle = 0;
    m_hasDwgHistoryHandleField = false;
    m_dwgHistoryHandleField = dwgHandle{};
    m_dwgHistoryHandleFieldSpan = DRW_DwgSubrecordRange{};
    m_dwgHistoryHandleFieldSpan.m_parseComplete = false;
    m_rawBytes.clear();
    m_dwgAcisPayload.clear();
    m_dxfPayloadChunks.clear();
    m_payloadRanges.clear();
    m_wireframe = DRW_AcisBrep();
    m_wireframeDecoded = false;
}

bool DRW_ModelerGeometry::parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs){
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

    dwgBuffer probe = sourceBuf->forkIndependent();
    dwgBuffer stringProbe = sourceBuf->forkIndependent();
    dwgBuffer *stringStream = v > DRW::AC1018 ? &stringProbe : nullptr;
    bool ret = DRW_Entity::parseDwg(v, &probe, stringStream, bs);
    if (!ret)
        return fail();
    DRW_DBG("\n***************************** parsing modeler geometry ******************\n");

    std::uint64_t bodyEndBit = 0;
    if (!entityBodyDataEndBit(
            stringStream != nullptr ? *stringStream : probe,
            v, objSize, bodyEndBit))
        return fail();
    const std::uint64_t sourceEndBit = proxyEntityEndBit(*sourceBuf, 0);
    if ((v >= DRW::AC1015 && objSize == 0) || bodyEndBit > sourceEndBit
        || currentDwgBit(&probe) > bodyEndBit)
        return fail();
    bool parsedIsEmpty = false;
    bool parsedUnknownBit = false;
    std::uint16_t parsedModelerVersion = 0;
    if (!readBoundedBit(probe, bodyEndBit, parsedIsEmpty)
        || !readBoundedBit(probe, bodyEndBit, parsedUnknownBit))
        return fail();
    const bool parsedHasModelerData = !parsedIsEmpty;
    if (parsedHasModelerData
        && !readBoundedBitShort(probe, bodyEndBit, parsedModelerVersion))
        return fail();
    // ODA v5.4.1 §20.4.41 defines only modeler versions 1 and 2. The
    // version field is absent for an empty ACIS body, so keep that case
    // distinct instead of treating its default zero as malformed. R2013+
    // entities with hasDsData store their SAB in AcDb:AcDsPrototype_1b;
    // their entity-local BS is not the external carrier's format version
    // (e.g. LibreDWG traces a local AC1027 sample as 168 before associating
    // its ACIS BinaryFile record). Do not reject an otherwise valid external-
    // payload entity for that value; once linked, the SAB signature supplies
    // the effective modeler version while m_rawBytes retains the frame.
    if (parsedHasModelerData
        && parsedModelerVersion != 1 && parsedModelerVersion != 2
        && !(v > DRW::AC1024 && hasDsData))
        return fail();
    if (!probe.isGood() || (stringStream != nullptr && !stringStream->isGood()))
        return fail();

    // ODA v5.4.1 §20.4.41: modeler version 1 stores SAT in length-prefixed
    // blocks; modeler version 2 carries an inline ACIS file. AC1018/R2004,
    // AC1021/R2007, and AC1024/R2010 layouts have separate bounded entity
    // bodies that may contain following wireframe fields. Other versions and
    // ambiguous/incomplete carriers stay opaque; never treat the remainder
    // of a DWG frame as ACIS data.
    const std::uint64_t modelerPayloadStartBit = currentDwgBit(&probe);
    std::vector<std::uint8_t> parsedInlineAcisPayload;
    std::vector<DRW_ModelerPayloadRange> parsedAcisPayloadRanges;
    bool hasParsedAcisPayload = false;
    bool parsedHasWireframe = false;
    bool parsedWireframePresence = false;
    const auto readWireframePresenceAt = [&](std::uint64_t startBit) {
        dwgBuffer wireframeProbe = sourceBuf->forkIndependent();
        if (!wireframeProbe.setPosition(startBit >> 3))
            return false;
        wireframeProbe.setBitPos(static_cast<std::uint8_t>(startBit & 7u));
        if (!wireframeProbe.isGood())
            return false;
        bool value = false;
        if (!readBoundedBit(wireframeProbe, bodyEndBit, value))
            return false;
        parsedHasWireframe = value;
        return true;
    };
    static constexpr std::uint8_t sabAcisEndMarker[] = {
        0x0E, 0x03, 'E', 'n', 'd', 0x0E, 0x02, 'o', 'f',
        0x0E, 0x04, 'A', 'C', 'I', 'S', 0x0D, 0x04,
        'd', 'a', 't', 'a'};
    static constexpr std::uint8_t sabHeaderSignature[] = {
        'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i', 'l', 'e'};
    try {
        if ((v == DRW::AC1018 || v == DRW::AC1021 || v == DRW::AC1024)
            && parsedHasModelerData
            && parsedModelerVersion == 2
            && matchesDwgBytePatternAt(*sourceBuf, modelerPayloadStartBit,
                                       bodyEndBit, sabHeaderSignature,
                                       sizeof(sabHeaderSignature))) {
            std::size_t markerCount = 0;
            std::uint64_t markerStartBit = 0;
            if (findUniqueDwgBytePattern(*sourceBuf, modelerPayloadStartBit,
                                         bodyEndBit, sabAcisEndMarker,
                                         sizeof(sabAcisEndMarker), markerCount,
                                         markerStartBit)
                && markerCount == 1) {
                const std::uint64_t markerBits =
                    static_cast<std::uint64_t>(sizeof(sabAcisEndMarker)) * 8u;
                const std::uint64_t payloadEndBit = markerStartBit + markerBits;
                if (payloadEndBit >= markerStartBit
                    && copyDwgBitRange(*sourceBuf, modelerPayloadStartBit,
                                       payloadEndBit,
                                       parsedInlineAcisPayload)
                    && !parsedInlineAcisPayload.empty()) {
                    DRW_ModelerPayloadRange parsedInlineAcisRange;
                    parsedInlineAcisRange.m_kind =
                        DRW_ModelerPayloadRange::Kind::Sab;
                    parsedInlineAcisRange.m_section =
                        DRW_ModelerPayloadRange::Section::Body;
                    parsedInlineAcisRange.m_offset = static_cast<std::size_t>(
                        modelerPayloadStartBit >> 3);
                    parsedInlineAcisRange.m_bitOffset =
                        static_cast<std::uint8_t>(modelerPayloadStartBit & 7u);
                    parsedInlineAcisRange.m_length =
                        parsedInlineAcisPayload.size();
                    parsedInlineAcisRange.m_consistency =
                        DRW_ModelerPayloadRange::Consistency::Exact;
                    parsedInlineAcisRange.m_confidence =
                        DRW_ModelerPayloadRange::Confidence::Marker;
                    parsedInlineAcisRange.m_markerText =
                        "End-of-ACIS-data (tagged SAB marker; AC1018/AC1021/AC1024)";
                    parsedAcisPayloadRanges.push_back(
                        std::move(parsedInlineAcisRange));
                    hasParsedAcisPayload = true;
                    parsedWireframePresence = readWireframePresenceAt(
                        payloadEndBit);
                }
            }
        }

        if ((v == DRW::AC1015 || v == DRW::AC1018)
            && parsedHasModelerData
            && parsedModelerVersion == 1) {
            dwgBuffer satProbe = probe.forkIndependent();
            std::vector<std::uint8_t> satPayload;
            std::vector<DRW_ModelerPayloadRange> satRanges;
            bool terminated = false;
            std::size_t blockCount = 0;
            while (currentDwgBit(&satProbe) < bodyEndBit) {
                std::int32_t blockSize = 0;
                if (!readBoundedBitLong(satProbe, bodyEndBit, blockSize))
                    break;
                if (blockSize == 0) {
                    terminated = true;
                    break;
                }
                if (blockSize < 0 || blockCount >= kMaxDwgSatV1Blocks)
                    break;
                const std::size_t byteCount =
                    static_cast<std::size_t>(blockSize);
                const std::uint64_t dataStartBit = currentDwgBit(&satProbe);
                if (satPayload.size() > DRW::kMaxDxfBinaryPayloadBytes
                    || byteCount > DRW::kMaxDxfBinaryPayloadBytes
                        - satPayload.size()
                    || dataStartBit > bodyEndBit
                    || static_cast<std::uint64_t>(byteCount)
                        > (bodyEndBit - dataStartBit) / 8u)
                    break;

                satPayload.reserve(satPayload.size() + byteCount);
                for (std::size_t i = 0; i < byteCount; ++i) {
                    std::uint8_t value = 0;
                    if (!readBoundedRawChar8(satProbe, bodyEndBit, value)) {
                        satPayload.clear();
                        satRanges.clear();
                        blockCount = kMaxDwgSatV1Blocks;
                        break;
                    }
                    if (value > 0x20u && value <= 0x7Eu)
                        value = static_cast<std::uint8_t>(0x9Fu - value);
                    if (value == '\t')
                        value = ' ';
                    satPayload.push_back(value);
                }
                if (blockCount >= kMaxDwgSatV1Blocks)
                    break;

                DRW_ModelerPayloadRange range;
                range.m_kind = DRW_ModelerPayloadRange::Kind::Sat;
                range.m_section = DRW_ModelerPayloadRange::Section::Body;
                range.m_offset = static_cast<std::size_t>(dataStartBit >> 3);
                range.m_bitOffset =
                    static_cast<std::uint8_t>(dataStartBit & 7u);
                range.m_length = byteCount;
                range.m_declaredByteSize = byteCount;
                range.m_consistency =
                    DRW_ModelerPayloadRange::Consistency::Exact;
                range.m_confidence =
                    DRW_ModelerPayloadRange::Confidence::DeclaredSize;
                range.m_markerText = "ODA v5.4.1 §20.4.41 SAT v1 block";
                satRanges.push_back(std::move(range));
                ++blockCount;
            }
            if (terminated && !satPayload.empty() && !satRanges.empty()) {
                parsedInlineAcisPayload = std::move(satPayload);
                parsedAcisPayloadRanges = std::move(satRanges);
                hasParsedAcisPayload = true;
                // ODA v5.4.1 §20.4.41 places the common wireframe-presence
                // bit after the bounded SAT-v1 block sequence. Retain only
                // the presence flag here; wireframe records and transforms
                // remain opaque and must not be inferred from SAT geometry.
                parsedWireframePresence = readWireframePresenceAt(
                    currentDwgBit(&satProbe));
            }
        }
    } catch (...) {
        // Exact extraction is optional: an allocation failure must not turn
        // an otherwise valid typed entity into a failed DWG read.
        parsedInlineAcisPayload.clear();
        parsedAcisPayloadRanges.clear();
        hasParsedAcisPayload = false;
    }

    std::uint64_t handleEndBit = 0;
    if (!dwgHandleStreamEndBit(*sourceBuf, v, objSize, bs, handleEndBit))
        return fail();
    // R13-R2004 modeler bodies contain opaque ACIS/SAT data between this
    // header and the common handles. Do not interpret that payload: jump to
    // the bounded object-data end exactly as the surface/proxy readers do.
    dwgBuffer handleProbe = sourceBuf->forkIndependent();
    if (v <= DRW::AC1018) {
        if (!handleProbe.setPosition(bodyEndBit >> 3))
            return fail();
        handleProbe.setBitPos(static_cast<std::uint8_t>(bodyEndBit & 7u));
        if (!handleProbe.isGood())
            return fail();
    }
    ret = DRW_Entity::parseDwgEntHandle(v, &handleProbe, true, handleEndBit);
    if (!ret || !handleProbe.isGood())
        return fail();
    std::uint32_t parsedHistoryHandle = 0;
    dwgHandle parsedHistoryHandleField;
    DRW_DwgSubrecordRange parsedHistoryHandleFieldSpan;
    parsedHistoryHandleFieldSpan.m_parseComplete = false;
    bool hasParsedHistoryHandleField = false;
    if (eType == DRW::E3DSOLID && v > DRW::AC1018) {
        if (!parseDwgHistoryHandleField(
                v, handleProbe, handleEndBit, hasParsedHistoryHandleField,
                parsedHistoryHandleField, parsedHistoryHandleFieldSpan))
            return fail();
        if (hasParsedHistoryHandleField) {
            parsedHistoryHandle = parsedHistoryHandleField.ref;
            DRW_DBG(" 3DSOLID history Handle: ");
            DRW_DBGHL(parsedHistoryHandleField.code,
                      parsedHistoryHandleField.size,
                      parsedHistoryHandleField.ref);
            DRW_DBG("\n");
            DRW_DBG(" 3DSOLID history H span bits: ");
            DRW_DBG(parsedHistoryHandleFieldSpan.m_startBit);
            DRW_DBG(".. ");
            DRW_DBG(parsedHistoryHandleFieldSpan.m_startBit
                    + parsedHistoryHandleFieldSpan.m_bitSize);
            DRW_DBG(" (size ");
            DRW_DBG(parsedHistoryHandleFieldSpan.m_bitSize);
            DRW_DBG(")\n");
        }
    } else if ((eType == DRW::REGION || eType == DRW::BODY)
               && v > DRW::AC1018) {
        // The history slot for these families is not yet independently
        // qualified. Retain the raw frame and record any bits beyond byte
        // alignment as an unclassified tail, without interpreting them as H.
        const std::uint64_t startBit = currentDwgBit(&handleProbe);
        if (startBit > handleEndBit)
            return fail();
        const std::uint64_t alignmentBits = (8u - (startBit & 7u)) & 7u;
        if (handleEndBit - startBit > alignmentBits) {
            parsedHistoryHandleFieldSpan.m_startBit = startBit;
            parsedHistoryHandleFieldSpan.m_bitSize = handleEndBit - startBit;
            parsedHistoryHandleFieldSpan.m_version = v;
        }
    }

    if (handleProbe.size() > std::numeric_limits<std::uint32_t>::max())
        return fail();
    m_bodyBitSize = bs;
    m_objectSize = static_cast<std::uint32_t>(probe.size());
    m_isEmpty = parsedIsEmpty;
    m_hasModelerData = parsedHasModelerData;
    m_modelerDataUnknownBit = parsedUnknownBit;
    m_modelerVersion = parsedModelerVersion;
    if (parsedWireframePresence)
        m_hasWireframe = parsedHasWireframe;
    m_historyHandle = parsedHistoryHandle;
    m_hasDwgHistoryHandleField = hasParsedHistoryHandleField;
    m_dwgHistoryHandleField = parsedHistoryHandleField;
    m_dwgHistoryHandleFieldSpan = std::move(parsedHistoryHandleFieldSpan);
    if (hasParsedAcisPayload) {
        m_payloadRanges = std::move(parsedAcisPayloadRanges);
        m_dwgAcisPayload = std::move(parsedInlineAcisPayload);
        m_dwgSourceVersion = v;
        if ((v == DRW::AC1015 || v == DRW::AC1018)
            && m_modelerVersion == 1) {
            DRW_DBG("  SAT v1 payload bytes: ");
            DRW_DBG(m_dwgAcisPayload.size());
            DRW_DBG(" unknown bit: ");
            DRW_DBG(m_modelerDataUnknownBit);
            DRW_DBG("\n");
        }
    } else if ((v == DRW::AC1015 || v == DRW::AC1018)
               && parsedModelerVersion == 1) {
        DRW_DBG("  SAT v1 payload was not exactly bounded\n");
    }
    *sourceBuf = handleProbe;
    return true;
}
