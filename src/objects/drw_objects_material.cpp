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
#include "intern/dxfmaterial.h"
#include "drw_object_parse_failure.h"
#include "drw_dwg_output_streams.h"

using drw_detail::Kind;
using drw_detail::appendRawBits;
using drw_detail::captureRawBits;
using drw_detail::currentObjectDwgBit;
using drw_detail::makeRefW;
using drw_detail::minimumObjectRecordBudget;
using drw_detail::objectBodyDataEnd;
using drw_detail::objectBodyFitsSize;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::rawEnumValue;
using drw_detail::read3BitDoubleWithinBody;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readHandleWithinBody;
using drw_detail::readRepresentableObjectHandleRefTransactional;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;
using drw_detail::validTableStyleValueDataType;
using drw_detail::validTableStyleValueUnitType;
using drw_detail::vxObjectBodyDataEnd;

namespace {

// Curve and point paths share the same bounded object frame and handle tail.
template <class ParseBase, class ParseBody, class ParseLinks>
bool readPathPayload(DRW::Version version, dwgBuffer* buf,
                     const std::uint32_t& objectSize, ParseBase parseBase,
                     ParseBody parseBody, ParseLinks parseLinks) {
    dwgBuffer strings = *buf;
    if (!parseBase(&strings))
        return false;
    dwgBuffer bodyStorage = *buf;
    dwgBuffer* body = version > DRW::AC1018 ? &bodyStorage : buf;
    std::uint32_t bodyEnd = 0, stringEnd = 0;
    if (!resolveR2007StreamBounds(version, strings, objectSize, bodyEnd, stringEnd)
        || !parseBody(body, bodyEnd) || !body->isGood() || !strings.isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(body), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(&strings), stringEnd))
        return false;
    dwgBuffer handleStorage = *buf;
    dwgBuffer* handles = version > DRW::AC1018 ? &handleStorage : buf;
    seekObjectHandleStream(version, handles, objectSize);
    return parseLinks(handles) && buf->isGood() && strings.isGood()
        && handles->isGood();
}

template <class WriteBody>
bool writeObjectPayload(DRW::Version version, dwgBufferW* buf,
                      dwgBufferW* handleBuf, std::uint32_t parent,
                      const std::vector<std::uint32_t>& reactors, std::int32_t reactorCount,
                      std::uint8_t xdictFlag, std::uint32_t xdict,
                      WriteBody writeBody) {
    drw_detail::DwgOutputStreams streams(version, buf, nullptr, handleBuf);
    buf = streams.body();
    handleBuf = streams.handles();
    dwgBufferW* handles = handleBuf && version > DRW::AC1014 ? handleBuf : buf;
    writeBody(buf);
    putCommonObjectHandlePrefix(handles, parent,
        reactorCount, xdictFlag, &reactors, xdict);
    if (!buf->isGood() || !handles->isGood())
        return false;
    streams.commit();
    return true;
}

} // namespace

