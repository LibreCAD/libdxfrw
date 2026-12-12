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

#include "drw_objects_detail.h"

using drw_detail::Kind;
using drw_detail::appendRawBits;
using drw_detail::currentObjectDwgBit;
using drw_detail::dictionaryWireLayout;
using drw_detail::hasGeoDataCivilTail;
using drw_detail::hasLegacyPlotViewName;
using drw_detail::hasSupportedCadValueFormatFlags;
using drw_detail::kMaxCadValueBytes;
using drw_detail::makeRefW;
using drw_detail::objectBodyFitsSize;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;
using drw_detail::validDictionaryHardOwner;
using drw_detail::validUnsignedBitShort;
using drw_detail::writeHandleWithCode;

namespace {

// A no-tail target cannot represent a source CIVIL tail. Also catch callers
// that populated its public fields without setting m_present, so down-target
// export never silently discards source data.
bool geoDataCivilTailHasUnrepresentedData(
    const DRW_GeoCivilTail& tail) noexcept {
    return tail.m_present || !tail.m_hasCivilData || tail.m_reservedFlag1
        || std::any_of(tail.m_referenceCoordinates.cbegin(),
                       tail.m_referenceCoordinates.cend(),
                       [](double value) { return value != 0.0; })
        || std::any_of(tail.m_reservedLongs.cbegin(),
                       tail.m_reservedLongs.cend(),
                       [](std::int32_t value) { return value != 0; })
        || std::any_of(tail.m_reservedCoordinates.cbegin(),
                       tail.m_reservedCoordinates.cend(),
                       [](double value) { return value != 0.0; })
        || tail.m_reservedFlag2 || tail.m_northDirectionDegrees != 0.0
        || tail.m_northDirectionRadians != 0.0
        || tail.m_scaleEstimationMethod != 1
        || tail.m_userSpecifiedScaleFactor != 1.0
        || tail.m_enableSeaLevelCorrection || tail.m_seaLevelElevation != 0.0
        || tail.m_coordinateProjectionRadius != 0.0;
}

enum class CadValueWireContext {
    Table,
    Field,
};

bool hasCadValuePayload(DRW::Version version, const DRW_CadValue& value,
                        CadValueWireContext context) {
    return context == CadValueWireContext::Field
        ? value.hasDwgFieldPayload(version)
        : value.hasDwgPayload(version);
}

} // namespace

bool DRW_Layout::encodeDwg(DRW::Version version, dwgBufferW *buf,
                            dwgBufferW *strBuf,
                            dwgBufferW *handleBuf) const {
    const auto finiteCoord = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (buf == nullptr
        || viewportCount < 0
        || viewportCount > kMaxViewportCount
        || viewportHandles.size()
            != static_cast<std::size_t>(viewportCount)
        || !dwgSafety::validReactorCount(numReactors)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1
        || !validUnsignedBitShort(plotLayoutFlags)
        || !validUnsignedBitShort(paperUnits)
        || !validUnsignedBitShort(plotRotation)
        || !validUnsignedBitShort(plotType)
        || !validUnsignedBitShort(scaleType)
        || !validUnsignedBitShort(layoutFlags)
        || !validUnsignedBitShort(orthoViewType)
        || (version >= DRW::AC1018
            && (!validUnsignedBitShort(shadePlotMode)
                || !validUnsignedBitShort(shadePlotResLevel)
                || !validUnsignedBitShort(shadePlotCustomDPI)))
        || !std::isfinite(marginLeft) || !std::isfinite(marginBottom)
        || !std::isfinite(marginRight) || !std::isfinite(marginTop)
        || !std::isfinite(paperWidth) || !std::isfinite(paperHeight)
        || !std::isfinite(plotOriginX) || !std::isfinite(plotOriginY)
        || !std::isfinite(windowMinX) || !std::isfinite(windowMinY)
        || !std::isfinite(windowMaxX) || !std::isfinite(windowMaxY)
        || !std::isfinite(realWorldUnits) || !std::isfinite(drawingUnits)
        || !std::isfinite(scaleFactor)
        || !std::isfinite(paperImageOriginX)
        || !std::isfinite(paperImageOriginY)
        || !finiteCoord(ucsOrigin)
        || !std::isfinite(limMinX) || !std::isfinite(limMinY)
        || !std::isfinite(limMaxX) || !std::isfinite(limMaxY)
        || !finiteCoord(insPoint) || !finiteCoord(ucsXAxis)
        || !finiteCoord(ucsYAxis) || !std::isfinite(elevation)
        || !finiteCoord(extMin) || !finiteCoord(extMax))
        return false;
    dwgBufferW *const stringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : buf;
    // R2000/R2004 keep the handle stream in the same object frame, but the
    // writer stages it separately so objSize can stop at the data boundary
    // before finishObject appends the tail. R2007+ uses the same buffer split.
    dwgBufferW *const handleDest = (handleBuf != nullptr && version > DRW::AC1014)
        ? handleBuf : buf;

    const bool separateStrings = stringDest != buf;
    const bool separateHandles = handleDest != buf && handleDest != stringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *buf;
        if (separateStrings)
            stagedStrings = *stringDest;
        if (separateHandles)
            stagedHandles = *handleDest;

        dwgBufferW *const bodyOut = &stagedBody;
        dwgBufferW *const stringOut = separateStrings
            ? &stagedStrings : bodyOut;
        dwgBufferW *const handleOut = handleDest == buf ? bodyOut
            : handleDest == stringDest ? stringOut : &stagedHandles;

        // --- PLOTSETTINGS prefix ---
        stringOut->putVariableText(version, pageSetupName);
        stringOut->putVariableText(version, printerConfig);
        bodyOut->putBitShort(static_cast<std::uint16_t>(plotLayoutFlags));
        bodyOut->putBitDouble(marginLeft);
        bodyOut->putBitDouble(marginBottom);
        bodyOut->putBitDouble(marginRight);
        bodyOut->putBitDouble(marginTop);
        bodyOut->putBitDouble(paperWidth);
        bodyOut->putBitDouble(paperHeight);
        stringOut->putVariableText(version, paperSize);
        bodyOut->putBitDouble(plotOriginX);
        bodyOut->putBitDouble(plotOriginY);
        bodyOut->putBitShort(static_cast<std::uint16_t>(paperUnits));
        bodyOut->putBitShort(static_cast<std::uint16_t>(plotRotation));
        bodyOut->putBitShort(static_cast<std::uint16_t>(plotType));
        bodyOut->putBitDouble(windowMinX);
        bodyOut->putBitDouble(windowMinY);
        bodyOut->putBitDouble(windowMaxX);
        bodyOut->putBitDouble(windowMaxY);

        if (hasLegacyPlotViewName(version)) {
            // R13-R2000: plotViewName precedes scale fields.
            stringOut->putVariableText(version, plotViewName);
        }

        bodyOut->putBitDouble(realWorldUnits);
        bodyOut->putBitDouble(drawingUnits);
        stringOut->putVariableText(version, currentStyleSheet);
        bodyOut->putBitShort(static_cast<std::uint16_t>(scaleType));
        bodyOut->putBitDouble(scaleFactor);
        bodyOut->putBitDouble(paperImageOriginX);
        bodyOut->putBitDouble(paperImageOriginY);

        if (version >= DRW::AC1018) {  // R2004+
            bodyOut->putBitShort(static_cast<std::uint16_t>(shadePlotMode));
            bodyOut->putBitShort(static_cast<std::uint16_t>(shadePlotResLevel));
            bodyOut->putBitShort(static_cast<std::uint16_t>(shadePlotCustomDPI));
        }

        // --- LAYOUT-specific fields ---
        stringOut->putVariableText(version, name);
        bodyOut->putBitLong(tabOrder);
        bodyOut->putBitShort(static_cast<std::uint16_t>(layoutFlags));
        bodyOut->put3BitDouble(ucsOrigin);
        bodyOut->putRawDouble(limMinX);
        bodyOut->putRawDouble(limMinY);
        bodyOut->putRawDouble(limMaxX);
        bodyOut->putRawDouble(limMaxY);
        bodyOut->put3BitDouble(insPoint);
        bodyOut->put3BitDouble(ucsXAxis);
        bodyOut->put3BitDouble(ucsYAxis);
        bodyOut->putBitDouble(elevation);
        bodyOut->putBitShort(static_cast<std::uint16_t>(orthoViewType));
        bodyOut->put3BitDouble(extMin);
        bodyOut->put3BitDouble(extMax);

        if (version >= DRW::AC1018) {
            // Match the BL representation confirmed by the AC1024 source-sample
            // trace and LibreDWG FIELD_BL. ODA v5.4.1 §20.4.84 says RL; that
            // published field-type discrepancy is documented at the reader above.
            bodyOut->putBitLong(viewportCount);
        }

        // --- Handle stream ---
        // Common prefix (parentHandle + reactors + xdic) FIRST, matching the
        // post-PR-2 parser's readCommonObjectHandles call ordering.
        putCommonObjectHandlePrefix(
            handleOut, static_cast<std::uint32_t>(parentHandle), numReactors, xDictFlag,
            &reactorHandles, xDictHandle);

        // Type-specific tail per ODA §20.4.84.  plotViewHandle and shadePlotHandle
        // are gated on the same version branches as the parser.
        if (version >= DRW::AC1018) {
            // ODA §20.4.84 defines plot view as a hard pointer; the following
            // Visual Style/ShadePlot reference is a soft pointer.
            handleOut->putHandle(writeHandleWithCode(
                plotViewHandle, DRW::DwgHardPointer)); // plotview
        }
        if (version > DRW::AC1018) {
            handleOut->putHandle(writeHandleWithCode(
                shadePlotHandle, DRW::DwgSoftPointer)); // shadeplot
        }
        handleOut->putHandle(writeHandleWithCode(
            paperSpaceBlockRecordHandle, DRW::DwgSoftPointer));
        handleOut->putHandle(writeHandleWithCode(
            lastActiveViewportHandle, DRW::DwgSoftPointer));
        handleOut->putHandle(writeHandleWithCode(
            baseUcsHandle, DRW::DwgHardPointer));
        handleOut->putHandle(writeHandleWithCode(
            namedUcsHandle, DRW::DwgHardPointer));

        if (version >= DRW::AC1018) {
            for (std::int32_t i = 0; i < viewportCount; ++i) {
                std::uint32_t ref = (i < static_cast<std::int32_t>(viewportHandles.size()))
                    ? viewportHandles[static_cast<size_t>(i)]
                    : 0;
                handleOut->putHandle(makeRefW(ref, DRW::DwgSoftPointer));
            }
        }
        if (!stagedBody.isGood() || !stringOut->isGood()
            || !handleOut->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateStrings)
            stringDest->swap(stagedStrings);
        if (separateHandles)
            handleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

// DICTIONARY (AcDbDictionary) encoder — ODA §20.4.44.  Inverts parseDwg
// above.  Body: numItems BL + (AC1014 RC=0 OR AC1015+ cloning BS +
// hardOwner RC) + per-entry name TV.  Handle stream: common prefix
// (parent + reactors + xdic) + per-entry soft-owner handle.  hardOwner
// affects DXF entry groups, not the DWG item-handle code.
bool DRW_Dictionary::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                dwgBufferW *strBuf,
                                dwgBufferW *handleBuf) const {
    return encodeDwgImpl(version, buf, strBuf, handleBuf, false);
}

