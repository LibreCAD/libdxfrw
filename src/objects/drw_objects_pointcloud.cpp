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

#include "drw_dwg_output_streams.h"
#include "drw_object_parse_failure.h"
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

    try {
        drw_detail::DwgOutputStreams streams(version, buf, strBuf, handleBuf);
        buf = streams.body();
        strBuf = streams.strings();
        handleBuf = streams.handles();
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

        streams.commit();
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
    const auto fail = drw_detail::makeDwgObjectParseFailure(
        buf, [this]() { reset(); });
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
    try {
        drw_detail::DwgOutputStreams streams(version, buf, strBuf, handleBuf);
        buf = streams.body();
        strBuf = streams.strings();
        handleBuf = streams.handles();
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

        streams.commit();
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
    const auto fail = drw_detail::makeDwgObjectParseFailure(
        buf, [this]() { reset(); });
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

    try {
        drw_detail::DwgOutputStreams streams(version, buf, strBuf, handleBuf);
        buf = streams.body();
        strBuf = streams.strings();
        handleBuf = streams.handles();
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

        streams.commit();
        return true;
    } catch (...) {
        return false;
    }
}

namespace {

// MATERIAL reuses the same group codes in different parts of one record.
// Keep the reader state on the object and bind only the active record here.
struct MaterialDxfFields {
    DRW_Material& mat;
    const std::unique_ptr<dxfReader>& reader;
    bool& pastBase;
    bool& diffuseBeforeRefraction;
    bool& inferredBoundary;
    bool& repeatedDiffuse;
    bool& awaitingStrength;
    bool& proceduralStarted;
    bool& proceduralEnded;
    bool& implicitTail;

    template<class T>
    bool integer(T& target, bool& present, int low = 0, int high = 1) const {
        int value = 0;
        if (!readDxfIntInRange(reader, low, high, value))
            return false;
        target = static_cast<T>(value);
        present = true;
        return true;
    }

    bool mode(std::int16_t& target, bool& present) const {
        return integer(target, present, (std::numeric_limits<std::int16_t>::min)(),
                       (std::numeric_limits<std::int16_t>::max)());
    }

    bool scalar(double& target, bool& present, bool unitInterval = false) const {
        const double value = reader->getDouble();
        if (!std::isfinite(value) || (unitInterval && (value < 0.0 || value > 1.0)))
            return false;
        target = value;
        present = true;
        return true;
    }

    bool color(std::uint32_t& target, bool& present) const {
        target = reader->getUInt32();
        present = true;
        return true;
    }

    bool readBlend() const {
        const double value = reader->getDouble();
        if (!std::isfinite(value))
            return false;
        if (!pastBase && mat.m_hasDiffuseMapBlendFactor) {
            // In the absence of 464/465, only a complete, unique diffuse
            // tuple followed by refraction can identify a second group 42.
            if (proceduralStarted || !diffuseBeforeRefraction || repeatedDiffuse
                || !mat.m_hasDiffuseMapSource || !mat.m_hasDiffuseMapFileName
                || !mat.m_hasDiffuseMapProjection || !mat.m_hasDiffuseMapTiling
                || !mat.m_hasDiffuseMapAutoTransform || !mat.m_hasRefractionIndex
                || !mat.m_hasRefractionMapBlendFactor || !mat.m_hasRefractionMapSource
                || !mat.m_hasRefractionMapProjection || !mat.m_hasRefractionMapTiling
                || !mat.m_hasRefractionMapAutoTransform)
                return false;
            pastBase = true;
            inferredBoundary = true;
        }
        if (pastBase) {
            if (inferredBoundary && mat.m_hasNormalMapBlendFactor)
                return false;
            mat.m_normalMapBlendFactor = value;
            mat.m_hasNormalMapBlendFactor = true;
        } else {
            mat.m_diffuseMapBlendFactor = value;
            mat.m_hasDiffuseMapBlendFactor = true;
        }
        return true;
    }

    // A repeated pre-boundary field prevents implicit normal-map inference,
    // even if the repeated value itself is rejected.
    bool acceptSharedField(bool diffusePresent, bool normalPresent) const {
        if (!pastBase && diffusePresent)
            repeatedDiffuse = true;
        return !pastBase || !inferredBoundary || !normalPresent;
    }

    bool sharedControl(std::uint8_t& diffuse, bool& diffusePresent,
                       std::uint8_t& normal, bool& normalPresent, int low, int high) const {
        if (!acceptSharedField(diffusePresent, normalPresent))
            return false;
        return pastBase ? integer(normal, normalPresent, low, high)
                        : integer(diffuse, diffusePresent, low, high);
    }

    // Source is a boolean choice, projection and tiling start at one,
    // and the automatic transform is a bitset of flags 1, 2 and 4.
    bool readBaseMap(int code) const {
        switch (code) {
        case 46: return scalar(mat.m_specularMapBlendFactor, mat.m_hasSpecularMapBlendFactor);
        case 77: return integer(mat.m_specularMapSource, mat.m_hasSpecularMapSource);
        case 78: return integer(mat.m_specularMapProjection, mat.m_hasSpecularMapProjection, 1, 4);
        case 79: return integer(mat.m_specularMapTiling, mat.m_hasSpecularMapTiling, 1, 3);
        case 170: return integer(mat.m_specularMapAutoTransform, mat.m_hasSpecularMapAutoTransform, 0, 7);
        case 48: return scalar(mat.m_reflectionMapBlendFactor, mat.m_hasReflectionMapBlendFactor);
        case 171: return integer(mat.m_reflectionMapSource, mat.m_hasReflectionMapSource);
        case 172: return integer(mat.m_reflectionMapProjection, mat.m_hasReflectionMapProjection, 1, 4);
        case 173: return integer(mat.m_reflectionMapTiling, mat.m_hasReflectionMapTiling, 1, 3);
        case 174: return integer(mat.m_reflectionMapAutoTransform, mat.m_hasReflectionMapAutoTransform, 0, 7);
        case 141: return scalar(mat.m_opacityMapBlendFactor, mat.m_hasOpacityMapBlendFactor);
        case 175: return integer(mat.m_opacityMapSource, mat.m_hasOpacityMapSource);
        case 176: return integer(mat.m_opacityMapProjection, mat.m_hasOpacityMapProjection, 1, 4);
        case 177: return integer(mat.m_opacityMapTiling, mat.m_hasOpacityMapTiling, 1, 3);
        case 178: return integer(mat.m_opacityMapAutoTransform, mat.m_hasOpacityMapAutoTransform, 0, 7);
        case 143: return scalar(mat.m_bumpMapBlendFactor, mat.m_hasBumpMapBlendFactor);
        case 179: return integer(mat.m_bumpMapSource, mat.m_hasBumpMapSource);
        case 270: return integer(mat.m_bumpMapProjection, mat.m_hasBumpMapProjection, 1, 4);
        case 271: return integer(mat.m_bumpMapTiling, mat.m_hasBumpMapTiling, 1, 3);
        case 272: return integer(mat.m_bumpMapAutoTransform, mat.m_hasBumpMapAutoTransform, 0, 7);
        case 146: return scalar(mat.m_refractionMapBlendFactor, mat.m_hasRefractionMapBlendFactor);
        case 273: return integer(mat.m_refractionMapSource, mat.m_hasRefractionMapSource);
        case 274: return integer(mat.m_refractionMapProjection, mat.m_hasRefractionMapProjection, 1, 4);
        case 275: return integer(mat.m_refractionMapTiling, mat.m_hasRefractionMapTiling, 1, 3);
        case 276: return integer(mat.m_refractionMapAutoTransform, mat.m_hasRefractionMapAutoTransform, 0, 7);
        default:
            return false;
        }
    }

    bool readRefractionIndex() const {
        if (pastBase)
            return true;
        const bool first = !mat.m_hasRefractionIndex;
        if (!scalar(mat.m_refractionIndex, mat.m_hasRefractionIndex))
            return false;
        diffuseBeforeRefraction = first && mat.m_hasDiffuseMapBlendFactor
            && mat.m_hasDiffuseMapSource && mat.m_hasDiffuseMapFileName
            && mat.m_hasDiffuseMapProjection && mat.m_hasDiffuseMapTiling
            && mat.m_hasDiffuseMapAutoTransform;
        return true;
    }

    bool readBoundary(int code) const {
        if (code == 464) {
            if (!scalar(mat.m_luminance, mat.m_hasLuminance))
                return false;
        } else {
            if (!scalar(mat.m_normalMapStrength, mat.m_hasNormalMapStrength))
                return false;
            if (awaitingStrength) {
                inferredBoundary = true;
                awaitingStrength = false;
            }
        }
        pastBase = true;
        return true;
    }

    // 270/271 can open a normal-map header before the strength marker,
    // following a complete refraction matrix and the corresponding bump field.
    bool readMode(int code) const {
        if (proceduralStarted && (!proceduralEnded || code != 270))
            return true;
        switch (code) {
        case 270:
            return proceduralEnded ? mode(mat.m_mapUTile, mat.m_hasMapUTile)
                : mode(mat.m_luminanceMode, mat.m_hasLuminanceMode);
        case 271:
            return mode(mat.m_normalMapMethod, mat.m_hasNormalMapMethod);
        case 272:
            return mode(mat.m_globalIlluminationMode, mat.m_hasGlobalIlluminationMode);
        default:
            return mode(mat.m_finalGatherMode, mat.m_hasFinalGatherMode);
        }
    }

    bool readProcedure(int code) const {
        if (implicitTail)
            return false;
        if (code == 292) {
            if (!integer(mat.m_genProcTableEnd, mat.m_hasGenProcTableEnd))
                return false;
            proceduralEnded = true;
        }
        proceduralStarted = true;
        return true;
    }

    bool readTail(int code, bool completeBase) const {
        if (!proceduralEnded) {
            if (proceduralStarted)
                return true;
            if (!completeBase) {
                // A sparse AC1032 channel mask requires raw replay of the
                // remaining fields instead of publishing a typed tail.
                if (code != 94 || reader->getInt32() != 63
                    || reader->getSourceVersion() != DRW::AC1032)
                    return false;
                proceduralStarted = true;
            }
            implicitTail = true;
        }
        switch (code) {
        case 148:
            return scalar(mat.m_translucence, mat.m_hasTranslucence);
        case 468:
            return scalar(mat.m_reflectivity, mat.m_hasReflectivity);
        case 93:
            mat.m_illuminationModel = reader->getInt32();
            mat.m_hasIlluminationModel = true;
            return true;
        default:
            mat.m_channelFlags = reader->getInt32();
            mat.m_hasChannelFlags = true;
            return true;
        }
    }
};

// Once a matrix starts it must occupy sixteen consecutive groups.
struct MaterialDxfMatrix {
    int code;
    std::array<double, 16>& values;
    std::size_t& count;
    bool& present;

    bool complete() const {
        return present && count == values.size();
    }

    bool accepts(int next) const {
        return !present || count >= values.size() || next == code;
    }

    bool append(const MaterialDxfFields& fields) const {
        if (count >= values.size() || !fields.scalar(values[count], present))
            return false;
        ++count;
        return true;
    }
};

bool completeMaterialBase(const DRW_Material& mat) {
    const auto map = [](bool blend, bool hasSource, std::uint8_t source, bool file,
                        bool projection, bool tiling, bool automatic) {
        return blend && hasSource && source <= 1u && file == (source == 1u)
            && projection && tiling && automatic;
    };
    const auto color = [](bool hasMethod, std::uint8_t method, bool factor, bool value) {
        return hasMethod && method <= 1u && factor && value == (method == 1u);
    };
    return mat.m_hasSpecularGlossFactor && mat.m_hasOpacityPercent && mat.m_hasRefractionIndex
        && color(mat.m_hasAmbientColorMethod, mat.m_ambientColorMethod,
                 mat.m_hasAmbientColorFactor, mat.m_hasAmbientColorValue)
        && color(mat.m_hasDiffuseColorMethod, mat.m_diffuseColorMethod,
                 mat.m_hasDiffuseColorFactor, mat.m_hasDiffuseColorValue)
        && color(mat.m_hasSpecularColorMethod, mat.m_specularColorMethod,
                 mat.m_hasSpecularColorFactor, mat.m_hasSpecularColorValue)
        && map(mat.m_hasDiffuseMapBlendFactor, mat.m_hasDiffuseMapSource,
               mat.m_diffuseMapSource, mat.m_hasDiffuseMapFileName, mat.m_hasDiffuseMapProjection,
               mat.m_hasDiffuseMapTiling, mat.m_hasDiffuseMapAutoTransform)
        && map(mat.m_hasSpecularMapBlendFactor, mat.m_hasSpecularMapSource,
               mat.m_specularMapSource, mat.m_hasSpecularMapFileName, mat.m_hasSpecularMapProjection,
               mat.m_hasSpecularMapTiling, mat.m_hasSpecularMapAutoTransform)
        && map(mat.m_hasReflectionMapBlendFactor, mat.m_hasReflectionMapSource,
               mat.m_reflectionMapSource, mat.m_hasReflectionMapFileName, mat.m_hasReflectionMapProjection,
               mat.m_hasReflectionMapTiling, mat.m_hasReflectionMapAutoTransform)
        && map(mat.m_hasOpacityMapBlendFactor, mat.m_hasOpacityMapSource,
               mat.m_opacityMapSource, mat.m_hasOpacityMapFileName, mat.m_hasOpacityMapProjection,
               mat.m_hasOpacityMapTiling, mat.m_hasOpacityMapAutoTransform)
        && map(mat.m_hasBumpMapBlendFactor, mat.m_hasBumpMapSource,
               mat.m_bumpMapSource, mat.m_hasBumpMapFileName, mat.m_hasBumpMapProjection,
               mat.m_hasBumpMapTiling, mat.m_hasBumpMapAutoTransform)
        && map(mat.m_hasRefractionMapBlendFactor, mat.m_hasRefractionMapSource,
               mat.m_refractionMapSource, mat.m_hasRefractionMapFileName, mat.m_hasRefractionMapProjection,
               mat.m_hasRefractionMapTiling, mat.m_hasRefractionMapAutoTransform);
}

} // namespace

bool DRW_Material::parseCode(int code, const std::unique_ptr<dxfReader>& reader) {
    if (m_dxfPreStrengthNormalMapMethod && code != 465)
        return false;

    const MaterialDxfMatrix diffuse{43, m_diffuseMapTransform,
        m_dxfDiffuseMapTransformCount, m_hasDiffuseMapTransform};
    const MaterialDxfMatrix specular{47, m_specularMapTransform,
        m_dxfSpecularMapTransformCount, m_hasSpecularMapTransform};
    const MaterialDxfMatrix reflection{49, m_reflectionMapTransform,
        m_dxfReflectionMapTransformCount, m_hasReflectionMapTransform};
    const MaterialDxfMatrix opacity{142, m_opacityMapTransform,
        m_dxfOpacityMapTransformCount, m_hasOpacityMapTransform};
    const MaterialDxfMatrix bump{144, m_bumpMapTransform,
        m_dxfBumpMapTransformCount, m_hasBumpMapTransform};
    const MaterialDxfMatrix refraction{147, m_refractionMapTransform,
        m_dxfRefractionMapTransformCount, m_hasRefractionMapTransform};
    const MaterialDxfMatrix normal{43, m_normalMapTransform,
        m_dxfNormalMapTransformCount, m_hasNormalMapTransform};
    if (!diffuse.accepts(code) || !specular.accepts(code) || !reflection.accepts(code)
        || !opacity.accepts(code) || !bump.accepts(code) || !refraction.accepts(code)
        || !normal.accepts(code))
        return false;

    const MaterialDxfFields fields{*this, reader, m_dxfPastPreNormalMapFields,
        m_dxfCompleteDiffuseBeforeRefraction, m_dxfInferredNormalMapBoundary,
        m_dxfRepeatedDiffuseMapField, m_dxfPreStrengthNormalMapMethod,
        m_dxfMaterialGenProcTableStarted, m_dxfMaterialGenProcTableEnded, m_dxfMaterialImplicitTail};
    // Some producers reuse 73 for the specular method after a complete
    // diffuse matrix and specular gloss. Leave sparse records ambiguous.
    if (code == 73 && m_hasSpecularGlossFactor && !m_hasSpecularColorMethod
        && !m_hasSpecularColorFactor && !m_hasSpecularMapBlendFactor && !fields.pastBase
        && diffuse.complete())
        return fields.integer(m_specularColorMethod, m_hasSpecularColorMethod);

    const auto readFile = [&](std::size_t& bytes, UTF8STRING& file, bool& present) {
        if (!replaceDxfRetainedStringField(reader, bytes, file, code == 9
                ? reader->getSemanticUtf8String() : reader->getUtf8String()))
            return false;
        present = true;
        return true;
    };
    switch (code) {
    case 1: return replaceDxfRetainedStringField(reader, m_dxfRetainedNameBytes,
                                                 m_name, reader->getUtf8String());
    case 2: return replaceDxfRetainedStringField(reader, m_dxfRetainedDescriptionBytes,
                                                 m_description, reader->getUtf8String());
    case 3:
        if (!fields.acceptSharedField(m_hasDiffuseMapFileName, m_hasNormalMapFileName))
            return false;
        return fields.pastBase
            ? readFile(m_dxfRetainedNormalMapFileNameBytes, m_normalMapFileName, m_hasNormalMapFileName)
            : readFile(m_dxfRetainedDiffuseMapFileNameBytes, m_diffuseMapFileName, m_hasDiffuseMapFileName);
    case 4:
        return fields.pastBase || readFile(m_dxfRetainedSpecularMapFileNameBytes,
                                           m_specularMapFileName, m_hasSpecularMapFileName);
    case 6:
        return fields.pastBase || readFile(m_dxfRetainedReflectionMapFileNameBytes,
                                           m_reflectionMapFileName, m_hasReflectionMapFileName);
    case 7:
        return fields.pastBase || readFile(m_dxfRetainedOpacityMapFileNameBytes,
                                           m_opacityMapFileName, m_hasOpacityMapFileName);
    case 8:
        return fields.pastBase || readFile(m_dxfRetainedBumpMapFileNameBytes,
                                           m_bumpMapFileName, m_hasBumpMapFileName);
    case 9:
        return fields.pastBase || readFile(m_dxfRetainedRefractionMapFileNameBytes,
                                           m_refractionMapFileName, m_hasRefractionMapFileName);
    case 70: return fields.integer(m_ambientColorMethod, m_hasAmbientColorMethod);
    case 71: return fields.integer(m_diffuseColorMethod, m_hasDiffuseColorMethod);
    case 76: return fields.integer(m_specularColorMethod, m_hasSpecularColorMethod);
    case 40: return fields.scalar(m_ambientColorFactor, m_hasAmbientColorFactor, true);
    case 41: return fields.scalar(m_diffuseColorFactor, m_hasDiffuseColorFactor, true);
    case 45: return fields.scalar(m_specularColorFactor, m_hasSpecularColorFactor, true);
    case 90: return fields.pastBase || fields.color(m_ambientColorValue, m_hasAmbientColorValue);
    case 91: return fields.color(m_diffuseColorValue, m_hasDiffuseColorValue);
    case 92: return fields.color(m_specularColorValue, m_hasSpecularColorValue);
    case 44: return fields.scalar(m_specularGlossFactor, m_hasSpecularGlossFactor);
    case 140: return fields.pastBase || fields.scalar(m_opacityPercent, m_hasOpacityPercent);
    case 145: return fields.readRefractionIndex();
    case 42: return fields.readBlend();
    case 43: return (fields.pastBase ? normal : diffuse).append(fields);
    case 47: return fields.pastBase || specular.append(fields);
    case 49: return fields.pastBase || reflection.append(fields);
    case 142: return fields.pastBase || opacity.append(fields);
    case 144: return fields.pastBase || bump.append(fields);
    case 147: return fields.pastBase || refraction.append(fields);
    case 72:
        return fields.sharedControl(m_diffuseMapSource, m_hasDiffuseMapSource,
                                    m_normalMapSource, m_hasNormalMapSource, 0, 1);
    case 73:
        return fields.sharedControl(m_diffuseMapProjection, m_hasDiffuseMapProjection,
                                    m_normalMapProjection, m_hasNormalMapProjection, 1, 4);
    case 74:
        return fields.sharedControl(m_diffuseMapTiling, m_hasDiffuseMapTiling,
                                    m_normalMapTiling, m_hasNormalMapTiling, 1, 3);
    case 75:
        return fields.sharedControl(m_diffuseMapAutoTransform, m_hasDiffuseMapAutoTransform,
                                    m_normalMapAutoTransform, m_hasNormalMapAutoTransform, 0, 7);
    case 46: case 48: case 77: case 78: case 79: case 170:
    case 171: case 172: case 173: case 174:
    case 141: case 143: case 146: case 175: case 176: case 177: case 178: case 179:
    case 274: case 275: case 276:
        return fields.pastBase || fields.readBaseMap(code);
    case 270: case 271: case 272: case 273:
        if (fields.pastBase || (!fields.proceduralStarted && refraction.complete()
            && ((code == 270 && m_hasBumpMapProjection) || (code == 271 && m_hasBumpMapTiling))))
            return fields.readMode(code);
        // A second 271 after bump tiling can precede 465 without a
        // refraction matrix. The next record must be the strength marker.
        if (!fields.proceduralStarted && code == 271 && m_hasBumpMapTiling && !refraction.present) {
            if (!fields.mode(m_normalMapMethod, m_hasNormalMapMethod))
                return false;
            fields.awaitingStrength = true;
            return true;
        }
        return fields.readBaseMap(code);
    case 460: return fields.proceduralStarted || fields.scalar(m_colorBleedScale, m_hasColorBleedScale);
    case 461: return fields.proceduralStarted || fields.scalar(m_indirectDumpScale, m_hasIndirectDumpScale);
    case 462: return fields.proceduralStarted || fields.scalar(m_reflectanceScale, m_hasReflectanceScale);
    case 463: return fields.proceduralStarted || fields.scalar(m_transmittanceScale, m_hasTransmittanceScale);
    case 290: return fields.proceduralStarted || fields.integer(m_twoSidedMaterial, m_hasTwoSidedMaterial);
    case 293: return fields.integer(m_materialsAnonymous, m_hasMaterialsAnonymous);
    case 464: case 465:
        return fields.readBoundary(code);
    case 300: case 292:
        return fields.readProcedure(code);
    case 93: case 94: case 148: case 468:
        return fields.readTail(code, diffuse.complete() && specular.complete()
            && reflection.complete() && opacity.complete() && bump.complete()
            && refraction.complete() && completeMaterialBase(*this));
    default:
        return DRW_TableEntry::parseCode(code, reader);
    }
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

    try {
        drw_detail::DwgOutputStreams streams(version, buf, strBuf, handleBuf);
        buf = streams.body();
        strBuf = streams.strings();
        handleBuf = streams.handles();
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

        streams.commit();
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
    const auto fail = drw_detail::makeDwgObjectParseFailure(
        buf, [this]() { reset(); });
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