bool DRW_MotionPath::encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf,
                               dwgBufferW *handleBuf) const {
    (void)strBuf;
    if (buf == nullptr || version < DRW::AC1015
        || m_classVersion < 0
        || m_classVersion > std::numeric_limits<std::uint16_t>::max()
        || m_frames < 0 || m_frames > std::numeric_limits<std::uint16_t>::max()
        || m_frameRate < 0
        || m_frameRate > std::numeric_limits<std::uint16_t>::max()
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;

    try {
        return writeObjectPayload(version, buf, handleBuf, parentHandle,
            reactorHandles, static_cast<std::int32_t>(reactorHandles.size()),
            version > DRW::AC1015 ? extensionDictionaryFlag() : 0, xDictHandle,
            [&](dwgBufferW* body) {
                body->putBitShort(static_cast<std::uint16_t>(m_classVersion));
                body->putHandle(makeRefW(m_cameraPathHandle, DRW::DwgHardPointer));
                body->putHandle(makeRefW(m_targetPathHandle, DRW::DwgHardPointer));
                body->putHandle(makeRefW(m_viewTableHandle, DRW::DwgHardPointer));
                body->putBitShort(static_cast<std::uint16_t>(m_frames));
                body->putBitShort(static_cast<std::uint16_t>(m_frameRate));
                body->putBit(m_cornerDeceleration ? 1 : 0);
            });
    } catch (...) {
        return false;
    }
}

bool DRW_CurvePath::parseCode(int code,
                              const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 90:
        if (m_seen90++ != 0)
            return false;
        m_classVersion = reader->getInt32();
        return true;
    case 340:
        if (m_seen340++ != 0)
            return false;
        m_entityHandle = reader->getHandleString();
        return true;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

void DRW_CurvePath::reset() {
    DRW_TableEntry::reset();
    tType = DRW::CURVEPATH;
    m_classVersion = 0;
    m_entityHandle = 0;
    m_seen90 = 0;
    m_seen340 = 0;
}

bool DRW_CurvePath::parseDwg(DRW::Version version, dwgBuffer* buf, std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf)
            buf->invalidate();
        reset();
        return false;
    };
    reset();
    if (!buf || version < DRW::AC1015)
        return false;
    try {
        std::int32_t classVersion = 0;
        dwgHandle entity;
        std::uint32_t parent = 0, xdict = 0;
        std::vector<std::uint32_t> reactors;
        if (!readPathPayload(version, buf, objSize,
            [&](dwgBuffer* strings) { return DRW_TableEntry::parseDwg(version, buf, strings, bs); },
            [&](dwgBuffer* body, std::uint32_t end) {
                return readBitLongWithinBody(body, version, end, classVersion)
                    && readHandleWithinBody(body, version, end, handle, false, entity);
            },
            [&](dwgBuffer* handles) {
                return readDwgObjectCommonHandles(version, handles, &parent, &reactors, &xdict);
            }))
            return fail();
        m_classVersion = classVersion;
        m_entityHandle = entity.ref;
        parentHandle = parent;
        reactorHandles = std::move(reactors);
        xDictHandle = xdict;
        return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_CurvePath::encodeDwg(DRW::Version version, dwgBufferW *buf,
                              dwgBufferW *strBuf,
                              dwgBufferW *handleBuf) const {
    (void)strBuf;
    if (buf == nullptr || version < DRW::AC1015
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;

    try {
        return writeObjectPayload(version, buf, handleBuf, parentHandle,
            reactorHandles, static_cast<std::int32_t>(reactorHandles.size()),
            version > DRW::AC1015 ? extensionDictionaryFlag() : 0, xDictHandle,
            [&](dwgBufferW* body) {
                body->putBitLong(m_classVersion);
                body->putHandle(makeRefW(m_entityHandle, DRW::DwgHardPointer));
            });
    } catch (...) {
        return false;
    }
}

bool DRW_PointPath::parseCode(int code,
                              const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 90:
        if (m_seen90++ != 0)
            return false;
        m_classVersion = reader->getInt32();
        return true;
    case 10:
        if (m_seen10++ != 0)
            return false;
        m_point.x = reader->getDouble();
        return true;
    case 20:
        if (m_seen10 != 1)
            return false;
        m_point.y = reader->getDouble();
        return true;
    case 30:
        if (m_seen10 != 1)
            return false;
        m_point.z = reader->getDouble();
        return true;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

void DRW_PointPath::reset() {
    DRW_TableEntry::reset();
    tType = DRW::POINTPATH;
    m_classVersion = 0;
    m_point = DRW_Coord{};
    m_seen90 = 0;
    m_seen10 = 0;
}

bool DRW_PointPath::parseDwg(DRW::Version version, dwgBuffer* buf, std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf)
            buf->invalidate();
        reset();
        return false;
    };
    reset();
    if (!buf || version < DRW::AC1015)
        return false;
    try {
        std::int32_t classVersion = 0;
        DRW_Coord point;
        std::uint32_t parent = 0, xdict = 0;
        std::vector<std::uint32_t> reactors;
        if (!readPathPayload(version, buf, objSize,
            [&](dwgBuffer* strings) { return DRW_TableEntry::parseDwg(version, buf, strings, bs); },
            [&](dwgBuffer* body, std::uint32_t end) {
                return readBitShortWithinBody(body, version, end, classVersion)
                    && read3BitDoubleWithinBody(body, version, end, point)
                    && std::isfinite(point.x) && std::isfinite(point.y)
                    && std::isfinite(point.z);
            },
            [&](dwgBuffer* handles) {
                return readDwgObjectCommonHandles(version, handles, &parent, &reactors, &xdict);
            }))
            return fail();
        m_classVersion = classVersion;
        m_point = point;
        parentHandle = parent;
        reactorHandles = std::move(reactors);
        xDictHandle = xdict;
        return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_PointPath::encodeDwg(DRW::Version version, dwgBufferW *buf,
                              dwgBufferW *strBuf,
                              dwgBufferW *handleBuf) const {
    (void)strBuf;
    const auto finiteCoord = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (buf == nullptr || version < DRW::AC1015
        || m_classVersion < 0
        || m_classVersion > std::numeric_limits<std::uint16_t>::max()
        || !finiteCoord(m_point)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;

    try {
        return writeObjectPayload(version, buf, handleBuf, parentHandle,
            reactorHandles, static_cast<std::int32_t>(reactorHandles.size()),
            version > DRW::AC1015 ? extensionDictionaryFlag() : 0, xDictHandle,
            [&](dwgBufferW* body) {
                body->putBitShort(static_cast<std::uint16_t>(m_classVersion));
                body->put3BitDouble(m_point);
            });
    } catch (...) {
        return false;
    }
}

bool DRW_ObjectPtr::parseCode(int code,
                              const std::unique_ptr<dxfReader>& reader) {
    return DRW_TableEntry::parseCode(code, reader);
}

void DRW_ObjectPtr::reset() {
    DRW_TableEntry::reset();
    tType = DRW::OBJECTPTR;
}

bool DRW_ObjectPtr::parseDwg(DRW::Version version, dwgBuffer *buf,
                             std::uint32_t bs) {
    const auto fail = drw_detail::makeDwgObjectParseFailure(
        buf, [this]() { reset(); });
    reset();
    if (buf == nullptr || version < DRW::AC1015)
        return false;
    try {

    dwgBuffer stringBuffer = *buf;
    if (!DRW_TableEntry::parseDwg(version, buf, &stringBuffer, bs))
        return fail();

    if (!objectBodyFitsSize(currentObjectDwgBit(buf), objSize))
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return buf->isGood() && stringBuffer.isGood() && handleBuf->isGood()
        ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_ObjectPtr::encodeDwg(DRW::Version version, dwgBufferW *buf,
                              dwgBufferW *strBuf,
                              dwgBufferW *handleBuf) const {
    (void)strBuf;
    if (buf == nullptr || version < DRW::AC1015
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || !dwgSafety::validReactorCount(reactorCount())
        || extensionDictionaryFlag() > 1)
        return false;
    try {
        return writeObjectPayload(version, buf, handleBuf, parentHandle,
            reactorHandles, reactorCount(), extensionDictionaryFlag(), xDictHandle,
            [](dwgBufferW*) {});
    } catch (...) {
        return false;
    }
}

bool DRW_PartialViewingIndex::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 10:
        if (m_pendingFields != 0)
            return false;
        m_pendingEntry = DRW_PartialViewingIndexEntry{};
        m_pendingEntry.extentsMin.x = reader->getDouble();
        if (!std::isfinite(m_pendingEntry.extentsMin.x))
            return false;
        m_pendingFields = 1u;
        return true;
    case 20:
        if (m_pendingFields != 1u)
            return false;
        m_pendingEntry.extentsMin.y = reader->getDouble();
        if (!std::isfinite(m_pendingEntry.extentsMin.y))
            return false;
        m_pendingFields = 3u;
        return true;
    case 30:
        if (m_pendingFields != 3u)
            return false;
        m_pendingEntry.extentsMin.z = reader->getDouble();
        if (!std::isfinite(m_pendingEntry.extentsMin.z))
            return false;
        m_pendingFields = 7u;
        return true;
    case 11:
        if (m_pendingFields != 7u)
            return false;
        m_pendingEntry.extentsMax.x = reader->getDouble();
        if (!std::isfinite(m_pendingEntry.extentsMax.x))
            return false;
        m_pendingFields = 15u;
        return true;
    case 21:
        if (m_pendingFields != 15u)
            return false;
        m_pendingEntry.extentsMax.y = reader->getDouble();
        if (!std::isfinite(m_pendingEntry.extentsMax.y))
            return false;
        m_pendingFields = 31u;
        return true;
    case 31:
        if (m_pendingFields != 31u)
            return false;
        m_pendingEntry.extentsMax.z = reader->getDouble();
        if (!std::isfinite(m_pendingEntry.extentsMax.z))
            return false;
        m_pendingFields = 63u;
        return true;
    case 340:
        if (m_pendingFields != 63u)
            return false;
        if (m_entries.size() >= kMaxEntryCount)
            return false;
        m_pendingEntry.objectHandle = reader->getHandleString();
        m_entries.push_back(m_pendingEntry);
        m_pendingEntry = DRW_PartialViewingIndexEntry{};
        m_pendingFields = 0;
        return true;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

void DRW_PartialViewingIndex::reset() {
    DRW_TableEntry::reset();
    tType = DRW::PARTIALVIEWINGINDEX;
    m_entryCount = 0;
    m_hasEntries = false;
    m_entries.clear();
    m_pendingEntry = DRW_PartialViewingIndexEntry{};
    m_pendingFields = 0;
}

bool DRW_PartialViewingIndex::finalizeDxf() {
    if (m_pendingFields != 0
        || m_entries.size() > kMaxEntryCount)
        return false;
    m_entryCount = static_cast<std::uint32_t>(m_entries.size());
    m_hasEntries = !m_entries.empty();
    return true;
}

bool DRW_PartialViewingIndex::parseDwg(DRW::Version version, dwgBuffer *buf,
                                       std::uint32_t bs) {
    const auto fail = drw_detail::makeDwgObjectParseFailure(
        buf, [this]() { reset(); });
    reset();
    if (buf == nullptr || version < DRW::AC1015)
        return false;
    try {

    dwgBuffer stringBuffer = *buf;
    if (!DRW_TableEntry::parseDwg(version, buf, &stringBuffer, bs))
        return fail();

    std::uint32_t bodyEnd = objSize;
    if (version > DRW::AC1018
        && !objectBodyDataEnd(version, &stringBuffer, objSize, bodyEnd))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    std::int32_t parsedEntryCount = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, parsedEntryCount)
        || !stringBuffer.isGood() || parsedEntryCount < 0
        || parsedEntryCount > static_cast<std::int32_t>(kMaxEntryCount))
        return fail();
    const auto entryCount = static_cast<std::uint32_t>(parsedEntryCount);

    bool hasEntries = false;
    if (entryCount != 0) {
        if (!readBitWithinBody(bodyBuf, version, bodyEnd, hasEntries))
            return fail();
    }
    if (!bodyBuf->isGood() || !stringBuffer.isGood()
        || static_cast<std::uint64_t>(entryCount)
               > minimumObjectRecordBudget(bodyBuf, bodyEnd))
        return fail();

    std::vector<DRW_PartialViewingIndexEntry> entries;
    if (!DRW::reserve(entries, static_cast<int>(entryCount)))
        return fail();
    for (std::uint32_t i = 0; i < entryCount; ++i) {
        DRW_PartialViewingIndexEntry entry;
        if (!read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                      entry.extentsMin)
            || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                         entry.extentsMax)
            || !std::isfinite(entry.extentsMin.x)
            || !std::isfinite(entry.extentsMin.y)
            || !std::isfinite(entry.extentsMin.z)
            || !std::isfinite(entry.extentsMax.x)
            || !std::isfinite(entry.extentsMax.y)
            || !std::isfinite(entry.extentsMax.z))
            return fail();
        dwgHandle objectHandle;
        if (!readHandleWithinBody(bodyBuf, version, bodyEnd, handle, false,
                                  objectHandle))
            return fail();
        entries.push_back(entry);
        entries.back().objectHandle = objectHandle.ref;
    }

    if (!bodyBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !stringBuffer.isGood())
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    m_entryCount = entryCount;
    m_hasEntries = hasEntries;
    m_entries = std::move(entries);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return buf->isGood() && stringBuffer.isGood() && handleBuf->isGood()
        ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_PartialViewingIndex::encodeDwg(
    DRW::Version version, dwgBufferW *buf, dwgBufferW *strBuf,
    dwgBufferW *handleBuf) const {
    (void)strBuf;
    const auto finiteCoord = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (buf == nullptr || version < DRW::AC1015
        || m_entries.size() > kMaxEntryCount
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || !dwgSafety::validReactorCount(reactorCount())
        || extensionDictionaryFlag() > 1)
        return false;
    if (!std::all_of(m_entries.begin(), m_entries.end(),
                     [&finiteCoord](const DRW_PartialViewingIndexEntry& entry) {
                         return finiteCoord(entry.extentsMin)
                             && finiteCoord(entry.extentsMax);
                     }))
        return false;

    try {
        drw_detail::DwgOutputStreams streams(version, buf, nullptr, handleBuf);
        buf = streams.body();
        handleBuf = streams.handles();
        dwgBufferW *hb = handleBuf != nullptr && version > DRW::AC1014
            ? handleBuf : buf;

        const std::uint32_t entryCount =
            static_cast<std::uint32_t>(m_entries.size());
        buf->putBitLong(entryCount);
        if (entryCount != 0)
            buf->putBit(1);
        for (const DRW_PartialViewingIndexEntry& entry : m_entries) {
            buf->put3BitDouble(entry.extentsMin);
            buf->put3BitDouble(entry.extentsMax);
            buf->putHandle(makeRefW(entry.objectHandle, DRW::DwgHardPointer));
        }
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), reactorCount(),
            extensionDictionaryFlag(), &reactorHandles, xDictHandle);
        if (!buf->isGood() || !hb->isGood())
            return false;
        streams.commit();
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_Background::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // AcDb*Background DXF.  Group codes are overloaded across the six variants
    // (90 in particular appears twice for solid/gradient/ground-plane), so they
    // are interpreted per m_kind (set from the entity name).  Code map per dwgTs
    // parseObjectsBackgroundSunLightDxf.ts.
    switch (code) {
    case 90:
        if (m_kind == Gradient) {
            if (m_seen90 == 0) m_classVersion = reader->getInt32();
            else if (m_seen90 == 1) m_colorTop = reader->getInt32();
            ++m_seen90;
        } else if (m_kind == GroundPlane) {
            if (m_seen90 == 0) m_classVersion = reader->getInt32();
            else if (m_seen90 == 1) m_colorSkyZenith = reader->getInt32();
            ++m_seen90;
        } else if (m_kind == Solid) {
            if (m_seen90 == 0) m_classVersion = reader->getInt32();
            else if (m_seen90 == 1) m_solidColor = reader->getInt32();
            ++m_seen90;
        } else {
            m_classVersion = reader->getInt32();  // image/ibl/skylight: single 90
        }
        break;
    case 91:
        if (m_kind == Gradient) m_colorMiddle = reader->getInt32();
        else if (m_kind == GroundPlane) m_colorSkyHorizon = reader->getInt32();
        break;
    case 92:
        if (m_kind == Gradient) m_colorBottom = reader->getInt32();
        else if (m_kind == GroundPlane) m_colorUndergroundHorizon = reader->getInt32();
        break;
    case 93: if (m_kind == GroundPlane) m_colorUndergroundAzimuth = reader->getInt32(); break;
    case 94: if (m_kind == GroundPlane) m_colorNear = reader->getInt32(); break;
    case 95: if (m_kind == GroundPlane) m_colorFar = reader->getInt32(); break;
    case 140:
        if (m_kind == Gradient) m_horizon = reader->getDouble();
        else if (m_kind == Image) m_offset.x = reader->getDouble();
        break;
    case 141:
        if (m_kind == Gradient) m_height = reader->getDouble();
        else if (m_kind == Image) m_offset.y = reader->getDouble();
        break;
    case 240:
        if (m_kind == Image
            && reader->classifierProfile()
                == DxfClassifierProfile::LibreCadMasterLegacy)
            m_offset.y = reader->getDouble();
        break;
    case 142:
        if (m_kind == Gradient) m_rotation = reader->getDouble();
        else if (m_kind == Image) m_scale.x = reader->getDouble();
        break;
    case 143:
        if (m_kind == Image) m_scale.y = reader->getDouble();
        break;
    case 242:
        if (m_kind == Image
            && reader->classifierProfile()
                == DxfClassifierProfile::LibreCadMasterLegacy)
            m_scale.y = reader->getDouble();
        break;
    case 40:  if (m_kind == Ibl) m_rotation = reader->getDouble(); break;
    case 1:
        if (m_kind == Ibl
            && !replaceDxfRetainedStringField(
                reader, m_dxfRetainedIblNameBytes, m_iblName,
                reader->getUtf8String()))
            return false;
        break;
    case 300:
        if (m_kind == Image
            && !replaceDxfRetainedStringField(
                reader, m_dxfRetainedFileNameBytes, m_fileName,
                reader->getUtf8String()))
            return false;
        break;
    case 290:
        if (m_kind == Image) m_fitToScreen = (reader->getInt32() != 0);
        else if (m_kind == Ibl) {
            if (m_seen290 == 0) m_enabled = (reader->getInt32() != 0);
            else m_displayImage = (reader->getInt32() != 0);
            ++m_seen290;
        }
        break;
    case 291: if (m_kind == Image) m_maintainAspect = (reader->getInt32() != 0); break;
    case 292: if (m_kind == Image) m_useTiling = (reader->getInt32() != 0); break;
    case 340:
        if (m_kind == Ibl) m_secondaryBackgroundHandle = reader->getHandleString();
        else if (m_kind == Skylight) m_sunHandle = reader->getHandleString();
        break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_Background::parseDwg(DRW::Version version, dwgBuffer *buf,
                              std::uint32_t bs) {
    const Kind kind = m_kind;
    const auto clearState = [this, kind]() {
        DRW_TableEntry::reset();
        tType = DRW::BACKGROUND;
        m_kind = kind;
        m_classVersion = 0;
        m_solidColor = 0;
        m_colorTop = 0;
        m_colorMiddle = 0;
        m_colorBottom = 0;
        m_horizon = 0.0;
        m_height = 0.0;
        m_rotation = 0.0;
        m_colorSkyZenith = 0;
        m_colorSkyHorizon = 0;
        m_colorUndergroundHorizon = 0;
        m_colorUndergroundAzimuth = 0;
        m_colorNear = 0;
        m_colorFar = 0;
        m_fileName.clear();
        m_fitToScreen = false;
        m_maintainAspect = false;
        m_useTiling = false;
        m_offset = DRW_Coord();
        m_scale = DRW_Coord{1.0, 1.0, 0.0};
        m_iblName.clear();
        m_enabled = false;
        m_displayImage = false;
        m_secondaryBackgroundHandle = 0;
        m_sunHandle = 0;
        m_seen90 = 0;
        m_seen290 = 0;
        m_dxfRetainedFileNameBytes = 0u;
        m_dxfRetainedIblNameBytes = 0u;
    };
    const auto fail = [&clearState, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        clearState();
        return false;
    };

    clearState();
    if (buf == nullptr)
        return fail();

    try {
    dwgBuffer stringBuffer = *buf;
    dwgBuffer *strBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, strBuf, bs))
        return fail();

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, stringBuffer, objSize, bodyEnd, stringEnd))
        return fail();

    std::int32_t classVersion = 0;
    std::int32_t solidColor = 0;
    std::int32_t colorTop = 0;
    std::int32_t colorMiddle = 0;
    std::int32_t colorBottom = 0;
    std::int32_t colorSkyZenith = 0;
    std::int32_t colorSkyHorizon = 0;
    std::int32_t colorUndergroundHorizon = 0;
    std::int32_t colorUndergroundAzimuth = 0;
    std::int32_t colorNear = 0;
    std::int32_t colorFar = 0;
    double horizon = 0.0;
    double height = 0.0;
    double rotation = 0.0;
    UTF8STRING fileName;
    bool fitToScreen = false;
    bool maintainAspect = false;
    bool useTiling = false;
    DRW_Coord offset;
    DRW_Coord scale{1.0, 1.0, 0.0};
    UTF8STRING iblName;
    bool enabled = false;
    bool displayImage = false;
    std::uint32_t secondaryBackgroundHandle = 0;
    std::uint32_t sunHandle = 0;

    const auto readLong = [&](std::int32_t& value) {
        return readBitLongWithinBody(buf, version, bodyEnd, value);
    };
    const auto readBit = [&](bool& value) {
        return readBitWithinBody(buf, version, bodyEnd, value);
    };
    const auto readDouble = [&](double& value) {
        return readBitDoubleWithinBody(buf, version, bodyEnd, value)
            && std::isfinite(value);
    };
    if (!readLong(classVersion))
        return fail();

    const auto readText = [version, buf, strBuf, bodyEnd, stringEnd](
                              UTF8STRING& value) {
        return readVariableTextWithinBounds(buf, strBuf, version, bodyEnd,
                                            stringEnd, value);
    };

    switch (kind) {
    case Solid:
        if (!readLong(solidColor))
            return fail();
        break;
    case Gradient:
        if (!readLong(colorTop)
            || !readLong(colorMiddle)
            || !readLong(colorBottom)
            || !readDouble(horizon)
            || !readDouble(height)
            || !readDouble(rotation))
            return fail();
        break;
    case GroundPlane:
        if (!readLong(colorSkyZenith)
            || !readLong(colorSkyHorizon)
            || !readLong(colorUndergroundHorizon)
            || !readLong(colorUndergroundAzimuth)
            || !readLong(colorNear)
            || !readLong(colorFar))
            return fail();
        break;
    case Image:
        if (!readText(fileName)
            || !readBit(fitToScreen)
            || !readBit(maintainAspect)
            || !readBit(useTiling)
            || !readDouble(offset.x)
            || !readDouble(offset.y)
            || !readDouble(scale.x)
            || !readDouble(scale.y))
            return fail();
        break;
    case Ibl:
        if (!readBit(enabled)
            || !readText(iblName)
            || !readDouble(rotation)
            || !readBit(displayImage))
            return fail();
        break;
    case Skylight:
        break;
    }

    if (!buf->isGood() || !strBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(strBuf), stringEnd))
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!handleBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    if (kind == Ibl || kind == Skylight) {
        std::uint64_t handleEndBit = 0;
        std::uint32_t parsedHandle = 0;
        if (!this->getDwgHandleEndBit(version, *handleBuf, handleEndBit)
            || !readRepresentableObjectHandleRefTransactional(
                handleBuf, parsedHandle, handleEndBit))
            return fail();
        if (kind == Ibl)
            secondaryBackgroundHandle = parsedHandle;
        else
            sunHandle = parsedHandle;
    }

    m_classVersion = classVersion;
    m_solidColor = solidColor;
    m_colorTop = colorTop;
    m_colorMiddle = colorMiddle;
    m_colorBottom = colorBottom;
    m_horizon = horizon;
    m_height = height;
    m_rotation = rotation;
    m_colorSkyZenith = colorSkyZenith;
    m_colorSkyHorizon = colorSkyHorizon;
    m_colorUndergroundHorizon = colorUndergroundHorizon;
    m_colorUndergroundAzimuth = colorUndergroundAzimuth;
    m_colorNear = colorNear;
    m_colorFar = colorFar;
    m_fileName = std::move(fileName);
    m_fitToScreen = fitToScreen;
    m_maintainAspect = maintainAspect;
    m_useTiling = useTiling;
    m_offset = offset;
    m_scale = scale;
    m_iblName = std::move(iblName);
    m_enabled = enabled;
    m_displayImage = displayImage;
    m_secondaryBackgroundHandle = secondaryBackgroundHandle;
    m_sunHandle = sunHandle;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return buf->isGood() && strBuf->isGood() && handleBuf->isGood()
        ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_Background::encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf,
                               dwgBufferW *handleBuf) const {
    const auto finite2D = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y);
    };
    auto kind = rawEnumValue(m_kind);
    if (buf == nullptr || version < DRW::AC1015
        || kind < static_cast<decltype(kind)>(Solid)
        || kind > static_cast<decltype(kind)>(Skylight)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;

    switch (m_kind) {
    case Gradient:
        if (!std::isfinite(m_horizon) || !std::isfinite(m_height)
            || !std::isfinite(m_rotation))
            return false;
        break;
    case Image:
        if (!finite2D(m_offset) || !finite2D(m_scale))
            return false;
        break;
    case Ibl:
        if (!std::isfinite(m_rotation))
            return false;
        break;
    case Solid:
    case GroundPlane:
    case Skylight:
        break;
    }

    try {
        drw_detail::DwgOutputStreams streams(version, buf, strBuf, handleBuf);
        buf = streams.body();
        strBuf = streams.strings();
        handleBuf = streams.handles();
        dwgBufferW *sb = strBuf != nullptr && version > DRW::AC1018
            ? strBuf : buf;
        dwgBufferW *hb = handleBuf != nullptr && version > DRW::AC1014
            ? handleBuf : buf;
        buf->putBitLong(m_classVersion);
        switch (m_kind) {
        case Solid:
            buf->putBitLong(m_solidColor);
            break;
        case Gradient:
            buf->putBitLong(m_colorTop);
            buf->putBitLong(m_colorMiddle);
            buf->putBitLong(m_colorBottom);
            buf->putBitDouble(m_horizon);
            buf->putBitDouble(m_height);
            buf->putBitDouble(m_rotation);
            break;
        case GroundPlane:
            buf->putBitLong(m_colorSkyZenith);
            buf->putBitLong(m_colorSkyHorizon);
            buf->putBitLong(m_colorUndergroundHorizon);
            buf->putBitLong(m_colorUndergroundAzimuth);
            buf->putBitLong(m_colorNear);
            buf->putBitLong(m_colorFar);
            break;
        case Image:
            sb->putVariableText(version, m_fileName);
            buf->putBit(m_fitToScreen ? 1 : 0);
            buf->putBit(m_maintainAspect ? 1 : 0);
            buf->putBit(m_useTiling ? 1 : 0);
            buf->putBitDouble(m_offset.x);
            buf->putBitDouble(m_offset.y);
            buf->putBitDouble(m_scale.x);
            buf->putBitDouble(m_scale.y);
            break;
        case Ibl: {
            buf->putBit(m_enabled ? 1 : 0);
            sb->putVariableText(version, m_iblName);
            buf->putBitDouble(m_rotation);
            buf->putBit(m_displayImage ? 1 : 0);
            break;
        }
        case Skylight: {
            break;
        }
        }
        const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
            ? extensionDictionaryFlag() : 0;
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            effectiveXDictFlag, &reactorHandles, xDictHandle);
        if (m_kind == Ibl) {
            hb->putHandle(makeRefW(m_secondaryBackgroundHandle,
                                   DRW::DwgHardPointer));
        } else if (m_kind == Skylight) {
            hb->putHandle(makeRefW(m_sunHandle, DRW::DwgHardPointer));
        }
        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;
        streams.commit();
        return true;
    } catch (...) {
        return false;
    }
}