bool DRW_Dictionary::isDwgPayloadValidImpl(
    DRW::Version version, bool withDefaultHandle) const noexcept {
    const auto layout = dictionaryWireLayout(version, withDefaultHandle);
    if (m_entries.size() > DRW_Dictionary::kMaxEntries ||
        !validDictionaryHardOwner(hardOwner) ||
        !dwgSafety::validReactorCount(numReactors) ||
        reactorHandles.size() > dwgSafety::MaxReactorCount || xDictFlag > 1 ||
        (layout.hasCloning && !validUnsignedBitShort(cloning))) {
        return false;
    }
    return std::all_of(m_entries.cbegin(), m_entries.cend(),
                       [](const Entry &entry) {
                         return !entry.m_name.empty();
                       });
}

bool DRW_Dictionary::isDwgPayloadValid(DRW::Version version) const noexcept {
    return isDwgPayloadValidImpl(version, false);
}

std::uint8_t DRW_Dictionary::dwgItemHandleCode() const noexcept {
    // ODA §20.4.44 defines DICTIONARY itemhandles as soft-owner handles.
    // hardOwner controls the DXF entry ownership policy (350/360), not this
    // DWG handle-stream field's wire code.
    return DRW::DwgSoftOwnership;
}

bool DRW_Dictionary::encodeDwgImpl(DRW::Version version, dwgBufferW *buf,
                                   dwgBufferW *strBuf,
                                   dwgBufferW *handleBuf,
                                   bool withDefaultHandle,
                                   bool typedLegacyNulls) const {
    if (buf == nullptr || !isDwgPayloadValidImpl(version, withDefaultHandle))
        return false;
    const auto layout = dictionaryWireLayout(version, withDefaultHandle);
    dwgBufferW *const stringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : buf;
    dwgBufferW *const handleDest =
        (handleBuf != nullptr && version > DRW::AC1014) ? handleBuf : buf;

    const bool separateStrings = stringDest != buf;
    const bool separateHandles = handleDest != buf && handleDest != stringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *buf;
        if (separateStrings)
            stagedStrings = *stringDest;
        if (separateHandles)
            stagedHandles = *handleDest;

        dwgBufferW *const bodyOut = &stagedBody;
        dwgBufferW *const stringOut = separateStrings
            ? &stagedStrings : bodyOut;
        dwgBufferW *const handleOut = handleDest == buf ? bodyOut
            : handleDest == stringDest ? stringOut : &stagedHandles;

        const std::int32_t numItems =
            static_cast<std::int32_t>(m_entries.size());
        bodyOut->putBitLong(numItems);
        if (layout.hasCloning)
            bodyOut->putBitShort(static_cast<std::uint16_t>(cloning));
        if (layout.hasHardOwner)
            bodyOut->putRawChar8(static_cast<std::uint8_t>(hardOwner));
        for (const auto& e : m_entries) {
            stringOut->putVariableText(version, e.m_name);
        }

        // Object handle prefix (owner offset + absolute reactors/xdictionary)
        // must precede per-entry handles per ODA §20.4.44.
        putCommonObjectHandlePrefix(
            handleOut, static_cast<std::uint32_t>(parentHandle), numReactors,
            xDictFlag, &reactorHandles, xDictHandle, DRW::DwgSoftPointer,
            version >= DRW::AC1018
                || (version == DRW::AC1015 && typedLegacyNulls),
            version == DRW::AC1015 && typedLegacyNulls);
        for (const auto& e : m_entries) {
            handleOut->putHandle(makeRefW(e.m_handle, dwgItemHandleCode()));
        }
        if (!bodyOut->isGood() || !stringOut->isGood()
            || !handleOut->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateStrings)
            stringDest->swap(stagedStrings);
        if (separateHandles)
            handleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

// RASTERVARIABLES (AcDbRasterVariables) encoder — ODA §20.4.91.  Inverts
// parseDwg above.  Body: classVersion BL + frame BS + quality BS + units BS.
// Handle stream: common prefix only (no type-specific handles).
bool DRW_RasterVariables::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                     dwgBufferW *strBuf,
                                     dwgBufferW *handleBuf) const {
    if (buf == nullptr || !dwgSafety::validReactorCount(numReactors)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1
        || m_classVersion < 0 || m_classVersion > 10
        || (m_imageFrame != 0 && m_imageFrame != 1)
        || (m_imageQuality != 0 && m_imageQuality != 1)
        || m_units < 0 || m_units > 8)
        return false;
    DRW_UNUSED(strBuf);
    try {
        dwgBufferW stagedBody = *buf;
        const bool separateHandles = handleBuf != nullptr
            && handleBuf != buf && version > DRW::AC1014;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *handleBuf;
        dwgBufferW *hb = separateHandles ? &stagedHandles : &stagedBody;

        stagedBody.putBitLong(static_cast<std::int32_t>(m_classVersion));
        stagedBody.putBitShort(static_cast<std::uint16_t>(m_imageFrame));
        stagedBody.putBitShort(static_cast<std::uint16_t>(m_imageQuality));
        stagedBody.putBitShort(static_cast<std::uint16_t>(m_units));

        // Common handle prefix (parentHandle + reactors + xdic).
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), numReactors,
            xDictFlag, &reactorHandles, xDictHandle);
        if (!stagedBody.isGood() || !hb->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateHandles)
            handleBuf->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

// SORTENTSTABLE (AcDbSortentsTable) encoder — ODA §20.4.93.  Inverts
// parseDwg above.  Layout: numEntries BL + N sort handles (INLINE in body
// via getOffsetHandle in the parser), then common handle prefix
// (parent + reactors + xdic), then block-owner handle, then N entity handles.
//
// The parser reads sort handles via `buf->getOffsetHandle` BEFORE the
// common prefix — so we must mirror that by emitting them inline in the
// body section, not in the handle stream tail.
bool DRW_SortEntsTable::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                   dwgBufferW *strBuf,
                                   dwgBufferW *handleBuf) const {
    if (buf == nullptr || !dwgSafety::validReactorCount(numReactors)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1
        || m_blockOwnerHandle == DRW::NoHandle
        || m_sortHandles.size() != m_entityHandles.size()
        || m_entityHandles.size() > kMaxEntries)
        return false;
    if (std::any_of(m_entityHandles.cbegin(), m_entityHandles.cend(),
                    [](std::uint32_t handle) {
                        return handle == DRW::NoHandle;
                    }))
        return false;
    DRW_UNUSED(strBuf);
    try {
        dwgBufferW stagedBody = *buf;
        const bool separateHandles = handleBuf != nullptr
            && handleBuf != buf && version > DRW::AC1014;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *handleBuf;
        dwgBufferW *hb = separateHandles ? &stagedHandles : &stagedBody;

        const std::size_t entryCount = m_entityHandles.size();
        stagedBody.putBitLong(static_cast<std::int32_t>(entryCount));

        // Sort handles — emitted inline in body to match parser's
        // `buf->getOffsetHandle(handle)` reads (pre-common-prefix).
        for (std::size_t i = 0; i < entryCount; ++i) {
            stagedBody.putHandle(makeRefW(
                m_sortHandles[i],
                DRW::DwgNullReference));
        }

        // Common handle prefix.
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), numReactors,
            xDictFlag, &reactorHandles, xDictHandle);

        // Block-owner handle (soft pointer to the parent BlockRecord).
        hb->putHandle(makeRefW(m_blockOwnerHandle, DRW::DwgSoftPointer));

        // Entity handles have the same exact count as the inline sort handles.
        for (std::size_t i = 0; i < entryCount; ++i) {
            hb->putHandle(makeRefW(
                m_entityHandles[i],
                DRW::DwgSoftPointer));
        }
        if (!stagedBody.isGood() || !hb->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateHandles)
            handleBuf->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

// SPATIAL_FILTER (AcDbSpatialFilter) encoder — ODA §20.4.94 / libreDWG
// dwg2.spec DWG_OBJECT(SPATIAL_FILTER).  Inverts parseDwg above.  Body order:
// point-count BS + N 2RD points + 3BD normal + 3BD origin + display-boundary BS
// + (front/back) clip flags BS + optional clip distances BD + two 4x3 BD
// transform matrices, THEN the common handle prefix (START_OBJECT_HANDLE_STREAM)
// LAST.  For AC1015/AC1018 the handle stream is inline (hb == buf), so writing
// the common prefix first would interleave its bits into the body BitShort the
// parser expects.
bool DRW_SpatialFilter::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                   dwgBufferW *strBuf,
                                   dwgBufferW *handleBuf) const {
    if (buf == nullptr || m_boundaryPoints.size() > kMaxBoundaryPoints
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    const auto finite2 = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y);
    };
    if (!std::all_of(m_boundaryPoints.begin(), m_boundaryPoints.end(), finite2)
        || !finite(m_normal) || !finite(m_origin)
        || (m_clipFrontPlane && !std::isfinite(m_frontDistance))
        || (m_clipBackPlane && !std::isfinite(m_backDistance))
        || !std::all_of(m_inverseInsertTransform.begin(),
                        m_inverseInsertTransform.end(),
                        [](double value) { return std::isfinite(value); })
        || !std::all_of(m_insertTransform.begin(), m_insertTransform.end(),
                        [](double value) { return std::isfinite(value); })) {
        return false;
    }
    DRW_UNUSED(strBuf);
    try {
        dwgBufferW stagedBody = *buf;
        const bool separateHandles = handleBuf != nullptr
            && handleBuf != buf && version > DRW::AC1014;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *handleBuf;
        dwgBufferW *hb = separateHandles ? &stagedHandles : &stagedBody;

        const std::uint16_t pointCount =
            static_cast<std::uint16_t>(m_boundaryPoints.size());
        stagedBody.putBitShort(pointCount);
        for (const auto& p : m_boundaryPoints)
            stagedBody.put2RawDouble(p);

        stagedBody.put3BitDouble(m_normal);
        stagedBody.put3BitDouble(m_origin);
        stagedBody.putBitShort(m_displayBoundary ? 1 : 0);
        stagedBody.putBitShort(m_clipFrontPlane ? 1 : 0);
        if (m_clipFrontPlane)
            stagedBody.putBitDouble(m_frontDistance);
        stagedBody.putBitShort(m_clipBackPlane ? 1 : 0);
        if (m_clipBackPlane)
            stagedBody.putBitDouble(m_backDistance);

        // 4x3 transforms — 12 bit-doubles each.  Pad with 0.0 if the parsed
        // vector is short (defensive: parser always reads exactly 12).
        const auto writeMatrix12 = [&stagedBody](
            const std::vector<double>& matrix) {
            for (size_t i = 0; i < 12; ++i)
                stagedBody.putBitDouble(i < matrix.size() ? matrix[i] : 0.0);
        };
        writeMatrix12(m_inverseInsertTransform);
        writeMatrix12(m_insertTransform);

        // Common handle prefix LAST (matches parser's post-body object handles).
        const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
            ? extensionDictionaryFlag() : 0;
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            effectiveXDictFlag, &reactorHandles, xDictHandle);
        if (!stagedBody.isGood() || !hb->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateHandles)
            handleBuf->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

