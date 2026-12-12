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
using drw_detail::countFitsObjectBody;
using drw_detail::currentObjectDwgBit;
using drw_detail::makeRefW;
using drw_detail::minimumObjectRecordBudget;
using drw_detail::objectBodyFitsSize;
using drw_detail::putCommonObjectHandlePrefix;
using drw_detail::rawEnumValue;
using drw_detail::read3BitDoubleWithinBody;
using drw_detail::readBitDoubleWithinBody;
using drw_detail::readBitLongWithinBody;
using drw_detail::readBitShortWithinBody;
using drw_detail::readBitWithinBody;
using drw_detail::readDxfIntInRange;
using drw_detail::readHandleWithinBody;
using drw_detail::readRawLong64WithinBody;
using drw_detail::readVariableTextWithinBounds;
using drw_detail::resolveR2007StreamBounds;
using drw_detail::seekObjectHandleStream;

bool DRW_PointCloudDef::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // AcDbPointCloudDef / ...DefEx DXF.  Reactors carry only the class version.
    // Code map per dwgTs parseObjectsPointCloudDxf.ts (code 160 is a reader-
    // "skipped" range, left to the raw-net).
    switch (code) {
    case 90:  m_classVersion = reader->getInt32(); break;
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedSourceFilenameBytes, m_sourceFilename,
                reader->getUtf8String()))
            return false;
        break;
    case 280: m_isLoaded = (reader->getInt32() != 0); break;
    case 160: {
        const std::int64_t pointCount = reader->getInt64();
        if (pointCount < 0)
            return false;
        m_pointCount = static_cast<std::uint64_t>(pointCount);
        break;
    }
    case 10:  m_extentsMin.x = reader->getDouble(); break;
    case 20:  m_extentsMin.y = reader->getDouble(); break;
    case 30:  m_extentsMin.z = reader->getDouble(); break;
    case 11:  m_extentsMax.x = reader->getDouble(); break;
    case 21:  m_extentsMax.y = reader->getDouble(); break;
    case 31:  m_extentsMax.z = reader->getDouble(); break;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

void DRW_PointCloudDef::reset() {
    m_dxfRetainedSourceFilenameBytes = 0u;
    DRW_TableEntry::reset();
    tType = DRW::POINTCLOUDDEF;
    m_classVersion = 0;
    m_sourceFilename.clear();
    m_isLoaded = false;
    m_pointCount = 0;
    m_extentsMin = {};
    m_extentsMax = {};
}