bool DRW_Material::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
    reset();
    const auto fail = drw_detail::makeDwgObjectParseFailure(
        buf, [this]() { reset(); });
    if (buf == nullptr)
        return fail();

    try {

    dwgBuffer sBuff = *buf;
    dwgBuffer *sBuf = buf;
    if (version > DRW::AC1018)
        sBuf = &sBuff;
    bool ret = DRW_TableEntry::parseDwg(version, buf, sBuf, bs);
    DRW_DBG("\n***************************** parsing Material *******************************\n");
    if (!ret)
        return fail();

    std::uint32_t bodyEnd = objSize;
    std::uint32_t stringEnd = objSize;
    std::uint64_t stringStartBit = objSize;
    if (version > DRW::AC1018 && objSize != 0) {
        std::uint64_t stringEndBit = 0;
        if (!sBuff.getR2007StringStreamBounds(
                objSize, stringStartBit, stringEndBit)
            || stringStartBit > objSize || stringEndBit > objSize
            || stringEndBit < stringStartBit
            || stringStartBit > std::numeric_limits<std::uint32_t>::max()
            || stringEndBit > std::numeric_limits<std::uint32_t>::max()
            || currentObjectDwgBit(&sBuff) != stringStartBit)
            return fail();
        bodyEnd = static_cast<std::uint32_t>(stringStartBit);
        stringEnd = static_cast<std::uint32_t>(stringEndBit);
        if (!vxObjectBodyDataEnd(version, &sBuff, objSize, bodyEnd))
            return fail();
    }

    const auto readText = [version, buf, sBuf, bodyEnd, stringEnd](
                               UTF8STRING& value) {
        // A modern object may have no detached string stream. In that form
        // the string cursor is placed at the object-data boundary by the
        // common preamble and each optional text field is empty.
        return readVariableTextWithinBounds(buf, sBuf, version, bodyEnd,
                                            stringEnd, value);
    };
    UTF8STRING parsedName;
    UTF8STRING parsedDescription;
    if (!readText(parsedName) || !readText(parsedDescription))
        return fail();

    struct ParsedColor {
        std::uint8_t method{0u};
        double factor{1.0};
        std::uint32_t value{0u};
        bool hasValue{false};
    };
    struct ParsedMap {
        double blend{1.0};
        std::uint8_t source{1u};
        UTF8STRING fileName;
        std::uint8_t projection{1u};
        std::uint8_t tiling{1u};
        std::uint8_t autoTransform{1u};
        std::array<double, 16> transform{};
    };
    ParsedColor ambientColor;
    ParsedColor diffuseColor;
    ParsedColor specularColor;
    ParsedMap diffuseMap;
    ParsedMap specularMap;
    ParsedMap reflectionMap;
    ParsedMap opacityMap;
    ParsedMap bumpMap;
    ParsedMap refractionMap;
    double specularGlossFactor = 0.5;
    double opacityPercent = 1.0;
    double refractionIndex = 1.0;
    double translucence = 0.0;
    double selfIllumination = 0.0;
    double reflectivity = 0.0;
    std::int32_t illuminationModel = 0;
    std::int32_t channelFlags = 0;
    std::int32_t mode = 0;
    bool parsedSemanticFields = false;

    // ODA v5.4.1 does not publish a MATERIAL body schema. LibreDWG's
    // dwg2.spec profile, corroborated against physical AC1021 and AC1024
    // witnesses, defines the fixed nonprocedural field order. Decode on independent
    // cursors so an unsupported procedural source or newer tail remains an
    // opaque same-version body and cannot poison the publishing cursor.
    if (version == DRW::AC1021 || version == DRW::AC1024
        || version == DRW::AC1027) {
        dwgBuffer bodyProbe = buf->forkIndependent();
        dwgBuffer textProbe = sBuf->forkIndependent();
        const auto inBounds = [&]() {
            return bodyProbe.isGood() && textProbe.isGood()
                && objectBodyFitsSize(currentObjectDwgBit(&bodyProbe), bodyEnd)
                && objectBodyFitsSize(currentObjectDwgBit(&textProbe), stringEnd);
        };
        const auto readColor = [&](ParsedColor& color) {
            color.method = bodyProbe.getRawChar8();
            if (!inBounds())
                return false;
            color.factor = bodyProbe.getBitDouble();
            if (!inBounds())
                return false;
            if (color.method == 1u) {
                color.value = static_cast<std::uint32_t>(
                    bodyProbe.getBitLong());
                color.hasValue = true;
            }
            return inBounds();
        };
        const auto readMap = [&](ParsedMap& map) {
            map.blend = bodyProbe.getBitDouble();
            if (!inBounds())
                return false;
            map.projection = bodyProbe.getRawChar8();
            if (!inBounds())
                return false;
            map.tiling = bodyProbe.getRawChar8();
            if (!inBounds())
                return false;
            map.autoTransform = bodyProbe.getRawChar8();
            if (!inBounds())
                return false;
            for (double& value : map.transform) {
                value = bodyProbe.getBitDouble();
                if (!inBounds())
                    return false;
            }
            map.source = bodyProbe.getRawChar8();
            if (!inBounds() || map.source > 1u)
                return false;
            if (map.source == 1u
                && !readVariableTextWithinBounds(
                    &bodyProbe, &textProbe, version, bodyEnd, stringEnd,
                    map.fileName))
                return false;
            return inBounds();
        };
        const auto consumeZeroPadding = [](dwgBuffer& source,
                                           std::uint32_t endBit) {
            const std::uint64_t current = currentObjectDwgBit(&source);
            if (current > endBit || endBit - current > 7u)
                return false;
            for (std::uint64_t bit = current; bit < endBit; ++bit) {
                if (source.getBit() != 0u)
                    return false;
            }
            return source.isGood()
                && currentObjectDwgBit(&source) == endBit;
        };
        bool supported = readColor(ambientColor)
            && readColor(diffuseColor)
            && readMap(diffuseMap)
            && readColor(specularColor)
            && readMap(specularMap);
        if (supported) {
            specularGlossFactor = bodyProbe.getBitDouble();
            supported = inBounds() && readMap(reflectionMap);
        }
        if (supported) {
            opacityPercent = bodyProbe.getBitDouble();
            supported = inBounds() && readMap(opacityMap)
                && readMap(bumpMap);
        }
        if (supported) {
            refractionIndex = bodyProbe.getBitDouble();
            supported = inBounds() && readMap(refractionMap);
        }
        if (supported) {
            translucence = bodyProbe.getBitDouble();
            supported = inBounds();
        }
        if (supported) {
            selfIllumination = bodyProbe.getBitDouble();
            supported = inBounds();
        }
        if (supported) {
            reflectivity = bodyProbe.getBitDouble();
            supported = inBounds();
        }
        if (supported) {
            illuminationModel = bodyProbe.getBitLong();
            supported = inBounds();
        }
        if (supported) {
            channelFlags = bodyProbe.getBitLong();
            supported = inBounds();
        }
        if (supported) {
            mode = bodyProbe.getBitLong();
            supported = inBounds()
                && consumeZeroPadding(bodyProbe, bodyEnd)
                && consumeZeroPadding(textProbe, stringEnd);
        }

        const auto validColor = [](const ParsedColor& color) {
            return color.method <= 1u && std::isfinite(color.factor)
                && color.factor >= 0.0 && color.factor <= 1.0
                && color.hasValue == (color.method == 1u);
        };
        const auto validMap = [](const ParsedMap& map) {
            return std::isfinite(map.blend)
                && map.source <= 1u && map.projection >= 1u
                && map.projection <= 4u && map.tiling >= 1u
                && map.tiling <= 3u && (map.autoTransform & ~7u) == 0u
                && std::all_of(map.transform.begin(), map.transform.end(),
                    [](double value) { return std::isfinite(value); });
        };
        parsedSemanticFields = supported && mode == 0
            && selfIllumination == 0.0
            && validColor(ambientColor) && validColor(diffuseColor)
            && validColor(specularColor)
            && validMap(diffuseMap) && validMap(specularMap)
            && validMap(reflectionMap) && validMap(opacityMap)
            && validMap(bumpMap) && validMap(refractionMap)
            && std::isfinite(specularGlossFactor)
            && std::isfinite(opacityPercent)
            && std::isfinite(refractionIndex)
            && std::isfinite(translucence)
            && std::isfinite(reflectivity);
    }

    if (version == DRW::AC1027 && parsedSemanticFields) {
        // The source-matched LibreDWG profile for the three AC1027 defaults
        // has inherited colors, six simple maps, scene-sourced refraction,
        // channel flags 127, and no procedural material. Match decoded
        // semantics rather than bytes from the AC1024 default encoder: the
        // AC1027 wire defaults differ (notably diffuse color and refraction
        // source), while the schema-defined fields remain independently
        // decoded and bounded above.
        const auto defaultColor = [](const ParsedColor& color) {
            return color.method == 0u && color.factor == 1.0
                && !color.hasValue;
        };
        const auto defaultMap = [](const ParsedMap& map,
                                  std::uint8_t expectedSource) {
            static constexpr std::array<double, 16> identity{{
                1.0, 0.0, 0.0, 0.0,
                0.0, 1.0, 0.0, 0.0,
                0.0, 0.0, 1.0, 0.0,
                0.0, 0.0, 0.0, 1.0}};
            return map.blend == 1.0 && map.projection == 1u
                && map.tiling == 1u && map.autoTransform == 1u
                && map.transform == identity
                && map.source == expectedSource && map.fileName.empty();
        };
        const bool known = parsedName == "Global" || parsedName == "ByBlock"
            || parsedName == "ByLayer";
        parsedSemanticFields = known && parsedDescription.empty()
            && defaultColor(ambientColor) && defaultColor(diffuseColor)
            && defaultColor(specularColor)
            && defaultMap(diffuseMap, 1u)
            && defaultMap(specularMap, 1u)
            && defaultMap(reflectionMap, 1u)
            && defaultMap(opacityMap, 1u)
            && defaultMap(bumpMap, 1u)
            && defaultMap(refractionMap, 0u)
            && specularGlossFactor == 0.5 && opacityPercent == 1.0
            && refractionIndex == 1.0 && translucence == 0.0
            && selfIllumination == 0.0 && reflectivity == 0.0
            && illuminationModel == 0 && channelFlags == 127 && mode == 0;
    }

    if (!buf->isGood() || !sBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(sBuf), stringEnd))
        return fail();

    const std::uint64_t tailStart = currentObjectDwgBit(buf);
    std::vector<std::uint8_t> parsedRawData;
    const bool hasOpaqueBodyTail = objSize != 0 && tailStart < bodyEnd;
    if (hasOpaqueBodyTail
        && !captureRawBits(buf, tailStart, bodyEnd, parsedRawData))
        return fail();

    dwgBuffer hBuff = *buf;
    dwgBuffer *hBuf = (version > DRW::AC1018) ? &hBuff : buf;
    seekObjectHandleStream(version, hBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!hBuf->isGood()
        || !this->readDwgObjectCommonHandles(version, hBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    if (!buf->isGood() || !sBuf->isGood() || !hBuf->isGood())
        return fail();

    m_name = std::move(parsedName);
    m_description = std::move(parsedDescription);
    if (parsedSemanticFields) {
        m_ambientColorMethod = ambientColor.method;
        m_ambientColorFactor = ambientColor.factor;
        m_ambientColorValue = ambientColor.value;
        m_hasAmbientColorMethod = true;
        m_hasAmbientColorFactor = true;
        m_hasAmbientColorValue = ambientColor.hasValue;
        m_diffuseColorMethod = diffuseColor.method;
        m_diffuseColorFactor = diffuseColor.factor;
        m_diffuseColorValue = diffuseColor.value;
        m_hasDiffuseColorMethod = true;
        m_hasDiffuseColorFactor = true;
        m_hasDiffuseColorValue = diffuseColor.hasValue;
        const auto assignMap = [](const ParsedMap& source, double& blend,
                                  std::uint8_t& mapSource,
                                  UTF8STRING& fileName,
                                  std::uint8_t& projection,
                                  std::uint8_t& tiling,
                                  std::uint8_t& autoTransform,
                                  std::array<double, 16>& transform,
                                  bool& hasFileName) {
            blend = source.blend;
            mapSource = source.source;
            fileName = source.fileName;
            projection = source.projection;
            tiling = source.tiling;
            autoTransform = source.autoTransform;
            transform = source.transform;
            hasFileName = source.source == 1u;
        };
        assignMap(diffuseMap, m_diffuseMapBlendFactor, m_diffuseMapSource,
                  m_diffuseMapFileName, m_diffuseMapProjection,
                  m_diffuseMapTiling, m_diffuseMapAutoTransform,
                  m_diffuseMapTransform, m_hasDiffuseMapFileName);
        m_hasDiffuseMapBlendFactor = true;
        m_hasDiffuseMapSource = true;
        m_hasDiffuseMapProjection = true;
        m_hasDiffuseMapTiling = true;
        m_hasDiffuseMapAutoTransform = true;
        m_hasDiffuseMapTransform = true;
        m_dxfDiffuseMapTransformCount = m_diffuseMapTransform.size();
        assignMap(specularMap, m_specularMapBlendFactor, m_specularMapSource,
                  m_specularMapFileName, m_specularMapProjection,
                  m_specularMapTiling, m_specularMapAutoTransform,
                  m_specularMapTransform, m_hasSpecularMapFileName);
        m_hasSpecularMapBlendFactor = true;
        m_hasSpecularMapSource = true;
        m_hasSpecularMapProjection = true;
        m_hasSpecularMapTiling = true;
        m_hasSpecularMapAutoTransform = true;
        m_hasSpecularMapTransform = true;
        m_dxfSpecularMapTransformCount = m_specularMapTransform.size();
        m_specularGlossFactor = specularGlossFactor;
        m_hasSpecularGlossFactor = true;
        m_specularColorMethod = specularColor.method;
        m_specularColorFactor = specularColor.factor;
        m_specularColorValue = specularColor.value;
        m_hasSpecularColorMethod = true;
        m_hasSpecularColorFactor = true;
        m_hasSpecularColorValue = specularColor.hasValue;
        assignMap(reflectionMap, m_reflectionMapBlendFactor,
                  m_reflectionMapSource, m_reflectionMapFileName,
                  m_reflectionMapProjection, m_reflectionMapTiling,
                  m_reflectionMapAutoTransform, m_reflectionMapTransform,
                  m_hasReflectionMapFileName);
        m_hasReflectionMapBlendFactor = true;
        m_hasReflectionMapSource = true;
        m_hasReflectionMapProjection = true;
        m_hasReflectionMapTiling = true;
        m_hasReflectionMapAutoTransform = true;
        m_hasReflectionMapTransform = true;
        m_dxfReflectionMapTransformCount = m_reflectionMapTransform.size();
        m_opacityPercent = opacityPercent;
        m_hasOpacityPercent = true;
        assignMap(opacityMap, m_opacityMapBlendFactor, m_opacityMapSource,
                  m_opacityMapFileName, m_opacityMapProjection,
                  m_opacityMapTiling, m_opacityMapAutoTransform,
                  m_opacityMapTransform, m_hasOpacityMapFileName);
        m_hasOpacityMapBlendFactor = true;
        m_hasOpacityMapSource = true;
        m_hasOpacityMapProjection = true;
        m_hasOpacityMapTiling = true;
        m_hasOpacityMapAutoTransform = true;
        m_hasOpacityMapTransform = true;
        m_dxfOpacityMapTransformCount = m_opacityMapTransform.size();
        assignMap(bumpMap, m_bumpMapBlendFactor, m_bumpMapSource,
                  m_bumpMapFileName, m_bumpMapProjection, m_bumpMapTiling,
                  m_bumpMapAutoTransform, m_bumpMapTransform,
                  m_hasBumpMapFileName);
        m_hasBumpMapBlendFactor = true;
        m_hasBumpMapSource = true;
        m_hasBumpMapProjection = true;
        m_hasBumpMapTiling = true;
        m_hasBumpMapAutoTransform = true;
        m_hasBumpMapTransform = true;
        m_dxfBumpMapTransformCount = m_bumpMapTransform.size();
        m_refractionIndex = refractionIndex;
        m_hasRefractionIndex = true;
        assignMap(refractionMap, m_refractionMapBlendFactor,
                  m_refractionMapSource, m_refractionMapFileName,
                  m_refractionMapProjection, m_refractionMapTiling,
                  m_refractionMapAutoTransform, m_refractionMapTransform,
                  m_hasRefractionMapFileName);
        m_hasRefractionMapBlendFactor = true;
        m_hasRefractionMapSource = true;
        m_hasRefractionMapProjection = true;
        m_hasRefractionMapTiling = true;
        m_hasRefractionMapAutoTransform = true;
        m_hasRefractionMapTransform = true;
        m_dxfRefractionMapTransformCount = m_refractionMapTransform.size();
        m_translucence = translucence;
        m_hasTranslucence = translucence != 0.0;
        m_reflectivity = reflectivity;
        m_hasReflectivity = reflectivity != 0.0;
        m_illuminationModel = illuminationModel;
        m_hasIlluminationModel = illuminationModel != 0;
        m_channelFlags = channelFlags;
        m_hasChannelFlags = channelFlags != 0;
        m_dwgSemanticFieldsParsed = true;
    }
    if (hasOpaqueBodyTail) {
        m_rawData = std::move(parsedRawData);
        m_rawDataBitSize = static_cast<std::uint32_t>(bodyEnd - tailStart);
        m_rawDataValid = true;
        m_rawDataVersion = version;
    }
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;

    DRW_DBG("material name: "); DRW_DBG(m_name.c_str());
    DRW_DBG(" description: "); DRW_DBG(m_description.c_str()); DRW_DBG("\n");
    return true;
    } catch (...) {
        return fail();
    }
}

