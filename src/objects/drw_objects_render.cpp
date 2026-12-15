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
using drw_detail::canonicalDwgCmcColor;
using drw_detail::captureRawBits;
using drw_detail::countFitsObjectBody;
using drw_detail::currentObjectDwgBit;
using drw_detail::hasOpaqueVxBodyTail;
using drw_detail::kMaxCadValueBytes;
using drw_detail::makeRefW;
using drw_detail::minimumHandleCountBudgetWithin;
using drw_detail::minimumObjectRecordBudget;
using drw_detail::objectBodyDataEnd;
using drw_detail::objectBodyFitsSize;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::rawEnumValue;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readCmColorWithinBounds;
using drw_detail::readHandleWithinBody;
using drw_detail::readRawCharWithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;
using drw_detail::vxObjectBodyDataEnd;

namespace {

std::atomic<bool> g_sortEntsSpanDiagnostic{false};

} // namespace

void DRW::setSortEntsSpanDiagnostic(bool enabled) noexcept {
    g_sortEntsSpanDiagnostic.store(enabled, std::memory_order_relaxed);
}

bool DRW_WipeoutVariables::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    if (code == 90) {
        m_classVersion = reader->getInt32();
        return true;
    }
    if (code == 70) {   //global display-frame flag
        const std::int32_t displayFrame = reader->getInt32();
        if (displayFrame < std::numeric_limits<std::int16_t>::min()
            || displayFrame > std::numeric_limits<std::int16_t>::max())
            return false;
        // The public carrier is unsigned, but DXF group 70 is a signed
        // 16-bit wire value. Preserve its 16-bit representation so
        // unsupported values remain distinguishable and strict output can
        // refuse them without narrowing aliases (for example, 65536 -> 0).
        m_displayFrame = static_cast<std::uint16_t>(
            static_cast<std::int16_t>(displayFrame));
        return true;
    }
    return DRW_TableEntry::parseCode(code, reader);
}