bool DRW_PointCloudDef::parseDwg(DRW::Version version, dwgBuffer *buf,
                                 std::uint32_t bs){
    const Kind kind = m_kind;
    const int kindValue = static_cast<int>(kind);
    const auto fail = [this, kind, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        m_kind = kind;
        return false;
    };
    reset();
    m_kind = kind;
    if (buf == nullptr
        || kindValue < static_cast<int>(Definition)
        || kindValue > static_cast<int>(ReactorEx))
        return fail();

    try {

    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, stringBuf, bs))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, stringBuffer, objSize, bodyEnd, stringEnd))
        return fail();
    std::int32_t classVersion = 0;
    if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, classVersion)
        || classVersion < 0 || classVersion > kMaxClassVersion)
        return fail();

    UTF8STRING sourceFilename;
    bool isLoaded = false;
    std::uint64_t pointCount = 0;
    DRW_Coord extentsMin;
    DRW_Coord extentsMax;
    if (m_kind == Definition || m_kind == DefinitionEx) {
        if (!readVariableTextWithinBounds(bodyBuf, stringBuf, version,
                                          bodyEnd, stringEnd, sourceFilename))
            return fail();
        if (!readBitWithinBody(bodyBuf, version, bodyEnd, isLoaded)
            || !readRawLong64WithinBody(bodyBuf, version, bodyEnd, pointCount)
            || pointCount > kMaxPointCount
            || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                         extentsMin)
            || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                         extentsMax)
            || !std::isfinite(extentsMin.x)
            || !std::isfinite(extentsMin.y)
            || !std::isfinite(extentsMin.z)
            || !std::isfinite(extentsMax.x)
            || !std::isfinite(extentsMax.y)
            || !std::isfinite(extentsMax.z))
            return fail();
    }
    if (!bodyBuf->isGood() || !stringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(stringBuf), stringEnd))
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();
    if (!buf->isGood() || !stringBuf->isGood() || !handleBuf->isGood())
        return fail();
    m_classVersion = static_cast<std::uint32_t>(classVersion);
    if (m_kind == Definition || m_kind == DefinitionEx) {
        m_sourceFilename = std::move(sourceFilename);
        m_isLoaded = isLoaded;
        m_pointCount = pointCount;
        m_extentsMin = extentsMin;
        m_extentsMax = extentsMax;
    }
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_PointCloudDef::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                  dwgBufferW *strBuf,
                                  dwgBufferW *handleBuf) const {
    auto kind = rawEnumValue(m_kind);
    const auto finiteCoord = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (buf == nullptr || version < DRW::AC1015
        || kind < static_cast<decltype(kind)>(Definition)
        || kind > static_cast<decltype(kind)>(ReactorEx)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;

    const bool hasDefinitionFields = m_kind == Definition
        || m_kind == DefinitionEx;
    if (m_classVersion < 0 || m_classVersion > kMaxClassVersion
        || (hasDefinitionFields && m_pointCount > kMaxPointCount)
        || (hasDefinitionFields
            && (!finiteCoord(m_extentsMin) || !finiteCoord(m_extentsMax))))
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
    try {
        dwgBufferW stagedBody = *callerBody;
        dwgBufferW stagedStrings;
        dwgBufferW stagedHandles;
        if (separateStrings)
            stagedStrings = *callerStringDest;
        if (separateHandles)
            stagedHandles = *callerHandleDest;

        buf = &stagedBody;
        strBuf = separateStrings ? &stagedStrings
            : callerStringDest == callerBody ? buf : &stagedBody;
        handleBuf = separateHandles ? &stagedHandles
            : callerHandleDest == callerStringDest && separateStrings
                ? &stagedStrings : buf;
        dwgBufferW *stringBuf = version > DRW::AC1018 && strBuf != nullptr
                                    ? strBuf : buf;
        dwgBufferW *handles = version > DRW::AC1014 && handleBuf != nullptr
                                  ? handleBuf : buf;
        buf->putBitLong(m_classVersion);
        if (m_kind == Definition || m_kind == DefinitionEx) {
            stringBuf->putVariableText(version, m_sourceFilename);
            buf->putBit(m_isLoaded ? 1 : 0);
            buf->putRawLong64(m_pointCount);
            buf->put3BitDouble(m_extentsMin);
            buf->put3BitDouble(m_extentsMax);
        }
        const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
            ? extensionDictionaryFlag() : 0;
        putCommonObjectHandlePrefix(
            handles, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            effectiveXDictFlag, &reactorHandles, xDictHandle);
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

bool DRW_NavisworksModelDef::parseCode(int code,
                                       const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 70:
        m_flags = reader->getInt32();
        return m_flags >= 0 && m_flags <= kMaxFlags;
    case 1:
    {
        std::string value = reader->getUtf8String();
        if (value.size() > kMaxPathLength)
            return false;
        return replaceDxfRetainedStringField(
            reader, m_dxfRetainedPathBytes, m_path, std::move(value));
    }
    case 290:
        if (m_seen290++ == 0)
            m_status = reader->getInt32() != 0;
        else
            m_hostDrawingVisibility = reader->getInt32() != 0;
        return true;
    case 291:
        m_hostDrawingVisibility = reader->getInt32() != 0;
        return true;
    case 10:
        m_minExtent.x = reader->getDouble();
        return true;
    case 20:
        m_minExtent.y = reader->getDouble();
        return true;
    case 30:
        m_minExtent.z = reader->getDouble();
        return true;
    case 11:
        m_maxExtent.x = reader->getDouble();
        return true;
    case 21:
        m_maxExtent.y = reader->getDouble();
        return true;
    case 31:
        m_maxExtent.z = reader->getDouble();
        return true;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

void DRW_NavisworksModelDef::reset() {
    m_dxfRetainedPathBytes = 0u;
    DRW_TableEntry::reset();
    tType = DRW::NAVISWORKSMODELDEF;
    m_flags = 0;
    m_path.clear();
    m_status = false;
    m_minExtent = {};
    m_maxExtent = {};
    m_hostDrawingVisibility = false;
    m_seen290 = 0;
}

bool DRW_NavisworksModelDef::parseDwg(DRW::Version version, dwgBuffer *buf,
                                      std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    reset();
    if (buf == nullptr)
        return fail();

    try {
    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, stringBuf, bs))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, stringBuffer, objSize, bodyEnd, stringEnd))
        return fail();
    std::int32_t parsedFlags = 0;
    UTF8STRING parsedPath;
    bool parsedStatus = false;
    DRW_Coord parsedMinExtent;
    DRW_Coord parsedMaxExtent;
    bool parsedHostDrawingVisibility = false;
    if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, parsedFlags)
        || parsedFlags < 0 || parsedFlags > kMaxFlags
        || !readVariableTextWithinBounds(bodyBuf, stringBuf, version,
                                         bodyEnd, stringEnd, parsedPath)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, parsedStatus)
        || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                     parsedMinExtent)
        || !read3BitDoubleWithinBody(bodyBuf, version, bodyEnd,
                                     parsedMaxExtent)
        || !readBitWithinBody(bodyBuf, version, bodyEnd,
                              parsedHostDrawingVisibility)
        || parsedPath.size() > kMaxPathLength
        || !std::isfinite(parsedMinExtent.x)
        || !std::isfinite(parsedMinExtent.y)
        || !std::isfinite(parsedMinExtent.z)
        || !std::isfinite(parsedMaxExtent.x)
        || !std::isfinite(parsedMaxExtent.y)
        || !std::isfinite(parsedMaxExtent.z))
        return fail();
    if (!bodyBuf->isGood() || !stringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(stringBuf), stringEnd))
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();
    if (!bodyBuf->isGood() || !stringBuf->isGood() || !handleBuf->isGood())
        return fail();
    m_flags = parsedFlags;
    m_path = std::move(parsedPath);
    m_status = parsedStatus;
    m_minExtent = parsedMinExtent;
    m_maxExtent = parsedMaxExtent;
    m_hostDrawingVisibility = parsedHostDrawingVisibility;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_NavisworksModelDef::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                       dwgBufferW *strBuf,
                                       dwgBufferW *handleBuf) const {
    const auto finiteCoord = [](const DRW_Coord& point) {
        return std::isfinite(point.x) && std::isfinite(point.y)
            && std::isfinite(point.z);
    };
    if (buf == nullptr || version < DRW::AC1015
        || m_flags < 0 || m_flags > kMaxFlags
        || m_path.size() > kMaxPathLength
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1
        || !finiteCoord(m_minExtent) || !finiteCoord(m_maxExtent))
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
        dwgBufferW *stringBuf = version > DRW::AC1018 && strBuf != nullptr
                                    ? strBuf : buf;
        dwgBufferW *handles = version > DRW::AC1014 && handleBuf != nullptr
                                  ? handleBuf : buf;
        buf->putBitShort(static_cast<std::int16_t>(m_flags));
        stringBuf->putVariableText(version, m_path);
        buf->putBit(m_status ? 1 : 0);
        buf->put3BitDouble(m_minExtent);
        buf->put3BitDouble(m_maxExtent);
        buf->putBit(m_hostDrawingVisibility ? 1 : 0);
        const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
            ? extensionDictionaryFlag() : 0;
        putCommonObjectHandlePrefix(
            handles, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            effectiveXDictFlag, &reactorHandles, xDictHandle);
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

bool DRW_PointCloudColorMap::parseCode(
    int code, const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 90:
        if (m_dxfActiveRamp >= 0) {
            auto& ramps = m_dxfClassification ? m_classificationColorRamps
                                               : m_colorRamps;
            if (static_cast<std::size_t>(m_dxfActiveRamp) >= ramps.size())
                return false;
            ramps[static_cast<std::size_t>(m_dxfActiveRamp)].m_classVersion =
                reader->getInt32();
            return ramps[static_cast<std::size_t>(m_dxfActiveRamp)].m_classVersion
                >= 0
                && ramps[static_cast<std::size_t>(m_dxfActiveRamp)].m_classVersion
                    <= kMaxClassVersion;
        }
        m_classVersion = reader->getInt32();
        return m_classVersion >= 0 && m_classVersion <= kMaxClassVersion;
    case 1:
        if (m_dxfActiveRamp >= 0) {
            auto& ramps = m_dxfClassification ? m_classificationColorRamps
                                               : m_colorRamps;
            auto& retainedBytes = m_dxfClassification
                ? m_dxfRetainedClassificationRampBytes
                : m_dxfRetainedColorRampBytes;
            const std::size_t rampIndex =
                static_cast<std::size_t>(m_dxfActiveRamp);
            if (rampIndex >= ramps.size()
                || rampIndex >= retainedBytes.size())
                return false;
            auto& ramp = ramps[rampIndex];
            if (ramp.m_colorSchemes.size() >= kMaxColorsPerRamp)
                return false;
            UTF8STRING scheme = reader->getUtf8String();
            if (scheme.size() > kMaxColorSchemeLength)
                return false;
            return appendDxfRetainedStringField(
                reader, retainedBytes[rampIndex], ramp.m_colorSchemes,
                std::move(scheme));
        }
        if (m_dxfDefaultSchemeCount >= 3u)
            return true;
        {
            const std::size_t schemeIndex = m_dxfDefaultSchemeCount;
            UTF8STRING scheme = reader->getUtf8String();
            if (scheme.size() > kMaxColorSchemeLength)
                return false;
            UTF8STRING *destination = nullptr;
            if (schemeIndex == 0u)
                destination = &m_defaultIntensityColorScheme;
            else if (schemeIndex == 1u)
                destination = &m_defaultElevationColorScheme;
            else
                destination = &m_defaultClassificationColorScheme;
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedDefaultSchemeBytes[schemeIndex],
                    *destination, std::move(scheme)))
                return false;
        }
        ++m_dxfDefaultSchemeCount;
        return true;
    case 91: {
        const std::int32_t count = reader->getInt32();
        if (count < 0 || static_cast<std::uint32_t>(count) > kMaxColorsPerRamp)
            return false;
        m_dxfActiveRamp = -1;
        auto& ramps = m_dxfClassification ? m_classificationColorRamps
                                           : m_colorRamps;
        auto& retainedBytes = m_dxfClassification
            ? m_dxfRetainedClassificationRampBytes
            : m_dxfRetainedColorRampBytes;
        if (ramps.size() >= kMaxRamps)
            return false;
        const int nextCount = static_cast<int>(ramps.size() + 1u);
        if (!DRW::reserve(ramps, nextCount)
            || !DRW::reserve(retainedBytes, nextCount))
            return false;
        ramps.push_back({});
        retainedBytes.push_back(0u);
        auto& ramp = ramps.back();
        ramp.m_rampCount = static_cast<std::uint32_t>(count);
        m_dxfActiveRamp = static_cast<std::int32_t>(ramps.size() - 1);
        if (m_dxfClassification)
            m_classificationColorRampCount = static_cast<std::uint32_t>(ramps.size());
        else
            m_colorRampCount = static_cast<std::uint32_t>(ramps.size());
        return true;
    }
    case 70:
        m_dxfActiveRamp = -1;
        if (reader->getInt32() == 1)
            m_dxfClassification = true;
        return true;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

void DRW_PointCloudColorMap::reset() {
    DRW_TableEntry::reset();
    tType = DRW::POINTCLOUDCOLORMAP;
    m_classVersion = 0;
    m_defaultIntensityColorScheme.clear();
    m_defaultElevationColorScheme.clear();
    m_defaultClassificationColorScheme.clear();
    m_colorRampCount = 0;
    m_colorRamps.clear();
    m_classificationColorRampCount = 0;
    m_classificationColorRamps.clear();
    m_dxfClassification = false;
    m_dxfActiveRamp = -1;
    m_dxfDefaultSchemeCount = 0;
    m_dxfRetainedDefaultSchemeBytes.fill(0u);
    m_dxfRetainedColorRampBytes.clear();
    m_dxfRetainedClassificationRampBytes.clear();
}