namespace {

// Both witnessed default-material profiles require these same scalar fields.
bool defaultMaterialScalars(const DRW_Material& m) noexcept {
    return m.m_specularGlossFactor == 0.5 && m.m_hasSpecularGlossFactor
        && m.m_opacityPercent == 1.0 && m.m_hasOpacityPercent
        && m.m_refractionIndex == 1.0 && m.m_hasRefractionIndex
        && m.m_translucence == 0.0 && !m.m_hasTranslucence
        && m.m_reflectivity == 0.0 && !m.m_hasReflectivity
        && m.m_illuminationModel == 0 && !m.m_hasIlluminationModel
        && m.m_channelFlags == 127 && m.m_hasChannelFlags
        && m.m_colorBleedScale == 0.0 && !m.m_hasColorBleedScale
        && m.m_indirectDumpScale == 0.0 && !m.m_hasIndirectDumpScale
        && m.m_reflectanceScale == 0.0 && !m.m_hasReflectanceScale
        && m.m_transmittanceScale == 0.0 && !m.m_hasTransmittanceScale
        && !m.m_twoSidedMaterial && !m.m_hasTwoSidedMaterial
        && !m.m_materialsAnonymous && !m.m_hasMaterialsAnonymous
        && m.m_luminance == 0.0 && !m.m_hasLuminance
        && m.m_luminanceMode == 0 && !m.m_hasLuminanceMode
        && m.m_normalMapMethod == 0 && !m.m_hasNormalMapMethod
        && m.m_normalMapStrength == 0.0 && !m.m_hasNormalMapStrength
        && m.m_globalIlluminationMode == 0 && !m.m_hasGlobalIlluminationMode
        && m.m_finalGatherMode == 0 && !m.m_hasFinalGatherMode
        && !m.m_genProcTableEnd && !m.m_hasGenProcTableEnd
        && m.m_mapUTile == 0 && !m.m_hasMapUTile;
}

bool defaultMaterialColor(std::uint8_t method, double factor,
                          std::uint32_t value, bool hasMethod,
                          bool hasFactor, bool hasValue) noexcept {
    return method == 0u && factor == 1.0 && value == 0u
        && hasMethod && hasFactor && !hasValue;
}

struct MaterialMapProfile {
    const std::array<double, 16>& transform;
    std::uint8_t source;
    std::uint8_t projection;
    bool present;
};

bool defaultMaterialMap(double blend, std::uint8_t source, const UTF8STRING& fileName,
                        std::uint8_t projection, std::uint8_t tiling,
                        std::uint8_t autoTransform, const std::array<double, 16>& transform,
                        bool hasBlend, bool hasSource, bool hasFileName,
                        bool hasProjection, bool hasTiling, bool hasAutoTransform,
                        bool hasTransform, std::size_t transformCount,
                        const MaterialMapProfile& profile) noexcept {
    return blend == 1.0 && source == profile.source && fileName.empty()
        && projection == profile.projection && tiling == 1u && autoTransform == 1u
        && transform == profile.transform && hasBlend == profile.present
        && hasSource == profile.present && hasProjection == profile.present
        && hasTiling == profile.present && hasAutoTransform == profile.present
        && hasTransform == profile.present
        && hasFileName == (profile.present && profile.source == 1u)
        && transformCount == (profile.present ? transform.size() : 0u);
}

} // namespace