bool DRW_WipeoutVariables::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {
    dwgBuffer stringBuffer = *buf;
    bool ret = DRW_TableEntry::parseDwg(version, buf, &stringBuffer, bs);
    DRW_DBG("\n***************************** parsing WipeoutVariables ***********************\n");
    if (!ret)
        return fail();
    // ODA / libreDWG WIPEOUTVARIABLES: a single BS display-frame flag (DXF 70)
    // before START_OBJECT_HANDLE_STREAM.
    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = stringBuffer;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();
    std::int32_t parsedDisplayFrame = 0;
    if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedDisplayFrame)
        || !bodyBuf->isGood()
        || !bodyStringBuf->isGood()
        || parsedDisplayFrame < 0
        || parsedDisplayFrame > std::numeric_limits<std::uint16_t>::max()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();
    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = version > DRW::AC1018 ? &hBuff : buf;
    if (version > DRW::AC1018)
        seekObjectHandleStream(version, hBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle)
        || !buf->isGood() || !hBuf->isGood())
        return fail();
    m_displayFrame = parsedDisplayFrame;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    DRW_DBG("wipeout display_frame: "); DRW_DBG(m_displayFrame); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_WipeoutVariables::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                     dwgBufferW *strBuf,
                                     dwgBufferW *handleBuf) const {
    if (buf == nullptr || !dwgSafety::validReactorCount(numReactors)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1 || m_displayFrame > 1u)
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

        stagedBody.putBitShort(m_displayFrame);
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



bool DRW_SortEntsTable::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    bool captureFieldSpans =
        g_sortEntsSpanDiagnostic.load(std::memory_order_relaxed);
    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {
    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : nullptr;
    bool ret = DRW_TableEntry::parseDwg(version, buf, stringBuf, bs);
    DRW_DBG("\n***************************** parsing SortEntsTable **************************\n");
    if (!ret)
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    std::uint32_t bodyEnd = objSize;
    if (version > DRW::AC1018
        && !objectBodyDataEnd(version, stringBuf, objSize, bodyEnd))
        return fail();

    const std::uint64_t bodyFieldStartBit = currentObjectDwgBit(bodyBuf);
    const std::uint64_t entryCountStartBit = bodyFieldStartBit;
    std::int32_t rawNumEntries = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, rawNumEntries)
        || rawNumEntries < 0
        || rawNumEntries > static_cast<std::int32_t>(kMaxEntries))
        return fail();
    const std::uint64_t entryCountEndBit = currentObjectDwgBit(bodyBuf);
    const std::uint32_t numEntries = static_cast<std::uint32_t>(rawNumEntries);

    if (static_cast<std::uint64_t>(numEntries)
            > minimumObjectRecordBudget(bodyBuf, bodyEnd))
        return fail();

    std::vector<std::uint32_t> parsedSortHandles;
    std::vector<std::pair<std::uint64_t, std::uint64_t>> sortHandleBitSpans;
    if (captureFieldSpans
        && !DRW::reserve(sortHandleBitSpans, static_cast<int>(numEntries)))
        captureFieldSpans = false;
    if (!DRW::reserve(parsedSortHandles, static_cast<int>(numEntries)))
        return fail();
    for (std::uint32_t i = 0; i < numEntries; ++i) {
        const std::uint64_t fieldStartBit = currentObjectDwgBit(bodyBuf);
        dwgHandle sortH;
        if (!readHandleWithinBody(bodyBuf, version, bodyEnd, handle, true,
                                  sortH)
            || sortH.code != DRW::DwgNullReference)
            return fail();
        if (captureFieldSpans)
            sortHandleBitSpans.emplace_back(
                fieldStartBit, currentObjectDwgBit(bodyBuf));
        parsedSortHandles.push_back(sortH.ref);
    }
    if (!bodyBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd))
        return fail();

    const std::uint64_t bodyBitOffset = currentObjectDwgBit(buf);
    if (!objectBodyFitsSize(bodyBitOffset, bodyEnd))
        return fail();

    // Keep the data and handle cursors independent for modern records. The
    // SORTENTSTABLE body ends before its common handle stream; mutating the
    // data cursor here used to hide an overrun and made later checks depend on
    // which version was being parsed.
    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, *handleBuf, handleEndBit))
        return fail();
    seekObjectHandleStream(version, handleBuf, objSize);
    const std::uint64_t handleStreamStartBit = currentObjectDwgBit(handleBuf);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle)
        || !buf->isGood() || !handleBuf->isGood())
        return fail();

    const std::uint64_t ownerFieldStartBit = currentObjectDwgBit(handleBuf);
    dwgHandle ownerH;
    if (!readDwgObjectHandleWithinFrame(version, *handleBuf, true, ownerH)
        || ownerH.code != DRW::DwgSoftPointer
        || ownerH.ref == DRW::NoHandle)
        return fail();
    const std::uint64_t ownerFieldEndBit = currentObjectDwgBit(handleBuf);
    const std::uint32_t parsedBlockOwnerHandle = ownerH.ref;

    if (static_cast<std::uint64_t>(numEntries)
            > minimumHandleCountBudgetWithin(handleBuf, handleEndBit))
        return fail();

    std::vector<std::uint32_t> parsedEntityHandles;
    std::vector<std::pair<std::uint64_t, std::uint64_t>> entityHandleBitSpans;
    if (captureFieldSpans
        && !DRW::reserve(entityHandleBitSpans, static_cast<int>(numEntries)))
        captureFieldSpans = false;
    if (!DRW::reserve(parsedEntityHandles, static_cast<int>(numEntries)))
        return fail();
    for (std::uint32_t i = 0; i < numEntries; ++i) {
        const std::uint64_t fieldStartBit = currentObjectDwgBit(handleBuf);
        dwgHandle entH;
        if (!readDwgObjectHandleWithinFrame(version, *handleBuf, true, entH)
            || entH.code != DRW::DwgSoftPointer)
            return fail();
        if (captureFieldSpans)
            entityHandleBitSpans.emplace_back(
                fieldStartBit, currentObjectDwgBit(handleBuf));
        // Preserve typed null source slots. The adapter's strict graph check
        // rejects any zero entity target before DXF publication.
        parsedEntityHandles.push_back(entH.ref);
    }
    if (!buf->isGood() || !handleBuf->isGood())
        return fail();

    if (captureFieldSpans) {
        try {
            std::ostringstream spanTrace;
            spanTrace << "sortentsSourceSpan coordinateFrame=objectDecompressedBitstreamBits"
                      << " handle=" << handle
                      << " version=" << static_cast<int>(version)
                      << " bodyStart=" << bodyFieldStartBit
                      << " bodyEnd=" << bodyEnd
                      << " count=" << numEntries
                      << " countSpan=" << entryCountStartBit << ':'
                      << entryCountEndBit
                      << " sortSpans=";
            for (std::size_t i = 0u; i < sortHandleBitSpans.size(); ++i) {
                if (i != 0u)
                    spanTrace << ',';
                spanTrace << i << ':' << sortHandleBitSpans[i].first << ':'
                          << sortHandleBitSpans[i].second << ':'
                          << parsedSortHandles[i];
            }
            spanTrace << " handleStreamStart=" << handleStreamStartBit
                      << " handleStreamEnd=" << handleEndBit
                      << " ownerSpan=" << ownerFieldStartBit << ':'
                      << ownerFieldEndBit << ':' << parsedBlockOwnerHandle
                      << " entitySpans=";
            for (std::size_t i = 0u; i < entityHandleBitSpans.size(); ++i) {
                if (i != 0u)
                    spanTrace << ',';
                spanTrace << i << ':' << entityHandleBitSpans[i].first << ':'
                          << entityHandleBitSpans[i].second << ':'
                          << parsedEntityHandles[i];
            }
            spanTrace << '\n';
            std::cerr << spanTrace.str();
        } catch (...) {
            // Optional source diagnostics must never change parsing behavior.
        }
    }

    m_sortHandles = std::move(parsedSortHandles);
    m_blockOwnerHandle = parsedBlockOwnerHandle;
    m_entityHandles = std::move(parsedEntityHandles);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;

    m_dwgEntriesComplete = true;
    DRW_DBG("sortents entries: "); DRW_DBG(static_cast<int>(m_entityHandles.size())); DRW_DBG("\n");
    return buf->isGood() ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_Section::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // SECTION_MANAGER / SECTION_SETTINGS DXF.  Body code 330 reuses the owner
    // handle code, so the "100 AcDbSection*" marker gates the body.  Code map
    // per dwgTs parseObjectsSectionFamilyDxf.ts.
    if (code == 100) { m_dxfInBody = true; return true; }
    if (!m_dxfInBody)
        return DRW_TableEntry::parseCode(code, reader);
    if (m_kind == Manager) {
        switch (code) {
        case 70:  m_isLive = (reader->getInt32() != 0); return true;
        case 90:  m_sectionCount = reader->getInt32(); return true;
        case 330: {
            const std::uint32_t h = reader->getHandleString();
            if (h != 0) {
                if (m_sectionHandles.size() >= dwgSafety::MaxOwnedObjectCount)
                    return false;
                m_sectionHandles.push_back(h);
            }
            return true;
        }
        default: break;
        }
    } else { // Settings
        auto currentType = [this]() -> DRW_SectionTypeSettings* {
            if (m_dxfTypeIndex < 0
                || static_cast<std::size_t>(m_dxfTypeIndex) >= m_types.size())
                return nullptr;
            return &m_types[static_cast<std::size_t>(m_dxfTypeIndex)];
        };
        auto currentGeometry = [this, &currentType]() -> DRW_SectionGeometrySettings* {
            DRW_SectionTypeSettings* type = currentType();
            if (type == nullptr || m_dxfGeometryIndex < 0
                || static_cast<std::size_t>(m_dxfGeometryIndex)
                    >= type->m_geometry.size())
                return nullptr;
            return &type->m_geometry[static_cast<std::size_t>(m_dxfGeometryIndex)];
        };
        switch (code) {
        case 90: {
            const std::int32_t value = reader->getInt32();
            if (DRW_SectionGeometrySettings* geometry = currentGeometry()) {
                geometry->m_numGeometries = value;
            } else if (DRW_SectionTypeSettings* type = currentType()) {
                type->m_type = value;
            } else if (m_settingsInts.size() < 3) {
                m_settingsInts.push_back(value);
                if (m_settingsInts.size() == 1) {
                    m_classVersion = value;
                    m_currentType = value;
                } else if (m_settingsInts.size() == 2) {
                    m_sectionType = value;
                    m_typeCount = value;
                } else {
                    m_generationOptions = value;
                }
            }
            return true;
        }
        case 91: {
            const std::int32_t value = reader->getInt32();
            if (DRW_SectionGeometrySettings* geometry = currentGeometry()) {
                geometry->m_hexIndex = value;
            } else if (DRW_SectionTypeSettings* type = currentType()) {
                type->m_generation = value;
            } else if (m_settingsInts.size() < 3) {
                m_settingsInts.push_back(value);
                if (m_settingsInts.size() == 1) {
                    m_classVersion = value;
                    m_currentType = value;
                } else if (m_settingsInts.size() == 2) {
                    m_sectionType = value;
                    m_typeCount = value;
                } else {
                    m_generationOptions = value;
                }
            }
            return true;
        }
        case 92: {
            const std::int32_t value = reader->getInt32();
            if (DRW_SectionGeometrySettings* geometry = currentGeometry())
                geometry->m_flags = value;
            else if (DRW_SectionTypeSettings* type = currentType())
                type->m_numSources = value;
            return true;
        }
        case 93:
            if (DRW_SectionTypeSettings* type = currentType())
                type->m_numGeometrySettings = reader->getInt32();
            else
                reader->getInt32();
            return true;
        case 1: {
            if (reader->getStringView() == "SectionTypeSettings") {
                if (m_types.size() >= static_cast<std::size_t>(kMaxSectionTypeCount))
                    return false;
                m_types.emplace_back();
                m_dxfTypeIndex = static_cast<int>(m_types.size() - 1);
                m_dxfGeometryIndex = -1;
                return true;
            }
            UTF8STRING value = reader->getUtf8String();
            if (DRW_SectionGeometrySettings* geometry = currentGeometry()) {
                if (!replaceDxfRetainedStringField(
                        reader, geometry->m_dxfRetainedPlotStyleBytes,
                        geometry->m_plotStyle, std::move(value)))
                    return false;
            } else if (DRW_SectionTypeSettings* type = currentType()) {
                const bool mirrorDestination = m_destinationFile.empty();
                const std::size_t oldTypeBytes =
                    type->m_dxfRetainedDestinationFileBytes;
                if (oldTypeBytes > m_dxfRetainedDestinationTextBytes)
                    return false;
                std::size_t ownerBytes =
                    m_dxfRetainedDestinationTextBytes - oldTypeBytes;
                const std::size_t maxBytes =
                    (std::numeric_limits<std::size_t>::max)();
                if (value.size() > maxBytes - ownerBytes)
                    return false;
                ownerBytes += value.size();
                const std::size_t valueBytes = value.size();
                if (mirrorDestination) {
                    if (value.size() > maxBytes - ownerBytes)
                        return false;
                    ownerBytes += value.size();
                }
                UTF8STRING typeDestination = std::move(value);
                UTF8STRING topLevelDestination;
                if (mirrorDestination)
                    topLevelDestination = typeDestination;
                if (!replaceDxfRetainedStringBytes(
                        reader, m_dxfRetainedDestinationTextBytes,
                        ownerBytes))
                    return false;
                type->m_destinationFile = std::move(typeDestination);
                type->m_dxfRetainedDestinationFileBytes =
                    reader->retainedByteBudget() != nullptr
                        ? valueBytes : 0u;
                if (mirrorDestination) {
                    m_destinationFile = std::move(topLevelDestination);
                    m_dxfRetainedDestinationFileMirrorBytes =
                        reader->retainedByteBudget() != nullptr
                            ? valueBytes : 0u;
                }
            }
            return true;
        }
        case 2: {
            if (reader->getStringView() == "SectionGeometrySettings") {
                DRW_SectionTypeSettings* type = currentType();
                if (type == nullptr
                    || type->m_geometry.size()
                        >= static_cast<std::size_t>(kMaxSectionGeometryCount))
                    return false;
                type->m_geometry.emplace_back();
                m_dxfGeometryIndex = static_cast<int>(type->m_geometry.size() - 1);
            } else if (DRW_SectionGeometrySettings* geometry = currentGeometry()) {
                UTF8STRING value = reader->getUtf8String();
                if (!replaceDxfRetainedStringField(
                        reader, geometry->m_dxfRetainedHatchPatternBytes,
                        geometry->m_hatchPattern, std::move(value)))
                    return false;
            } else {
                reader->getUtf8String();
            }
            return true;
        }
        case 3:
            reader->getUtf8String();
            return true;
        case 8:
            if (DRW_SectionGeometrySettings* geometry = currentGeometry()) {
                if (!replaceDxfRetainedStringField(
                        reader, geometry->m_dxfRetainedLayerBytes,
                        geometry->m_layer, reader->getUtf8String()))
                    return false;
            } else {
                reader->getUtf8String();
            }
            return true;
        case 6:
            if (DRW_SectionGeometrySettings* geometry = currentGeometry()) {
                if (!replaceDxfRetainedStringField(
                        reader, geometry->m_dxfRetainedLineTypeBytes,
                        geometry->m_lineType, reader->getUtf8String()))
                    return false;
            } else {
                reader->getUtf8String();
            }
            return true;
        case 40:
            if (DRW_SectionGeometrySettings* geometry = currentGeometry())
                geometry->m_lineTypeScale = reader->getDouble();
            else
                reader->getDouble();
            return true;
        case 41:
            if (DRW_SectionGeometrySettings* geometry = currentGeometry())
                geometry->m_hatchAngle = reader->getDouble();
            else
                reader->getDouble();
            return true;
        case 42:
            if (DRW_SectionGeometrySettings* geometry = currentGeometry())
                geometry->m_hatchSpacing = reader->getDouble();
            else
                reader->getDouble();
            return true;
        case 43:
            if (DRW_SectionGeometrySettings* geometry = currentGeometry())
                geometry->m_hatchScale = reader->getDouble();
            else
                reader->getDouble();
            return true;
        case 62: // Retain the historical local alias when reading old files.
        case 63:
            if (DRW_SectionGeometrySettings* geometry = currentGeometry()) {
                geometry->m_color = reader->getInt32();
                geometry->m_rgbColor = 0;
                geometry->m_hasRgbColor = false;
                geometry->m_colorMethod = 0;
                geometry->m_colorFlags = 0;
                geometry->m_colorRawIndex = 0;
                geometry->m_colorName.clear();
                geometry->m_colorBookName.clear();
            } else
                reader->getInt32();
            return true;
        case 420:
            if (DRW_SectionGeometrySettings* geometry = currentGeometry()) {
                geometry->m_hasRgbColor = true;
                geometry->m_rgbColor = reader->getInt32();
                geometry->m_colorMethod = 0;
                geometry->m_colorFlags = 0;
                geometry->m_colorRawIndex = 0;
                geometry->m_colorName.clear();
                geometry->m_colorBookName.clear();
            } else {
                reader->getInt32();
            }
            return true;
        case 70:
            if (DRW_SectionGeometrySettings* geometry = currentGeometry()) {
                const int value = reader->getInt32();
                if (value < 0
                    || value > std::numeric_limits<std::uint16_t>::max())
                    return false;
                geometry->m_faceTransparency =
                    static_cast<std::uint16_t>(value);
            } else {
                reader->getInt32();
            }
            return true;
        case 71:
            if (DRW_SectionGeometrySettings* geometry = currentGeometry()) {
                const int value = reader->getInt32();
                if (value < 0
                    || value > std::numeric_limits<std::uint16_t>::max())
                    return false;
                geometry->m_edgeTransparency =
                    static_cast<std::uint16_t>(value);
            } else {
                reader->getInt32();
            }
            return true;
        case 72:
            if (DRW_SectionGeometrySettings* geometry = currentGeometry()) {
                const int value = reader->getInt32();
                if (value < 0
                    || value > std::numeric_limits<std::uint16_t>::max())
                    return false;
                geometry->m_hatchType =
                    static_cast<std::uint16_t>(value);
            } else {
                reader->getInt32();
            }
            return true;
        case 370:
            if (DRW_SectionGeometrySettings* geometry = currentGeometry())
                geometry->m_lineWeight = reader->getInt32();
            else
                reader->getInt32();
            return true;
        case 330:
            if (DRW_SectionTypeSettings* type = currentType()) {
                if (type->m_sourceHandles.size()
                    >= static_cast<std::size_t>(kMaxSectionSourceCount))
                    return false;
                const std::uint32_t handle = reader->getHandleString();
                type->m_sourceHandles.push_back(handle);
                if (m_sourceHandle == 0)
                    m_sourceHandle = handle;
            } else {
                m_sourceHandle = reader->getHandleString();
            }
            return true;
        case 331:
            if (DRW_SectionTypeSettings* type = currentType()) {
                const std::uint32_t handle = reader->getHandleString();
                type->m_destinationBlockHandle = handle;
                if (m_destinationBlockHandle == 0)
                    m_destinationBlockHandle = handle;
            } else {
                m_destinationBlockHandle = reader->getHandleString();
            }
            return true;
        default:
            break;
        }
    }
    return DRW_TableEntry::parseCode(code, reader);
}

