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

    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerHandleDest =
        handleBuf != nullptr && version > DRW::AC1014
            ? handleBuf : callerBody;
    const bool separateHandles = callerHandleDest != callerBody;
    try {
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        handleBuf = separateHandles ? &stagedHandles : buf;
        dwgBufferW *hb = handleBuf != nullptr && version > DRW::AC1014
            ? handleBuf : buf;
        buf->putBitShort(static_cast<std::uint16_t>(m_classVersion));
        buf->putHandle(makeRefW(m_cameraPathHandle, DRW::DwgHardPointer));
        buf->putHandle(makeRefW(m_targetPathHandle, DRW::DwgHardPointer));
        buf->putHandle(makeRefW(m_viewTableHandle, DRW::DwgHardPointer));
        buf->putBitShort(static_cast<std::uint16_t>(m_frames));
        buf->putBitShort(static_cast<std::uint16_t>(m_frameRate));
        buf->putBit(m_cornerDeceleration ? 1 : 0);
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

bool DRW_CurvePath::parseDwg(DRW::Version version, dwgBuffer *buf,
                             std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    reset();
    if (buf == nullptr || version < DRW::AC1015)
        return false;
    try {

    dwgBuffer stringBuffer = *buf;
    if (!DRW_TableEntry::parseDwg(version, buf, &stringBuffer, bs))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, stringBuffer, objSize, bodyEnd, stringEnd))
        return fail();

    std::int32_t classVersion = 0;
    dwgHandle entity;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, classVersion)
        || !readHandleWithinBody(bodyBuf, version, bodyEnd, handle, false,
                                 entity)
        || !bodyBuf->isGood() || !stringBuffer.isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(&stringBuffer), stringEnd))
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    m_classVersion = classVersion;
    m_entityHandle = entity.ref;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return buf->isGood() && stringBuffer.isGood() && handleBuf->isGood()
        ? true : fail();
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

    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerHandleDest =
        handleBuf != nullptr && version > DRW::AC1014
            ? handleBuf : callerBody;
    const bool separateHandles = callerHandleDest != callerBody;
    try {
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        handleBuf = separateHandles ? &stagedHandles : buf;
        dwgBufferW *hb = handleBuf != nullptr && version > DRW::AC1014
            ? handleBuf : buf;
        buf->putBitLong(m_classVersion);
        buf->putHandle(makeRefW(m_entityHandle, DRW::DwgHardPointer));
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

bool DRW_PointPath::parseDwg(DRW::Version version, dwgBuffer *buf,
                             std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    reset();
    if (buf == nullptr || version < DRW::AC1015)
        return false;
    try {

    dwgBuffer stringBuffer = *buf;
    if (!DRW_TableEntry::parseDwg(version, buf, &stringBuffer, bs))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, stringBuffer, objSize, bodyEnd, stringEnd))
        return fail();

    std::int32_t classVersion = 0;
    DRW_Coord point;
    if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, classVersion)
        || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd, point)
        || !std::isfinite(point.x)
        || !std::isfinite(point.y)
        || !std::isfinite(point.z)
        || !bodyBuf->isGood() || !stringBuffer.isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(&stringBuffer), stringEnd))
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();

    m_classVersion = static_cast<std::int32_t>(classVersion);
    m_point = point;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return buf->isGood() && stringBuffer.isGood() && handleBuf->isGood()
        ? true : fail();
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

    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerHandleDest =
        handleBuf != nullptr && version > DRW::AC1014
            ? handleBuf : callerBody;
    const bool separateHandles = callerHandleDest != callerBody;
    try {
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        handleBuf = separateHandles ? &stagedHandles : buf;
        dwgBufferW *hb = handleBuf != nullptr && version > DRW::AC1014
            ? handleBuf : buf;
        buf->putBitShort(static_cast<std::uint16_t>(m_classVersion));
        buf->put3BitDouble(m_point);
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
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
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
        dwgBufferW *const callerBody = buf;
        dwgBufferW *const callerHandleDest =
            handleBuf != nullptr && version > DRW::AC1014
                ? handleBuf : callerBody;
        const bool separateHandles = callerHandleDest != callerBody;
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        handleBuf = separateHandles ? &stagedHandles : buf;
        dwgBufferW *hb = handleBuf != nullptr && version > DRW::AC1014
            ? handleBuf : buf;
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), reactorCount(),
            extensionDictionaryFlag(), &reactorHandles, xDictHandle);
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
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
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
        dwgBufferW *const callerBody = buf;
        dwgBufferW *const callerHandleDest =
            handleBuf != nullptr && version > DRW::AC1014
                ? handleBuf : callerBody;
        const bool separateHandles = callerHandleDest != callerBody;
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedHandles;
        if (separateHandles)
            stagedHandles = *callerHandleDest;
        buf = &stagedBody;
        handleBuf = separateHandles ? &stagedHandles : buf;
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
        callerBody->swap(stagedBody);
        if (separateHandles)
            callerHandleDest->swap(stagedHandles);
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