// Bind the public map fields and their retained transform count in one place.
// These are field references only; the profile checks live in defaultMaterialMap.
#define DRW_MATERIAL_MAP_FIELDS(lower, upper) \
    m_##lower##MapBlendFactor, m_##lower##MapSource, m_##lower##MapFileName, \
    m_##lower##MapProjection, m_##lower##MapTiling, m_##lower##MapAutoTransform, \
    m_##lower##MapTransform, m_has##upper##MapBlendFactor, m_has##upper##MapSource, \
    m_has##upper##MapFileName, m_has##upper##MapProjection, m_has##upper##MapTiling, \
    m_has##upper##MapAutoTransform, m_has##upper##MapTransform, \
    m_dxf##upper##MapTransformCount

bool DRW_Material::hasDefaultDwgReplayTail() const noexcept {
    return !m_dxfMaterialGenProcTableStarted
        && !m_dxfMaterialGenProcTableEnded && !m_dxfMaterialImplicitTail
        && !m_dxfPastPreNormalMapFields
        && !m_dxfCompleteDiffuseBeforeRefraction
        && !m_dxfInferredNormalMapBoundary
        && !m_dxfRepeatedDiffuseMapField
        && !m_dxfPreStrengthNormalMapMethod
        && m_dxfRetainedNameBytes == 0u
        && m_dxfRetainedDescriptionBytes == 0u
        && m_dxfRetainedDiffuseMapFileNameBytes == 0u
        && m_dxfRetainedSpecularMapFileNameBytes == 0u
        && m_dxfRetainedReflectionMapFileNameBytes == 0u
        && m_dxfRetainedOpacityMapFileNameBytes == 0u
        && m_dxfRetainedBumpMapFileNameBytes == 0u
        && m_dxfRetainedRefractionMapFileNameBytes == 0u
        && m_dxfRetainedNormalMapFileNameBytes == 0u;
}