bool DRW_PointCloudColorMap::parseDwg(DRW::Version version, dwgBuffer *buf,
                                      std::uint32_t bs) {
    const auto fail = [this, buf]() {
        if (buf != nullptr)
            buf->invalidate();
        reset();
        return false;
    };
    reset();
    if (buf == nullptr)
        return fail();
    try {
    dwgBuffer stringBuffer = *buf;
    dwgBuffer *stringBuf = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, stringBuf, bs))
        return fail();

    dwgBuffer bodyBuffer = *buf;
    dwgBuffer bodyStringBuffer = *stringBuf;
    dwgBuffer *bodyBuf = version > DRW::AC1018 ? &bodyBuffer : buf;
    dwgBuffer *bodyStringBuf = version > DRW::AC1018
        ? &bodyStringBuffer : buf;
    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, bodyStringBuffer, objSize, bodyEnd, stringEnd))
        return fail();
    std::int32_t classVersion = 0;
    if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, classVersion)
        || classVersion < 0 || classVersion > kMaxClassVersion)
        return fail();

    UTF8STRING defaultIntensityColorScheme;
    UTF8STRING defaultElevationColorScheme;
    UTF8STRING defaultClassificationColorScheme;
    const auto readScheme = [&](UTF8STRING& scheme) {
        return readVariableTextWithinBounds(bodyBuf, bodyStringBuf, version,
                                            bodyEnd, stringEnd, scheme)
            && scheme.size() <= kMaxColorSchemeLength;
    };
    if (!readScheme(defaultIntensityColorScheme)
        || !readScheme(defaultElevationColorScheme)
        || !readScheme(defaultClassificationColorScheme))
        return fail();

    std::uint64_t recordBudget = minimumObjectRecordBudget(bodyBuf, bodyEnd);
    const auto spend = [&recordBudget](std::uint64_t records) {
        if (records > recordBudget)
            return false;
        recordBudget -= records;
        return true;
    };
    auto readRamps = [&](std::vector<DRW_PointCloudColorMapRamp>& ramps,
                         std::uint32_t& count) {
        std::int32_t rampCount = 0;
        if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, rampCount)
            || rampCount < 0
            || static_cast<std::uint32_t>(rampCount) > kMaxRamps
            || static_cast<std::uint64_t>(rampCount) > recordBudget)
            return false;
        std::vector<DRW_PointCloudColorMapRamp> parsedRamps;
        if (!DRW::reserve(parsedRamps, rampCount))
            return false;
        for (std::int32_t i = 0; i < rampCount; ++i) {
            DRW_PointCloudColorMapRamp ramp;
            if (!readBitShortWithinBody(bodyBuf, version, bodyEnd,
                                        ramp.m_classVersion)
                || ramp.m_classVersion < 0
                || ramp.m_classVersion > kMaxClassVersion)
                return false;
            std::int32_t colorCount = 0;
            if (!readBitLongWithinBody(bodyBuf, version, bodyEnd, colorCount)
                || colorCount < 0
                || static_cast<std::uint32_t>(colorCount) > kMaxColorsPerRamp
                || !spend(1)
                || static_cast<std::uint64_t>(colorCount) > recordBudget)
                return false;
            ramp.m_rampCount = static_cast<std::uint32_t>(colorCount);
            if (!DRW::reserve(ramp.m_colorSchemes, colorCount))
                return false;
            for (std::int32_t j = 0; j < colorCount; ++j) {
                UTF8STRING scheme;
                if (!readScheme(scheme) || !spend(1))
                    return false;
                ramp.m_colorSchemes.push_back(std::move(scheme));
            }
            parsedRamps.push_back(std::move(ramp));
        }
        count = static_cast<std::uint32_t>(parsedRamps.size());
        ramps = std::move(parsedRamps);
        return true;
    };
    std::vector<DRW_PointCloudColorMapRamp> colorRamps;
    std::vector<DRW_PointCloudColorMapRamp> classificationColorRamps;
    std::uint32_t colorRampCount = 0;
    std::uint32_t classificationColorRampCount = 0;
    if (!readRamps(colorRamps, colorRampCount)
        || !readRamps(classificationColorRamps, classificationColorRampCount))
        return fail();

    if (!bodyBuf->isGood() || !bodyStringBuf->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(bodyBuf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(bodyStringBuf), stringEnd))
        return fail();

    dwgBuffer handleBuffer = *buf;
    dwgBuffer *handleBuf = version > DRW::AC1018 ? &handleBuffer : buf;
    seekObjectHandleStream(version, handleBuf, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, handleBuf, &parsedParentHandle, &parsedReactors, &parsedXDictHandle))
        return fail();
    if (!buf->isGood() || !stringBuf->isGood() || !handleBuf->isGood())
        return fail();
    m_classVersion = classVersion;
    m_defaultIntensityColorScheme = std::move(defaultIntensityColorScheme);
    m_defaultElevationColorScheme = std::move(defaultElevationColorScheme);
    m_defaultClassificationColorScheme = std::move(defaultClassificationColorScheme);
    m_colorRampCount = colorRampCount;
    m_colorRamps = std::move(colorRamps);
    m_classificationColorRampCount = classificationColorRampCount;
    m_classificationColorRamps = std::move(classificationColorRamps);
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return true;
    } catch (...) {
        return fail();
    }
}