bool DRW_Section::parseDwg(DRW::Version version, dwgBuffer *buf,
                           std::uint32_t bs) {
    if (buf == nullptr) {
        reset();
        return false;
    }

    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };

    try {
    dwgBuffer stringBuffer = *buf;
    if (!DRW_TableEntry::parseDwg(version, buf, &stringBuffer, bs))
        return fail();

    std::uint32_t bodyEnd = objSize;
    std::uint32_t stringEnd = objSize;
    if (version > DRW::AC1018 && objSize != 0) {
        std::uint64_t stringStartBit = 0;
        std::uint64_t stringEndBit = 0;
        if (!stringBuffer.getR2007StringStreamBounds(
                objSize, stringStartBit, stringEndBit)
            || stringStartBit > objSize || stringEndBit > objSize
            || stringEndBit < stringStartBit
            || stringStartBit > std::numeric_limits<std::uint32_t>::max()
            || stringEndBit > std::numeric_limits<std::uint32_t>::max()
            || currentObjectDwgBit(&stringBuffer) != stringStartBit)
            return fail();
        bodyEnd = static_cast<std::uint32_t>(stringStartBit);
        stringEnd = static_cast<std::uint32_t>(stringEndBit);
        if (!vxObjectBodyDataEnd(version, &stringBuffer, objSize, bodyEnd))
            return fail();
    }

    const auto bodyWithinBounds = [&]() {
        return version <= DRW::AC1018 || objSize == 0
            || currentObjectDwgBit(buf) <= bodyEnd;
    };
    dwgBuffer *textBuffer = version > DRW::AC1018 ? &stringBuffer : buf;

    if (m_kind == Manager) {
        bool parsedIsLive = false;
        std::int32_t parsedSectionCount = 0;
        if (!readBitWithinBody(buf, version, bodyEnd, parsedIsLive)
            || !readBitShortWithinBody(buf, version, bodyEnd,
                                       parsedSectionCount)
            || !buf->isGood() || !stringBuffer.isGood() || !bodyWithinBounds()
            || parsedSectionCount < 0
            || parsedSectionCount > kMaxSectionCount)
            return fail();

        const std::uint64_t rawStartBit = currentObjectDwgBit(buf);
        std::vector<std::uint8_t> parsedRawData;
        const bool hasOpaqueBodyTail =
            objSize != 0 && hasOpaqueVxBodyTail(rawStartBit, bodyEnd);
        if (hasOpaqueBodyTail
            && !captureRawBits(buf, rawStartBit, bodyEnd, parsedRawData))
            return fail();

        dwgBuffer handleBuffer = *buf;
        std::uint64_t handleEndBit = 0;
        if (!getDwgHandleEndBit(version, handleBuffer, handleEndBit))
            return fail();
        seekObjectHandleStream(version, &handleBuffer, objSize,
                               /*includeLegacyObjectSize=*/true);
        std::uint32_t parsedParentHandle = 0;
        std::vector<std::uint32_t> parsedReactors;
        std::uint32_t parsedXDictHandle = 0;
        if (!this->readDwgObjectCommonHandles(version, &handleBuffer, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
            return fail();

        if (static_cast<std::uint64_t>(parsedSectionCount)
                > minimumHandleCountBudgetWithin(&handleBuffer, handleEndBit))
            return fail();

        std::vector<std::uint32_t> parsedSectionHandles;
        if (!DRW::reserve(parsedSectionHandles, parsedSectionCount))
            return fail();
        for (std::int32_t i = 0; i < parsedSectionCount; ++i) {
            dwgHandle sectionHandle;
            if (!readDwgObjectHandleWithinFrame(version, handleBuffer, false, sectionHandle))
                return fail();
            if (sectionHandle.ref != 0)
                parsedSectionHandles.push_back(sectionHandle.ref);
        }
        if (!buf->isGood() || !stringBuffer.isGood() || !handleBuffer.isGood())
            return fail();

        m_isLive = parsedIsLive;
        m_sectionCount = parsedSectionCount;
        m_sectionHandles = std::move(parsedSectionHandles);
        parentHandle = parsedParentHandle;
        reactorHandles = std::move(parsedReactors);
        xDictHandle = parsedXDictHandle;
        if (hasOpaqueBodyTail) {
            m_rawData = std::move(parsedRawData);
            m_rawDataBitSize = static_cast<std::uint32_t>(
                bodyEnd - rawStartBit);
            m_rawDataValid = true;
            m_rawDataVersion = version;
        }
        return true;
    }

    std::int32_t parsedCurrentType = 0;
    std::int32_t parsedTypeCount = 0;
    std::vector<DRW_SectionTypeSettings> parsedTypes;

    const auto readBodyLong = [&](std::int32_t& value) {
        return readBitLongWithinBody(buf, version, bodyEnd, value)
            && bodyWithinBounds();
    };
    const auto readBodyShort = [&](std::uint16_t& value) {
        std::int32_t parsed = 0;
        if (!readBitShortWithinBody(buf, version, bodyEnd, parsed))
            return false;
        value = static_cast<std::uint16_t>(parsed);
        return bodyWithinBounds();
    };
    const auto readBodyDouble = [&](double& value) {
        return readBitDoubleWithinBody(buf, version, bodyEnd, value)
            && bodyWithinBounds();
    };
    const auto readBodyColor = [&](DRW_SectionGeometrySettings& geometry) {
        std::uint32_t parsedColor = 0;
        std::int32_t parsedRgb = -1;
        UTF8STRING parsedName, parsedBookName;
        std::uint8_t parsedMethod = 0;
        std::uint8_t parsedFlags = 0;
        std::uint16_t parsedRawIndex = 0;
        if (!readCmColorWithinBounds(buf, textBuffer, version, bodyEnd,
                                     stringEnd, parsedColor,
                                     &parsedRgb, &parsedName, &parsedBookName,
                                     &geometry.m_hasRgbColor, &parsedMethod,
                                     &parsedFlags, &parsedRawIndex))
            return false;
        geometry.m_color = static_cast<std::int32_t>(parsedColor);
        geometry.m_rgbColor = geometry.m_hasRgbColor ? parsedRgb : 0;
        geometry.m_colorMethod = parsedMethod;
        geometry.m_colorFlags = parsedFlags;
        geometry.m_colorRawIndex = parsedRawIndex;
        geometry.m_colorName = std::move(parsedName);
        geometry.m_colorBookName = std::move(parsedBookName);
        return bodyWithinBounds();
    };
    const auto readBodyText = [&](UTF8STRING& value) {
        return readVariableTextWithinBounds(buf, textBuffer, version, bodyEnd,
                                            stringEnd, value)
            && bodyWithinBounds();
    };

    if (!readBodyLong(parsedCurrentType)
        || !readBodyLong(parsedTypeCount)
        || parsedTypeCount < 0
        || parsedTypeCount > kMaxSectionTypeCount
        || !countFitsObjectBody(buf, version, bodyEnd, parsedTypeCount, 10))
        return fail();

    if (!DRW::reserve(parsedTypes, parsedTypeCount))
        return fail();
    for (std::int32_t typeIndex = 0; typeIndex < parsedTypeCount; ++typeIndex) {
        DRW_SectionTypeSettings type;
        if (!readBodyLong(type.m_type)
            || !readBodyLong(type.m_generation)
            || !readBodyLong(type.m_numSources)
            || type.m_numSources < 0
            || type.m_numSources > kMaxSectionSourceCount
            || !readBodyText(type.m_destinationFile)
            || !readBodyLong(type.m_numGeometrySettings)
            || type.m_numGeometrySettings < 0
            || type.m_numGeometrySettings > kMaxSectionGeometryCount
            || !countFitsObjectBody(buf, version, bodyEnd,
                                    type.m_numGeometrySettings, 32)
            || !countFitsObjectBody(textBuffer, version, stringEnd,
                                    type.m_numGeometrySettings, 8))
            return fail();

        if (!DRW::reserve(type.m_geometry, type.m_numGeometrySettings))
            return fail();
        for (std::int32_t geometryIndex = 0;
             geometryIndex < type.m_numGeometrySettings; ++geometryIndex) {
            DRW_SectionGeometrySettings geometry;
            if (!readBodyLong(geometry.m_numGeometries)
                || !readBodyLong(geometry.m_hexIndex)
                || !readBodyLong(geometry.m_flags)
                || geometry.m_numGeometries < 0
                || geometry.m_numGeometries > kMaxSectionGeometryEntryCount
                || !readBodyColor(geometry)
                || !readBodyText(geometry.m_layer)
                || !readBodyText(geometry.m_lineType)
                || !readBodyDouble(geometry.m_lineTypeScale)
                || !readBodyText(geometry.m_plotStyle)
                || !readBodyLong(geometry.m_lineWeight)
                || !readBodyShort(geometry.m_faceTransparency)
                || !readBodyShort(geometry.m_edgeTransparency)
                || !readBodyShort(geometry.m_hatchType)
                || !readBodyText(geometry.m_hatchPattern)
                || !readBodyDouble(geometry.m_hatchAngle)
                || !readBodyDouble(geometry.m_hatchSpacing)
                || !readBodyDouble(geometry.m_hatchScale))
                return fail();
            if (geometry.m_hatchPattern.empty())
                geometry.m_hatchPattern = "SOLID";
            type.m_geometry.push_back(std::move(geometry));
        }
        parsedTypes.push_back(std::move(type));
    }

    const std::uint64_t rawStartBit = currentObjectDwgBit(buf);
    std::vector<std::uint8_t> parsedRawData;
    const bool hasOpaqueBodyTail =
        objSize != 0 && hasOpaqueVxBodyTail(rawStartBit, bodyEnd);
    if (hasOpaqueBodyTail
        && !captureRawBits(buf, rawStartBit, bodyEnd, parsedRawData))
        return fail();

    // The handle stream follows the bounded body.  Type source and destination
    // handles are hard/soft pointer references and therefore are not offset
    // resolved; only the common owner handle uses the object-base offset.
    if (version > DRW::AC1018 && objSize != 0) {
        if (!buf->setPosition(objSize >> 3))
            return fail();
        buf->setBitPos(static_cast<std::uint8_t>(objSize & 7));
        if (!buf->isGood())
            return fail();
    }

    dwgBuffer handleBuffer = *buf;
    std::uint64_t handleEndBit = 0;
    if (!getDwgHandleEndBit(version, handleBuffer, handleEndBit))
        return fail();
    seekObjectHandleStream(version, &handleBuffer, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, &handleBuffer, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    for (DRW_SectionTypeSettings& type : parsedTypes) {
        const std::uint64_t minimumSourceHandleCount =
            static_cast<std::uint64_t>(type.m_numSources) + 1u;
        if (minimumSourceHandleCount > minimumHandleCountBudgetWithin(
                &handleBuffer, handleEndBit))
            return fail();
        if (!DRW::reserve(type.m_sourceHandles, type.m_numSources))
            return fail();
        for (std::int32_t sourceIndex = 0;
             sourceIndex < type.m_numSources; ++sourceIndex) {
            dwgHandle sourceHandle;
            if (!readDwgObjectHandleWithinFrame(version, handleBuffer, false, sourceHandle))
                return fail();
            type.m_sourceHandles.push_back(sourceHandle.ref);
        }
        dwgHandle destinationBlockHandle;
        if (!readDwgObjectHandleWithinFrame(version, handleBuffer, false, destinationBlockHandle))
            return fail();
        type.m_destinationBlockHandle = destinationBlockHandle.ref;
    }

    if (!buf->isGood() || !stringBuffer.isGood() || !handleBuffer.isGood())
        return fail();

    m_classVersion = 0;
    m_sectionType = parsedCurrentType;
    m_generationOptions = 0;
    m_currentType = parsedCurrentType;
    m_typeCount = parsedTypeCount;
    m_types = std::move(parsedTypes);
    if (!m_types.empty()) {
        m_sourceHandle = m_types.front().m_sourceHandles.empty()
            ? 0 : m_types.front().m_sourceHandles.front();
        m_destinationBlockHandle = m_types.front().m_destinationBlockHandle;
        m_destinationFile = m_types.front().m_destinationFile;
    }
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    if (hasOpaqueBodyTail) {
        m_rawData = std::move(parsedRawData);
        m_rawDataBitSize = static_cast<std::uint32_t>(bodyEnd - rawStartBit);
        m_rawDataValid = true;
        m_rawDataVersion = version;
    }
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_Section::encodeDwg(DRW::Version version, dwgBufferW *buf,
                            dwgBufferW *strBuf, dwgBufferW *handleBuf) const {
    if (buf == nullptr || version < DRW::AC1021)
        return false;
    if (m_rawDataValid && m_rawDataVersion != DRW::UNKNOWNV
        && version != m_rawDataVersion)
        return false;
    if (reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1)
        return false;

    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest = strBuf != nullptr ? strBuf
                                                           : callerBody;
    dwgBufferW *const callerHandleDest = handleBuf != nullptr ? handleBuf
                                                               : callerBody;
    const bool separateStrings = callerStringDest != callerBody;
    const bool separateHandles = callerHandleDest != callerBody
        && callerHandleDest != callerStringDest;
    try {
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
    dwgBufferW *sb = strBuf != nullptr ? strBuf : buf;
    dwgBufferW *hb = handleBuf != nullptr ? handleBuf : buf;
    const auto publish = [&]() {
        callerBody->swap(stagedBody);
        if (separateStrings)
            callerStringDest->swap(stagedStrings);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
    };
    const std::int32_t reactorCount = static_cast<std::int32_t>(
        reactorHandles.size());
    if (m_kind == Manager) {
        if (m_sectionHandles.size()
                > static_cast<std::size_t>(kMaxSectionCount)
            || m_sectionHandles.size()
                > static_cast<std::size_t>(std::numeric_limits<std::uint16_t>::max()))
            return false;
        buf->putBit(m_isLive ? 1 : 0);
        buf->putBitShort(static_cast<std::uint16_t>(m_sectionHandles.size()));
        if (m_rawDataValid
            && !appendRawBits(m_rawData, m_rawDataBitSize, buf))
            return false;
        putCommonObjectHandlePrefix(hb, static_cast<std::uint32_t>(parentHandle),
                                    reactorCount, xDictFlag, &reactorHandles,
                                    xDictHandle);
        for (std::uint32_t handle : m_sectionHandles)
            hb->putHandle(makeRefW(handle, DRW::DwgHardPointer));
        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;
        publish();
        return true;
    }

    if (m_types.size() > static_cast<std::size_t>(kMaxSectionTypeCount))
        return false;
    const auto prepareGeometryColor = [version, strBuf, buf](
            const DRW_SectionGeometrySettings& geometry,
            std::uint8_t& method, std::uint16_t& index,
            std::uint8_t& flags) {
        const std::int32_t scalar = geometry.m_color < 0
            ? 256 : geometry.m_color;
        const bool hasRgb = geometry.m_hasRgbColor
            || geometry.m_rgbColor != 0;
        const std::int32_t rgb = hasRgb ? geometry.m_rgbColor : -1;
        std::uint8_t canonicalMethod = 0u;
        flags = geometry.m_colorFlags;
        if (flags == 0u && (!geometry.m_colorName.empty()
                            || !geometry.m_colorBookName.empty())) {
            flags = static_cast<std::uint8_t>(
                (geometry.m_colorName.empty() ? 0u : 1u)
                | (geometry.m_colorBookName.empty() ? 0u : 2u));
        }
        if (scalar < 0 || scalar > 256
            || !canonicalDwgCmcColor(static_cast<std::uint32_t>(scalar),
                                     rgb, canonicalMethod, index)
            || (geometry.m_colorMethod != 0u
                && geometry.m_colorMethod != canonicalMethod)
            || geometry.m_colorRawIndex != 0u
            || (flags & ~0x03u) != 0u
            || ((flags & 0x01u) == 0u
                && !geometry.m_colorName.empty())
            || ((flags & 0x02u) == 0u
                && !geometry.m_colorBookName.empty())
            || geometry.m_colorName.size() > kMaxCadValueBytes
            || geometry.m_colorBookName.size()
                > kMaxCadValueBytes - geometry.m_colorName.size()
            || (version > DRW::AC1018 && flags != 0u
                && (strBuf == nullptr || strBuf == buf))
            || (version < DRW::AC1018
                && (flags != 0u || hasRgb
                    || !geometry.m_colorName.empty()
                    || !geometry.m_colorBookName.empty())))
            return false;
        method = geometry.m_colorMethod != 0u
            ? geometry.m_colorMethod : canonicalMethod;
        return true;
    };
    for (const DRW_SectionTypeSettings& type : m_types) {
        if (type.m_sourceHandles.size()
                > static_cast<std::size_t>(kMaxSectionSourceCount)
            || type.m_geometry.size()
                > static_cast<std::size_t>(kMaxSectionGeometryCount))
            return false;
        for (const DRW_SectionGeometrySettings& geometry : type.m_geometry) {
            std::uint8_t method = 0u, flags = 0u;
            std::uint16_t index = 0u;
            if (geometry.m_numGeometries < 0
                || geometry.m_numGeometries > kMaxSectionGeometryEntryCount
                || !prepareGeometryColor(geometry, method, index, flags))
                return false;
        }
    }
    buf->putBitLong(m_currentType);
    buf->putBitLong(static_cast<std::int32_t>(m_types.size()));
    for (const DRW_SectionTypeSettings& type : m_types) {
        buf->putBitLong(type.m_type);
        buf->putBitLong(type.m_generation);
        buf->putBitLong(static_cast<std::int32_t>(type.m_sourceHandles.size()));
        sb->putVariableText(version, type.m_destinationFile);
        buf->putBitLong(static_cast<std::int32_t>(type.m_geometry.size()));
        for (const DRW_SectionGeometrySettings& geometry : type.m_geometry) {
            buf->putBitLong(geometry.m_numGeometries);
            buf->putBitLong(geometry.m_hexIndex);
            buf->putBitLong(geometry.m_flags);
            std::uint8_t method = 0u, flags = 0u;
            std::uint16_t index = 0u;
            const bool prepared = prepareGeometryColor(
                geometry, method, index, flags);
            if (!prepared)
                return false;
            const std::int32_t rgb = geometry.m_hasRgbColor
                    || geometry.m_rgbColor != 0
                ? geometry.m_rgbColor : -1;
            buf->putCmColorWithFlags(
                version, method, index, rgb, geometry.m_colorName,
                geometry.m_colorBookName, flags, sb);
            sb->putVariableText(version, geometry.m_layer);
            sb->putVariableText(version, geometry.m_lineType);
            buf->putBitDouble(geometry.m_lineTypeScale);
            sb->putVariableText(version, geometry.m_plotStyle);
            buf->putBitLong(geometry.m_lineWeight);
            buf->putBitShort(geometry.m_faceTransparency);
            buf->putBitShort(geometry.m_edgeTransparency);
            buf->putBitShort(geometry.m_hatchType);
            sb->putVariableText(version, geometry.m_hatchPattern.empty()
                                     ? UTF8STRING("SOLID")
                                     : geometry.m_hatchPattern);
            buf->putBitDouble(geometry.m_hatchAngle);
            buf->putBitDouble(geometry.m_hatchSpacing);
            buf->putBitDouble(geometry.m_hatchScale);
        }
    }

    if (m_rawDataValid
        && !appendRawBits(m_rawData, m_rawDataBitSize, buf))
        return false;

    // The DWG specification places destination/source references after the
    // common object handle prefix, in type order.
    putCommonObjectHandlePrefix(hb, static_cast<std::uint32_t>(parentHandle),
                                reactorCount, xDictFlag, &reactorHandles,
                                xDictHandle);
    for (const DRW_SectionTypeSettings& type : m_types) {
        for (std::uint32_t handle : type.m_sourceHandles)
            hb->putHandle(makeRefW(handle, DRW::DwgHardPointer));
        hb->putHandle(makeRefW(
            type.m_destinationBlockHandle, DRW::DwgSoftPointer));
    }
    if (!buf->isGood() || !sb->isGood() || !hb->isGood())
        return false;
    publish();
    return true;
    } catch (...) {
        return false;
    }
}

bool DRW_RenderSettings::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    return parseDxfValue(code, reader, 8u);
}

bool DRW_RenderSettings::parseDxfValue(
        int code, const std::unique_ptr<dxfReader>& reader,
        unsigned stringRoles) {
    // Positional values stay available independently of the named projection.
    // The production DXF decoder supplies original subclass-specific string
    // roles; direct parseCode callers retain the markerless compatibility path.
    switch (code) {
    case 90:
        if (m_longs.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        m_longs.push_back(reader->getInt32());
        if (m_longs.size() == 1) m_classVersion = m_longs.front();
        break;
    case 1:
        if (m_strings.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        {
            const std::size_t stringIndex = m_strings.size();
            UTF8STRING value = reader->getUtf8String();
            const std::size_t valueBytes = value.size();
            if (!appendDxfRetainedStringField(
                    reader, m_dxfRetainedStringVectorBytes, m_strings,
                    std::move(value)))
                return false;

            const auto rollbackString = [this, &reader, valueBytes]() {
                if (reader->retainedByteBudget() != nullptr) {
                    if (valueBytes > m_dxfRetainedStringVectorBytes
                        || !releaseDxfRetainedStringBytes(valueBytes))
                        return false;
                    m_dxfRetainedStringVectorBytes -= valueBytes;
                }
                m_strings.pop_back();
                return true;
            };

            if (stringRoles == 8u) {
                stringRoles = stringIndex == 0u ? 1u : 0u;
                if (m_kind == Environment && stringIndex == 0u)
                    stringRoles |= 2u;
                if (m_kind == Settings || m_kind == RapidRT
                    || m_kind == MentalRay) {
                    if (stringIndex == 1u) stringRoles |= 2u;
                    if (stringIndex == 2u) stringRoles |= 4u;
                }
            }
            const UTF8STRING& retainedValue = m_strings.back();
            bool retainedNamedField = true;
            if ((stringRoles & 1u) != 0u) {
                retainedNamedField = replaceDxfRetainedStringField(
                    reader, m_dxfRetainedNameBytes, m_name, retainedValue);
            }
            if (retainedNamedField && (stringRoles & 2u) != 0u) {
                retainedNamedField = replaceDxfRetainedStringField(
                    reader, m_dxfRetainedEnvironmentFilenameBytes,
                    m_environmentImageFilename, retainedValue);
            }
            if (retainedNamedField && (stringRoles & 4u) != 0u) {
                retainedNamedField = replaceDxfRetainedStringField(
                    reader, m_dxfRetainedDescriptionBytes,
                    m_description, retainedValue);
            }
            if (!retainedNamedField) {
                if (!rollbackString())
                    return false;
                return false;
            }
        }
        break;
    case 290:
        if (m_bools.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        m_bools.push_back(reader->getInt32() != 0);
        break;
    case 70:
        if (m_shorts.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        m_shorts.push_back(reader->getInt32());
        break;
    case 280:
        if (m_bytes.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        m_bytes.push_back(reader->getInt32());
        break;
    case 40:
        if (m_doubles.size() >= dwgSafety::MaxOwnedObjectCount)
            return false;
        m_doubles.push_back(reader->getDouble());
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

void DRW_RenderSettings::finalize(){
    const auto lng = [&](std::size_t i, std::int32_t d){
        return i < m_longs.size() ? m_longs[i] : d; };
    const auto bl  = [&](std::size_t i){ return i < m_bools.size() ? m_bools[i] : false; };
    const auto byt = [&](std::size_t i){ return i < m_bytes.size() ? m_bytes[i] : 0; };
    const auto dbl = [&](std::size_t i){ return i < m_doubles.size() ? m_doubles[i] : 0.0; };
    if (m_kind == Settings || m_kind == RapidRT || m_kind == MentalRay) {
        m_fogEnabled = bl(0);
        m_fogBackgroundEnabled = bl(1);
        m_backfacesEnabled = bl(2);
        m_environmentImageEnabled = bl(3);
        m_name = m_strings.empty() ? UTF8STRING() : m_strings[0];
        m_environmentImageFilename = m_strings.size() > 1
            ? m_strings[1] : UTF8STRING();
        m_description = m_strings.size() > 2
            ? m_strings[2] : UTF8STRING();
        m_displayIndex = lng(1, 0);
    } else if (m_kind == Environment) {
        m_fogEnabled = bl(0);
        m_fogBackgroundEnabled = bl(1);
        m_environmentImageEnabled = bl(2);
        m_fogColorR = byt(0); m_fogColorG = byt(1); m_fogColorB = byt(2);
        m_fogDensityNear = dbl(0); m_fogDensityFar = dbl(1);
        m_fogDistanceNear = dbl(2); m_fogDistanceFar = dbl(3);
    } else if (m_kind == Global) {
        m_procedure = lng(1, 0);
        m_destination = lng(2, 0);
    }
}

void DRW_RenderSettings::reset() {
    const Kind kind = m_kind;
    DRW_TableEntry::reset();
    tType = DRW::RENDERSETTINGS;
    m_kind = kind;
    m_classVersion = 0;
    m_name.clear();
    m_longs.clear();
    m_strings.clear();
    m_dxfRetainedStringVectorBytes = 0u;
    m_dxfRetainedNameBytes = 0u;
    m_dxfRetainedEnvironmentFilenameBytes = 0u;
    m_dxfRetainedDescriptionBytes = 0u;
    m_bools.clear();
    m_shorts.clear();
    m_bytes.clear();
    m_doubles.clear();
    m_fogEnabled = false;
    m_fogBackgroundEnabled = false;
    m_backfacesEnabled = false;
    m_environmentImageEnabled = false;
    m_environmentImageFilename.clear();
    m_description.clear();
    m_displayIndex = 0;
    m_hasPredefined = false;
    m_hasPredefinedPresent = false;
    m_fogColorR = 0;
    m_fogColorG = 0;
    m_fogColorB = 0;
    m_fogDensityNear = 0.0;
    m_fogDensityFar = 0.0;
    m_fogDistanceNear = 0.0;
    m_fogDistanceFar = 0.0;
    m_procedure = 0;
    m_destination = 0;
    m_rawData.clear();
    m_rawDataBitSize = 0;
    m_rawDataValid = false;
    m_rawDataVersion = DRW::UNKNOWNV;
}

bool DRW_RenderSettings::parseDwg(DRW::Version version, dwgBuffer *buf,
                                  std::uint32_t bs) {
    const Kind kind = m_kind;
    const auto fail = [this, kind, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        m_kind = kind;
        reset();
        return false;
    };
    reset();
    m_kind = kind;
    if (buf == nullptr || version < DRW::AC1015)
        return fail();

    try {

    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, stringBuf, bs))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = *stringBuf;
    dwgBuffer *bodyBuf = &bodyBuffer;
    dwgBuffer *bodyStringBuf = stringBuf != buf ? &bodyStringBuffer
                                                 : &bodyBuffer;
    std::uint32_t bodyEnd = objSize;
    std::uint32_t stringEnd = objSize;
    if (version > DRW::AC1018 && objSize != 0) {
        std::uint64_t stringStartBit = 0;
        std::uint64_t stringEndBit = 0;
        if (!stringBuffer.getR2007StringStreamBounds(
                objSize, stringStartBit, stringEndBit)
            || stringStartBit > objSize || stringEndBit > objSize
            || stringEndBit < stringStartBit
            || stringStartBit > std::numeric_limits<std::uint32_t>::max()
            || stringEndBit > std::numeric_limits<std::uint32_t>::max()
            || currentObjectDwgBit(&stringBuffer) != stringStartBit)
            return fail();
        bodyEnd = static_cast<std::uint32_t>(stringStartBit);
        stringEnd = static_cast<std::uint32_t>(stringEndBit);
        if (!vxObjectBodyDataEnd(version, &stringBuffer, objSize, bodyEnd))
            return fail();
    }
    std::int32_t classVersion = 0;
    std::vector<std::int32_t> longs;
    std::vector<UTF8STRING> strings;
    std::vector<bool> bools;
    std::vector<std::int32_t> shorts;
    std::vector<std::int32_t> bytes;
    std::vector<double> doubles;
    bool hasPredefined = false;
    bool hasPredefinedPresent = false;
    const auto readLong = [&](std::int32_t& value) {
        return readBitLongWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readShort = [&](std::int32_t& value) {
        return readBitShortWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readBool = [&](bool& value) {
        return readBitWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readByte = [&](std::uint8_t& value) {
        return readRawCharWithinBody(bodyBuf, version, bodyEnd, value);
    };
    const auto readDouble = [&](double& value) {
        return readBitDoubleWithinBody(bodyBuf, version, bodyEnd, value)
            && std::isfinite(value);
    };
    const auto readText = [&](UTF8STRING& value) {
        return readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                            bodyEnd, stringEnd, value);
    };
    const auto appendLong = [&]() {
        std::int32_t value = 0;
        if (!readLong(value))
            return false;
        longs.push_back(value);
        return true;
    };
    const auto appendShort = [&]() {
        std::int32_t value = 0;
        if (!readShort(value))
            return false;
        shorts.push_back(value);
        return true;
    };
    const auto appendBool = [&]() {
        bool value = false;
        if (!readBool(value))
            return false;
        bools.push_back(value);
        return true;
    };
    const auto appendByte = [&]() {
        std::uint8_t value = 0;
        if (!readByte(value))
            return false;
        bytes.push_back(value);
        return true;
    };
    const auto appendDouble = [&]() {
        double value = 0.0;
        if (!readDouble(value))
            return false;
        doubles.push_back(value);
        return true;
    };
    const auto appendText = [&]() {
        UTF8STRING value;
        if (!readText(value))
            return false;
        strings.push_back(std::move(value));
        return true;
    };
    const auto readBaseClassVersion = [&]() -> std::int32_t {
        std::int32_t encoded = 0;
        if (!readLong(encoded))
            return std::numeric_limits<std::int32_t>::min();
        if (version < DRW::AC1027)
            return encoded;
        if (encoded <= 0)
            return std::numeric_limits<std::int32_t>::min();
        return encoded - 1;
    };
    const auto seekBodyEnd = [&]() {
        if (objSize == 0)
            return true;
        const std::uint64_t current = currentObjectDwgBit(bodyBuf);
        if (current > objSize || !bodyBuf->setPosition(objSize >> 3))
            return false;
        bodyBuf->setBitPos(static_cast<std::uint8_t>(objSize & 7));
        return bodyBuf->isGood();
    };
    const auto readBase = [&]() {
        const std::int32_t parsedVersion = readBaseClassVersion();
        if (parsedVersion == std::numeric_limits<std::int32_t>::min())
            return false;
        classVersion = parsedVersion;
        longs.push_back(classVersion);
        if (!appendText())
            return false;
        for (int i = 0; i < 4; ++i)
            if (!appendBool())
                return false;
        if (!appendText() || !appendText() || !appendLong())
            return false;
        if (kind != RapidRT && kind != MentalRay
            && version >= DRW::AC1027) {
            if (!readBool(hasPredefined))
                return false;
            hasPredefinedPresent = true;
            bools.push_back(hasPredefined);
        }
        return true;
    };
    if (kind == Settings || kind == RapidRT || kind == MentalRay) {
        if (!readBase())
            return fail();
    } else if (kind == Entry) {
        if (!readLong(classVersion) || !appendText() || !appendText()
            || !appendText())
            return fail();
        longs.push_back(classVersion);
        if (!appendLong() || !appendLong())
            return fail();
        for (int i = 0; i < 6; ++i)
            if (!appendShort())
                return fail();
        if (!appendDouble())
            return fail();
        for (int i = 0; i < 5; ++i)
            if (!appendLong())
                return fail();
    } else if (kind == Environment) {
        if (!readLong(classVersion))
            return fail();
        longs.push_back(classVersion);
        if (!appendBool() || !appendBool())
            return fail();
        for (int i = 0; i < 3; ++i)
            if (!appendByte())
                return fail();
        for (int i = 0; i < 4; ++i)
            if (!appendDouble())
                return fail();
        if (!appendBool() || !appendText())
            return fail();
    } else {
        if (!readLong(classVersion))
            return fail();
        longs.push_back(classVersion);
        if (!appendLong() || !appendLong() || !appendBool()
            || !appendText() || !appendLong() || !appendLong()
            || !appendBool() || !appendBool())
            return fail();
    }
    if (kind == RapidRT) {
        for (int i = 0; i < 6; ++i)
            if (!appendLong())
                return fail();
        if (!appendDouble() || !appendDouble())
            return fail();
        if (version < DRW::AC1027) {
            if (!readBool(hasPredefined))
                return fail();
            hasPredefinedPresent = true;
            bools.push_back(hasPredefined);
        }
    }

    const auto readMentalRayFields = [&]() {
        for (int i = 0; i < 3; ++i)
            if (!appendLong())
                return false;
        if (!appendShort() || !appendDouble() || !appendDouble())
            return false;
        for (int i = 0; i < 4; ++i)
            if (!appendDouble())
                return false;
        if (!appendShort() || !appendBool() || !appendBool())
            return false;
        for (int i = 0; i < 3; ++i)
            if (!appendLong())
                return false;
        if (!appendBool() || !appendLong() || !appendBool()
            || !appendDouble() || !appendLong())
            return false;
        for (int i = 0; i < 3; ++i)
            if (!appendLong())
                return false;
        if (!appendBool() || !appendLong())
            return false;
        for (int i = 0; i < 3; ++i)
            if (!appendBool())
                return false;
        for (int i = 0; i < 3; ++i)
            if (!appendDouble())
                return false;
        if (!appendShort() || !appendShort() || !appendDouble()
            || !appendShort() || !appendShort() || !appendBool()
            || !appendText() || !appendLong() || !appendShort()
            || !appendLong() || !appendBool() || !appendDouble())
            return false;
        return true;
    };

    if (kind == MentalRay) {
        // R2013+ MentalRay records have two observed layouts for this base
        // flag: the generated codec includes it, while the inspected ODA
        // R2018 source frame reaches the exact bounded body tail only when it
        // is absent. Probe both layouts transactionally and publish one only
        // when the complete modeled body has a unique valid interpretation.
        const dwgBuffer baseBody = bodyBuffer;
        const dwgBuffer baseStrings = bodyStringBuffer;
        const auto baseLongs = longs;
        const auto baseStringsValues = strings;
        const auto baseBools = bools;
        const auto baseShorts = shorts;
        const auto baseBytes = bytes;
        const auto baseDoubles = doubles;
        const auto parseCandidate = [&](bool includePredefined) {
            bodyBuffer = baseBody;
            bodyStringBuffer = baseStrings;
            longs = baseLongs;
            strings = baseStringsValues;
            bools = baseBools;
            shorts = baseShorts;
            bytes = baseBytes;
            doubles = baseDoubles;
            hasPredefined = false;
            hasPredefinedPresent = false;
            if (includePredefined) {
                if (!readBool(hasPredefined))
                    return false;
                hasPredefinedPresent = true;
                bools.push_back(hasPredefined);
            }
            return readMentalRayFields() && bodyBuf->isGood()
                && bodyStringBuf->isGood()
                && objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
                && objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf),
                                      stringEnd);
        };

        const bool withPredefined = version >= DRW::AC1027
            && parseCandidate(true);
        dwgBuffer withBody = bodyBuffer;
        dwgBuffer withStrings = bodyStringBuffer;
        const auto withLongs = longs;
        const auto withStringValues = strings;
        const auto withBools = bools;
        const auto withShorts = shorts;
        const auto withBytes = bytes;
        const auto withDoubles = doubles;
        const bool withHasPredefined = hasPredefined;
        const bool withHasPredefinedPresent = hasPredefinedPresent;

        const bool withoutPredefined = parseCandidate(false);
        if (withPredefined == withoutPredefined)
            return fail();
        if (withPredefined) {
            bodyBuffer = withBody;
            bodyStringBuffer = withStrings;
            longs = withLongs;
            strings = withStringValues;
            bools = withBools;
            shorts = withShorts;
            bytes = withBytes;
            doubles = withDoubles;
            hasPredefined = withHasPredefined;
            hasPredefinedPresent = withHasPredefinedPresent;
        }
    }

    const std::uint64_t rawStartBit = currentObjectDwgBit(bodyBuf);
    std::vector<std::uint8_t> parsedRawData;
    const bool hasOpaqueBodyTail =
        version > DRW::AC1018 && objSize != 0
        && hasOpaqueVxBodyTail(rawStartBit, bodyEnd);
    if (hasOpaqueBodyTail
        && !captureRawBits(bodyBuf, rawStartBit, bodyEnd, parsedRawData))
        return fail();
    if (!seekBodyEnd() || !bodyBuf->isGood() || !bodyStringBuf->isGood())
        return fail();

    *buf = *bodyBuf;
    if (stringBuf != buf)
        *stringBuf = *bodyStringBuf;

    dwgBuffer handleBuffer = *buf;
    seekObjectHandleStream(version, &handleBuffer, objSize,
                           /*includeLegacyObjectSize=*/true);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, &handleBuffer, &parsedParentHandle, &parsedReactors, &parsedXDictHandle)
        || !handleBuffer.isGood())
        return fail();

    m_classVersion = classVersion;
    m_longs = std::move(longs);
    m_strings = std::move(strings);
    m_bools = std::move(bools);
    m_shorts = std::move(shorts);
    m_bytes = std::move(bytes);
    m_doubles = std::move(doubles);
    m_name = m_strings.empty() ? UTF8STRING() : m_strings.front();
    m_hasPredefined = hasPredefined;
    m_hasPredefinedPresent = hasPredefinedPresent;
    finalize();
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    if (hasOpaqueBodyTail) {
        m_rawData = std::move(parsedRawData);
        m_rawDataBitSize = static_cast<std::uint32_t>(bodyEnd - rawStartBit);
        m_rawDataValid = true;
        m_rawDataVersion = version;
    }
    return buf->isGood() && stringBuf->isGood() && handleBuffer.isGood()
        && objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd)
        ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_RenderSettings::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                   dwgBufferW *strBuf,
                                   dwgBufferW *handleBuf) const {
    auto kind = rawEnumValue(m_kind);
    if (buf == nullptr || version < DRW::AC1015
        || kind < static_cast<decltype(kind)>(Settings)
        || kind > static_cast<decltype(kind)>(MentalRay)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || xDictFlag > 1)
        return false;
    if (m_rawDataValid && m_rawDataVersion != DRW::UNKNOWNV
        && version != m_rawDataVersion)
        return false;

    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest =
        version > DRW::AC1018 && strBuf != nullptr ? strBuf : callerBody;
    dwgBufferW *const callerHandleDest =
        version > DRW::AC1014 && handleBuf != nullptr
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
    } catch (...) {
        return false;
    }
    buf = &stagedBody;
    strBuf = separateStrings ? &stagedStrings : buf;
    handleBuf = separateHandles ? &stagedHandles
        : callerHandleDest == callerStringDest && separateStrings
            ? &stagedStrings : buf;
    dwgBufferW *stringBuf = version > DRW::AC1018 && strBuf != nullptr
        ? strBuf : buf;
    dwgBufferW *handles = version > DRW::AC1014 && handleBuf != nullptr
        ? handleBuf : buf;
    const auto longAt = [this](std::size_t index, std::int32_t fallback) {
        return index < m_longs.size() ? m_longs[index] : fallback;
    };
    const auto stringAt = [this](std::size_t index,
                                 const UTF8STRING& fallback) {
        return index < m_strings.size() ? m_strings[index] : fallback;
    };
    const auto boolAt = [this](std::size_t index, bool fallback) {
        return index < m_bools.size() ? m_bools[index] : fallback;
    };
    const auto shortAt = [this](std::size_t index) {
        return index < m_shorts.size() ? m_shorts[index] : 0;
    };
    const auto byteAt = [this](std::size_t index) {
        return index < m_bytes.size() ? m_bytes[index] : 0;
    };
    const auto doubleAt = [this](std::size_t index) {
        return index < m_doubles.size() ? m_doubles[index] : 0.0;
    };
    const auto validShort = [](std::int32_t value) {
        return value >= 0
            && value <= std::numeric_limits<std::uint16_t>::max();
    };
    const auto validByte = [](std::int32_t value) {
        return value >= 0 && value <= std::numeric_limits<std::uint8_t>::max();
    };
    const auto validFiniteDouble = [&](std::size_t index) {
        return std::isfinite(doubleAt(index));
    };
    const auto validRawData = [&]() {
        if (!m_rawDataValid)
            return true;
        constexpr std::size_t maxBitSize =
            std::numeric_limits<std::uint32_t>::max();
        constexpr std::size_t maxBytes = maxBitSize / 8u;
        const std::size_t bitCapacity = m_rawData.size() > maxBytes
            ? maxBitSize : m_rawData.size() * 8u;
        return m_rawDataBitSize <= bitCapacity;
    };
    if (!validRawData())
        return false;
    if ((m_kind == Settings || m_kind == RapidRT || m_kind == MentalRay)
        && version >= DRW::AC1027) {
        const std::int32_t value = longAt(0, m_classVersion);
        if (value < 0 || value == std::numeric_limits<std::int32_t>::max())
            return false;
    }
    if (m_kind == Entry) {
        for (std::size_t i = 0; i < 6; ++i) {
            if (!validShort(shortAt(i)))
                return false;
        }
        if (!validFiniteDouble(0))
            return false;
    } else if (m_kind == Environment) {
        for (std::size_t i = 0; i < 3; ++i) {
            if (!validByte(byteAt(i)))
                return false;
        }
        for (std::size_t i = 0; i < 4; ++i) {
            if (!validFiniteDouble(i))
                return false;
        }
    } else if (m_kind == RapidRT) {
        for (std::size_t i = 0; i < 2; ++i) {
            if (!validFiniteDouble(i))
                return false;
        }
    } else if (m_kind == MentalRay) {
        for (std::size_t i = 0; i < 7; ++i) {
            if (!validShort(shortAt(i)))
                return false;
        }
        for (std::size_t i = 0; i < 12; ++i) {
            if (!validFiniteDouble(i))
                return false;
        }
    }
    try {
    const auto putClassVersion = [&]() {
        const std::int32_t value = longAt(0, m_classVersion);
        if (version >= DRW::AC1027
            && value == std::numeric_limits<std::int32_t>::max())
            return false;
        buf->putBitLong(version >= DRW::AC1027 ? value + 1 : value);
        return true;
    };
    const auto putBase = [&]() {
        if (!putClassVersion())
            return false;
        stringBuf->putVariableText(version, stringAt(0, m_name));
        buf->putBit(boolAt(0, m_fogEnabled) ? 1 : 0);
        buf->putBit(boolAt(1, m_fogBackgroundEnabled) ? 1 : 0);
        buf->putBit(boolAt(2, m_backfacesEnabled) ? 1 : 0);
        buf->putBit(boolAt(3, m_environmentImageEnabled) ? 1 : 0);
        stringBuf->putVariableText(version,
                                    stringAt(1, m_environmentImageFilename));
        stringBuf->putVariableText(version, stringAt(2, m_description));
        buf->putBitLong(longAt(1, m_displayIndex));
        if (m_kind != RapidRT && version >= DRW::AC1027
            && (m_kind != MentalRay || m_hasPredefinedPresent
                || m_hasPredefined))
            buf->putBit(m_hasPredefined ? 1 : 0);
        return true;
    };

    if (m_kind == Settings || m_kind == RapidRT || m_kind == MentalRay) {
        if (!putBase())
            return false;
    } else if (m_kind == Entry) {
        buf->putBitLong(longAt(0, m_classVersion));
        stringBuf->putVariableText(version, stringAt(0, m_name));
        stringBuf->putVariableText(version, stringAt(1, UTF8STRING()));
        stringBuf->putVariableText(version, stringAt(2, UTF8STRING()));
        buf->putBitLong(longAt(1, 0));
        buf->putBitLong(longAt(2, 0));
        for (std::size_t i = 0; i < 6; ++i) {
            buf->putBitShort(static_cast<std::uint16_t>(shortAt(i)));
        }
        buf->putBitDouble(doubleAt(0));
        for (std::size_t i = 3; i < 8; ++i)
            buf->putBitLong(longAt(i, 0));
    } else if (m_kind == Environment) {
        buf->putBitLong(longAt(0, m_classVersion));
        buf->putBit(boolAt(0, m_fogEnabled) ? 1 : 0);
        buf->putBit(boolAt(1, m_fogBackgroundEnabled) ? 1 : 0);
        for (std::size_t i = 0; i < 3; ++i) {
            if (!validByte(byteAt(i)))
                return false;
            buf->putRawChar8(static_cast<std::uint8_t>(byteAt(i)));
        }
        for (std::size_t i = 0; i < 4; ++i)
            buf->putBitDouble(doubleAt(i));
        buf->putBit(boolAt(2, m_environmentImageEnabled) ? 1 : 0);
        stringBuf->putVariableText(version, stringAt(0, m_name));
    } else if (m_kind == Global) {
        buf->putBitLong(longAt(0, m_classVersion));
        buf->putBitLong(longAt(1, m_procedure));
        buf->putBitLong(longAt(2, m_destination));
        buf->putBit(boolAt(0, false) ? 1 : 0);
        stringBuf->putVariableText(version, stringAt(0, m_name));
        buf->putBitLong(longAt(3, 0));
        buf->putBitLong(longAt(4, 0));
        buf->putBit(boolAt(1, false) ? 1 : 0);
        buf->putBit(boolAt(2, false) ? 1 : 0);
    }
    if (m_kind == RapidRT) {
        buf->putBitLong(longAt(2, 0)); // rapidrt_version
        buf->putBitLong(longAt(3, 0)); // render_target
        buf->putBitLong(longAt(4, 0)); // render_level
        buf->putBitLong(longAt(5, 0)); // render_time
        buf->putBitLong(longAt(6, 0)); // lighting_model
        buf->putBitLong(longAt(7, 0)); // filter_type
        buf->putBitDouble(doubleAt(0));
        buf->putBitDouble(doubleAt(1));
        if (version < DRW::AC1027)
            buf->putBit(m_hasPredefined ? 1 : 0);
    } else if (m_kind == MentalRay) {
        buf->putBitLong(longAt(2, 0));
        buf->putBitLong(longAt(3, 0));
        buf->putBitLong(longAt(4, 0));
        buf->putBitShort(static_cast<std::uint16_t>(shortAt(0)));
        for (std::size_t i = 0; i < 6; ++i)
            buf->putBitDouble(doubleAt(i));
        buf->putBitShort(static_cast<std::uint16_t>(shortAt(1)));
        const bool predefinedEncoded = version >= DRW::AC1027
            && (m_kind != MentalRay || m_hasPredefinedPresent
                || m_hasPredefined);
        const std::size_t baseBool = predefinedEncoded ? 5 : 4;
        const auto derivedBool = [&](std::size_t index, bool fallback = false) {
            return boolAt(baseBool + index, fallback);
        };
        buf->putBit(derivedBool(0) ? 1 : 0);
        buf->putBit(derivedBool(1) ? 1 : 0);
        for (std::size_t i = 0; i < 3; ++i)
            buf->putBitLong(longAt(5 + i, 0));
        buf->putBit(derivedBool(2) ? 1 : 0);
        buf->putBitLong(longAt(8, 0));
        buf->putBit(derivedBool(3) ? 1 : 0);
        buf->putBitDouble(doubleAt(6));
        buf->putBitLong(longAt(9, 0));
        for (std::size_t i = 0; i < 3; ++i)
            buf->putBitLong(longAt(10 + i, 0));
        buf->putBit(derivedBool(4) ? 1 : 0);
        buf->putBitLong(longAt(13, 0));
        for (std::size_t i = 0; i < 3; ++i)
            buf->putBit(derivedBool(5 + i) ? 1 : 0);
        for (std::size_t i = 0; i < 3; ++i)
            buf->putBitDouble(doubleAt(7 + i));
        buf->putBitShort(static_cast<std::uint16_t>(shortAt(2)));
        buf->putBitShort(static_cast<std::uint16_t>(shortAt(3)));
        buf->putBitDouble(doubleAt(10));
        buf->putBitShort(static_cast<std::uint16_t>(shortAt(4)));
        buf->putBitShort(static_cast<std::uint16_t>(shortAt(5)));
        buf->putBit(derivedBool(8) ? 1 : 0);
        stringBuf->putVariableText(version, stringAt(3, UTF8STRING()));
        buf->putBitLong(longAt(14, 0));
        buf->putBitShort(static_cast<std::uint16_t>(shortAt(6)));
        buf->putBitLong(longAt(15, 0));
        buf->putBit(derivedBool(9) ? 1 : 0);
        buf->putBitDouble(doubleAt(11));
    }
    if (m_rawDataValid
        && !appendRawBits(m_rawData, m_rawDataBitSize, buf))
        return false;
    putCommonObjectHandlePrefix(
        handles, static_cast<std::uint32_t>(parentHandle),
        static_cast<std::int32_t>(reactorHandles.size()), xDictFlag,
        &reactorHandles, xDictHandle);
    if (!buf->isGood() || !stringBuf->isGood() || !handles->isGood())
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

void DRW_SunStudy::reset() {
    m_dxfRetainedTextBytes.fill(0u);
    DRW_TableEntry::reset();
    tType = DRW::SUNSTUDY;
    m_classVersion = 0;
    m_setupName.clear();
    m_description.clear();
    m_sheetSetName.clear();
    m_sheetSubsetName.clear();
    m_outputType = 0;
    m_useSubset = false;
    m_selectDatesFromCalendar = false;
    m_selectRangeOfDates = false;
    m_lockViewports = false;
    m_labelViewports = false;
    m_startTime = 0;
    m_endTime = 0;
    m_interval = 0;
    m_shadePlotType = 0;
    m_viewportCount = 0;
    m_rowCount = 0;
    m_columnCount = 0;
    m_spacing = 0.0;
    m_dates.clear();
    m_hours.clear();
    m_pageSetupWizardHandle = 0;
    m_viewHandle = 0;
    m_visualStyleHandle = 0;
    m_textStyleHandle = 0;
    m_seen90 = 0;
    m_seen290 = 0;
    m_dxfDateCountSeen = false;
    m_dxfHourCountSeen = false;
    m_dxfDateValuesRemaining = 0;
    m_dxfHourValuesRemaining = 0;
    m_dxfDateValue = 0;
    m_dxfHasPendingDateValue = false;
}

bool DRW_SunStudy::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // Group 90 is positional for the class version and date pairs. Group 91
    // counts the dates; group 73 counts the hour flags carried by group 290.
    const auto readShort = [&reader](std::int32_t& target) {
        const int value = reader->getInt32();
        if (value < std::numeric_limits<std::int16_t>::min()
            || value > std::numeric_limits<std::int16_t>::max())
            return false;
        target = value;
        return true;
    };
    switch (code) {
    case 90:
        if (m_seen90++ == 0) {
            m_classVersion = reader->getInt32();
        } else if (m_dxfDateValuesRemaining > 0) {
            const std::int32_t value = reader->getInt32();
            if (!m_dxfHasPendingDateValue) {
                m_dxfDateValue = value;
                m_dxfHasPendingDateValue = true;
            } else {
                const std::int64_t milliseconds =
                    static_cast<std::int64_t>(value) * 1000;
                if (value < 0
                    || milliseconds
                        > std::numeric_limits<std::int32_t>::max())
                    return false;
                m_dates.push_back({m_dxfDateValue,
                    static_cast<std::int32_t>(milliseconds)});
                m_dxfHasPendingDateValue = false;
            }
            --m_dxfDateValuesRemaining;
        }
        break;
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[0], m_setupName,
                reader->getUtf8String()))
            return false;
        break;
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[1], m_description,
                reader->getUtf8String()))
            return false;
        break;
    case 3:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[2], m_sheetSetName,
                reader->getUtf8String()))
            return false;
        break;
    case 4:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedTextBytes[3], m_sheetSubsetName,
                reader->getUtf8String()))
            return false;
        break;
    case 70:  if (!readShort(m_outputType)) return false; break;
    case 290:
        if (m_outputType == 0 && m_seen290 == 0
            && !m_dxfDateCountSeen && !m_dxfHourCountSeen) {
            ++m_seen290;
            m_useSubset = (reader->getInt32() != 0);
        } else if (m_dxfHourCountSeen
                   && m_dxfHourValuesRemaining > 0) {
            m_hours.push_back(reader->getInt32() != 0);
            --m_dxfHourValuesRemaining;
        } else {
            return false;
        }
        break;
    case 91: {
        const std::int32_t count = reader->getInt32();
        if (m_dxfDateCountSeen || count < 0 || count > kMaxDateCount)
            return false;
        m_dxfDateCountSeen = true;
        m_dxfDateValuesRemaining = count * 2;
        if (!DRW::reserve(m_dates, count))
            return false;
        break;
    }
    case 73: {
        std::int32_t count = 0;
        if (m_dxfHourCountSeen || !readShort(count)
            || count < 0 || count > kMaxHourCount)
            return false;
        m_dxfHourCountSeen = true;
        m_dxfHourValuesRemaining = count;
        if (!DRW::reserve(m_hours, count))
            return false;
        break;
    }
    case 291: m_selectDatesFromCalendar = (reader->getInt32() != 0); break;
    case 292: m_selectRangeOfDates = (reader->getInt32() != 0); break;
    case 293: m_lockViewports = (reader->getInt32() != 0); break;
    case 294: m_labelViewports = (reader->getInt32() != 0); break;
    case 93:  m_startTime = reader->getInt32(); break;
    case 94:  m_endTime = reader->getInt32(); break;
    case 95:  m_interval = reader->getInt32(); break;
    case 74:  if (!readShort(m_shadePlotType)) return false; break;
    case 75:  if (!readShort(m_viewportCount)) return false; break;
    case 76:  if (!readShort(m_rowCount)) return false; break;
    case 77:  if (!readShort(m_columnCount)) return false; break;
    case 40:  m_spacing = reader->getDouble(); break;
    case 340: m_pageSetupWizardHandle = reader->getHandleString(); break;
    case 341: m_viewHandle = reader->getHandleString(); break;
    case 342: m_visualStyleHandle = reader->getHandleString(); break;
    case 343: m_textStyleHandle = reader->getHandleString(); break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