bool DRW_Material::canReplayAc1027DefaultDwgBody() const noexcept {
    static constexpr std::array<double, 16> identity{{
        1.0, 0.0, 0.0, 0.0,
        0.0, 1.0, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0}};
    const MaterialMapProfile map{identity, 1u, 1u, true};
    const MaterialMapProfile refraction{identity, 0u, 1u, true};
    const MaterialMapProfile omitted{identity, 1u, 1u, false};
    const bool knownName = m_name == "Global" || m_name == "ByBlock"
        || m_name == "ByLayer";
    return m_rawDataValid && m_rawDataVersion == DRW::AC1027
        && m_rawDataBitSize == 516u && m_rawData.size() == 65u
        && m_dwgSemanticFieldsParsed && knownName && m_description.empty()
        && defaultMaterialColor(m_ambientColorMethod, m_ambientColorFactor,
                          m_ambientColorValue, m_hasAmbientColorMethod,
                          m_hasAmbientColorFactor, m_hasAmbientColorValue)
        && defaultMaterialColor(m_diffuseColorMethod, m_diffuseColorFactor,
                          m_diffuseColorValue, m_hasDiffuseColorMethod,
                          m_hasDiffuseColorFactor, m_hasDiffuseColorValue)
        && defaultMaterialColor(m_specularColorMethod, m_specularColorFactor,
                          m_specularColorValue, m_hasSpecularColorMethod,
                          m_hasSpecularColorFactor, m_hasSpecularColorValue)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(diffuse, Diffuse), map)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(specular, Specular), map)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(reflection, Reflection), map)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(opacity, Opacity), map)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(bump, Bump), map)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(refraction, Refraction), refraction)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(normal, Normal), omitted)
        && defaultMaterialScalars(*this)
        && hasDefaultDwgReplayTail();
}