// GEODATA (AcDbGeoData) encoder — ODA §20.4.78.  Inverts parseDwg below.
// AC1015/AC1018 keep the type-specific host-block handle inline before the
// body.  R2007+ places the common owner/reactor/xDictionary prefix first in
// the deferred handle stream, followed by the host-block handle.
//
// Mesh points + faces follow the object-version body; the target-version-
// gated CIVIL tail follows those arrays for AC1021 and AC1024.
bool DRW_GeoData::encodeDwg(DRW::Version version, dwgBufferW *buf,
                             dwgBufferW *strBuf,
                             dwgBufferW *handleBuf) const {
    const bool writesCivilTail = hasGeoDataCivilTail(version);
    if (buf == nullptr
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1
        || (!writesCivilTail
            && geoDataCivilTailHasUnrepresentedData(m_civilTail)))
        return false;
    if (m_version < 1 || m_version > 3
        || (m_version >= 2
            && (m_coordinatesType < 0 || m_coordinatesType > 3))
        || m_points.size() > static_cast<std::size_t>(kMaxMeshItems)
        || m_faces.size() > static_cast<std::size_t>(kMaxMeshItems))
        return false;
    if ((m_version == 1 && m_scaleEstimationMethod != 1)
        || (m_version >= 2 && (m_scaleEstimationMethod < 1
                               || m_scaleEstimationMethod > 4)))
        return false;
    if (m_version >= 2
        && (m_horizontalUnits < 0 || m_horizontalUnits > 24
            || m_verticalUnits < 0 || m_verticalUnits > 24))
        return false;
    const auto finite = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (!finite(m_designPoint) || !finite(m_referencePoint)
        || !finite(m_upDirection) || !finite(m_northDirection)
        || !std::isfinite(m_horizontalUnitScale)
        || !std::isfinite(m_verticalUnitScale)
        || !std::isfinite(m_userSpecifiedScaleFactor)
        || !std::isfinite(m_seaLevelElevation)
        || !std::isfinite(m_coordinateProjectionRadius)) {
        return false;
    }
    if (writesCivilTail) {
        if (!m_civilTail.m_hasCivilData || m_civilTail.m_reservedFlag1
            || m_civilTail.m_reservedFlag2
            || m_civilTail.m_scaleEstimationMethod < 1
            || m_civilTail.m_scaleEstimationMethod > 4
            || std::any_of(m_civilTail.m_reservedLongs.cbegin(),
                           m_civilTail.m_reservedLongs.cend(),
                           [](std::int32_t value) { return value != 0; })
            || std::any_of(m_civilTail.m_reservedCoordinates.cbegin(),
                           m_civilTail.m_reservedCoordinates.cend(),
                           [](double value) { return value != 0.0; }))
            return false;
        for (const double value : m_civilTail.m_referenceCoordinates) {
            if (!std::isfinite(value))
                return false;
        }
        for (const double value : m_civilTail.m_reservedCoordinates) {
            if (!std::isfinite(value))
                return false;
        }
        if (!std::isfinite(m_civilTail.m_northDirectionDegrees)
            || !std::isfinite(m_civilTail.m_northDirectionRadians)
            || !std::isfinite(m_civilTail.m_userSpecifiedScaleFactor)
            || !std::isfinite(m_civilTail.m_seaLevelElevation)
            || !std::isfinite(m_civilTail.m_coordinateProjectionRadius))
            return false;
    }
    for (const DRW_GeoMeshPoint& point : m_points) {
        if (!finite(point.m_source) || !finite(point.m_destination))
            return false;
    }
    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
    dwgBufferW *const callerHandleDest =
        (handleBuf != nullptr && version > DRW::AC1014)
            ? handleBuf : callerBody;
    const bool separateStrings = callerStringDest != callerBody;
    const bool separateHandles = callerHandleDest != callerBody
        && callerHandleDest != callerStringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
    stagedBody = *callerBody;
    if (separateStrings)
        stagedStrings = *callerStringDest;
    if (separateHandles)
        stagedHandles = *callerHandleDest;

    buf = &stagedBody;
    strBuf = separateStrings ? &stagedStrings : buf;
    handleBuf = separateHandles ? &stagedHandles
        : callerHandleDest == callerStringDest && separateStrings
            ? &stagedStrings : buf;
    dwgBufferW *sb = (strBuf != nullptr && version > DRW::AC1018)
        ? strBuf : buf;
    dwgBufferW *hb = (handleBuf != nullptr && version > DRW::AC1014)
        ? handleBuf : buf;
    // GEODATA keeps its type-specific host-block handle in the body through
    // AC1018; only the common object-handle tail uses the staged buffer there.
    dwgBufferW *hostBuf = (handleBuf != nullptr && version > DRW::AC1018)
        ? handleBuf : buf;

    buf->putBitLong(m_version);
    // AC1015/AC1018 keep the host-block handle inline at this position.
    // R2007+ stores it after the common owner/reactor/xdictionary prefix in
    // the deferred handle stream (ODA §20.4.78).
    if (version <= DRW::AC1018)
        hostBuf->putHandle(makeRefW(m_hostBlockHandle, DRW::DwgSoftPointer));
    // ODA §20.4.78 adds Design coordinate type only for GEODATA object
    // versions 2/3 (AutoCAD 2010+). Version 1 begins directly with the
    // legacy reference-point fields.
    if (m_version >= 2)
        buf->putBitShort(m_coordinatesType);

    if (m_version == 1) {
        buf->put3BitDouble(m_referencePoint);
        buf->putBitLong(m_horizontalUnits);
        buf->put3BitDouble(m_designPoint);
        buf->put3BitDouble(DRW_Coord{0.0, 0.0, 0.0});   // obsolete
        buf->put3BitDouble(m_upDirection);
        // Parser computes angle = pi/2 - bitDouble, then
        // northDirection = (cos(angle), sin(angle), 0).  Round-trip the
        // angle directly by inverting: angle = atan2(north.y, north.x).
        const double angle = std::atan2(m_northDirection.y, m_northDirection.x);
        buf->putBitDouble(M_PI / 2.0 - angle);
        buf->put3BitDouble(DRW_Coord{1.0, 1.0, 1.0});   // obsolete
        sb->putVariableText(version, m_coordinateSystemDefinition);
        sb->putVariableText(version, m_geoRssTag);
        buf->putBitDouble(m_horizontalUnitScale);
        sb->putVariableText(version, std::string());     // obsolete datum
        sb->putVariableText(version, std::string());     // obsolete WKT
    } else if (m_version == 2 || m_version == 3) {
        buf->put3BitDouble(m_designPoint);
        buf->put3BitDouble(m_referencePoint);
        buf->putBitDouble(m_horizontalUnitScale);
        buf->putBitLong(m_horizontalUnits);
        buf->putBitDouble(m_verticalUnitScale);
        buf->putBitLong(m_verticalUnits);
        buf->put3BitDouble(m_upDirection);
        buf->put2RawDouble(m_northDirection);
        buf->putBitLong(m_scaleEstimationMethod);
        buf->putBitDouble(m_userSpecifiedScaleFactor);
        buf->putBit(m_enableSeaLevelCorrection ? 1 : 0);
        buf->putBitDouble(m_seaLevelElevation);
        buf->putBitDouble(m_coordinateProjectionRadius);
        sb->putVariableText(version, m_coordinateSystemDefinition);
        sb->putVariableText(version, m_geoRssTag);
    } else {
        return false;
    }

    sb->putVariableText(version, m_observationFromTag);
    sb->putVariableText(version, m_observationToTag);
    sb->putVariableText(version, m_observationCoverageTag);

    const std::int32_t pointCount = static_cast<std::int32_t>(m_points.size());
    buf->putBitLong(pointCount);
    for (const auto& p : m_points) {
        buf->put2RawDouble(p.m_source);
        buf->put2RawDouble(p.m_destination);
    }

    const std::int32_t faceCount = static_cast<std::int32_t>(m_faces.size());
    buf->putBitLong(faceCount);
    for (const auto& f : m_faces) {
        buf->putBitLong(f.m_index1);
        buf->putBitLong(f.m_index2);
        buf->putBitLong(f.m_index3);
    }

    // ODA §20.4.78's CIVIL tail is selected by the target DWG release, not
    // by m_version. Keep the fixed fields verbatim and separate from their
    // similar-looking main-body counterparts.
    if (writesCivilTail) {
        buf->putBit(m_civilTail.m_hasCivilData ? 1u : 0u);
        buf->putBit(m_civilTail.m_reservedFlag1 ? 1u : 0u);
        for (const double value : m_civilTail.m_referenceCoordinates)
            buf->putRawDouble(value);
        for (const std::int32_t value : m_civilTail.m_reservedLongs)
            buf->putBitLong(value);
        for (const double value : m_civilTail.m_reservedCoordinates)
            buf->putRawDouble(value);
        buf->putBit(m_civilTail.m_reservedFlag2 ? 1u : 0u);
        buf->putBitDouble(m_civilTail.m_northDirectionDegrees);
        buf->putBitDouble(m_civilTail.m_northDirectionRadians);
        buf->putBitLong(m_civilTail.m_scaleEstimationMethod);
        buf->putBitDouble(m_civilTail.m_userSpecifiedScaleFactor);
        buf->putBit(m_civilTail.m_enableSeaLevelCorrection ? 1u : 0u);
        buf->putBitDouble(m_civilTail.m_seaLevelElevation);
        buf->putBitDouble(m_civilTail.m_coordinateProjectionRadius);
    }

    // START_OBJECT_HANDLE_STREAM: R2007+ common handles precede the deferred
    // type-specific host-block reference; legacy versions keep the inline
    // host handle before the body.
    const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
        ? extensionDictionaryFlag() : 0;
    putCommonObjectHandlePrefix(
        hb, static_cast<std::uint32_t>(parentHandle),
        static_cast<std::int32_t>(reactorHandles.size()),
        effectiveXDictFlag, &reactorHandles, xDictHandle);
    if (version > DRW::AC1018)
        hb->putHandle(makeRefW(m_hostBlockHandle, DRW::DwgSoftPointer));
    if (!buf->isGood() || !sb->isGood() || !hb->isGood())
        return false;

    callerBody->swap(stagedBody);
    if (separateStrings)
        callerStringDest->swap(stagedStrings);
    if (separateHandles)
        callerHandleDest->swap(stagedHandles);
    return true;
    } catch (...) {
        return false;
    }
}