// Raster and wipeout drawing variables share the rendering module.
bool DRW_RasterVariables::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    switch (code) {
    case 90:
        m_classVersion = reader->getInt32();
        break;
    case 70:
        m_imageFrame = reader->getInt32();
        break;
    case 71:
        m_imageQuality = reader->getInt32();
        break;
    case 72:
        m_units = reader->getInt32();
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_RasterVariables::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    reset();
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    if (buf == nullptr)
        return fail();
    try {
    dwgBuffer stringBuffer = *buf;
    bool ret = DRW_TableEntry::parseDwg(version, buf, &stringBuffer, bs);
    DRW_DBG("\n***************************** parsing RasterVariables ************************\n");
    if (!ret)
        return fail();

    std::int32_t parsedClassVersion = 0;
    std::int32_t parsedImageFrame = 0;
    std::int32_t parsedImageQuality = 0;
    std::int32_t parsedUnits = 0;
    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = stringBuffer;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedClassVersion)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedImageFrame)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedImageQuality)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedUnits)
        || !bodyBuf->isGood()
        || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = version > DRW::AC1018 ? &hBuff : buf;
    seekObjectHandleStream(version, hBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle)
        || !buf->isGood() || !hBuf->isGood())
        return fail();

    m_classVersion = parsedClassVersion;
    m_imageFrame = parsedImageFrame;
    m_imageQuality = parsedImageQuality;
    m_units = parsedUnits;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;

    DRW_DBG("raster variables classVersion: "); DRW_DBG(m_classVersion);
    DRW_DBG(" frame: "); DRW_DBG(m_imageFrame);
    DRW_DBG(" quality: "); DRW_DBG(m_imageQuality);
    DRW_DBG(" units: "); DRW_DBG(m_units); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}