bool DRW_Material::canReplayAc1024AutoCad2016DefaultDwgBody() const noexcept {
    static constexpr std::array<double, 16> transform{{
        1.0 / 48.0, 0.0, 0.0, 0.0,
        0.0, 1.0 / 48.0, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0}};
    const MaterialMapProfile map{transform, 0u, 2u, true};
    const bool knownName = m_name == "Global" || m_name == "ByBlock"
        || m_name == "ByLayer";
    return m_rawDataValid && m_rawDataVersion == DRW::AC1024
        && m_rawDataBitSize == 1284u && m_rawData.size() == 161u
        && m_dwgSemanticFieldsParsed && knownName && m_description.empty()
        && defaultMaterialColor(m_ambientColorMethod, m_ambientColorFactor,
                        m_ambientColorValue, m_hasAmbientColorMethod,
                        m_hasAmbientColorFactor, m_hasAmbientColorValue)
        && defaultMaterialColor(m_diffuseColorMethod, m_diffuseColorFactor,
                        m_diffuseColorValue, m_hasDiffuseColorMethod,
                        m_hasDiffuseColorFactor, m_hasDiffuseColorValue)
        && defaultMaterialColor(m_specularColorMethod, m_specularColorFactor,
                        m_specularColorValue, m_hasSpecularColorMethod,
                        m_hasSpecularColorFactor, m_hasSpecularColorValue)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(diffuse, Diffuse), map)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(specular, Specular), map)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(reflection, Reflection), map)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(opacity, Opacity), map)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(bump, Bump), map)
        && defaultMaterialMap(DRW_MATERIAL_MAP_FIELDS(refraction, Refraction), map)
        && defaultMaterialScalars(*this)
        && hasDefaultDwgReplayTail();
}

#undef DRW_MATERIAL_MAP_FIELDS

bool DRW_Material::encodeDwg(DRW::Version version, dwgBufferW *buf,
                             dwgBufferW *strBuf,
                             dwgBufferW *handleBuf) const {
    return drw_detail::encodeMaterial(*this, version, buf, strBuf, handleBuf, false);
}

bool drw_detail::encodeMaterial(const DRW_Material& material, DRW::Version version,
                                dwgBufferW* buf, dwgBufferW* strBuf, dwgBufferW* handleBuf,
                                bool legacyFrame) {
    if (buf == nullptr || material.requiresRawDxfMaterialReplay()
        || !dwgSafety::validReactorCount(material.reactorCount())
        || material.extensionDictionaryFlag() > 1)
        return false;
    if (material.hasDwgRawData() && material.dwgRawDataVersion() != DRW::UNKNOWNV
        && version != material.dwgRawDataVersion())
        return false;
    // Modern replay is limited to exact source profiles. Retained body bits
    // and the profile-specific detached strings are emitted only after all
    // typed selectors pass their profile predicate.
    if (version > DRW::AC1018
        && !((version == DRW::AC1024
              && material.canReplayAc1024AutoCad2016DefaultDwgBody())
             || (version == DRW::AC1027
                 && material.canReplayAc1027DefaultDwgBody())))
        return false;

    try {
        if (legacyFrame && !dxfMaterial::sameSurfaceState(material, DRW_Material{}))
            return false;
        DwgOutputStreams streams(version, buf, strBuf, handleBuf);
        buf = streams.body();
        strBuf = streams.strings();
        handleBuf = streams.handles();
        dwgBufferW *sb = (strBuf != nullptr && version > DRW::AC1018)
            ? strBuf : buf;
        dwgBufferW *hb = (handleBuf != nullptr && version > DRW::AC1014)
            ? handleBuf : buf;

        sb->putVariableText(version, material.m_name);
        sb->putVariableText(version, material.m_description);
        // ODA-produced R2000/R2004 defaults carry the six maps inline.
        // Never append defaults to retained source bits or a standalone prefix.
        if (legacyFrame && !material.hasDwgRawData())
            drwDwgDefaultMaterial::putDefaultSurface(*buf, *buf, false);
        if (version == DRW::AC1027) {
            // The five image-backed default maps have source=1 and carry an
            // explicit empty detached string. Refraction is scene-backed (0).
            for (unsigned i = 0u; i < 5u; ++i)
                sb->putVariableText(version, "");
        }
        if (material.hasDwgRawData()
            && !appendRawBits(material.dwgRawData(), material.dwgRawDataBitSize(), buf))
            return false;
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(material.parentHandle), material.reactorCount(),
            material.extensionDictionaryFlag(), &material.reactorHandles, material.xDictHandle,
            DRW::DwgSoftPointer, false, legacyFrame);
        if (!buf->isGood() || !sb->isGood() || !hb->isGood())
            return false;
        streams.commit();
        return true;
    } catch (...) {
        return false;
    }
}

namespace {

// R24 TABLESTYLE fields are positional. A subrecord resumes at a specific
// field of the enclosing table, even when optional margins or grids are absent.
template<class Section, class Target>
struct TableStyleDxfFields {
    DRW_TableStyleCellStyle& style;
    Section& section;
    Target& target;
    std::size_t& field;
    std::size_t& borderCount;
    std::size_t& borderIndex;
    int code;
    dxfReader& reader;

    bool marker(int expected, std::string_view text) const {
        return code == expected && reader.getStringView() == text;
    }

    bool enter(Section next, std::size_t index = 0u) const {
        section = next;
        field = index;
        return true;
    }

    bool integer(int expected, int& value) const {
        if (code != expected)
            return false;
        value = reader.getInt32();
        return true;
    }

    // Flags are published after validation. Numeric payloads retain
    // the decoded value for diagnostics on a domain failure.
    template<class T>
    bool flags(int expected, T& destination, int maximum = std::numeric_limits<int>::max()) const {
        int value = 0;
        if (!integer(expected, value) || value < 0 || value > maximum)
            return false;
        destination = static_cast<T>(value);
        return true;
    }

    bool real(int expected, double& value) const {
        if (code != expected)
            return false;
        value = reader.getDouble();
        return std::isfinite(value);
    }

    bool handle(std::uint32_t& destination) const {
        if (code != 340)
            return false;
        destination = reader.getHandleString();
        return true;
    }

    bool color(Target owner, int& index, DRW_TableStyleCmcColor& cmc) const {
        target = owner;
        if (code != 62)
            return false;
        const int value = reader.getInt32();
        cmc = DRW_TableStyleCmcColor();
        if (value < 0 || value > 257)
            return false;
        index = value == 257 ? 256 : value;
        cmc.m_method = index == 0 ? dwgColor::BYBLOCK
            : index == 256 ? dwgColor::BYLAYER : dwgColor::ACIS;
        return true;
    }

    bool beginBorders() const {
        int count = 0;
        if (!flags(94, count, 6))
            return false;
        try {
            style.m_borders.resize(static_cast<std::size_t>(count));
        } catch (...) {
            return false;
        }
        borderCount = static_cast<std::size_t>(count);
        borderIndex = 0;
        return count ? enter(Section::Border) : enter(Section::Table, 12);
    }

    bool table() const {
        switch (field) {
        case 0: return integer(90, style.m_type) && style.m_type >= 1 && style.m_type <= 5;
        case 1: return flags(170, style.m_hasData, 1);
        case 2: return flags(91, style.m_propertyOverrideFlags);
        case 3: return flags(92, style.m_mergeFlags);
        case 4: return color(Target::Background, style.m_backgroundColor, style.m_backgroundColorCmc);
        case 5: return flags(93, style.m_contentLayout);
        case 6: return marker(300, "CONTENTFORMAT");
        case 7: return marker(1, "CONTENTFORMAT_BEGIN") && enter(Section::Content);
        case 8: return flags(171, style.m_marginOverrideFlags, 1);
        case 9:
            if (style.m_marginOverrideFlags == 0 && code == 94)
                return beginBorders();
            return marker(301, "MARGIN");
        case 10: return marker(1, "CELLMARGIN_BEGIN") && enter(Section::Margin);
        case 11: return beginBorders();
        case 12: return marker(309, "TABLEFORMAT_END");
        case 13: return marker(1, "CELLSTYLE_BEGIN") && enter(Section::Identity);
        default: return false;
        }
    }