bool DRW_PointCloudColorMap::encodeDwg(DRW::Version version, dwgBufferW *buf,
                                       dwgBufferW *strBuf,
                                       dwgBufferW *handleBuf) const {
    if (buf == nullptr || version < DRW::AC1015
        || m_classVersion < 0 || m_classVersion > kMaxClassVersion
        || m_colorRamps.size() > kMaxRamps
        || m_classificationColorRamps.size() > kMaxRamps
        || m_colorRampCount != m_colorRamps.size()
        || m_classificationColorRampCount != m_classificationColorRamps.size()
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || extensionDictionaryFlag() > 1)
        return false;
    const auto validScheme = [](const UTF8STRING& scheme) {
        return scheme.size() <= kMaxColorSchemeLength;
    };
    if (!validScheme(m_defaultIntensityColorScheme)
        || !validScheme(m_defaultElevationColorScheme)
        || !validScheme(m_defaultClassificationColorScheme))
        return false;
    const auto validRamp = [&validScheme](const DRW_PointCloudColorMapRamp& ramp) {
        if (ramp.m_classVersion < 0
            || ramp.m_classVersion > kMaxClassVersion
            || ramp.m_rampCount != ramp.m_colorSchemes.size()
            || ramp.m_rampCount > kMaxColorsPerRamp)
            return false;
        return std::all_of(ramp.m_colorSchemes.begin(), ramp.m_colorSchemes.end(),
                           validScheme);
    };
    const auto validRamps = [&validRamp](
                                const std::vector<DRW_PointCloudColorMapRamp>& ramps) {
        return std::all_of(ramps.begin(), ramps.end(), validRamp);
    };
    if (!validRamps(m_colorRamps)
        || !validRamps(m_classificationColorRamps))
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
        dwgBufferW *stringBuf = version > DRW::AC1018 && strBuf != nullptr
                                    ? strBuf : buf;
        dwgBufferW *handles = version > DRW::AC1014 && handleBuf != nullptr
                                  ? handleBuf : buf;
        buf->putBitShort(static_cast<std::uint16_t>(m_classVersion));
        stringBuf->putVariableText(version, m_defaultIntensityColorScheme);
        stringBuf->putVariableText(version, m_defaultElevationColorScheme);
        stringBuf->putVariableText(version, m_defaultClassificationColorScheme);
        const auto writeRamps = [&](const std::vector<DRW_PointCloudColorMapRamp>& ramps) {
            buf->putBitLong(static_cast<std::int32_t>(ramps.size()));
            for (const auto& ramp : ramps) {
                buf->putBitShort(static_cast<std::uint16_t>(ramp.m_classVersion));
                buf->putBitLong(static_cast<std::int32_t>(ramp.m_rampCount));
                for (const UTF8STRING& scheme : ramp.m_colorSchemes) {
                    stringBuf->putVariableText(version, scheme);
                }
            }
            return true;
        };
        if (!writeRamps(m_colorRamps)
            || !writeRamps(m_classificationColorRamps))
            return false;
        const std::uint8_t effectiveXDictFlag = version > DRW::AC1015
            ? extensionDictionaryFlag() : 0;
        putCommonObjectHandlePrefix(
            handles, static_cast<std::uint32_t>(parentHandle),
            static_cast<std::int32_t>(reactorHandles.size()),
            effectiveXDictFlag, &reactorHandles, xDictHandle);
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

bool DRW_Material::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // AcDbMaterial: name/description, color/physical controls, and all
    // documented base plus Normal Map fields are typed. Later procedural and
    // physical fields still reuse codes and remain raw unless unambiguous.
    if (m_dxfPreStrengthNormalMapMethod && code != 465)
        return false;
    if (m_hasDiffuseMapTransform
        && m_dxfDiffuseMapTransformCount < m_diffuseMapTransform.size()
        && code != 43)
        return false;
    if (m_hasSpecularMapTransform
        && m_dxfSpecularMapTransformCount < m_specularMapTransform.size()
        && code != 47)
        return false;
    if (m_hasReflectionMapTransform
        && m_dxfReflectionMapTransformCount
            < m_reflectionMapTransform.size()
        && code != 49)
        return false;
    if (m_hasOpacityMapTransform
        && m_dxfOpacityMapTransformCount < m_opacityMapTransform.size()
        && code != 142)
        return false;
    if (m_hasBumpMapTransform
        && m_dxfBumpMapTransformCount < m_bumpMapTransform.size()
        && code != 144)
        return false;
    if (m_hasRefractionMapTransform
        && m_dxfRefractionMapTransformCount
            < m_refractionMapTransform.size()
        && code != 147)
        return false;
    if (m_hasNormalMapTransform
        && m_dxfNormalMapTransformCount < m_normalMapTransform.size()
        && code != 43)
        return false;
    // Only a unique preceding diffuse tuple can distinguish an inferred
    // normal-map tuple. Preserve existing explicit-marker profiles.
    if (!m_dxfPastPreNormalMapFields) {
        if ((code == 3 && m_hasDiffuseMapFileName)
            || (code == 72 && m_hasDiffuseMapSource)
            || (code == 73 && m_hasDiffuseMapProjection)
            || (code == 74 && m_hasDiffuseMapTiling)
            || (code == 75 && m_hasDiffuseMapAutoTransform))
            m_dxfRepeatedDiffuseMapField = true;
    } else if (m_dxfInferredNormalMapBoundary) {
        if ((code == 3 && m_hasNormalMapFileName)
            || (code == 72 && m_hasNormalMapSource)
            || (code == 73 && m_hasNormalMapProjection)
            || (code == 74 && m_hasNormalMapTiling)
            || (code == 75 && m_hasNormalMapAutoTransform))
            return false;
    }
    const auto completeMap = [](
            bool hasBlend, bool hasSource, std::uint8_t source,
            bool hasFileName, bool hasProjection, bool hasTiling,
            bool hasAutoTransform, bool hasTransform,
            std::size_t transformCount) {
        return hasBlend && hasSource && source <= 1u
            && hasFileName == (source == 1u) && hasProjection && hasTiling
            && hasAutoTransform && hasTransform && transformCount == 16u;
    };
    const bool completeNonproceduralBaseMaps =
        m_hasAmbientColorMethod && m_hasAmbientColorFactor
        && m_ambientColorMethod <= 1u
        && m_hasAmbientColorValue == (m_ambientColorMethod == 1u)
        && m_hasDiffuseColorMethod && m_hasDiffuseColorFactor
        && m_diffuseColorMethod <= 1u
        && m_hasDiffuseColorValue == (m_diffuseColorMethod == 1u)
        && m_hasSpecularColorMethod && m_hasSpecularColorFactor
        && m_specularColorMethod <= 1u
        && m_hasSpecularColorValue == (m_specularColorMethod == 1u)
        && m_hasSpecularGlossFactor
        && completeMap(m_hasDiffuseMapBlendFactor,
            m_hasDiffuseMapSource, m_diffuseMapSource,
            m_hasDiffuseMapFileName, m_hasDiffuseMapProjection,
            m_hasDiffuseMapTiling, m_hasDiffuseMapAutoTransform,
            m_hasDiffuseMapTransform, m_dxfDiffuseMapTransformCount)
        && completeMap(m_hasSpecularMapBlendFactor,
            m_hasSpecularMapSource, m_specularMapSource,
            m_hasSpecularMapFileName, m_hasSpecularMapProjection,
            m_hasSpecularMapTiling, m_hasSpecularMapAutoTransform,
            m_hasSpecularMapTransform, m_dxfSpecularMapTransformCount)
        && completeMap(m_hasReflectionMapBlendFactor,
            m_hasReflectionMapSource, m_reflectionMapSource,
            m_hasReflectionMapFileName, m_hasReflectionMapProjection,
            m_hasReflectionMapTiling, m_hasReflectionMapAutoTransform,
            m_hasReflectionMapTransform, m_dxfReflectionMapTransformCount)
        && m_hasOpacityPercent
        && completeMap(m_hasOpacityMapBlendFactor,
            m_hasOpacityMapSource, m_opacityMapSource,
            m_hasOpacityMapFileName, m_hasOpacityMapProjection,
            m_hasOpacityMapTiling, m_hasOpacityMapAutoTransform,
            m_hasOpacityMapTransform, m_dxfOpacityMapTransformCount)
        && completeMap(m_hasBumpMapBlendFactor,
            m_hasBumpMapSource, m_bumpMapSource,
            m_hasBumpMapFileName, m_hasBumpMapProjection,
            m_hasBumpMapTiling, m_hasBumpMapAutoTransform,
            m_hasBumpMapTransform, m_dxfBumpMapTransformCount)
        && m_hasRefractionIndex
        && completeMap(m_hasRefractionMapBlendFactor,
            m_hasRefractionMapSource, m_refractionMapSource,
            m_hasRefractionMapFileName, m_hasRefractionMapProjection,
            m_hasRefractionMapTiling, m_hasRefractionMapAutoTransform,
            m_hasRefractionMapTransform, m_dxfRefractionMapTransformCount);
    switch (code) {
    case 1:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedNameBytes, m_name,
                reader->getUtf8String()))
            return false;
        break;
    case 2:
        if (!replaceDxfRetainedStringField(
                reader, m_dxfRetainedDescriptionBytes, m_description,
                reader->getUtf8String()))
            return false;
        break;
    case 3:
        if (!m_dxfPastPreNormalMapFields) {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedDiffuseMapFileNameBytes,
                    m_diffuseMapFileName, reader->getUtf8String()))
                return false;
            m_hasDiffuseMapFileName = true;
        } else {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedNormalMapFileNameBytes,
                    m_normalMapFileName, reader->getUtf8String()))
                return false;
            m_hasNormalMapFileName = true;
        }
        break;
    case 4:
        if (!m_dxfPastPreNormalMapFields) {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedSpecularMapFileNameBytes,
                    m_specularMapFileName, reader->getUtf8String()))
                return false;
            m_hasSpecularMapFileName = true;
        }
        break;
    case 6:
        if (!m_dxfPastPreNormalMapFields) {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedReflectionMapFileNameBytes,
                    m_reflectionMapFileName, reader->getUtf8String()))
                return false;
            m_hasReflectionMapFileName = true;
        }
        break;
    case 7:
        if (!m_dxfPastPreNormalMapFields) {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedOpacityMapFileNameBytes,
                    m_opacityMapFileName, reader->getUtf8String()))
                return false;
            m_hasOpacityMapFileName = true;
        }
        break;
    case 8:
        if (!m_dxfPastPreNormalMapFields) {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedBumpMapFileNameBytes,
                    m_bumpMapFileName, reader->getUtf8String()))
                return false;
            m_hasBumpMapFileName = true;
        }
        break;
    case 9:
        if (!m_dxfPastPreNormalMapFields) {
            if (!replaceDxfRetainedStringField(
                    reader, m_dxfRetainedRefractionMapFileNameBytes,
                    m_refractionMapFileName, reader->getSemanticUtf8String()))
                return false;
            m_hasRefractionMapFileName = true;
        }
        break;
    case 70:
    case 71: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0, 1, value))
            return false;
        if (code == 70) {
            m_ambientColorMethod = static_cast<std::uint8_t>(value);
            m_hasAmbientColorMethod = true;
        } else {
            m_diffuseColorMethod = static_cast<std::uint8_t>(value);
            m_hasDiffuseColorMethod = true;
        }
        break;
    }
    case 40:
    case 41: {
        const double value = reader->getDouble();
        if (!std::isfinite(value) || value < 0.0 || value > 1.0)
            return false;
        if (code == 40) {
            m_ambientColorFactor = value;
            m_hasAmbientColorFactor = true;
        } else {
            m_diffuseColorFactor = value;
            m_hasDiffuseColorFactor = true;
        }
        break;
    }
    case 90:
        if (m_dxfPastPreNormalMapFields)
            break;
        m_ambientColorValue = reader->getUInt32();
        m_hasAmbientColorValue = true;
        break;
    case 91:
        m_diffuseColorValue = reader->getUInt32();
        m_hasDiffuseColorValue = true;
        break;
    case 44: {
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        m_specularGlossFactor = value;
        m_hasSpecularGlossFactor = true;
        break;
    }
    case 76: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0, 1, value))
            return false;
        m_specularColorMethod = static_cast<std::uint8_t>(value);
        m_hasSpecularColorMethod = true;
        break;
    }
    case 45: {
        const double value = reader->getDouble();
        if (!std::isfinite(value) || value < 0.0 || value > 1.0)
            return false;
        m_specularColorFactor = value;
        m_hasSpecularColorFactor = true;
        break;
    }
    case 92:
        m_specularColorValue = reader->getUInt32();
        m_hasSpecularColorValue = true;
        break;
    case 46: {
        if (m_dxfPastPreNormalMapFields)
            break;
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        m_specularMapBlendFactor = value;
        m_hasSpecularMapBlendFactor = true;
        break;
    }
    case 460:
    case 461:
    case 462:
    case 463: {
        if (m_dxfMaterialGenProcTableStarted)
            break;
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        if (code == 460) {
            m_colorBleedScale = value;
            m_hasColorBleedScale = true;
        } else if (code == 461) {
            m_indirectDumpScale = value;
            m_hasIndirectDumpScale = true;
        } else if (code == 462) {
            m_reflectanceScale = value;
            m_hasReflectanceScale = true;
        } else {
            m_transmittanceScale = value;
            m_hasTransmittanceScale = true;
        }
        break;
    }
    case 290: {
        if (m_dxfMaterialGenProcTableStarted)
            break;
        int value = 0;
        if (!readDxfIntInRange(reader, 0, 1, value))
            return false;
        m_twoSidedMaterial = value != 0;
        m_hasTwoSidedMaterial = true;
        break;
    }
    case 293: {
        int value = 0;
        if (!readDxfIntInRange(reader, 0, 1, value))
            return false;
        m_materialsAnonymous = value != 0;
        m_hasMaterialsAnonymous = true;
        break;
    }
    case 47: {
        if (m_dxfPastPreNormalMapFields)
            break;
        if (m_dxfSpecularMapTransformCount
            >= m_specularMapTransform.size())
            return false;
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        m_specularMapTransform[m_dxfSpecularMapTransformCount++] = value;
        m_hasSpecularMapTransform = true;
        break;
    }
    case 77:
    case 78:
    case 79:
    case 170: {
        if (m_dxfPastPreNormalMapFields)
            break;
        int value = 0;
        const int minimum = code == 77 ? 0 : code == 170 ? 0 : 1;
        const int maximum = code == 77 ? 1 : code == 78 ? 4
            : code == 79 ? 3 : 7;
        if (!readDxfIntInRange(reader, minimum, maximum, value))
            return false;
        if (code == 77) {
            m_specularMapSource = static_cast<std::uint8_t>(value);
            m_hasSpecularMapSource = true;
        } else if (code == 78) {
            m_specularMapProjection = static_cast<std::uint8_t>(value);
            m_hasSpecularMapProjection = true;
        } else if (code == 79) {
            m_specularMapTiling = static_cast<std::uint8_t>(value);
            m_hasSpecularMapTiling = true;
        } else {
            // Group 170 is a bitset whose documented flags are 1, 2, and 4.
            if ((value & ~7) != 0)
                return false;
            m_specularMapAutoTransform = static_cast<std::uint8_t>(value);
            m_hasSpecularMapAutoTransform = true;
        }
        break;
    }
    case 48: {
        if (m_dxfPastPreNormalMapFields)
            break;
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        m_reflectionMapBlendFactor = value;
        m_hasReflectionMapBlendFactor = true;
        break;
    }
    case 49: {
        if (m_dxfPastPreNormalMapFields)
            break;
        if (m_dxfReflectionMapTransformCount
            >= m_reflectionMapTransform.size())
            return false;
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        m_reflectionMapTransform[m_dxfReflectionMapTransformCount++] = value;
        m_hasReflectionMapTransform = true;
        break;
    }
    case 171:
    case 172:
    case 173:
    case 174: {
        if (m_dxfPastPreNormalMapFields)
            break;
        int value = 0;
        const int minimum = code == 171 ? 0 : code == 174 ? 0 : 1;
        const int maximum = code == 171 ? 1 : code == 172 ? 4
            : code == 173 ? 3 : 7;
        if (!readDxfIntInRange(reader, minimum, maximum, value))
            return false;
        if (code == 171) {
            m_reflectionMapSource = static_cast<std::uint8_t>(value);
            m_hasReflectionMapSource = true;
        } else if (code == 172) {
            m_reflectionMapProjection = static_cast<std::uint8_t>(value);
            m_hasReflectionMapProjection = true;
        } else if (code == 173) {
            m_reflectionMapTiling = static_cast<std::uint8_t>(value);
            m_hasReflectionMapTiling = true;
        } else {
            // Group 174 is a bitset whose documented flags are 1, 2, and 4.
            if ((value & ~7) != 0)
                return false;
            m_reflectionMapAutoTransform = static_cast<std::uint8_t>(value);
            m_hasReflectionMapAutoTransform = true;
        }
        break;
    }
    case 140:
    case 141: {
        if (m_dxfPastPreNormalMapFields)
            break;
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        if (code == 140) {
            m_opacityPercent = value;
            m_hasOpacityPercent = true;
        } else {
            m_opacityMapBlendFactor = value;
            m_hasOpacityMapBlendFactor = true;
        }
        break;
    }
    case 142: {
        if (m_dxfPastPreNormalMapFields)
            break;
        if (m_dxfOpacityMapTransformCount
            >= m_opacityMapTransform.size())
            return false;
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        m_opacityMapTransform[m_dxfOpacityMapTransformCount++] = value;
        m_hasOpacityMapTransform = true;
        break;
    }
    case 143: {
        if (m_dxfPastPreNormalMapFields)
            break;
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        m_bumpMapBlendFactor = value;
        m_hasBumpMapBlendFactor = true;
        break;
    }
    case 145:
    case 146: {
        if (m_dxfPastPreNormalMapFields)
            break;
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        if (code == 145) {
            m_dxfCompleteDiffuseBeforeRefraction = !m_hasRefractionIndex &&
                m_hasDiffuseMapBlendFactor && m_hasDiffuseMapSource
                && m_hasDiffuseMapFileName && m_hasDiffuseMapProjection
                && m_hasDiffuseMapTiling && m_hasDiffuseMapAutoTransform;
            m_refractionIndex = value;
            m_hasRefractionIndex = true;
        } else {
            m_refractionMapBlendFactor = value;
            m_hasRefractionMapBlendFactor = true;
        }
        break;
    }
    case 144: {
        if (m_dxfPastPreNormalMapFields)
            break;
        if (m_dxfBumpMapTransformCount >= m_bumpMapTransform.size())
            return false;
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        m_bumpMapTransform[m_dxfBumpMapTransformCount++] = value;
        m_hasBumpMapTransform = true;
        break;
    }
    case 147: {
        if (m_dxfPastPreNormalMapFields)
            break;
        if (m_dxfRefractionMapTransformCount
            >= m_refractionMapTransform.size())
            return false;
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        m_refractionMapTransform[m_dxfRefractionMapTransformCount++] = value;
        m_hasRefractionMapTransform = true;
        break;
    }
    case 464:
    case 465: {
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        if (code == 464) {
            m_luminance = value;
            m_hasLuminance = true;
        } else {
            m_normalMapStrength = value;
            m_hasNormalMapStrength = true;
            if (m_dxfPreStrengthNormalMapMethod) {
                m_dxfInferredNormalMapBoundary = true;
                m_dxfPreStrengthNormalMapMethod = false;
            }
        }
        // Group 465 is an alternate start marker when group 464 is omitted.
        m_dxfPastPreNormalMapFields = true;
        break;
    }
    case 300:
        // Autodesk's generic procedural table starts with group 300. Later
        // fields reuse 270/271, which otherwise identify luminance mode and
        // Normal Map method in the preceding MATERIAL blocks.
        if (m_dxfMaterialImplicitTail)
            return false;
        m_dxfMaterialGenProcTableStarted = true;
        break;
    case 292: {
        if (m_dxfMaterialImplicitTail)
            return false;
        int value = 0;
        if (!readDxfIntInRange(reader, 0, 1, value))
            return false;
        m_genProcTableEnd = value != 0;
        m_hasGenProcTableEnd = true;
        m_dxfMaterialGenProcTableStarted = true;
        m_dxfMaterialGenProcTableEnded = true;
        break;
    }
    case 148:
    case 468: {
        if (!m_dxfMaterialGenProcTableEnded) {
            if (m_dxfMaterialGenProcTableStarted)
                break;
            if (!completeNonproceduralBaseMaps)
                return false;
            m_dxfMaterialImplicitTail = true;
        }
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        if (code == 148) {
            m_translucence = value;
            m_hasTranslucence = true;
        } else {
            m_reflectivity = value;
            m_hasReflectivity = true;
        }
        break;
    }
    case 93:
    case 94: {
        const std::int32_t value = reader->getInt32();
        if (!m_dxfMaterialGenProcTableEnded) {
            if (m_dxfMaterialGenProcTableStarted)
                break;
            if (!completeNonproceduralBaseMaps) {
                if (code == 94 && value == 63
                    && reader->getSourceVersion() == DRW::AC1032) {
                    // This AC1032 channel mask can terminate a sparse or
                    // partially modeled base-material profile. Keep the
                    // entire remaining record raw for same-version replay;
                    // do not publish a typed interpretation of its tail.
                    m_channelFlags = value;
                    m_hasChannelFlags = true;
                    m_dxfMaterialImplicitTail = true;
                    m_dxfMaterialGenProcTableStarted = true;
                    break;
                }
                return false;
            }
            m_dxfMaterialImplicitTail = true;
        }
        if (code == 93) {
            m_illuminationModel = value;
            m_hasIlluminationModel = true;
        } else {
            m_channelFlags = value;
            m_hasChannelFlags = true;
        }
        break;
    }
    case 42: {
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        if (!m_dxfPastPreNormalMapFields && m_hasDiffuseMapBlendFactor) {
            // A second blend factor after complete diffuse and refraction
            // fields starts the normal map even when optional 464/465 are
            // omitted. Without those preceding fields its role is ambiguous;
            // refuse instead of overwriting an already published diffuse map.
            if (m_dxfMaterialGenProcTableStarted
                || !m_dxfCompleteDiffuseBeforeRefraction
                || m_dxfRepeatedDiffuseMapField
                || !m_hasDiffuseMapSource || !m_hasDiffuseMapFileName
                || !m_hasDiffuseMapProjection || !m_hasDiffuseMapTiling
                || !m_hasDiffuseMapAutoTransform || !m_hasRefractionIndex
                || !m_hasRefractionMapBlendFactor || !m_hasRefractionMapSource
                || !m_hasRefractionMapProjection || !m_hasRefractionMapTiling
                || !m_hasRefractionMapAutoTransform)
                return false;
            m_dxfPastPreNormalMapFields = true;
            m_dxfInferredNormalMapBoundary = true;
        }
        if (m_dxfPastPreNormalMapFields) {
            if (m_dxfInferredNormalMapBoundary && m_hasNormalMapBlendFactor)
                return false;
            m_normalMapBlendFactor = value;
            m_hasNormalMapBlendFactor = true;
        } else {
            m_diffuseMapBlendFactor = value;
            m_hasDiffuseMapBlendFactor = true;
        }
        break;
    }
    case 43: {
        std::array<double, 16>& transform = m_dxfPastPreNormalMapFields
            ? m_normalMapTransform : m_diffuseMapTransform;
        std::size_t& transformCount = m_dxfPastPreNormalMapFields
            ? m_dxfNormalMapTransformCount : m_dxfDiffuseMapTransformCount;
        bool& hasTransform = m_dxfPastPreNormalMapFields
            ? m_hasNormalMapTransform : m_hasDiffuseMapTransform;
        if (transformCount >= transform.size())
            return false;
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        transform[transformCount++] = value;
        hasTransform = true;
        break;
    }
    case 175:
    case 176:
    case 177:
    case 178:
    case 179:
    case 270:
    case 271:
    case 272:
    case 273:
    case 274:
    case 275:
    case 276: {
        // Some producers omit luminance and put the normal header before
        // strength. A complete refraction matrix can close the last base mapper
        // in that profile. Another observed layout repeats group 271 after bump
        // tiling, immediately before group 465; that pair identifies the
        // pre-strength normal method without a refraction matrix. Keep a first
        // group 271 in the bump role, and require a complete normal tuple at
        // object publication. Procedural values remain separate.
        const bool preStrengthNormalMethod = !m_dxfMaterialGenProcTableStarted
            && !m_dxfPastPreNormalMapFields && code == 271
            && m_hasBumpMapTiling && !m_hasRefractionMapTransform;
        const bool normalHeader = !m_dxfMaterialGenProcTableStarted
            && m_hasRefractionMapTransform
            && m_dxfRefractionMapTransformCount == m_refractionMapTransform.size()
            && ((code == 270 && m_hasBumpMapProjection)
                || (code == 271 && m_hasBumpMapTiling));
        if ((m_dxfPastPreNormalMapFields || normalHeader)
            && (code == 270 || code == 271 || code == 272 || code == 273)) {
            if (m_dxfMaterialGenProcTableStarted
                && (!m_dxfMaterialGenProcTableEnded || code != 270))
                break;
            int value = 0;
            if (!readDxfIntInRange(
                    reader, (std::numeric_limits<std::int16_t>::min)(),
                    (std::numeric_limits<std::int16_t>::max)(), value))
                return false;
            if (code == 270) {
                if (m_dxfMaterialGenProcTableEnded) {
                    m_mapUTile = static_cast<std::int16_t>(value);
                    m_hasMapUTile = true;
                } else {
                    m_luminanceMode = static_cast<std::int16_t>(value);
                    m_hasLuminanceMode = true;
                }
            } else if (code == 271) {
                m_normalMapMethod = static_cast<std::int16_t>(value);
                m_hasNormalMapMethod = true;
            } else if (code == 272) {
                m_globalIlluminationMode = static_cast<std::int16_t>(value);
                m_hasGlobalIlluminationMode = true;
            } else {
                m_finalGatherMode = static_cast<std::int16_t>(value);
                m_hasFinalGatherMode = true;
            }
            break;
        }
        if (preStrengthNormalMethod) {
            int value = 0;
            if (!readDxfIntInRange(
                    reader, (std::numeric_limits<std::int16_t>::min)(),
                    (std::numeric_limits<std::int16_t>::max)(), value))
                return false;
            m_normalMapMethod = static_cast<std::int16_t>(value);
            m_hasNormalMapMethod = true;
            m_dxfPreStrengthNormalMapMethod = true;
            break;
        }
        if (m_dxfPastPreNormalMapFields)
            break;
        int value = 0;
        const int minimum = (code == 175 || code == 178 || code == 179
                             || code == 272 || code == 273 || code == 276)
            ? 0 : 1;
        const int maximum = (code == 175 || code == 179 || code == 273) ? 1
            : (code == 176 || code == 270 || code == 274) ? 4
            : (code == 177 || code == 271 || code == 275) ? 3 : 7;
        if (!readDxfIntInRange(reader, minimum, maximum, value))
            return false;
        if (code == 273) {
            m_refractionMapSource = static_cast<std::uint8_t>(value);
            m_hasRefractionMapSource = true;
        } else if (code == 274) {
            m_refractionMapProjection = static_cast<std::uint8_t>(value);
            m_hasRefractionMapProjection = true;
        } else if (code == 275) {
            m_refractionMapTiling = static_cast<std::uint8_t>(value);
            m_hasRefractionMapTiling = true;
        } else if (code == 276) {
            if ((value & ~7) != 0)
                return false;
            m_refractionMapAutoTransform = static_cast<std::uint8_t>(value);
            m_hasRefractionMapAutoTransform = true;
        } else if (code == 179) {
            m_bumpMapSource = static_cast<std::uint8_t>(value);
            m_hasBumpMapSource = true;
        } else if (code == 270) {
            m_bumpMapProjection = static_cast<std::uint8_t>(value);
            m_hasBumpMapProjection = true;
        } else if (code == 271) {
            m_bumpMapTiling = static_cast<std::uint8_t>(value);
            m_hasBumpMapTiling = true;
        } else if (code == 272) {
            if ((value & ~7) != 0)
                return false;
            m_bumpMapAutoTransform = static_cast<std::uint8_t>(value);
            m_hasBumpMapAutoTransform = true;
        } else if (code == 175) {
            m_opacityMapSource = static_cast<std::uint8_t>(value);
            m_hasOpacityMapSource = true;
        } else if (code == 176) {
            m_opacityMapProjection = static_cast<std::uint8_t>(value);
            m_hasOpacityMapProjection = true;
        } else if (code == 177) {
            m_opacityMapTiling = static_cast<std::uint8_t>(value);
            m_hasOpacityMapTiling = true;
        } else {
            // Group 178 is a bitset whose documented flags are 1, 2, and 4.
            if ((value & ~7) != 0)
                return false;
            m_opacityMapAutoTransform = static_cast<std::uint8_t>(value);
            m_hasOpacityMapAutoTransform = true;
        }
        break;
    }
    case 72:
    case 73:
    case 74:
    case 75: {
        int value = 0;
        const int minimum = (code == 72 || code == 75) ? 0 : 1;
        const int maximum = code == 72 ? 1 : code == 73 ? 4
            : code == 74 ? 3 : 7;
        if (!readDxfIntInRange(reader, minimum, maximum, value))
            return false;
        if (code == 72) {
            if (m_dxfPastPreNormalMapFields) {
                m_normalMapSource = static_cast<std::uint8_t>(value);
                m_hasNormalMapSource = true;
            } else {
                m_diffuseMapSource = static_cast<std::uint8_t>(value);
                m_hasDiffuseMapSource = true;
            }
        } else if (code == 73) {
            if (m_dxfPastPreNormalMapFields) {
                m_normalMapProjection = static_cast<std::uint8_t>(value);
                m_hasNormalMapProjection = true;
            } else {
                m_diffuseMapProjection = static_cast<std::uint8_t>(value);
                m_hasDiffuseMapProjection = true;
            }
        } else if (code == 74) {
            if (m_dxfPastPreNormalMapFields) {
                m_normalMapTiling = static_cast<std::uint8_t>(value);
                m_hasNormalMapTiling = true;
            } else {
                m_diffuseMapTiling = static_cast<std::uint8_t>(value);
                m_hasDiffuseMapTiling = true;
            }
        } else {
            // Group 75 is a bitset whose documented flags are 1, 2, and 4.
            if ((value & ~7) != 0)
                return false;
            if (m_dxfPastPreNormalMapFields) {
                m_normalMapAutoTransform = static_cast<std::uint8_t>(value);
                m_hasNormalMapAutoTransform = true;
            } else {
                m_diffuseMapAutoTransform = static_cast<std::uint8_t>(value);
                m_hasDiffuseMapAutoTransform = true;
            }
        }
        break;
    }
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_DbColor::parseCode(int code, const std::unique_ptr<dxfReader>& reader){
    // DXF represents the CMC payload as ACI (62), true color (420), and the
    // optional book/entry spelling (430 = BOOK$ENTRY). Keep the method byte
    // consistent with the DWG parser while retaining the source names.
    switch (code) {
    case 62: {
        const int value = reader->getInt32();
        if (value < 0 || value > std::numeric_limits<std::uint16_t>::max())
            return false;
        setDxfColorIndex(static_cast<std::uint16_t>(value));
        // True color takes precedence over the ACI fallback regardless of the
        // order in which an OBJECTS record supplies groups 62 and 420.
        if (rgb < 0)
            colorMethod = 0xC3;
        colorDwgFlags = 0u;
        colorDwgIndex = 0u;
        colorDwgMetadataPresent = false;
        break;
    }
    case 420:
        rgb = reader->getInt32();
        colorMethod = 0xC2;
        colorDwgFlags = 0u;
        colorDwgIndex = 0u;
        colorDwgMetadataPresent = false;
        break;
    case 430: {
        UTF8STRING value = reader->getUtf8String();
        const UTF8STRING::size_type separator = value.find('$');
        UTF8STRING parsedBookName;
        UTF8STRING parsedName;
        if (separator == UTF8STRING::npos) {
            parsedName = std::move(value);
        } else {
            parsedBookName.assign(value, 0, separator);
            value.erase(0, separator + 1);
            parsedName = std::move(value);
        }
        // The high bit of the private byte counter represents group-62
        // presence; the shared budget must see only the retained byte count.
        if (parsedBookName.size() >= kDxfColorIndexPresent)
            return false;
        const std::size_t presence = m_dxfRetainedBookNameBytes
            & kDxfColorIndexPresent;
        std::size_t bookNameBytes = m_dxfRetainedBookNameBytes
            & ~kDxfColorIndexPresent;
        if (!replaceDxfRetainedNameAndStringField(
                reader, bookNameBytes, bookName,
                std::move(parsedName), std::move(parsedBookName)))
            return false;
        m_dxfRetainedBookNameBytes = bookNameBytes | presence;
        colorDwgFlags = 0u;
        colorDwgIndex = 0u;
        colorDwgMetadataPresent = false;
        break;
    }
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
    return true;
}

bool DRW_SunStudy::parseDwg(DRW::Version version, dwgBuffer *buf,
                            std::uint32_t bs) {
    if (buf == nullptr)
        return false;

    const auto fail = [this, buf]() {
        reset();
        buf->invalidate();
        return false;
    };

    reset();
    try {
    dwgBuffer stringBuffer = *buf;
    dwgBuffer *textBuffer = version > DRW::AC1018 ? &stringBuffer : buf;
    if (!DRW_TableEntry::parseDwg(version, buf, textBuffer, bs))
        return fail();

    std::uint32_t bodyEnd = 0;
    std::uint32_t stringEnd = 0;
    if (!resolveR2007StreamBounds(version, stringBuffer, objSize, bodyEnd, stringEnd))
        return fail();

    const auto readLong = [&](std::int32_t& value) {
        return readBitLongWithinBody(buf, version, bodyEnd, value);
    };
    const auto readBit = [&](bool& value) {
        return readBitWithinBody(buf, version, bodyEnd, value);
    };
    const auto readDouble = [&](double& value) {
        return readBitDoubleWithinBody(buf, version, bodyEnd, value);
    };

    std::int32_t classVersion = 0;
    if (!readLong(classVersion))
        return fail();
    if (classVersion < 0 || classVersion > 10)
        return fail();

    const auto readText = [&](UTF8STRING& value) {
        return readVariableTextWithinBounds(buf, textBuffer, version, bodyEnd,
                                            stringEnd, value);
    };
    UTF8STRING setupName;
    UTF8STRING description;
    if (!readText(setupName) || !readText(description))
        return fail();
    std::int32_t outputTypeValue = 0;
    if (!readLong(outputTypeValue))
        return fail();
    const auto outputType = outputTypeValue;

    bool useSubset = false;
    UTF8STRING sheetSetName;
    UTF8STRING sheetSubsetName;
    if (outputType == 0) {
        if (!readBit(useSubset))
            return fail();
        if (!readText(sheetSetName) || !readText(sheetSubsetName))
            return fail();
    }

    bool parsedSelectDatesFromCalendar = false;
    if (!readBit(parsedSelectDatesFromCalendar))
        return fail();
    std::int32_t dateCount = 0;
    if (!readLong(dateCount)
        || !countFitsObjectBody(buf, version, bodyEnd, dateCount, 4))
        return fail();
    if (dateCount < 0 || dateCount > kMaxDateCount)
        return fail();
    std::vector<DRW_SunStudyDate> dates;
    if (!DRW::reserve(dates, dateCount))
        return fail();
    for (std::int32_t i = 0; i < dateCount; ++i) {
        DRW_SunStudyDate date;
        if (!readLong(date.m_julianDay)
            || !readLong(date.m_milliseconds))
            return fail();
        dates.push_back(date);
    }

    bool parsedSelectRangeOfDates = false;
    if (!readBit(parsedSelectRangeOfDates))
        return fail();
    std::int32_t startTime = 0;
    std::int32_t endTime = 0;
    std::int32_t interval = 0;
    if (parsedSelectRangeOfDates) {
        if (!readLong(startTime)
            || !readLong(endTime)
            || !readLong(interval))
            return fail();
    }

    std::int32_t hourCount = 0;
    if (!readLong(hourCount)
        || !countFitsObjectBody(buf, version, bodyEnd, hourCount, 1))
        return fail();
    if (hourCount < 0 || hourCount > kMaxHourCount)
        return fail();
    std::vector<bool> hours;
    if (!DRW::reserve(hours, hourCount))
        return fail();
    for (std::int32_t i = 0; i < hourCount; ++i) {
        bool hour = false;
        if (!readBit(hour))
            return fail();
        hours.push_back(hour);
    }

    std::int32_t shadePlotTypeValue = 0;
    std::int32_t viewportCountValue = 0;
    std::int32_t rowCountValue = 0;
    std::int32_t columnCountValue = 0;
    if (!readLong(shadePlotTypeValue)
        || !readLong(viewportCountValue)
        || !readLong(rowCountValue)
        || !readLong(columnCountValue))
        return fail();
    double spacing = 0.0;
    if (!readDouble(spacing))
        return fail();
    bool lockViewports = false;
    bool labelViewports = false;
    if (!readBit(lockViewports)
        || !readBit(labelViewports)
        || !std::isfinite(spacing))
        return fail();
    if (!buf->isGood() || !textBuffer->isGood()
        || !objectBodyFitsSize(currentObjectDwgBit(buf), bodyEnd)
        || !objectBodyFitsSize(currentObjectDwgBit(textBuffer), stringEnd))
        return fail();

    if (version > DRW::AC1018 && objSize != 0) {
        if (!buf->setPosition(objSize >> 3))
            return fail();
        buf->setBitPos(static_cast<std::uint8_t>(objSize & 7));
        if (!buf->isGood())
            return fail();
    }
    dwgBuffer handleBuffer = *buf;
    seekObjectHandleStream(version, &handleBuffer, objSize);
    std::uint32_t parsedParentHandle = 0;
    std::vector<std::uint32_t> parsedReactors;
    std::uint32_t parsedXDictHandle = 0;
    if (!this->readDwgObjectCommonHandles(version, &handleBuffer, &parsedParentHandle, &parsedReactors, &parsedXDictHandle)
        || !handleBuffer.isGood())
        return fail();

    dwgHandle pageSetupWizard;
    dwgHandle view;
    dwgHandle visualStyle;
    dwgHandle textStyle;
    if (!readDwgObjectHandleWithinFrame(version, handleBuffer, false, pageSetupWizard)
        || !readDwgObjectHandleWithinFrame(version, handleBuffer, false, view)
        || !readDwgObjectHandleWithinFrame(version, handleBuffer, false, visualStyle)
        || !readDwgObjectHandleWithinFrame(version, handleBuffer, false, textStyle))
        return fail();

    m_classVersion = classVersion;
    m_setupName = std::move(setupName);
    m_description = std::move(description);
    m_outputType = outputType;
    m_useSubset = useSubset;
    m_sheetSetName = std::move(sheetSetName);
    m_sheetSubsetName = std::move(sheetSubsetName);
    m_selectDatesFromCalendar = parsedSelectDatesFromCalendar;
    m_dates = std::move(dates);
    m_selectRangeOfDates = parsedSelectRangeOfDates;
    m_startTime = startTime;
    m_endTime = endTime;
    m_interval = interval;
    m_hours = std::move(hours);
    m_shadePlotType = shadePlotTypeValue;
    m_viewportCount = viewportCountValue;
    m_rowCount = rowCountValue;
    m_columnCount = columnCountValue;
    m_spacing = spacing;
    m_lockViewports = lockViewports;
    m_labelViewports = labelViewports;
    m_pageSetupWizardHandle = pageSetupWizard.ref;
    m_viewHandle = view.ref;
    m_visualStyleHandle = visualStyle.ref;
    m_textStyleHandle = textStyle.ref;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return buf->isGood() && textBuffer->isGood() && handleBuffer.isGood()
        ? true : fail();
    } catch (...) {
        return fail();
    }
}

bool DRW_SunStudy::encodeDwg(DRW::Version version, dwgBufferW *buf,
                             dwgBufferW *strBuf,
                             dwgBufferW *handleBuf) const {
    if (buf == nullptr || version < DRW::AC1015
        || !hasCompleteDxfArrays()
        || m_dates.size() > static_cast<std::size_t>(kMaxDateCount)
        || m_hours.size() > static_cast<std::size_t>(kMaxHourCount)
        || !std::isfinite(m_spacing)
        || reactorHandles.size() > dwgSafety::MaxReactorCount
        || !dwgSafety::validReactorCount(reactorCount())
        || extensionDictionaryFlag() > 1)
        return false;

    dwgBufferW *const callerBody = buf;
    dwgBufferW *const callerStringDest =
        strBuf != nullptr && version > DRW::AC1018 ? strBuf : callerBody;
    dwgBufferW *const callerHandleDest =
        handleBuf != nullptr && version > DRW::AC1014
            ? handleBuf : callerBody;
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
        dwgBufferW *sb = strBuf != nullptr && version > DRW::AC1018
            ? strBuf : buf;
        // R2000/R2004 store the handle stream after the object body. The
        // writer stages it separately so finishObject() can publish the body
        // boundary.
        dwgBufferW *hb = handleBuf != nullptr && version > DRW::AC1014
            ? handleBuf : buf;
        buf->putBitLong(m_classVersion);
        sb->putVariableText(version, m_setupName);
        sb->putVariableText(version, m_description);
        buf->putBitLong(m_outputType);
        if (m_outputType == 0) {
            buf->putBit(m_useSubset ? 1 : 0);
            sb->putVariableText(version, m_sheetSetName);
            sb->putVariableText(version, m_sheetSubsetName);
        }
        buf->putBit(m_selectDatesFromCalendar ? 1 : 0);
        buf->putBitLong(static_cast<std::int32_t>(m_dates.size()));
        for (const DRW_SunStudyDate& date : m_dates) {
            buf->putBitLong(date.m_julianDay);
            buf->putBitLong(date.m_milliseconds);
        }
        buf->putBit(m_selectRangeOfDates ? 1 : 0);
        if (m_selectRangeOfDates) {
            buf->putBitLong(m_startTime);
            buf->putBitLong(m_endTime);
            buf->putBitLong(m_interval);
        }
        buf->putBitLong(static_cast<std::int32_t>(m_hours.size()));
        for (bool hour : m_hours)
            buf->putBit(hour ? 1 : 0);
        buf->putBitLong(m_shadePlotType);
        buf->putBitLong(m_viewportCount);
        buf->putBitLong(m_rowCount);
        buf->putBitLong(m_columnCount);
        buf->putBitDouble(m_spacing);
        buf->putBit(m_lockViewports ? 1 : 0);
        buf->putBit(m_labelViewports ? 1 : 0);
        putCommonObjectHandlePrefix(
            hb, static_cast<std::uint32_t>(parentHandle), reactorCount(),
            extensionDictionaryFlag(), &reactorHandles, xDictHandle);
        hb->putHandle(makeRefW(m_pageSetupWizardHandle, DRW::DwgHardPointer));
        hb->putHandle(makeRefW(m_viewHandle, DRW::DwgHardPointer));
        hb->putHandle(makeRefW(m_visualStyleHandle, DRW::DwgHardPointer));
        hb->putHandle(makeRefW(m_textStyleHandle, DRW::DwgHardPointer));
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

bool DRW_MotionPath::parseCode(int code,
                               const std::unique_ptr<dxfReader>& reader) {
    switch (code) {
    case 90:
        if (m_seen90 == 0)
            m_classVersion = reader->getInt32();
        else if (m_seen90 == 1)
            m_frames = reader->getInt32();
        else if (m_seen90 == 2)
            m_frameRate = reader->getInt32();
        else
            return false;
        ++m_seen90;
        return true;
    case 340:
        if (m_seen340 == 0)
            m_cameraPathHandle = reader->getHandleString();
        else if (m_seen340 == 1)
            m_targetPathHandle = reader->getHandleString();
        else if (m_seen340 == 2)
            m_viewTableHandle = reader->getHandleString();
        else
            return false;
        ++m_seen340;
        return true;
    case 290:
        m_cornerDeceleration = reader->getInt32() != 0;
        return true;
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
}

void DRW_MotionPath::reset() {
    DRW_TableEntry::reset();
    tType = DRW::MOTIONPATH;
    m_classVersion = 0;
    m_cameraPathHandle = 0;
    m_targetPathHandle = 0;
    m_viewTableHandle = 0;
    m_frames = 0;
    m_frameRate = 0;
    m_cornerDeceleration = false;
    m_seen90 = 0;
    m_seen340 = 0;
}

bool DRW_MotionPath::parseDwg(DRW::Version version, dwgBuffer *buf,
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
    dwgHandle cameraPath;
    dwgHandle targetPath;
    dwgHandle viewTable;
    std::int32_t frames = 0;
    std::int32_t frameRate = 0;
    bool cornerDeceleration = false;
    if (!readBitShortWithinBody(bodyBuf, version, bodyEnd, classVersion)
        || !readHandleWithinBody(bodyBuf, version, bodyEnd, handle, false,
                                 cameraPath)
        || !readHandleWithinBody(bodyBuf, version, bodyEnd, handle, false,
                                 targetPath)
        || !readHandleWithinBody(bodyBuf, version, bodyEnd, handle, false,
                                 viewTable)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd, frames)
        || !readBitShortWithinBody(bodyBuf, version, bodyEnd, frameRate)
        || !readBitWithinBody(bodyBuf, version, bodyEnd, cornerDeceleration)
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
    m_cameraPathHandle = cameraPath.ref;
    m_targetPathHandle = targetPath.ref;
    m_viewTableHandle = viewTable.ref;
    m_frames = static_cast<std::int32_t>(frames);
    m_frameRate = static_cast<std::int32_t>(frameRate);
    m_cornerDeceleration = cornerDeceleration;
    parentHandle = parsedParentHandle;
    reactorHandles = std::move(parsedReactors);
    xDictHandle = parsedXDictHandle;
    return buf->isGood() && stringBuffer.isGood() && handleBuf->isGood()
        ? true : fail();
    } catch (...) {
        return fail();
    }
}