// DICTIONARYVAR (AcDbDictionaryVar) encoder — ODA §20.4.46.  Body: schema RC
// + value TV.  Handle stream: common prefix only.
bool DRW_DictionaryVar::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                   dwgBufferW *strBuf,
                                   dwgBufferW *handleBuf) const {
    if (buf == nullptr || !dwgSafety::validReactorCount(numReactors)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1 || m_schema < 0 || m_schema > 0xff)
        return false;
    dwgBufferW *const stringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : buf;
    dwgBufferW *const handleDest =
        (handleBuf != nullptr && version > DRW::AC1014) ? handleBuf : buf;
    const bool separateStrings = stringDest != buf;
    const bool separateHandles = handleDest != buf && handleDest != stringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *buf;
        if (separateStrings)
            stagedStrings = *stringDest;
        if (separateHandles)
            stagedHandles = *handleDest;

        dwgBufferW *const bodyOut = &stagedBody;
        dwgBufferW *const stringOut = separateStrings
            ? &stagedStrings : bodyOut;
        dwgBufferW *const handleOut = handleDest == buf ? bodyOut
            : handleDest == stringDest ? stringOut : &stagedHandles;
        bodyOut->putRawChar8(static_cast<std::uint8_t>(m_schema));
        stringOut->putVariableText(version, m_value);

        putCommonObjectHandlePrefix(
            handleOut, static_cast<std::uint32_t>(parentHandle), numReactors,
            xDictFlag, &reactorHandles, xDictHandle);
        if (!bodyOut->isGood() || !stringOut->isGood()
            || !handleOut->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateStrings)
            stringDest->swap(stagedStrings);
        if (separateHandles)
            handleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

// DICTIONARYWDFLT (AcDbDictionaryWithDefault) encoder — ODA §20.4.45.
// Inherits DICTIONARY's body + handle stream and appends a single default-
// entry handle at the tail of the handle stream.
bool DRW_DictionaryWithDefault::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                           dwgBufferW *strBuf,
                                           dwgBufferW *handleBuf) const {
    return encodeDwgForWriter(version, buf, strBuf, handleBuf, false);
}

bool DRW_DictionaryWithDefault::encodeDwgForWriter(
        DRW::Version version, dwgBufferW *buf, dwgBufferW *strBuf,
        dwgBufferW *handleBuf, bool typedLegacyNulls) const {
    if (buf == nullptr || !isDwgPayloadValid(version)) return false;
    dwgBufferW *const stringDest =
        (strBuf != nullptr && version > DRW::AC1018) ? strBuf : buf;
    dwgBufferW *const handleDest =
        (handleBuf != nullptr && version > DRW::AC1014) ? handleBuf : buf;
    const bool separateStrings = stringDest != buf;
    const bool separateHandles = handleDest != buf && handleDest != stringDest;
    dwgBufferW stagedBody;
    dwgBufferW stagedStrings;
    dwgBufferW stagedHandles;
    try {
        stagedBody = *buf;
        if (separateStrings)
            stagedStrings = *stringDest;
        if (separateHandles)
            stagedHandles = *handleDest;

        dwgBufferW *const bodyOut = &stagedBody;
        dwgBufferW *const stringOut = separateStrings
            ? &stagedStrings : bodyOut;
        dwgBufferW *const handleOut = handleDest == buf ? bodyOut
            : handleDest == stringDest ? stringOut : &stagedHandles;
        if (!DRW_Dictionary::encodeDwgImpl(
                version, bodyOut, stringOut, handleOut, true,
                typedLegacyNulls))
            return false;

        handleOut->putHandle(
            makeRefW(m_defaultEntryHandle, DRW::DwgHardPointer));
        if (!bodyOut->isGood() || !stringOut->isGood()
            || !handleOut->isGood())
            return false;

        buf->swap(stagedBody);
        if (separateStrings)
            stringDest->swap(stagedStrings);
        if (separateHandles)
            handleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_DictionaryWithDefault::isDwgPayloadValid(
    DRW::Version version) const noexcept {
    return m_defaultEntryHandle != 0 &&
           isDwgPayloadValidImpl(version, true);
}

// IDBUFFER (AcDbIdBuffer) encoder — ODA §20.4.79.  Body: class_version RC +
// numIds BL.  Handle stream: common prefix + N object handles.
bool DRW_IDBuffer::encodeDwg(DRW::Version version, dwgBufferW *buf,
                              dwgBufferW *strBuf,
                              dwgBufferW *handleBuf) const {
    if (buf == nullptr || classVersion < 0 || classVersion > 0xff
        || objIds.size() > kMaxObjectIds
        || !dwgSafety::validReactorCount(numReactors)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1)
        return false;
    DRW_UNUSED(strBuf);
    try {
        dwgBufferW *const callerBody = buf;
        dwgBufferW *const callerHandleDest =
            (handleBuf != nullptr && version > DRW::AC1014)
                ? handleBuf : callerBody;
        const bool separateHandles = callerHandleDest != callerBody;
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        handleBuf = separateHandles ? &stagedHandles : buf;
        dwgBufferW *hb = (handleBuf != nullptr && version > DRW::AC1014)
            ? handleBuf : buf;

        buf->putRawChar8(static_cast<std::uint8_t>(classVersion));
        buf->putBitLong(static_cast<std::int32_t>(objIds.size()));

        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), numReactors,
            xDictFlag, &reactorHandles, xDictHandle);
        for (std::uint32_t ref : objIds)
            hb->putHandle(makeRefW(ref, DRW::DwgSoftPointer));
        if (!buf->isGood() || !hb->isGood())
            return false;
        callerBody->swap(stagedBody);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

// LAYER_INDEX (AcDbLayerIndex) encoder — ODA §20.4.83.  Body: timestamp1 BL +
// timestamp2 BL + numEntries BL + N (indexLong BL + name TV).  Handle
// stream: common prefix + N entry handles (one per entry, soft pointers to
// the matching IDBUFFER).
bool DRW_LayerIndex::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                dwgBufferW *strBuf,
                                dwgBufferW *handleBuf) const {
    if (buf == nullptr || entries.size() > kMaxEntries
        || !dwgSafety::validReactorCount(numReactors)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1)
        return false;
    try {
        dwgBufferW *const callerBody = buf;
        dwgBufferW *const callerStringDest =
            (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
        dwgBufferW *const callerHandleDest =
            (handleBuf != nullptr && version > DRW::AC1014)
                ? handleBuf : callerBody;
        const bool separateStrings = callerStringDest != callerBody;
        const bool separateHandles = callerHandleDest != callerBody
            && callerHandleDest != callerStringDest;
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedStrings;
        dwgBufferW stagedHandles;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        strBuf = separateStrings ? &stagedStrings : buf;
        handleBuf = separateHandles ? &stagedHandles
            : callerHandleDest == callerStringDest && separateStrings
                ? &stagedStrings : buf;
        dwgBufferW *sb = (strBuf != nullptr && version > DRW::AC1018)
            ? strBuf : buf;
        dwgBufferW *hb = (handleBuf != nullptr && version > DRW::AC1014)
            ? handleBuf : buf;

        buf->putBitLong(static_cast<std::int32_t>(timestamp1));
        buf->putBitLong(static_cast<std::int32_t>(timestamp2));
        buf->putBitLong(static_cast<std::int32_t>(entries.size()));
        for (const auto& e : entries) {
            buf->putBitLong(e.indexLong);
            sb->putVariableText(version, e.name);
        }

        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), numReactors,
            xDictFlag, &reactorHandles, xDictHandle);
        for (const auto& e : entries)
            hb->putHandle(makeRefW(e.entryHandle, DRW::DwgHardPointer));
        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;
        callerBody->swap(stagedBody);
        if (separateStrings)
            callerStringDest->swap(stagedStrings);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

// SPATIAL_INDEX (AcDbSpatialIndex) encoder — ODA §20.4.95.  Replay the
// bounded opaque body when it came from the same DWG version, then emit the
// common handle prefix in the version-appropriate handle stream.
bool DRW_SpatialIndex::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                  dwgBufferW *strBuf,
                                  dwgBufferW *handleBuf) const {
    if (buf == nullptr || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1)
        return false;
    DRW_UNUSED(strBuf);
    if (m_rawDataValid && m_rawDataVersion != DRW::UNKNOWNV
        && version != m_rawDataVersion)
        return false;
    try {
        dwgBufferW *const callerBody = buf;
        dwgBufferW *const callerHandleDest =
            (handleBuf != nullptr && version > DRW::AC1014)
                ? handleBuf : callerBody;
        const bool separateHandles = callerHandleDest != callerBody;
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        handleBuf = separateHandles ? &stagedHandles : buf;
        dwgBufferW *hb = (handleBuf != nullptr && version > DRW::AC1014)
            ? handleBuf : buf;

        buf->putBitLong(static_cast<std::int32_t>(timestamp1));
        buf->putBitLong(static_cast<std::int32_t>(timestamp2));
        if (m_rawDataValid
            && !appendRawBits(m_rawData, m_rawDataBitSize, buf))
            return false;

        const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
            ? extensionDictionaryFlag() : 0;
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            effectiveXDictFlag, &reactorHandles, xDictHandle);
        if (!buf->isGood() || !hb->isGood())
            return false;
        callerBody->swap(stagedBody);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

bool isValidCadValue(const DRW_CadValue& value) {
    if (value.m_rawData.size() > kMaxCadValueBytes
        || value.m_dataSize > kMaxCadValueBytes)
        return false;

    if (value.m_dataType == 16 || value.m_dataType == 32) {
        const std::uint32_t expected =
            static_cast<std::uint32_t>(value.m_dataType == 16 ? 16 : 24);
        if (value.m_dataSize < expected) {
            if (value.m_value.type() == DRW_Variant::COORD
                || value.m_rawData.size() != value.m_dataSize)
                return false;
        } else if (value.m_value.type() == DRW_Variant::COORD) {
            if (value.m_rawData.size() != value.m_dataSize - expected)
                return false;
        } else if (value.m_rawData.size() != value.m_dataSize) {
            return false;
        }
        if (value.m_value.type() == DRW_Variant::COORD) {
            const DRW_Coord *point = value.m_value.coord();
            if (point == nullptr || !std::isfinite(point->x)
                || !std::isfinite(point->y)
                || (value.m_dataType == 32 && !std::isfinite(point->z)))
                return false;
        }
    }
    return true;
}

bool isWritableCadValue(
    DRW::Version version, const DRW_CadValue& value,
    CadValueWireContext context = CadValueWireContext::Table,
    bool allowObservedRootProfile = false) {
    if (!isValidCadValue(value))
        return false;
    if (!hasSupportedCadValueFormatFlags(version, value,
                                         allowObservedRootProfile))
        return false;
    if (!hasCadValuePayload(version, value, context)) {
        // ODA §20.4.99 retains the data-type BL while the low format flag bits
        // suppress the type-specific payload. Preserve this bounded type-0
        // profile as an empty transport value; it carries no inferred value.
        const bool knownType =
            value.m_dataType == 0 || value.m_dataType == 1
            || value.m_dataType == 2 || value.m_dataType == 4
            || value.m_dataType == 8
            || value.m_dataType == 16 || value.m_dataType == 32
            || value.m_dataType == 64 || value.m_dataType == 512;
        return knownType && value.m_value.type() == DRW_Variant::INVALID
            && value.m_dataSize == 0u && value.m_rawData.empty()
            && value.m_handle == 0u;
    }
    if ((value.m_dataType != 64 && value.m_handle != 0u)
        || ((value.m_dataType == 0 || value.m_dataType == 1
             || value.m_dataType == 2
             || value.m_dataType == 4 || value.m_dataType == 64)
            && (value.m_dataSize != 0u || !value.m_rawData.empty())))
        return false;

    switch (value.m_dataType) {
    case 0:
    case 1:
        return value.m_value.type() == DRW_Variant::INTEGER;
    case 2:
        return value.m_value.type() == DRW_Variant::DOUBLE
            && std::isfinite(value.m_value.d_val());
    case 4:
        return value.m_value.type() == DRW_Variant::STRING;
    case 8:
        return value.m_rawData.size()
            <= static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max());
    case 512:
        return version > DRW::AC1018
            && value.m_rawData.size()
                <= static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())
            && (value.m_dataSize == 0
                || value.m_dataSize == value.m_rawData.size());
    case 16:
    case 32:
        return value.m_rawData.size()
            <= static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max());
    case 64:
        return true;
    default:
        return false;
    }
}