    bool content(DRW::Version version) const {
        auto& format = style.m_contentFormat;
        switch (field) {
        case 0: return flags(90, format.m_propertyOverrideFlags, 0x7FFFF);
        case 1: return flags(91, format.m_propertyFlags);
        case 2:
            return integer(92, format.m_valueDataType)
                && validTableStyleValueDataType(version, format.m_valueDataType);
        case 3:
            return integer(93, format.m_valueUnitType)
                && validTableStyleValueUnitType(version, format.m_valueUnitType);
        // Field 4 is the retained format string read by DRW_TableStyle.
        case 5: return real(40, format.m_rotation);
        case 6: return real(140, format.m_blockScale);
        case 7:
            return integer(94, format.m_cellAlignment)
                && format.m_cellAlignment >= 1 && format.m_cellAlignment <= 9;
        case 8: return color(Target::Content, format.m_contentColor, format.m_contentColorCmc);
        case 9: return handle(format.m_textStyleHandle);
        case 10: return real(144, format.m_textHeight);
        case 11: return marker(309, "CONTENTFORMAT_END") && enter(Section::Table, 8);
        default: return false;
        }
    }

    bool margin() const {
        double* margins[] = {&style.m_verticalMargin, &style.m_horizontalMargin,
            &style.m_bottomMargin, &style.m_rightMargin,
            &style.m_marginHorizontalSpacing, &style.m_marginVerticalSpacing};
        if (field < 6u)
            return real(40, *margins[field]);
        return field == 6u && marker(309, "CELLMARGIN_END") && enter(Section::Table, 11);
    }

    bool border() const {
        if (borderIndex >= style.m_borders.size())
            return false;
        auto& edge = style.m_borders[borderIndex];
        switch (field) {
        case 0: return integer(95, edge.m_edgeFlags) && edge.m_edgeFlags >= 0 && edge.m_edgeFlags <= 0x3F;
        case 1: return marker(302, "GRIDFORMAT");
        case 2: return marker(1, "GRIDFORMAT_BEGIN");
        case 3: return flags(90, edge.m_propertyOverrideFlags);
        case 4: return integer(91, edge.m_borderType);
        case 5: return color(Target::Border, edge.m_color, edge.m_colorCmc);
        case 6: return integer(92, edge.m_lineWeight);
        case 7: return handle(edge.m_lineTypeHandle);
        case 8: return integer(93, edge.m_visible) && edge.m_visible >= 0 && edge.m_visible <= 1;
        case 9: return real(40, edge.m_doubleLineSpacing);
        case 10:
            if (!marker(309, "GRIDFORMAT_END"))
                return false;
            ++borderIndex;
            return borderIndex == borderCount ? enter(Section::Table, 12) : enter(Section::Border);
        default: return false;
        }
    }
};

} // namespace

bool DRW_TableStyle::parseDxfR24NestedStyle(
    int code, const std::unique_ptr<dxfReader>& reader, bool& handled) {
    const auto version = reader->hasSourceVersion()
        ? reader->getSourceVersion() : static_cast<DRW::Version>(reader->getVersion());
    handled = true;
    // Invalid structure disables typed publication but preserves raw replay.
    // Retained text failures instead return false without advancing the field.
    const auto fail = [this]() {
        m_dxfR24NestedStylesValid = false;
        m_dxfR24Section = DxfR24Section::Invalid;
        return true;
    };
    if (m_dxfR24Section == DxfR24Section::Invalid)
        return true;
    if (m_dxfR24Section == DxfR24Section::None) {
        if (code != 1 || reader->getStringView() != "TABLEFORMAT_BEGIN") {
            handled = false;
            return true;
        }
        if (m_dxfR24NestedStylesComplete || m_dxfR24StyleCount >= 4u
            || (m_dxfR24SourceVersion != DRW::UNKNOWNV && m_dxfR24SourceVersion != version))
            return fail();
        try {
            if (m_dxfR24StyleCount == 0u)
                m_tableCellStyle = DRW_TableStyleCellStyle();
            else
                m_cellStyles.emplace_back();
        } catch (...) {
            return fail();
        }
        m_dxfR24NestedStylesSeen = true;
        m_dxfR24SourceVersion = version;
        m_dxfR24Section = DxfR24Section::Table;
        m_dxfR24FieldIndex = m_dxfR24BorderCount = m_dxfR24BorderIndex = 0u;
        return true;
    }

    if (m_dxfR24StyleCount && m_cellStyles.empty())
        return fail();
    auto& style = m_dxfR24StyleCount ? m_cellStyles.back() : m_tableCellStyle;
    auto& format = style.m_contentFormat;
    if (code == 420 || code == 430) {
        DRW_TableStyleCmcColor* color = nullptr;
        if (m_dxfColorTarget == DxfColorTarget::Background)
            color = &style.m_backgroundColorCmc;
        else if (m_dxfColorTarget == DxfColorTarget::Content)
            color = &format.m_contentColorCmc;
        else if (m_dxfColorTarget == DxfColorTarget::Border && m_dxfR24BorderIndex < style.m_borders.size())
            color = &style.m_borders[m_dxfR24BorderIndex].m_colorCmc;
        if (!color)
            return fail();
        if (code == 420) {
            const int rgb = reader->getInt32();
            if (rgb < 0 || rgb > 0xFFFFFF || (m_dxfR24ColorFieldsPresent & 1u) || color->m_rgb >= 0)
                return fail();
            color->m_rgb = rgb;
            color->m_method = 0xC2u;
            m_dxfR24ColorFieldsPresent |= 1u;
            return true;
        }
        const auto value = reader->takeString();
        const auto split = value.find('$');
        const bool hasBook = split != std::string::npos;
        if (value.empty() || (hasBook && (split == 0u || split + 1u >= value.size()
                             || value.find('$', split + 1u) != std::string::npos))
            || (m_dxfR24ColorFieldsPresent & 2u) || color->m_rgb < 0
            || color->m_dxfNamePresent || color->m_dxfBookNamePresent)
            return fail();
        const auto book = hasBook ? value.substr(0u, split) : std::string{};
        const auto name = hasBook ? value.substr(split + 1u) : value;
        if (hasBook && !replaceDxfRetainedStringField(
                reader, color->m_dxfRetainedBookNameBytes, color->m_bookName, book))
            return false;
        if (!replaceDxfRetainedStringField(reader, color->m_dxfRetainedNameBytes, color->m_name, name))
            return false;
        color->m_dxfBookNamePresent = hasBook;
        color->m_dxfNamePresent = true;
        color->m_flags = hasBook ? 3u : 1u;
        color->m_method = 0xC2u;
        m_dxfR24ColorFieldsPresent |= 2u;
        return true;
    }
    m_dxfColorTarget = DxfColorTarget::None;
    m_dxfR24ColorFieldsPresent = 0u;
    const TableStyleDxfFields<DxfR24Section, DxfColorTarget> record{
        style, m_dxfR24Section, m_dxfColorTarget, m_dxfR24FieldIndex,
        m_dxfR24BorderCount, m_dxfR24BorderIndex, code, *reader};

    const auto section = m_dxfR24Section;
    const auto index = m_dxfR24FieldIndex;
    if ((section == DxfR24Section::Identity && index == 2u)
        || (section == DxfR24Section::Content && index == 4u)) {
        if (code != 300)
            return fail();
        const bool name = section == DxfR24Section::Identity;
        if (!replaceDxfRetainedStringField(reader,
                name ? style.m_dxfRetainedNameBytes : format.m_dxfRetainedValueFormatBytes,
                name ? style.m_name : format.m_valueFormatString, reader->getUtf8String()))
            return false;
    } else {
        switch (section) {
        case DxfR24Section::Table:
            if (!record.table())
                return fail();
            break;
        case DxfR24Section::Content:
            if (!record.content(version))
                return fail();
            break;
        case DxfR24Section::Margin:
            if (!record.margin())
                return fail();
            break;
        case DxfR24Section::Border:
            if (!record.border())
                return fail();
            break;
        case DxfR24Section::Identity:
            if (index == 3u && record.marker(309, "CELLSTYLE_END")) {
                ++m_dxfR24StyleCount;
                m_dxfR24NestedStylesComplete = m_dxfR24StyleCount == 4u;
                return record.enter(DxfR24Section::None);
            }
            if (index > 1u || !record.integer(index == 0u ? 90 : 91,
                                             index == 0u ? style.m_id : style.m_styleClass))
                return fail();
            break;
        default: return fail();
        }
    }
    // A transition already positioned the cursor for the next group.
    if (section == m_dxfR24Section && index == m_dxfR24FieldIndex)
        ++m_dxfR24FieldIndex;
    return true;
}