bool DRW_Material::parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs){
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

bool DRW_Material::canReplayAc1027DefaultDwgBody() const noexcept {
    static constexpr std::array<double, 16> identity{{
        1.0, 0.0, 0.0, 0.0,
        0.0, 1.0, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0}};
    const auto colorIsDefault = [](std::uint8_t method, double factor,
                                   std::uint32_t value, bool hasMethod,
                                   bool hasFactor, bool hasValue) {
        return method == 0u && factor == 1.0 && value == 0u
            && hasMethod && hasFactor && !hasValue;
    };
    const auto mapIsDefault = [](
            double blend, std::uint8_t source, const UTF8STRING& fileName,
            std::uint8_t projection, std::uint8_t tiling,
            std::uint8_t autoTransform,
            const std::array<double, 16>& transform,
            bool hasBlend, bool hasSource, bool hasFileName,
            bool hasProjection, bool hasTiling, bool hasAutoTransform,
            bool hasTransform, std::size_t transformCount,
            std::uint8_t expectedSource) {
        return blend == 1.0 && source == expectedSource && fileName.empty()
            && projection == 1u && tiling == 1u && autoTransform == 1u
            && transform == identity && hasBlend && hasSource
            && hasFileName == (expectedSource == 1u) && hasProjection
            && hasTiling && hasAutoTransform && hasTransform
            && transformCount == transform.size();
    };
    const auto defaultMapFields = [](
            double blend, std::uint8_t source, const UTF8STRING& fileName,
            std::uint8_t projection, std::uint8_t tiling,
            std::uint8_t autoTransform,
            const std::array<double, 16>& transform,
            bool hasBlend, bool hasSource, bool hasFileName,
            bool hasProjection, bool hasTiling, bool hasAutoTransform,
            bool hasTransform, std::size_t transformCount) {
        return blend == 1.0 && source == 1u && fileName.empty()
            && projection == 1u && tiling == 1u && autoTransform == 1u
            && transform == identity && !hasBlend && !hasSource
            && !hasFileName && !hasProjection && !hasTiling
            && !hasAutoTransform && !hasTransform && transformCount == 0u;
    };
    const bool knownName = m_name == "Global" || m_name == "ByBlock"
        || m_name == "ByLayer";
    return m_rawDataValid && m_rawDataVersion == DRW::AC1027
        && m_rawDataBitSize == 516u && m_rawData.size() == 65u
        && m_dwgSemanticFieldsParsed && knownName && m_description.empty()
        && colorIsDefault(m_ambientColorMethod, m_ambientColorFactor,
                          m_ambientColorValue, m_hasAmbientColorMethod,
                          m_hasAmbientColorFactor, m_hasAmbientColorValue)
        && colorIsDefault(m_diffuseColorMethod, m_diffuseColorFactor,
                          m_diffuseColorValue, m_hasDiffuseColorMethod,
                          m_hasDiffuseColorFactor, m_hasDiffuseColorValue)
        && colorIsDefault(m_specularColorMethod, m_specularColorFactor,
                          m_specularColorValue, m_hasSpecularColorMethod,
                          m_hasSpecularColorFactor, m_hasSpecularColorValue)
        && mapIsDefault(m_diffuseMapBlendFactor, m_diffuseMapSource,
                        m_diffuseMapFileName, m_diffuseMapProjection,
                        m_diffuseMapTiling, m_diffuseMapAutoTransform,
                        m_diffuseMapTransform, m_hasDiffuseMapBlendFactor,
                        m_hasDiffuseMapSource, m_hasDiffuseMapFileName,
                        m_hasDiffuseMapProjection, m_hasDiffuseMapTiling,
                        m_hasDiffuseMapAutoTransform,
                        m_hasDiffuseMapTransform,
                        m_dxfDiffuseMapTransformCount, 1u)
        && mapIsDefault(m_specularMapBlendFactor, m_specularMapSource,
                        m_specularMapFileName, m_specularMapProjection,
                        m_specularMapTiling, m_specularMapAutoTransform,
                        m_specularMapTransform, m_hasSpecularMapBlendFactor,
                        m_hasSpecularMapSource, m_hasSpecularMapFileName,
                        m_hasSpecularMapProjection, m_hasSpecularMapTiling,
                        m_hasSpecularMapAutoTransform,
                        m_hasSpecularMapTransform,
                        m_dxfSpecularMapTransformCount, 1u)
        && mapIsDefault(m_reflectionMapBlendFactor, m_reflectionMapSource,
                        m_reflectionMapFileName, m_reflectionMapProjection,
                        m_reflectionMapTiling,
                        m_reflectionMapAutoTransform,
                        m_reflectionMapTransform,
                        m_hasReflectionMapBlendFactor,
                        m_hasReflectionMapSource,
                        m_hasReflectionMapFileName,
                        m_hasReflectionMapProjection,
                        m_hasReflectionMapTiling,
                        m_hasReflectionMapAutoTransform,
                        m_hasReflectionMapTransform,
                        m_dxfReflectionMapTransformCount, 1u)
        && mapIsDefault(m_opacityMapBlendFactor, m_opacityMapSource,
                        m_opacityMapFileName, m_opacityMapProjection,
                        m_opacityMapTiling, m_opacityMapAutoTransform,
                        m_opacityMapTransform, m_hasOpacityMapBlendFactor,
                        m_hasOpacityMapSource, m_hasOpacityMapFileName,
                        m_hasOpacityMapProjection, m_hasOpacityMapTiling,
                        m_hasOpacityMapAutoTransform,
                        m_hasOpacityMapTransform,
                        m_dxfOpacityMapTransformCount, 1u)
        && mapIsDefault(m_bumpMapBlendFactor, m_bumpMapSource,
                        m_bumpMapFileName, m_bumpMapProjection,
                        m_bumpMapTiling, m_bumpMapAutoTransform,
                        m_bumpMapTransform, m_hasBumpMapBlendFactor,
                        m_hasBumpMapSource, m_hasBumpMapFileName,
                        m_hasBumpMapProjection, m_hasBumpMapTiling,
                        m_hasBumpMapAutoTransform,
                        m_hasBumpMapTransform,
                        m_dxfBumpMapTransformCount, 1u)
        && mapIsDefault(m_refractionMapBlendFactor, m_refractionMapSource,
                        m_refractionMapFileName, m_refractionMapProjection,
                        m_refractionMapTiling,
                        m_refractionMapAutoTransform,
                        m_refractionMapTransform,
                        m_hasRefractionMapBlendFactor,
                        m_hasRefractionMapSource,
                        m_hasRefractionMapFileName,
                        m_hasRefractionMapProjection,
                        m_hasRefractionMapTiling,
                        m_hasRefractionMapAutoTransform,
                        m_hasRefractionMapTransform,
                        m_dxfRefractionMapTransformCount, 0u)
        && m_specularGlossFactor == 0.5 && m_hasSpecularGlossFactor
        && m_opacityPercent == 1.0 && m_hasOpacityPercent
        && m_refractionIndex == 1.0 && m_hasRefractionIndex
        && m_translucence == 0.0 && !m_hasTranslucence
        && m_reflectivity == 0.0 && !m_hasReflectivity
        && m_illuminationModel == 0 && !m_hasIlluminationModel
        && m_channelFlags == 127 && m_hasChannelFlags
        && defaultMapFields(m_normalMapBlendFactor, m_normalMapSource,
                            m_normalMapFileName, m_normalMapProjection,
                            m_normalMapTiling, m_normalMapAutoTransform,
                            m_normalMapTransform, m_hasNormalMapBlendFactor,
                            m_hasNormalMapSource, m_hasNormalMapFileName,
                            m_hasNormalMapProjection, m_hasNormalMapTiling,
                            m_hasNormalMapAutoTransform,
                            m_hasNormalMapTransform,
                            m_dxfNormalMapTransformCount)
        && m_colorBleedScale == 0.0 && !m_hasColorBleedScale
        && m_indirectDumpScale == 0.0 && !m_hasIndirectDumpScale
        && m_reflectanceScale == 0.0 && !m_hasReflectanceScale
        && m_transmittanceScale == 0.0 && !m_hasTransmittanceScale
        && !m_twoSidedMaterial && !m_hasTwoSidedMaterial
        && !m_materialsAnonymous && !m_hasMaterialsAnonymous
        && m_luminance == 0.0 && !m_hasLuminance
        && m_luminanceMode == 0 && !m_hasLuminanceMode
        && m_normalMapMethod == 0 && !m_hasNormalMapMethod
        && m_normalMapStrength == 0.0 && !m_hasNormalMapStrength
        && m_globalIlluminationMode == 0 && !m_hasGlobalIlluminationMode
        && m_finalGatherMode == 0 && !m_hasFinalGatherMode
        && !m_genProcTableEnd && !m_hasGenProcTableEnd
        && m_mapUTile == 0 && !m_hasMapUTile
        && !m_dxfMaterialGenProcTableStarted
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

bool DRW_Material::canReplayAc1024AutoCad2016DefaultDwgBody() const noexcept {
    static constexpr std::array<double, 16> transform{{
        1.0 / 48.0, 0.0, 0.0, 0.0,
        0.0, 1.0 / 48.0, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0}};
    const auto defaultColor = [](std::uint8_t method, double factor,
                                std::uint32_t value, bool hasMethod,
                                bool hasFactor, bool hasValue) {
        return method == 0u && factor == 1.0 && value == 0u
            && hasMethod && hasFactor && !hasValue;
    };
    const auto defaultMap = [](
            double blend, std::uint8_t source, const UTF8STRING& fileName,
            std::uint8_t projection, std::uint8_t tiling,
            std::uint8_t autoTransform,
            const std::array<double, 16>& actualTransform,
            bool hasBlend, bool hasSource, bool hasFileName,
            bool hasProjection, bool hasTiling, bool hasAutoTransform,
            bool hasTransform, std::size_t transformCount) {
        return blend == 1.0 && source == 0u && fileName.empty()
            && projection == 2u && tiling == 1u && autoTransform == 1u
            && actualTransform == transform && hasBlend && hasSource
            && !hasFileName && hasProjection && hasTiling
            && hasAutoTransform && hasTransform
            && transformCount == actualTransform.size();
    };
    const bool knownName = m_name == "Global" || m_name == "ByBlock"
        || m_name == "ByLayer";
    return m_rawDataValid && m_rawDataVersion == DRW::AC1024
        && m_rawDataBitSize == 1284u && m_rawData.size() == 161u
        && m_dwgSemanticFieldsParsed && knownName && m_description.empty()
        && defaultColor(m_ambientColorMethod, m_ambientColorFactor,
                        m_ambientColorValue, m_hasAmbientColorMethod,
                        m_hasAmbientColorFactor, m_hasAmbientColorValue)
        && defaultColor(m_diffuseColorMethod, m_diffuseColorFactor,
                        m_diffuseColorValue, m_hasDiffuseColorMethod,
                        m_hasDiffuseColorFactor, m_hasDiffuseColorValue)
        && defaultColor(m_specularColorMethod, m_specularColorFactor,
                        m_specularColorValue, m_hasSpecularColorMethod,
                        m_hasSpecularColorFactor, m_hasSpecularColorValue)
        && defaultMap(m_diffuseMapBlendFactor, m_diffuseMapSource,
                      m_diffuseMapFileName, m_diffuseMapProjection,
                      m_diffuseMapTiling, m_diffuseMapAutoTransform,
                      m_diffuseMapTransform, m_hasDiffuseMapBlendFactor,
                      m_hasDiffuseMapSource, m_hasDiffuseMapFileName,
                      m_hasDiffuseMapProjection, m_hasDiffuseMapTiling,
                      m_hasDiffuseMapAutoTransform,
                      m_hasDiffuseMapTransform,
                      m_dxfDiffuseMapTransformCount)
        && defaultMap(m_specularMapBlendFactor, m_specularMapSource,
                      m_specularMapFileName, m_specularMapProjection,
                      m_specularMapTiling, m_specularMapAutoTransform,
                      m_specularMapTransform, m_hasSpecularMapBlendFactor,
                      m_hasSpecularMapSource, m_hasSpecularMapFileName,
                      m_hasSpecularMapProjection, m_hasSpecularMapTiling,
                      m_hasSpecularMapAutoTransform,
                      m_hasSpecularMapTransform,
                      m_dxfSpecularMapTransformCount)
        && defaultMap(m_reflectionMapBlendFactor, m_reflectionMapSource,
                      m_reflectionMapFileName, m_reflectionMapProjection,
                      m_reflectionMapTiling, m_reflectionMapAutoTransform,
                      m_reflectionMapTransform,
                      m_hasReflectionMapBlendFactor,
                      m_hasReflectionMapSource,
                      m_hasReflectionMapFileName,
                      m_hasReflectionMapProjection,
                      m_hasReflectionMapTiling,
                      m_hasReflectionMapAutoTransform,
                      m_hasReflectionMapTransform,
                      m_dxfReflectionMapTransformCount)
        && defaultMap(m_opacityMapBlendFactor, m_opacityMapSource,
                      m_opacityMapFileName, m_opacityMapProjection,
                      m_opacityMapTiling, m_opacityMapAutoTransform,
                      m_opacityMapTransform, m_hasOpacityMapBlendFactor,
                      m_hasOpacityMapSource, m_hasOpacityMapFileName,
                      m_hasOpacityMapProjection, m_hasOpacityMapTiling,
                      m_hasOpacityMapAutoTransform,
                      m_hasOpacityMapTransform,
                      m_dxfOpacityMapTransformCount)
        && defaultMap(m_bumpMapBlendFactor, m_bumpMapSource,
                      m_bumpMapFileName, m_bumpMapProjection,
                      m_bumpMapTiling, m_bumpMapAutoTransform,
                      m_bumpMapTransform, m_hasBumpMapBlendFactor,
                      m_hasBumpMapSource, m_hasBumpMapFileName,
                      m_hasBumpMapProjection, m_hasBumpMapTiling,
                      m_hasBumpMapAutoTransform, m_hasBumpMapTransform,
                      m_dxfBumpMapTransformCount)
        && defaultMap(m_refractionMapBlendFactor, m_refractionMapSource,
                      m_refractionMapFileName, m_refractionMapProjection,
                      m_refractionMapTiling, m_refractionMapAutoTransform,
                      m_refractionMapTransform,
                      m_hasRefractionMapBlendFactor,
                      m_hasRefractionMapSource,
                      m_hasRefractionMapFileName,
                      m_hasRefractionMapProjection,
                      m_hasRefractionMapTiling,
                      m_hasRefractionMapAutoTransform,
                      m_hasRefractionMapTransform,
                      m_dxfRefractionMapTransformCount)
        && m_specularGlossFactor == 0.5 && m_hasSpecularGlossFactor
        && m_opacityPercent == 1.0 && m_hasOpacityPercent
        && m_refractionIndex == 1.0 && m_hasRefractionIndex
        && m_translucence == 0.0 && !m_hasTranslucence
        && m_reflectivity == 0.0 && !m_hasReflectivity
        && m_illuminationModel == 0 && !m_hasIlluminationModel
        && m_channelFlags == 127 && m_hasChannelFlags
        && m_colorBleedScale == 0.0 && !m_hasColorBleedScale
        && m_indirectDumpScale == 0.0 && !m_hasIndirectDumpScale
        && m_reflectanceScale == 0.0 && !m_hasReflectanceScale
        && m_transmittanceScale == 0.0 && !m_hasTransmittanceScale
        && !m_twoSidedMaterial && !m_hasTwoSidedMaterial
        && !m_materialsAnonymous && !m_hasMaterialsAnonymous
        && m_luminance == 0.0 && !m_hasLuminance
        && m_luminanceMode == 0 && !m_hasLuminanceMode
        && m_normalMapMethod == 0 && !m_hasNormalMapMethod
        && m_normalMapStrength == 0.0 && !m_hasNormalMapStrength
        && m_globalIlluminationMode == 0 && !m_hasGlobalIlluminationMode
        && m_finalGatherMode == 0 && !m_hasFinalGatherMode
        && !m_genProcTableEnd && !m_hasGenProcTableEnd
        && m_mapUTile == 0 && !m_hasMapUTile
        && !m_dxfMaterialGenProcTableStarted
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

bool DRW_Material::encodeDwg(DRW::Version version, dwgBufferW *buf,
                             dwgBufferW *strBuf,
                             dwgBufferW *handleBuf) const {
    if (buf == nullptr || requiresRawDxfMaterialReplay()
        || !dwgSafety::validReactorCount(reactorCount())
        || extensionDictionaryFlag() > 1)
        return false;
    if (m_rawDataValid && m_rawDataVersion != DRW::UNKNOWNV
        && version != m_rawDataVersion)
        return false;
    // Modern replay is limited to exact source profiles. Retained body bits
    // and the profile-specific detached strings are emitted only after all
    // typed selectors pass their profile predicate.
    if (version > DRW::AC1018
        && !((version == DRW::AC1024
              && canReplayAc1024AutoCad2016DefaultDwgBody())
             || (version == DRW::AC1027
                 && canReplayAc1027DefaultDwgBody())))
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

        sb->putVariableText(version, m_name);
        sb->putVariableText(version, m_description);
        if (version == DRW::AC1027) {
            // The five image-backed default maps have source=1 and carry an
            // explicit empty detached string. Refraction is scene-backed (0).
            for (unsigned i = 0u; i < 5u; ++i)
                sb->putVariableText(version, "");
        }
        if (m_rawDataValid
            && !appendRawBits(m_rawData, m_rawDataBitSize, buf))
            return false;
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), reactorCount(),
            extensionDictionaryFlag(), &reactorHandles, xDictHandle);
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

bool DRW_TableStyle::parseDxfR24NestedStyle(
        int code, const std::unique_ptr<dxfReader>& reader, bool& handled) {
    handled = false;
    const DRW::Version sourceVersion = reader->hasSourceVersion()
        ? reader->getSourceVersion()
        : static_cast<DRW::Version>(reader->getVersion());
    const auto fail = [this, &handled]() {
        m_dxfR24NestedStylesValid = false;
        m_dxfR24Section = DxfR24Section::Invalid;
        handled = true;
        return true;
    };
    const auto textIs = [&reader, code](int expectedCode,
                                        std::string_view expected) {
        return code == expectedCode
            && reader->getStringView() == expected;
    };
    const auto readColor = [&reader, code](int expectedCode, int& value,
            DRW_TableStyleCmcColor& cmc) {
        if (code != expectedCode)
            return false;
        const int dxfColor = reader->getInt32();
        cmc = DRW_TableStyleCmcColor();
        if (dxfColor == 257) {
            value = 256;
            cmc.m_method = dwgColor::BYLAYER;
        } else if (dxfColor >= 0 && dxfColor <= 256) {
            value = dxfColor;
            cmc.m_method = dxfColor == 0 ? dwgColor::BYBLOCK
                : dxfColor == 256 ? dwgColor::BYLAYER : dwgColor::ACIS;
        } else {
            return false;
        }
        return true;
    };
    const auto currentStyle = [this]() -> DRW_TableStyleCellStyle* {
        if (m_dxfR24StyleCount == 0u)
            return &m_tableCellStyle;
        if (m_cellStyles.empty())
            return nullptr;
        return &m_cellStyles.back();
    };
    const auto startStyle = [this, &handled, &fail, sourceVersion]() {
        if (m_dxfR24NestedStylesComplete || m_dxfR24StyleCount >= 4u)
            return fail();
        if (m_dxfR24SourceVersion != DRW::UNKNOWNV
            && m_dxfR24SourceVersion != sourceVersion)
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
        m_dxfR24SourceVersion = sourceVersion;
        m_dxfR24Section = DxfR24Section::Table;
        m_dxfR24FieldIndex = 0u;
        m_dxfR24BorderCount = 0u;
        m_dxfR24BorderIndex = 0u;
        handled = true;
        return true;
    };

    if (m_dxfR24Section == DxfR24Section::Invalid) {
        handled = true;
        return true;
    }
    if (m_dxfR24Section == DxfR24Section::None) {
        if (textIs(1, "TABLEFORMAT_BEGIN"))
            return startStyle();
        return true;
    }

    handled = true;
    DRW_TableStyleCellStyle* style = currentStyle();
    if (style == nullptr)
        return fail();
    if (code != 420 && code != 430) {
        m_dxfColorTarget = DxfColorTarget::None;
        m_dxfR24ColorFieldsPresent = 0u;
    }
    if (code == 420 || code == 430) {
        DRW_TableStyleCmcColor* cmc = nullptr;
        if (m_dxfColorTarget == DxfColorTarget::Background)
            cmc = &style->m_backgroundColorCmc;
        else if (m_dxfColorTarget == DxfColorTarget::Content)
            cmc = &style->m_contentFormat.m_contentColorCmc;
        else if (m_dxfColorTarget == DxfColorTarget::Border
                 && m_dxfR24BorderIndex < style->m_borders.size())
            cmc = &style->m_borders[m_dxfR24BorderIndex].m_colorCmc;
        if (cmc == nullptr)
            return fail();
        if (code == 420) {
            const int rgb = reader->getInt32();
            if (rgb < 0 || rgb > 0xFFFFFF
                || (m_dxfR24ColorFieldsPresent & 0x01u) != 0u
                || cmc->m_rgb >= 0)
                return fail();
            cmc->m_rgb = rgb;
            cmc->m_method = 0xC2u;
            m_dxfR24ColorFieldsPresent |= 0x01u;
            handled = true;
            return true;
        }
        const std::string value = reader->takeString();
        const std::size_t separator = value.find('$');
        if (value.empty()
            || (separator != std::string::npos
                && (separator == 0u || separator + 1u >= value.size()
                    || value.find('$', separator + 1u)
                        != std::string::npos))
            || (m_dxfR24ColorFieldsPresent & 0x02u) != 0u
            || cmc->m_rgb < 0 || cmc->m_dxfNamePresent
            || cmc->m_dxfBookNamePresent)
            return fail();
        const std::string bookName = separator == std::string::npos
            ? std::string{} : value.substr(0u, separator);
        const std::string name = separator == std::string::npos
            ? value : value.substr(separator + 1u);
        if (separator != std::string::npos
            && !replaceDxfRetainedStringField(reader,
                    cmc->m_dxfRetainedBookNameBytes,
                    cmc->m_bookName, bookName))
            return false;
        if (!replaceDxfRetainedStringField(reader,
                cmc->m_dxfRetainedNameBytes, cmc->m_name, name))
            return false;
        cmc->m_dxfBookNamePresent = separator != std::string::npos;
        cmc->m_dxfNamePresent = true;
        cmc->m_flags = static_cast<std::uint8_t>(0x01u
            | (separator == std::string::npos ? 0u : 0x02u));
        cmc->m_method = 0xC2u;
        m_dxfR24ColorFieldsPresent |= 0x02u;
        handled = true;
        return true;
    }
    const auto expectCode = [code](int expected) {
        return code == expected;
    };
    const auto next = [this]() { ++m_dxfR24FieldIndex; };
    const auto readBorderCount = [this, &reader, &expectCode, &fail,
                                  &handled, &style]() {
        int count = 0;
        if (!expectCode(94) || !reader || (count = reader->getInt32()) < 0
            || count > 6)
            return fail();
        try {
            style->m_borders.resize(static_cast<std::size_t>(count));
        } catch (...) {
            return fail();
        }
        m_dxfR24BorderCount = static_cast<std::size_t>(count);
        m_dxfR24BorderIndex = 0u;
        if (count != 0) {
            m_dxfR24Section = DxfR24Section::Border;
            m_dxfR24FieldIndex = 0u;
        } else {
            m_dxfR24FieldIndex = 12u;
        }
        handled = true;
        return true;
    };
    const auto readInteger = [&reader, &expectCode](int expectedCode,
                                                     int& destination) {
        if (!expectCode(expectedCode))
            return false;
        destination = reader->getInt32();
        return true;
    };
    const auto readDouble = [&reader, &expectCode](int expectedCode,
                                                    double& destination) {
        if (!expectCode(expectedCode))
            return false;
        destination = reader->getDouble();
        return std::isfinite(destination);
    };
    switch (m_dxfR24Section) {
    case DxfR24Section::Table:
        switch (m_dxfR24FieldIndex) {
        case 0:
            if (!readInteger(90, style->m_type)
                || style->m_type < 1 || style->m_type > 5)
                return fail();
            next(); return true;
        case 1: {
            int hasData = 0;
            if (!readInteger(170, hasData) || (hasData != 0 && hasData != 1))
                return fail();
            style->m_hasData = hasData != 0;
            next(); return true;
        }
        case 2: {
            int flags = 0;
            if (!readInteger(91, flags) || flags < 0)
                return fail();
            style->m_propertyOverrideFlags = static_cast<std::uint32_t>(flags);
            next(); return true;
        }
        case 3: {
            int flags = 0;
            if (!readInteger(92, flags) || flags < 0)
                return fail();
            style->m_mergeFlags = static_cast<std::uint32_t>(flags);
            next(); return true;
        }
        case 4:
            m_dxfColorTarget = DxfColorTarget::Background;
            if (!readColor(62, style->m_backgroundColor,
                           style->m_backgroundColorCmc))
                return fail();
            next(); return true;
        case 5: {
            int layout = 0;
            if (!readInteger(93, layout) || layout < 0)
                return fail();
            style->m_contentLayout = static_cast<std::uint32_t>(layout);
            next(); return true;
        }
        case 6:
            if (!textIs(300, "CONTENTFORMAT"))
                return fail();
            next(); return true;
        case 7:
            if (!textIs(1, "CONTENTFORMAT_BEGIN"))
                return fail();
            m_dxfR24Section = DxfR24Section::Content;
            m_dxfR24FieldIndex = 0u;
            return true;
        case 8: {
            int flags = 0;
            if (!readInteger(171, flags) || flags < 0 || flags > 1)
                return fail();
            style->m_marginOverrideFlags = flags;
            next(); return true;
        }
        case 9:
            if (style->m_marginOverrideFlags == 0 && expectCode(94))
                return readBorderCount();
            if (!textIs(301, "MARGIN"))
                return fail();
            next(); return true;
        case 10:
            if (!textIs(1, "CELLMARGIN_BEGIN"))
                return fail();
            m_dxfR24Section = DxfR24Section::Margin;
            m_dxfR24FieldIndex = 0u;
            return true;
        case 11:
            return readBorderCount();
        case 12:
            if (!textIs(309, "TABLEFORMAT_END"))
                return fail();
            next(); return true;
        case 13:
            if (!textIs(1, "CELLSTYLE_BEGIN"))
                return fail();
            m_dxfR24Section = DxfR24Section::Identity;
            m_dxfR24FieldIndex = 0u;
            return true;
        default:
            return fail();
        }
    case DxfR24Section::Content: {
        DRW_TableStyleContentFormat& format = style->m_contentFormat;
        switch (m_dxfR24FieldIndex) {
        case 0:
        {
            int flags = 0;
            if (!readInteger(90, flags) || flags < 0
                || (static_cast<std::uint32_t>(flags) & ~0x7FFFFu) != 0u)
                return fail();
            format.m_propertyOverrideFlags = static_cast<std::uint32_t>(flags);
            next(); return true;
        }
        case 1: {
            int flags = 0;
            if (!readInteger(91, flags) || flags < 0)
                return fail();
            format.m_propertyFlags = static_cast<std::uint32_t>(flags);
            next(); return true;
        }
        case 2:
            if (!readInteger(92, format.m_valueDataType)
                || !validTableStyleValueDataType(
                    sourceVersion, format.m_valueDataType))
                return fail();
            next(); return true;
        case 3:
            if (!readInteger(93, format.m_valueUnitType)
                || !validTableStyleValueUnitType(
                    sourceVersion, format.m_valueUnitType))
                return fail();
            next(); return true;
        case 4:
            if (!expectCode(300)) return fail();
            if (!replaceDxfRetainedStringField(
                    reader, format.m_dxfRetainedValueFormatBytes,
                    format.m_valueFormatString, reader->getUtf8String()))
                return false;
            next(); return true;
        case 5:
            if (!readDouble(40, format.m_rotation)) return fail();
            next(); return true;
        case 6:
            if (!readDouble(140, format.m_blockScale)) return fail();
            next(); return true;
        case 7:
            if (!readInteger(94, format.m_cellAlignment)
                || format.m_cellAlignment < 1 || format.m_cellAlignment > 9)
                return fail();
            next(); return true;
        case 8:
            m_dxfColorTarget = DxfColorTarget::Content;
            if (!readColor(62, format.m_contentColor,
                           format.m_contentColorCmc))
                return fail();
            next(); return true;
        case 9:
            if (!expectCode(340)) return fail();
            format.m_textStyleHandle = reader->getHandleString();
            next(); return true;
        case 10:
            if (!readDouble(144, format.m_textHeight)) return fail();
            next(); return true;
        case 11:
            if (!textIs(309, "CONTENTFORMAT_END")) return fail();
            m_dxfR24Section = DxfR24Section::Table;
            m_dxfR24FieldIndex = 8u;
            return true;
        default:
            return fail();
        }
    }
    case DxfR24Section::Margin:
        if (m_dxfR24FieldIndex < 6u) {
            double* margins[] = {&style->m_verticalMargin,
                &style->m_horizontalMargin, &style->m_bottomMargin,
                &style->m_rightMargin, &style->m_marginHorizontalSpacing,
                &style->m_marginVerticalSpacing};
            if (!readDouble(40, *margins[m_dxfR24FieldIndex]))
                return fail();
            next(); return true;
        }
        if (m_dxfR24FieldIndex != 6u
            || !textIs(309, "CELLMARGIN_END"))
            return fail();
        m_dxfR24Section = DxfR24Section::Table;
        m_dxfR24FieldIndex = 11u;
        return true;
    case DxfR24Section::Border: {
        if (m_dxfR24BorderIndex >= style->m_borders.size())
            return fail();
        DRW_TableStyleBorder& border =
            style->m_borders[m_dxfR24BorderIndex];
        switch (m_dxfR24FieldIndex) {
        case 0:
            if (!readInteger(95, border.m_edgeFlags)
                || border.m_edgeFlags < 0 || border.m_edgeFlags > 0x3F)
                return fail();
            next(); return true;
        case 1:
            if (!textIs(302, "GRIDFORMAT")) return fail();
            next(); return true;
        case 2:
            if (!textIs(1, "GRIDFORMAT_BEGIN")) return fail();
            next(); return true;
        case 3: {
            int flags = 0;
            if (!readInteger(90, flags) || flags < 0)
                return fail();
            border.m_propertyOverrideFlags = flags;
            next(); return true;
        }
        case 4:
            if (!readInteger(91, border.m_borderType)) return fail();
            next(); return true;
        case 5:
            m_dxfColorTarget = DxfColorTarget::Border;
            if (!readColor(62, border.m_color, border.m_colorCmc))
                return fail();
            next(); return true;
        case 6:
            if (!readInteger(92, border.m_lineWeight)) return fail();
            next(); return true;
        case 7:
            if (!expectCode(340)) return fail();
            border.m_lineTypeHandle = reader->getHandleString();
            next(); return true;
        case 8:
            if (!readInteger(93, border.m_visible)
                || border.m_visible < 0 || border.m_visible > 1)
                return fail();
            next(); return true;
        case 9:
            if (!readDouble(40, border.m_doubleLineSpacing)) return fail();
            next(); return true;
        case 10:
            if (!textIs(309, "GRIDFORMAT_END")) return fail();
            ++m_dxfR24BorderIndex;
            if (m_dxfR24BorderIndex == m_dxfR24BorderCount) {
                m_dxfR24Section = DxfR24Section::Table;
                m_dxfR24FieldIndex = 12u;
            }
            m_dxfR24FieldIndex = m_dxfR24BorderIndex
                    == m_dxfR24BorderCount
                ? 12u : 0u;
            return true;
        default:
            return fail();
        }
    }
    case DxfR24Section::Identity:
        switch (m_dxfR24FieldIndex) {
        case 0:
            if (!readInteger(90, style->m_id))
                return fail();
            next(); return true;
        case 1:
            if (!readInteger(91, style->m_styleClass))
                return fail();
            next(); return true;
        case 2:
            if (!expectCode(300)) return fail();
            if (!replaceDxfRetainedStringField(
                    reader, style->m_dxfRetainedNameBytes, style->m_name,
                    reader->getUtf8String()))
                return false;
            next(); return true;
        case 3:
            if (!textIs(309, "CELLSTYLE_END")) return fail();
            ++m_dxfR24StyleCount;
            m_dxfR24Section = DxfR24Section::None;
            m_dxfR24FieldIndex = 0u;
            m_dxfR24NestedStylesComplete = m_dxfR24StyleCount == 4u;
            return true;
        default:
            return fail();
        }
    case DxfR24Section::None:
    case DxfR24Section::Invalid:
        return fail();
    }
    return fail();
}