// Helper: invert readCadValue. Inverts the dataType-switch, preserving raw
// bytes and typed values. Unsupported types (including 128 and 256) fail
// closed rather than being emitted with a guessed layout.
bool writeCadValue(DRW::Version version, dwgBufferW *buf, dwgBufferW *strBuf,
                   const DRW_CadValue& value,
                   CadValueWireContext context = CadValueWireContext::Table,
                   bool allowObservedRootProfile = false) {
    if (buf == nullptr
        || !isWritableCadValue(version, value, context,
                               allowObservedRootProfile))
        return false;

    dwgBufferW *textBuf = strBuf != nullptr && version > DRW::AC1018
        ? strBuf : buf;
    if (version > DRW::AC1018)
        buf->putBitLong(value.m_formatFlags);
    buf->putBitLong(value.m_dataType);
    if (hasCadValuePayload(version, value, context)) {
        switch (value.m_dataType) {
        case 0:
        case 1:
            buf->putBitLong(value.m_value.i_val());
            break;
        case 2:
            buf->putBitDouble(value.m_value.d_val());
            break;
        case 4:
            if (value.m_value.type() != DRW_Variant::STRING)
                return false;
            textBuf->putVariableText(version, value.m_value.c_str());
            break;
        case 8:
        case 512:
            if (value.m_dataType == 512 && version <= DRW::AC1018)
                return false;
            buf->putBitLong(static_cast<std::int32_t>(value.m_rawData.size()));
            for (std::uint8_t b : value.m_rawData)
                buf->putRawChar8(b);
            break;
        case 16:
        case 32: {
            buf->putBitLong(static_cast<std::int32_t>(value.m_dataSize));
            // Round-trip the bytes we have: if the parser stored a coord
            // payload via addCoord, the dataSize covers the original RD
            // values and we emit them via the coord; otherwise emit the
            // raw bytes directly (binary fallback path).
            const int dims = value.m_dataType == 16 ? 2 : 3;
            const std::uint32_t expected = static_cast<std::uint32_t>(dims) * 8;
            if (value.m_dataSize >= expected && value.m_value.type() == DRW_Variant::COORD) {
                DRW_Coord *c = value.m_value.coord();
                buf->putRawDouble(c->x);
                buf->putRawDouble(c->y);
                if (dims == 3) buf->putRawDouble(c->z);
                for (std::uint8_t b : value.m_rawData)
                    buf->putRawChar8(b);
            } else {
                for (std::uint8_t b : value.m_rawData)
                    buf->putRawChar8(b);
            }
            break;
        }
        case 64:
            // Object IDs are emitted after the common handle prefix, in the
            // same stream as the child/object handles.
            break;
        default:
            // Unsupported value type — caller is expected to handle the
            // FIELD shell as best as possible; encoder returns false.
            return false;
        }
    }
    if (version > DRW::AC1018) {
        buf->putBitLong(value.m_unitType);
        textBuf->putVariableText(version, value.m_formatString);
        // DWG carries this TV even when our DXF writer suppresses group 302.
        textBuf->putVariableText(version, value.m_valueString);
    }
    return true;
}

bool writeCadValueHandle(
    DRW::Version version, dwgBufferW *buf, const DRW_CadValue& value,
    CadValueWireContext context = CadValueWireContext::Table) {
    const bool hasSlot = value.m_dataType == 64
        && hasCadValuePayload(version, value, context);
    if (buf == nullptr)
        return false;
    if (!hasSlot)
        return value.m_handle == 0u;

    if (value.m_handle == DRW::NoHandle)
        return false;
    buf->putHandle(makeRefW(value.m_handle, DRW::DwgSoftPointer));
    return buf->isGood();
}

namespace {

bool validTableContentText(const UTF8STRING& text) {
    return text.size() <= 4u * 0xFFFEu
        && text.find('\0') == UTF8STRING::npos
        && DRW_TextCodec::isUtf8ScalarText(text);
}

bool validTableContentStyleId(std::int32_t id) {
    return id >= 0 && (id <= 3 || id >= 101);
}

bool validTableContentOverrideType(std::int32_t type) {
    return type >= 1 && type <= 5;
}

bool validTableContentValue(const DRW_CadValue& value) {
    if (!isWritableCadValue(DRW::AC1021, value)
        || (value.m_unitType != 0 && value.m_unitType != 1
            && value.m_unitType != 2 && value.m_unitType != 4
            && value.m_unitType != 8)
        || !validTableContentText(value.m_formatString)
        || !validTableContentText(value.m_valueString)
        || (value.m_dataType != 64 && value.m_handle != 0u))
        return false;
    if (value.m_dataType == 1 || value.m_dataType == 2
        || value.m_dataType == 4 || value.m_dataType == 64) {
        if (!value.m_rawData.empty() || value.m_dataSize != 0u)
            return false;
    }
    if (!value.hasDwgPayload(DRW::AC1021))
        return true;
    if (value.m_dataType == 4)
        return validTableContentText(value.m_value.c_str());
    if (value.m_dataType == 8 || value.m_dataType == 512) {
        if (value.m_dataSize != 0u && value.m_dataSize != value.m_rawData.size())
            return false;
        return value.m_value.type() == DRW_Variant::INVALID
            || (value.m_value.type() == DRW_Variant::BINARY
                && *value.m_value.binary() == value.m_rawData);
    }
    if (value.m_dataType == 64) {
        return value.m_handle != 0u
            && (value.m_value.type() == DRW_Variant::INVALID
                || (value.m_value.type() == DRW_Variant::INTEGER
                    && static_cast<std::uint32_t>(value.m_value.i_val())
                        == value.m_handle));
    }
    return true;
}

// These fields belong to the legacy TABLE profile or an unqualified geometry
// cache, rather than the complete TABLECONTENT projection encoded below.
bool hasUnencodedTableCellFields(const DRW_TableCell& cell) {
    if (cell.m_type != 0 || cell.m_edgeFlags != 0 || cell.m_isMerged
        || cell.m_autoFit || cell.m_mergedWidth != 0 || cell.m_mergedHeight != 0
        || cell.m_rotation != 0.0 || !cell.m_textStyleName.empty()
        || cell.m_virtualEdgeFlags != 0 || cell.m_overrideFlags != 0u
        || cell.m_valueHandle != 0u || cell.m_textStyleHandle != 0u
        || cell.m_textStyleOverrideHandle != 0u || cell.m_blockHandle != 0u
        || cell.m_blockScale != 1.0 || cell.m_width != 0.0
        || cell.m_height != 0.0 || cell.m_geometryFlags != 0u
        || cell.m_geometryHandle != 0u || cell.m_geometryRecordFlags != 0u
        || cell.m_geometryTopLeft.x != 0.0 || cell.m_geometryTopLeft.y != 0.0
        || cell.m_geometryTopLeft.z != 0.0 || cell.m_geometryCenter.x != 0.0
        || cell.m_geometryCenter.y != 0.0 || cell.m_geometryCenter.z != 0.0
        || cell.m_contentWidth != 0.0 || cell.m_contentHeight != 0.0
        || cell.m_geometryWidth != 0.0 || cell.m_geometryHeight != 0.0
        || cell.m_textColorRgb != -1 || cell.m_textColorMethod != 0u
        || cell.m_fillColorRgb != -1 || cell.m_fillColorMethod != 0u
        || cell.m_backgroundEnabled || cell.m_textAlignment != 0
        || cell.m_textHeight != 0.0)
        return true;
    return std::any_of(cell.m_borders.begin(), cell.m_borders.end(),
        [](const DRW_TableBorder& border) {
            return border.m_lineWeight != 0 || !border.m_visible
                || border.m_colorRgb != -1 || border.m_colorMethod != 0u;
        });
}

} // namespace

bool DRW_TableContentObject::validateDwgPayload(DRW::Version version) const {
    // §20.4.97 defines a standalone object only for R21. Later DWG versions
    // require the enclosing TABLE entity's inline framing and graph.
    if (version != DRW::AC1021 || !m_semanticContentComplete || m_dxfMetadata
        || !dwgSafety::validReactorCount(numReactors)
        || static_cast<std::size_t>(numReactors) != reactorHandles.size()
        || extensionDictionaryFlag() > 1u
        || (extensionDictionaryFlag() == 1u && xDictHandle != 0u)
        || !validTableContentText(m_content.m_name)
        || !validTableContentText(m_content.m_description)
        || !validTableContentOverrideType(m_content.m_overrideStyleType)
        || m_content.m_columns.size() > 1000u
        || m_content.m_rows.size() > 10000u
        || m_content.m_fieldHandles.size() > 100000u
        || m_content.m_mergedRanges.size() > 100000u)
        return false;
    const std::size_t columns = m_content.m_columns.size();
    const std::size_t rows = m_content.m_rows.size();
    if (columns != 0u && rows > 200000u / columns)
        return false;
    bool hasStyleReference = false;
    std::vector<std::uint32_t> referencedFields;
    if (!DRW::reserve(referencedFields,
                      static_cast<int>(m_content.m_fieldHandles.size())))
        return false;
    for (const DRW_TableColumn& column : m_content.m_columns) {
        if (!validTableContentText(column.m_name)
            || !std::isfinite(column.m_width) || column.m_width < 0.0
            || !validTableContentStyleId(column.m_styleId))
            return false;
        if (!validTableContentOverrideType(column.m_overrideStyleType))
            return false;
        hasStyleReference |= column.m_styleId != 0;
    }
    for (const DRW_TableRow& row : m_content.m_rows) {
        if (row.m_cells.size() != columns || !std::isfinite(row.m_height)
            || row.m_height < 0.0 || !validTableContentStyleId(row.m_styleId)
            || !validTableContentOverrideType(row.m_overrideStyleType))
            return false;
        hasStyleReference |= row.m_styleId != 0;
        for (const DRW_TableCell& cell : row.m_cells) {
            if ((static_cast<std::uint32_t>(cell.m_flags) & ~0x7Fu) != 0u
                || !validTableContentText(cell.m_toolTip)
                || !validTableContentStyleId(cell.m_styleId)
                || !validTableContentOverrideType(cell.m_overrideStyleType)
                || hasUnencodedTableCellFields(cell)
                || cell.m_contents.size() > 100000u
                || cell.m_attributes.size() > 10000u
                || (cell.m_hasLinkedData && cell.m_dataLinkHandle == 0u)
                || (!cell.m_hasLinkedData
                    && (cell.m_dataLinkHandle != 0u
                        || cell.m_linkedDataRowCount != 0
                        || cell.m_linkedDataColumnCount != 0
                        || cell.m_linkedDataUnknown != 0)))
                return false;
            hasStyleReference |= cell.m_styleId != 0;
            for (const DRW_TableCellContent& content : cell.m_contents) {
                if (content.m_type == 1) {
                    if (content.m_handle != 0u
                        || !validTableContentValue(content.m_value))
                        return false;
                    const UTF8STRING text = content.m_value.m_value.type() == DRW_Variant::STRING
                        ? content.m_value.m_value.c_str()
                        : content.m_value.m_valueString;
                    if (!content.m_text.empty() && content.m_text != text)
                        return false;
                } else if (content.m_type == 2 || content.m_type == 4) {
                    const DRW_CadValue& value = content.m_value;
                    if (content.m_handle == 0u || !content.m_text.empty()
                        || value.m_formatFlags != 0 || value.m_dataType != 0
                        || value.m_dataSize != 0u || value.m_unitType != 0
                        || value.m_value.type() != DRW_Variant::INVALID
                        || !value.m_formatString.empty()
                        || !value.m_valueString.empty() || value.m_handle != 0u
                        || !value.m_rawData.empty())
                        return false;
                    if (content.m_type == 2) {
                        if (referencedFields.size() >= m_content.m_fieldHandles.size())
                            return false;
                        referencedFields.push_back(content.m_handle);
                    }
                } else {
                    return false;
                }
            }
            std::uint32_t previousContent = 0u;
            for (const DRW_TableCellAttribute& attribute : cell.m_attributes) {
                if (attribute.m_attdefHandle == 0u || attribute.m_index < 1
                    || attribute.m_contentIndex >= cell.m_contents.size()
                    || attribute.m_contentIndex < previousContent
                    || !validTableContentText(attribute.m_text))
                    return false;
                previousContent = attribute.m_contentIndex;
            }
        }
    }
    if (hasStyleReference && m_content.m_tableStyleHandle == 0u)
        return false;
    if (std::any_of(m_content.m_fieldHandles.begin(),
                    m_content.m_fieldHandles.end(),
                    [](std::uint32_t ref) { return ref == 0u; }))
        return false;
    // §20.4.97's ownership list has one entry per FIELD cell content. Match
    // its multiset without imposing an order on the source ownership list.
    if (referencedFields.size() != m_content.m_fieldHandles.size())
        return false;
    std::vector<std::uint32_t> ownedFields;
    if (!DRW::reserve(ownedFields,
                      static_cast<int>(m_content.m_fieldHandles.size())))
        return false;
    for (std::uint32_t handle : m_content.m_fieldHandles)
        ownedFields.push_back(handle);
    std::sort(referencedFields.begin(), referencedFields.end());
    std::sort(ownedFields.begin(), ownedFields.end());
    if (referencedFields != ownedFields)
        return false;

    // At most 200,000 cells are visited before either accepting all disjoint
    // ranges or detecting the first overlap; avoid a quadratic range census.
    std::vector<std::uint8_t> merged;
    if (!DRW::resize(merged, static_cast<int>(rows * columns)))
        return false;
    for (const DRW_TableMergedRange& range : m_content.m_mergedRanges) {
        if (range.m_topRow < 0 || range.m_leftColumn < 0
            || range.m_bottomRow < range.m_topRow
            || range.m_rightColumn < range.m_leftColumn
            || static_cast<std::size_t>(range.m_bottomRow) >= rows
            || static_cast<std::size_t>(range.m_rightColumn) >= columns)
            return false;
        for (int row = range.m_topRow; row <= range.m_bottomRow; ++row) {
            for (int col = range.m_leftColumn; col <= range.m_rightColumn; ++col) {
                const std::size_t index = static_cast<std::size_t>(row) * columns
                    + static_cast<std::size_t>(col);
                if (merged[index] != 0u)
                    return false;
                merged[index] = 1u;
            }
        }
    }
    return true;
}

bool DRW_TableContentObject::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                      dwgBufferW *strBuf,
                                      dwgBufferW *handleBuf) const try {
    if (buf == nullptr || strBuf == nullptr || handleBuf == nullptr
        || buf == strBuf || buf == handleBuf || strBuf == handleBuf
        || !buf->isGood() || !strBuf->isGood() || !handleBuf->isGood()
        || !validateDwgPayload(version))
        return false;
    // Preserve partial-byte cursors and handle-occurrence tracking on refusal.
    dwgBufferW body = *buf, strings = *strBuf, handles = *handleBuf;
    const auto emptyStyle = [&body](std::int32_t type) {
        body.putBitLong(type);
        body.putBitShort(0);
    };
    putCommonObjectHandlePrefix(&handles, parentHandle, numReactors,
        extensionDictionaryFlag(), &reactorHandles, xDictHandle);
    strings.putVariableText(version, m_content.m_name);
    strings.putVariableText(version, m_content.m_description);
    body.putBitLong(static_cast<std::int32_t>(m_content.m_columns.size()));
    for (const DRW_TableColumn& column : m_content.m_columns) {
        strings.putVariableText(version, column.m_name);
        body.putBitLong(0); // no unretained custom data or collection
        body.putBitLong(0);
        emptyStyle(column.m_overrideStyleType);
        body.putBitLong(column.m_styleId);
        body.putBitDouble(column.m_width);
    }
    body.putBitLong(static_cast<std::int32_t>(m_content.m_rows.size()));
    for (const DRW_TableRow& row : m_content.m_rows) {
        body.putBitLong(static_cast<std::int32_t>(row.m_cells.size()));
        for (const DRW_TableCell& cell : row.m_cells) {
            body.putBitLong(cell.m_flags);
            strings.putVariableText(version, cell.m_toolTip);
            body.putBitLong(0); // no unretained custom data or collection
            body.putBitLong(0);
            body.putBitLong(cell.m_hasLinkedData ? 1 : 0);
            if (cell.m_hasLinkedData) {
                handles.putHandle(makeRefW(cell.m_dataLinkHandle,
                                           DRW::DwgHardPointer));
                body.putBitLong(cell.m_linkedDataRowCount);
                body.putBitLong(cell.m_linkedDataColumnCount);
                body.putBitLong(cell.m_linkedDataUnknown);
            }
            body.putBitLong(static_cast<std::int32_t>(cell.m_contents.size()));
            std::size_t attributeIndex = 0u;
            for (std::size_t i = 0; i < cell.m_contents.size(); ++i) {
                const DRW_TableCellContent& content = cell.m_contents[i];
                body.putBitLong(content.m_type);
                if (content.m_type == 1) {
                    if (!writeCadValue(version, &body, &strings, content.m_value)
                        || !writeCadValueHandle(version, &handles,
                                                content.m_value))
                        return false;
                } else {
                    handles.putHandle(makeRefW(content.m_handle,
                                               DRW::DwgHardPointer));
                }
                const std::size_t firstAttribute = attributeIndex;
                while (attributeIndex < cell.m_attributes.size()
                       && cell.m_attributes[attributeIndex].m_contentIndex == i)
                    ++attributeIndex;
                body.putBitLong(static_cast<std::int32_t>(
                    attributeIndex - firstAttribute));
                for (std::size_t a = firstAttribute; a < attributeIndex; ++a) {
                    const DRW_TableCellAttribute& attribute = cell.m_attributes[a];
                    handles.putHandle(makeRefW(attribute.m_attdefHandle,
                                               DRW::DwgSoftPointer));
                    strings.putVariableText(version, attribute.m_text);
                    body.putBitLong(attribute.m_index);
                }
                body.putBitShort(0); // no unretained per-content format
            }
            emptyStyle(cell.m_overrideStyleType);
            body.putBitLong(cell.m_styleId);
            body.putBitLong(0); // no unqualified optional geometry cache
        }
        body.putBitLong(0); // row custom data / collection
        body.putBitLong(0);
        emptyStyle(row.m_overrideStyleType);
        body.putBitLong(row.m_styleId);
        body.putBitDouble(row.m_height);
    }
    body.putBitLong(static_cast<std::int32_t>(m_content.m_fieldHandles.size()));
    for (std::uint32_t ref : m_content.m_fieldHandles)
        handles.putHandle(makeRefW(ref, DRW::DwgHardOwnership));
    emptyStyle(m_content.m_overrideStyleType);
    body.putBitLong(static_cast<std::int32_t>(m_content.m_mergedRanges.size()));
    for (const DRW_TableMergedRange& range : m_content.m_mergedRanges) {
        body.putBitLong(range.m_topRow);
        body.putBitLong(range.m_leftColumn);
        body.putBitLong(range.m_bottomRow);
        body.putBitLong(range.m_rightColumn);
    }
    handles.putHandle(makeRefW(m_content.m_tableStyleHandle,
                               DRW::DwgHardPointer));
    if (!body.isGood() || !strings.isGood() || !handles.isGood())
        return false;
    buf->swap(body);
    strBuf->swap(strings);
    handleBuf->swap(handles);
    return true;
} catch (...) {
    // This public object writer uses staged copies to preserve all three
    // caller buffers. Keep allocation failures inside that transaction and
    // report them through the normal false-return contract.
    return false;
}

DRW_Field::DwgReferencePolicy DRW_Field::dwgReferencePolicy(
    DRW::Version version, DwgReferenceKind kind,
    const DRW_CadValue *value) noexcept {
  if (version < DRW::AC1015)
    return {};
  switch (kind) {
  case DwgReferenceKind::ChildField:
    return {DRW::DwgHardOwnership, true, false};
  case DwgReferenceKind::Object:
    return {DRW::DwgSoftPointer, true, false};
  case DwgReferenceKind::CadValueObjectId:
    return {DRW::DwgSoftPointer,
            value != nullptr && value->m_dataType == 64
                && value->hasDwgFieldPayload(version),
            false};
  case DwgReferenceKind::FieldListMember:
    return {DRW::DwgSoftPointer, true, true};
  }
  return {};
}

bool DRW_Field::cadValueHasDwgObjectHandle(DRW::Version version,
                                           const DRW_CadValue &value) noexcept {
  return dwgReferencePolicy(version, DwgReferenceKind::CadValueObjectId,
                            &value)
      .hasHandleStreamSlot;
}

bool DRW_Field::isDwgPayloadValid(DRW::Version version) const noexcept {
  if (!m_dwgPayloadComplete)
    return false;
  const DwgReferencePolicy childPolicy =
      dwgReferencePolicy(version, DwgReferenceKind::ChildField);
  const DwgReferencePolicy objectPolicy =
      dwgReferencePolicy(version, DwgReferenceKind::Object);
  const auto validCadValue = [version](const DRW_CadValue &value,
                                       bool allowObservedRootProfile) {
    const bool hasObjectHandle = cadValueHasDwgObjectHandle(version, value);
    return isWritableCadValue(version, value, CadValueWireContext::Field,
                              allowObservedRootProfile) &&
           (!hasObjectHandle || value.m_handle != DRW::NoHandle);
  };
  if (version < DRW::AC1015 || m_childHandles.size() > kMaxItems ||
      m_objectHandles.size() > kMaxItems || m_childValues.size() > kMaxItems ||
      !dwgSafety::validReactorCount(numReactors) ||
      static_cast<std::size_t>(numReactors) != reactorHandles.size() ||
      reactorHandles.size() > dwgSafety::MaxReactorCount || xDictFlag > 1 ||
      !childPolicy.hasHandleStreamSlot || childPolicy.allowsNull ||
      !objectPolicy.hasHandleStreamSlot || objectPolicy.allowsNull ||
      !validCadValue(m_value, true)) {
    return false;
  }
  if (std::any_of(
          m_childHandles.cbegin(), m_childHandles.cend(),
          [](std::uint32_t handle) { return handle == DRW::NoHandle; }) ||
      std::any_of(
          m_objectHandles.cbegin(), m_objectHandles.cend(),
          [](std::uint32_t handle) { return handle == DRW::NoHandle; })) {
    return false;
  }
  return std::all_of(m_childValues.cbegin(), m_childValues.cend(),
                     [&validCadValue](const ChildValue &child) {
                       return validCadValue(child.m_value, false);
                     });
}

// FIELD (AcDbField) encoder — ODA §20.4.76. Body: evaluator + fieldCode TVs
// + numChildren + numObjects BLs + (pre-R2007 only) formatString TV + flag
// BLs + error message TV + value Variant + valueString TV + length BL +
// child values vector + child handles + object handles.
bool DRW_Field::encodeDwg(DRW::Version version, dwgBufferW *buf,
                          dwgBufferW *strBuf, dwgBufferW *handleBuf) const {
  if (buf == nullptr || !isDwgPayloadValid(version))
    return false;
  dwgBufferW *sb = (strBuf != nullptr && version > DRW::AC1018) ? strBuf : buf;
  dwgBufferW *hb =
      (handleBuf != nullptr && version > DRW::AC1014) ? handleBuf : buf;
  try {
    dwgBufferW bodyStage = *buf;
    DwgBufferStage stringStageStorage;
    dwgBufferW *stringStage = &bodyStage;
    if (sb != buf) {
      stringStageStorage.emplace(*sb);
      stringStage = &*stringStageStorage;
    }
    DwgBufferStage handleStageStorage;
    dwgBufferW *handleStage = &bodyStage;
    if (hb == buf) {
      handleStage = &bodyStage;
    } else if (hb == sb) {
      handleStage = stringStage;
    } else {
      handleStageStorage.emplace(*hb);
      handleStage = &*handleStageStorage;
    }

    stringStage->putVariableText(version, m_evaluatorId);
    stringStage->putVariableText(version, m_fieldCode);
    bodyStage.putBitLong(static_cast<std::int32_t>(m_childHandles.size()));
    bodyStage.putBitLong(static_cast<std::int32_t>(m_objectHandles.size()));
    if (version < DRW::AC1021)
      stringStage->putVariableText(version, m_formatString);
    bodyStage.putBitLong(m_evaluationOptionFlags);
    bodyStage.putBitLong(m_filingOptionFlags);
    bodyStage.putBitLong(m_fieldStateFlags);
    bodyStage.putBitLong(m_evaluationStatusFlags);
    bodyStage.putBitLong(m_evaluationErrorCode);
    stringStage->putVariableText(version, m_evaluationErrorMessage);
    if (!writeCadValue(version, &bodyStage, stringStage, m_value,
                       CadValueWireContext::Field, true))
      return false;
    stringStage->putVariableText(version, m_valueString);
    bodyStage.putBitLong(m_valueStringLength);
    bodyStage.putBitLong(static_cast<std::int32_t>(m_childValues.size()));
    for (const auto &cv : m_childValues) {
      stringStage->putVariableText(version, cv.m_key);
      if (!writeCadValue(version, &bodyStage, stringStage, cv.m_value,
                         CadValueWireContext::Field))
        return false;
    }

    // Common handle prefix + child handles + object handles. Note: parser
    // reads child + object handles inline after the common prefix at AC1018.
    putCommonObjectHandlePrefix(
        handleStage, static_cast<std::uint32_t>(parentHandle), numReactors,
        xDictFlag, &reactorHandles, xDictHandle);
    if (cadValueHasDwgObjectHandle(version, m_value)
        && !writeCadValueHandle(version, handleStage, m_value,
                                CadValueWireContext::Field))
      return false;
    for (const auto &cv : m_childValues) {
      if (cadValueHasDwgObjectHandle(version, cv.m_value)
          && !writeCadValueHandle(version, handleStage, cv.m_value,
                                  CadValueWireContext::Field))
        return false;
    }
    const DwgReferencePolicy childPolicy =
        dwgReferencePolicy(version, DwgReferenceKind::ChildField);
    const DwgReferencePolicy objectPolicy =
        dwgReferencePolicy(version, DwgReferenceKind::Object);
    if (!childPolicy.hasHandleStreamSlot || !objectPolicy.hasHandleStreamSlot)
      return false;
    for (std::uint32_t ref : m_childHandles)
      handleStage->putHandle(makeRefW(ref, childPolicy.wireHandleCode));
    for (std::uint32_t ref : m_objectHandles)
      handleStage->putHandle(makeRefW(ref, objectPolicy.wireHandleCode));

    if (!bodyStage.isGood() || !stringStage->isGood()
        || !handleStage->isGood())
      return false;
    buf->swap(bodyStage);
    if (sb != buf)
      sb->swap(*stringStageStorage);
    if (hb != buf && hb != sb)
      hb->swap(*handleStageStorage);
    return true;
  } catch (const std::bad_alloc &) {
    return false;
  }
}

bool DRW_FieldList::isDwgPayloadValid(DRW::Version version) const noexcept {
    const DRW_Field::DwgReferencePolicy fieldPolicy =
        DRW_Field::dwgReferencePolicy(
            version, DRW_Field::DwgReferenceKind::FieldListMember);
    return version >= DRW::AC1015 && (m_unknown == 0 || m_unknown == 1)
        && m_fieldHandles.size() <= DRW_Field::kMaxItems
        && dwgSafety::validReactorCount(numReactors)
        && static_cast<std::size_t>(numReactors) == reactorHandles.size()
        && reactorHandles.size() <= dwgSafety::MaxReactorCount && xDictFlag <= 1
        && fieldPolicy.hasHandleStreamSlot && fieldPolicy.allowsNull;
}

// FIELDLIST (AcDbFieldList) encoder — ODA §20.4.67.  Body: numFields BL +
// unknown bit B.  Handle stream: common prefix + N field handles.
bool DRW_FieldList::encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf,
                               dwgBufferW *handleBuf) const {
    if (buf == nullptr || !isDwgPayloadValid(version))
        return false;
    DRW_UNUSED(strBuf);
    dwgBufferW *hb = (handleBuf != nullptr && version > DRW::AC1014) ? handleBuf : buf;

    try {
        dwgBufferW bodyStage = *buf;
        DwgBufferStage handleStageStorage;
        dwgBufferW *handleStage = &bodyStage;
        if (hb != buf) {
            handleStageStorage.emplace(*hb);
            handleStage = &*handleStageStorage;
        }
        bodyStage.putBitLong(static_cast<std::int32_t>(m_fieldHandles.size()));
        bodyStage.putBit(m_unknown ? 1 : 0);

    putCommonObjectHandlePrefix(
        handleStage, static_cast<std::uint32_t>(parentHandle), numReactors,
        xDictFlag, &reactorHandles, xDictHandle);
    const DRW_Field::DwgReferencePolicy fieldPolicy =
        DRW_Field::dwgReferencePolicy(
            version, DRW_Field::DwgReferenceKind::FieldListMember);
    if (!fieldPolicy.hasHandleStreamSlot)
        return false;
    for (std::uint32_t ref : m_fieldHandles) {
        handleStage->putHandle(makeRefW(
            ref, ref == DRW::NoHandle ? DRW::DwgNullReference
                                       : fieldPolicy.wireHandleCode));
    }
        if (!bodyStage.isGood() || !handleStage->isGood())
            return false;
        buf->swap(bodyStage);
        if (hb != buf)
            hb->swap(*handleStageStorage);
        return true;
    } catch (const std::bad_alloc &) {
        return false;
    }
}

bool DRW_MLeaderStyle::validateDwgPayload(DRW::Version version) const {
    const auto validColor = [version](int color, std::int32_t rgb24,
                                      std::uint8_t sourceMethod,
                                      bool metadataPresent) {
        if (color < 0 || color > 256 || rgb24 < -1
            || rgb24 > 0x00FFFFFF
            || (rgb24 >= 0
                && (version < DRW::AC1018 || color != 256)))
            return false;
        const std::uint8_t canonicalMethod = rgb24 >= 0 ? dwgColor::RGB
            : color == 256 ? dwgColor::BYLAYER
            : color == 0 ? dwgColor::BYBLOCK : dwgColor::ACIS;
        if (sourceMethod == 0)
            return !metadataPresent;
        return sourceMethod == canonicalMethod
            && (sourceMethod == dwgColor::BYLAYER
                || sourceMethod == dwgColor::BYBLOCK
                || sourceMethod == dwgColor::RGB
                || sourceMethod == dwgColor::ACIS);
    };
    const auto hasNames = [](const UTF8STRING& name,
                             const UTF8STRING& bookName) {
        return !name.empty() || !bookName.empty();
    };
    const auto validCmcMetadata = [](
            bool metadataPresent, std::uint8_t flags,
            std::uint16_t reservedIndex, const UTF8STRING& name,
            const UTF8STRING& bookName) {
        if (!metadataPresent)
            return flags == 0u && reservedIndex == 0u;
        return reservedIndex == 0u && (flags & ~0x03u) == 0u
            && ((flags & 0x01u) != 0u || name.empty())
            && ((flags & 0x02u) != 0u || bookName.empty());
    };
    return version >= DRW::AC1015
        && reactorHandles.size() <= dwgSafety::MaxReactorCount
        && extensionDictionaryFlag() <= 1
        && (version < DRW::AC1024 || styleVersion <= 10)
        && validColor(leaderColor, leaderColorRgb,
                      leaderColorDwgMethod,
                      leaderColorDwgMetadataPresent)
        && validCmcMetadata(leaderColorDwgMetadataPresent,
                            leaderColorDwgFlags, leaderColorDwgIndex,
                            leaderColorName, leaderColorBookName)
        && validColor(textColor, textColorRgb, textColorDwgMethod,
                      textColorDwgMetadataPresent)
        && validCmcMetadata(textColorDwgMetadataPresent, textColorDwgFlags,
                            textColorDwgIndex, textColorName,
                            textColorBookName)
        && validColor(blockColor, blockColorRgb, blockColorDwgMethod,
                      blockColorDwgMetadataPresent)
        && validCmcMetadata(blockColorDwgMetadataPresent,
                            blockColorDwgFlags, blockColorDwgIndex,
                            blockColorName, blockColorBookName)
        && (version >= DRW::AC1018
            || (!hasNames(leaderColorName, leaderColorBookName)
                && !hasNames(textColorName, textColorBookName)
                && !hasNames(blockColorName, blockColorBookName)
                && leaderColorDwgFlags == 0u
                && textColorDwgFlags == 0u
                && blockColorDwgFlags == 0u))
        && std::isfinite(firstSegmentAngle)
        && std::isfinite(secondSegmentAngle)
        && std::isfinite(landingGap)
        && std::isfinite(landingDistance)
        && std::isfinite(arrowHeadSize)
        && std::isfinite(textHeight)
        && std::isfinite(alignSpace)
        && std::isfinite(blockScale.x)
        && std::isfinite(blockScale.y)
        && std::isfinite(blockScale.z)
        && std::isfinite(blockRotation)
        && std::isfinite(scaleFactor)
        && std::isfinite(breakSize);
}

bool DRW_MLeaderStyle::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                 dwgBufferW *strBuf,
                                 dwgBufferW *handleBuf) const {
    if (buf == nullptr || !validateDwgPayload(version))
        return false;

    const auto hasNames = [](const UTF8STRING& name,
                             const UTF8STRING& bookName) {
        return !name.empty() || !bookName.empty();
    };
    const bool anyColorNames = hasNames(leaderColorName, leaderColorBookName)
        || hasNames(textColorName, textColorBookName)
        || hasNames(blockColorName, blockColorBookName)
        || (leaderColorDwgMetadataPresent && leaderColorDwgFlags != 0u)
        || (textColorDwgMetadataPresent && textColorDwgFlags != 0u)
        || (blockColorDwgMetadataPresent && blockColorDwgFlags != 0u);
    if (version > DRW::AC1018 && anyColorNames
        && (strBuf == nullptr || strBuf == buf))
        return false;

    try {
        dwgBufferW *const callerBody = buf;
        dwgBufferW *const callerStringDest =
            (strBuf != nullptr && version > DRW::AC1018) ? strBuf : callerBody;
        dwgBufferW *const callerHandleDest =
            (handleBuf != nullptr && version > DRW::AC1014)
                ? handleBuf : callerBody;
        const bool separateStrings = callerStringDest != callerBody;
        const bool separateHandles = callerHandleDest != callerBody
            && callerHandleDest != callerStringDest;
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedStrings;
        dwgBufferW stagedHandles;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        dwgBufferW *sb = separateStrings ? &stagedStrings : buf;
        dwgBufferW *hb = separateHandles ? &stagedHandles
            : callerHandleDest == callerStringDest && separateStrings
                ? &stagedStrings : buf;
        const auto writeColor = [version, buf, sb](
                int color, std::int32_t rgb24, std::uint8_t sourceMethod,
                const UTF8STRING& name, const UTF8STRING& bookName,
                bool metadataPresent, std::uint8_t flags) {
            if (version < DRW::AC1018) {
                buf->putCmColor(version, static_cast<std::uint16_t>(color));
                return;
            }
            const std::uint8_t method = sourceMethod != 0 ? sourceMethod
                : rgb24 >= 0 ? static_cast<std::uint8_t>(dwgColor::RGB)
                : color == 256 ? static_cast<std::uint8_t>(dwgColor::BYLAYER)
                : color == 0 ? static_cast<std::uint8_t>(dwgColor::BYBLOCK)
                             : static_cast<std::uint8_t>(dwgColor::ACIS);
            if (metadataPresent) {
                buf->putCmColorWithFlags(version, method,
                    static_cast<std::uint16_t>(color), rgb24,
                    name, bookName, flags, sb);
            } else {
                buf->putCmColor(version, method,
                    static_cast<std::uint16_t>(color), rgb24,
                    name, bookName, sb);
            }
        };

        if (version >= DRW::AC1024)
            buf->putBitShort(styleVersion);
        buf->putBitShort(contentType);
        buf->putBitShort(drawMLeaderOrder);
        buf->putBitShort(drawLeaderOrder);
        buf->putBitLong(maxLeaderPoints);
        buf->putBitDouble(firstSegmentAngle);
        buf->putBitDouble(secondSegmentAngle);
        buf->putBitShort(leaderType);
        writeColor(leaderColor, leaderColorRgb, leaderColorDwgMethod,
                   leaderColorName, leaderColorBookName,
                   leaderColorDwgMetadataPresent, leaderColorDwgFlags);
        buf->putBitLong(leaderLineWeight);
        buf->putBit(landingEnabled ? 1 : 0);
        buf->putBitDouble(landingGap);
        buf->putBit(autoIncludeLanding ? 1 : 0);
        buf->putBitDouble(landingDistance);
        sb->putVariableText(version, description);
        buf->putBitDouble(arrowHeadSize);
        sb->putVariableText(version, textDefault);
        buf->putBitShort(leftAttachment);
        buf->putBitShort(rightAttachment);
        // Gate on class_version>=2 (styleVersion), not file version — see parseDwg.
        // styleVersion defaults to 2 so AC1021 emits these too (libreDWG parity).
        if (styleVersion >= 2)
            buf->putBitShort(textAngleType);
        buf->putBitShort(textAlignmentType);
        writeColor(textColor, textColorRgb, textColorDwgMethod,
                   textColorName, textColorBookName,
                   textColorDwgMetadataPresent, textColorDwgFlags);
        buf->putBitDouble(textHeight);
        buf->putBit(textFrameEnabled ? 1 : 0);
        if (styleVersion >= 2)
            buf->putBit(alwaysAlignTextLeft ? 1 : 0);
        buf->putBitDouble(alignSpace);
        writeColor(blockColor, blockColorRgb, blockColorDwgMethod,
                   blockColorName, blockColorBookName,
                   blockColorDwgMetadataPresent, blockColorDwgFlags);
        buf->putBitDouble(blockScale.x);
        buf->putBitDouble(blockScale.y);
        buf->putBitDouble(blockScale.z);
        buf->putBit(blockScaleEnabled ? 1 : 0);
        buf->putBitDouble(blockRotation);
        buf->putBit(blockRotationEnabled ? 1 : 0);
        buf->putBitShort(blockConnectionType);
        buf->putBitDouble(scaleFactor);
        buf->putBit(propertyChanged ? 1 : 0);
        buf->putBit(isAnnotative ? 1 : 0);
        buf->putBitDouble(breakSize);
        if (version >= DRW::AC1024) {
            buf->putBitShort(attachmentDirection);
            buf->putBitShort(topAttachment);
            buf->putBitShort(bottomAttachment);
        }
        if (version >= DRW::AC1027)
            buf->putBit(textExtended ? 1 : 0);

        const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
            ? extensionDictionaryFlag() : 0;
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            effectiveXDictFlag, &reactorHandles, xDictHandle);
        hb->putHandle(makeRefW(leaderLineTypeHandle.ref, DRW::DwgHardPointer));
        hb->putHandle(makeRefW(arrowHeadBlockHandle.ref, DRW::DwgHardPointer));
        hb->putHandle(makeRefW(textStyleHandle.ref, DRW::DwgHardPointer));
        hb->putHandle(makeRefW(blockHandle.ref, DRW::DwgHardPointer));
        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;
        callerBody->swap(stagedBody);
        if (separateStrings)
            callerStringDest->swap(stagedStrings);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
        return true;
    } catch (...) {
        return false;
    }
}

// UNDERLAYDEFINITION (AcDb{Pdf,Dgn,Dwf}Definition) — custom-class object.
// Layout: common preamble + TV filename + TV sheetName.
bool DRW_UnderlayDefinition::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    const Kind parsedKind = kind;
    const auto fail = [this, parsedKind, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        kind = parsedKind;
        return false;
    };
    if (buf == nullptr) {
        reset();
        kind = parsedKind;
        return false;
    }
    reset();
    kind = parsedKind;
    try {
    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018) {
        sBuf = &sBuff;
    }
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing UNDERLAYDEFINITION ***************\n");
    if (!ret) return fail();
    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = *sBuf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();
    const auto readText = [version, bodyBuf, bodyStringBuf, bodyEnd, stringEnd](
                               UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                            bodyEnd, stringEnd, value);
    };
    UTF8STRING parsedFilename;
    UTF8STRING parsedSheetName;
    if (!readText(parsedFilename) || !readText(parsedSheetName))
        return fail();
    DRW_DBG(" filename: "); DRW_DBG(parsedFilename);
    DRW_DBG(" sheet: "); DRW_DBG(parsedSheetName); DRW_DBG("\n");

    if (!bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    dwgBuffer hBuff = *buf;
    if (version > DRW::AC1018)
        seekObjectHandleStream(version, &hBuff, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, &hBuff, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();
    if (!buf->isGood() || !sBuf->isGood() || !hBuff.isGood())
        return fail();
    filename = parsedFilename;
    sheetName = parsedSheetName;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}
