/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw.h"
#include "libdxfrw_detail.h"
#include "intern/dxfwriter.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
bool finiteCoord(const DRW_Coord& point) {
    return std::isfinite(point.x) && std::isfinite(point.y)
        && std::isfinite(point.z);
}
} // namespace

bool dxfRW::writePointCloud(DRW_PointCloud *ent){
    if (!preflightEntity(ent))
        return false;
    if (ent == nullptr || version <= DRW::AC1018
        || ent->classVersion > std::numeric_limits<std::uint16_t>::max()
        || ent->sourceFileCount < 0
        || ent->sourceFileCount > static_cast<int>(DRW_PointCloud::kMaxItems)
        || ent->sourceFiles.size() != static_cast<std::size_t>(ent->sourceFileCount)
        || ent->pointCount > static_cast<std::uint64_t>(
               std::numeric_limits<std::int32_t>::max())
        || ent->showIntensity || ent->showClipping
        || ent->clippingCount != 0 || !ent->clippings.empty()) {
        m_writeError = true;
        return false;
    }
    // These fields are emitted only by the later POINTCLOUD DXF profile.
    if (version <= DRW::AC1024
        && (ent->definitionHandle != 0u || ent->reactorHandle != 0u
            || ent->intensityScheme != 0
            || ent->intensityStyle.minIntensity != 0.0
            || ent->intensityStyle.maxIntensity != 0.0
            || ent->intensityStyle.lowThreshold != 0.0
            || ent->intensityStyle.highThreshold != 0.0)) {
        m_writeError = true;
        return false;
    }
    if (!finiteCoord(ent->origin) || !finiteCoord(ent->extentsMin)
        || !finiteCoord(ent->extentsMax) || !finiteCoord(ent->ucsOrigin)
        || !finiteCoord(ent->ucsXDirection) || !finiteCoord(ent->ucsYDirection)
        || !finiteCoord(ent->ucsZDirection)
        || !std::isfinite(ent->intensityStyle.minIntensity)
        || !std::isfinite(ent->intensityStyle.maxIntensity)
        || !std::isfinite(ent->intensityStyle.lowThreshold)
        || !std::isfinite(ent->intensityStyle.highThreshold)
        || ent->intensityScheme < 0
        || ent->intensityScheme > std::numeric_limits<std::uint16_t>::max()) {
        m_writeError = true;
        return false;
    }
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    std::uint32_t definitionHandle = 0u;
    std::uint32_t reactorHandle = 0u;
    if (version > DRW::AC1024) {
        definitionHandle = emittedReference(ent->definitionHandle);
        reactorHandle = emittedReference(ent->reactorHandle);
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "POINTCLOUD");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbPointCloud");
    writer->writeInt16(70, ent->classVersion);
    writer->writeDouble(10, ent->origin.x);
    writer->writeDouble(20, ent->origin.y);
    writer->writeDouble(30, ent->origin.z);
    writer->writeUtf8String(1, ent->savedFilename);
    writer->writeInt32(90, ent->sourceFileCount);
    for (const UTF8STRING& srcFile : ent->sourceFiles) {
        writer->writeUtf8String(2, srcFile);
    }
    // DXF carries the geometry/reference fields for both source-file forms.
    // The source-count conditional applies to the DWG bit stream only.
    writer->writeDouble(11, ent->extentsMin.x);
    writer->writeDouble(21, ent->extentsMin.y);
    writer->writeDouble(31, ent->extentsMin.z);
    writer->writeDouble(12, ent->extentsMax.x);
    writer->writeDouble(22, ent->extentsMax.y);
    writer->writeDouble(32, ent->extentsMax.z);
    writer->writeInt32(92, static_cast<int>(ent->pointCount));
    writer->writeUtf8String(3, ent->ucsName);
    writer->writeDouble(13, ent->ucsOrigin.x);
    writer->writeDouble(23, ent->ucsOrigin.y);
    writer->writeDouble(33, ent->ucsOrigin.z);
    writer->writeDouble(210, ent->ucsXDirection.x);
    writer->writeDouble(220, ent->ucsXDirection.y);
    writer->writeDouble(230, ent->ucsXDirection.z);
    writer->writeDouble(211, ent->ucsYDirection.x);
    writer->writeDouble(221, ent->ucsYDirection.y);
    writer->writeDouble(231, ent->ucsYDirection.z);
    writer->writeDouble(212, ent->ucsZDirection.x);
    writer->writeDouble(222, ent->ucsZDirection.y);
    writer->writeDouble(232, ent->ucsZDirection.z);
    if (version > DRW::AC1024) {
        writer->writeString(330, toHexStr(definitionHandle));
        writer->writeString(360, toHexStr(reactorHandle));
        writer->writeInt16(71, ent->intensityScheme);
        writer->writeDouble(40, ent->intensityStyle.minIntensity);
        writer->writeDouble(41, ent->intensityStyle.maxIntensity);
        writer->writeDouble(42, ent->intensityStyle.lowThreshold);
        writer->writeDouble(43, ent->intensityStyle.highThreshold);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writePointCloudEx(DRW_PointCloudEx *ent){
    if (!preflightEntity(ent))
        return false;
    const auto fitsUint16 = [](int value) {
        return value >= 0
            && value <= std::numeric_limits<std::uint16_t>::max();
    };
    const auto integral32 = [](double value) {
        return std::isfinite(value)
            && value >= static_cast<double>(std::numeric_limits<std::int32_t>::min())
            && value <= static_cast<double>(std::numeric_limits<std::int32_t>::max())
            && std::floor(value) == value;
    };
    if (ent == nullptr || version <= DRW::AC1024
        || ent->classVersion > std::numeric_limits<std::uint16_t>::max()
        || ent->croppingCount < 0
        || ent->croppingCount > static_cast<int>(DRW_PointCloudEx::kMaxItems)
        || ent->croppings.size() != static_cast<std::size_t>(ent->croppingCount)
        || (ent->croppingCount != 0
            && (ent->unknownInt0 != 0 || ent->unknownInt1 != 0))) {
        m_writeError = true;
        return false;
    }
    if (!finiteCoord(ent->extentsMin) || !finiteCoord(ent->extentsMax)
        || !finiteCoord(ent->ucsOrigin) || !finiteCoord(ent->ucsXDirection)
        || !finiteCoord(ent->ucsYDirection) || !finiteCoord(ent->ucsZDirection)
        || !std::isfinite(ent->elevationMin)
        || !std::isfinite(ent->elevationMax)
        || !integral32(ent->intensityMin) || !integral32(ent->intensityMax)
        || !fitsUint16(ent->stylizationType)
        || !fitsUint16(ent->intensityOutOfRangeBehavior)
        || !fitsUint16(ent->elevationOutOfRangeBehavior)) {
        m_writeError = true;
        return false;
    }
    for (const DRW_PointCloudExCropping& cropping : ent->croppings) {
        if (cropping.type < 0 || cropping.type > 0xffff
            || cropping.pointCount < 0
            || cropping.pointCount > static_cast<int>(DRW_PointCloudEx::kMaxItems)
            || cropping.points.size() != static_cast<std::size_t>(cropping.pointCount)
            || !finiteCoord(cropping.cropPlane)
            || !finiteCoord(cropping.cropXDirection)
            || !finiteCoord(cropping.cropYDirection)) {
            m_writeError = true;
            return false;
        }
        for (const DRW_Coord& point : cropping.points) {
            if (!finiteCoord(point)) {
                m_writeError = true;
                return false;
            }
        }
    }
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    const std::uint32_t definitionHandle =
        emittedReference(ent->definitionHandle);
    const std::uint32_t reactorHandle = emittedReference(ent->reactorHandle);
    // AutoCAD's PointCloudEx contract requires both a definition object and
    // its reactor. A caller-supplied resolver may intentionally omit optional
    // references elsewhere, but serializing either required PointCloudEx edge
    // as handle zero would leave an unusable entity in the drawing.
    if (ent->definitionHandle == 0u || ent->reactorHandle == 0u
        || definitionHandle == 0u || reactorHandle == 0u) {
        m_writeError = true;
        return false;
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "POINTCLOUDEX");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbPointCloud");
    writer->writeInt16(70, ent->classVersion);
    writer->writeDouble(10, ent->extentsMin.x);
    writer->writeDouble(20, ent->extentsMin.y);
    writer->writeDouble(30, ent->extentsMin.z);
    writer->writeDouble(11, ent->extentsMax.x);
    writer->writeDouble(21, ent->extentsMax.y);
    writer->writeDouble(31, ent->extentsMax.z);
    writer->writeDouble(12, ent->ucsOrigin.x);
    writer->writeDouble(22, ent->ucsOrigin.y);
    writer->writeDouble(32, ent->ucsOrigin.z);
    writer->writeDouble(210, ent->ucsXDirection.x);
    writer->writeDouble(220, ent->ucsXDirection.y);
    writer->writeDouble(230, ent->ucsXDirection.z);
    writer->writeDouble(211, ent->ucsYDirection.x);
    writer->writeDouble(221, ent->ucsYDirection.y);
    writer->writeDouble(231, ent->ucsYDirection.z);
    writer->writeDouble(212, ent->ucsZDirection.x);
    writer->writeDouble(222, ent->ucsZDirection.y);
    writer->writeDouble(232, ent->ucsZDirection.z);
    writer->writeBool(290, ent->isLocked);
    writer->writeString(330, toHexStr(definitionHandle));
    writer->writeString(360, toHexStr(reactorHandle));
    writer->writeUtf8String(1, ent->name);
    writer->writeBool(291, ent->showIntensity);
    writer->writeInt16(71, ent->stylizationType);
    writer->writeUtf8String(1, ent->intensityColorScheme);
    writer->writeUtf8String(1, ent->currentColorScheme);
    writer->writeUtf8String(1, ent->classificationColorScheme);
    writer->writeDouble(40, ent->elevationMin);
    writer->writeDouble(41, ent->elevationMax);
    writer->writeInt32(90, static_cast<std::int32_t>(ent->intensityMin));
    writer->writeInt32(91, static_cast<std::int32_t>(ent->intensityMax));
    writer->writeInt16(71, ent->intensityOutOfRangeBehavior);
    writer->writeInt16(72, ent->elevationOutOfRangeBehavior);
    writer->writeBool(292, ent->elevationApplyToFixedRange);
    writer->writeBool(293, ent->intensityAsGradient);
    writer->writeBool(294, ent->elevationAsGradient);
    writer->writeBool(295, ent->showCropping);
    writer->writeInt32(92, ent->croppingCount);
    if (ent->croppingCount == 0) {
        writer->writeInt32(93, ent->unknownInt0);
    writer->writeInt32(93, ent->unknownInt1);
    }
    for (const DRW_PointCloudExCropping& cropping : ent->croppings) {
        writer->writeInt16(280, cropping.type);
        writer->writeBool(290, cropping.isInside);
        writer->writeBool(290, cropping.isInverted);
        writer->writeDouble(13, cropping.cropPlane.x);
        writer->writeDouble(23, cropping.cropPlane.y);
        writer->writeDouble(33, cropping.cropPlane.z);
        writer->writeDouble(213, cropping.cropXDirection.x);
        writer->writeDouble(223, cropping.cropXDirection.y);
        writer->writeDouble(233, cropping.cropXDirection.z);
        writer->writeDouble(213, cropping.cropYDirection.x);
        writer->writeDouble(223, cropping.cropYDirection.y);
        writer->writeDouble(233, cropping.cropYDirection.z);
        writer->writeInt32(93, cropping.pointCount);
        for (const DRW_Coord& point : cropping.points) {
            writer->writeDouble(13, point.x);
            writer->writeDouble(23, point.y);
            writer->writeDouble(33, point.z);
        }
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}

bool dxfRW::writePointCloudDef(DRW_PointCloudDef *ent) {
    if (!preflightTableEntry(ent))
        return false;
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("POINTCLOUDDEFINITION");

    const char *recordName = "POINTCLOUDDEFINITION";
    const char *subclassName = "AcDbPointCloudDef";
    switch (ent->m_kind) {
    case DRW_PointCloudDef::Definition:
        break;
    case DRW_PointCloudDef::DefinitionEx:
        recordName = "POINTCLOUDDEFINITIONEX";
        subclassName = "AcDbPointCloudDefEx";
        break;
    case DRW_PointCloudDef::Reactor:
        recordName = "POINTCLOUDDEFREACTOR";
        subclassName = "AcDbPointCloudDefReactor";
        break;
    case DRW_PointCloudDef::ReactorEx:
        recordName = "POINTCLOUDDEFREACTOREX";
        subclassName = "AcDbPointCloudDefReactorEx";
        break;
    default:
        m_writeError = true;
        return false;
    }
    if (ent->m_classVersion < 0
        || ent->m_classVersion > DRW_PointCloudDef::kMaxClassVersion
        || ent->m_pointCount > DRW_PointCloudDef::kMaxPointCount) {
        m_writeError = true;
        return false;
    }

    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    if (!reserveDxfObjectRecordHandle(sourceHandle, emittedHandle))
        return false;

    DxfWriterRecordScope record(*writer);
    writer->writeString(0, recordName);
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, subclassName);
    writer->writeInt32(90, ent->m_classVersion);
    if (ent->m_kind == DRW_PointCloudDef::Definition
        || ent->m_kind == DRW_PointCloudDef::DefinitionEx) {
        writer->writeUtf8String(1, ent->m_sourceFilename);
        writer->writeInt16(280, ent->m_isLoaded ? 1 : 0);
        writer->writeInt64(160, static_cast<std::int64_t>(ent->m_pointCount));
        writer->writeDouble(10, ent->m_extentsMin.x);
        writer->writeDouble(20, ent->m_extentsMin.y);
        writer->writeDouble(30, ent->m_extentsMin.z);
        writer->writeDouble(11, ent->m_extentsMax.x);
        writer->writeDouble(21, ent->m_extentsMax.y);
        writer->writeDouble(31, ent->m_extentsMax.z);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return commitDxfObjectRecord(record, state, sourceHandle, emittedHandle);
}

bool dxfRW::writeNavisworksModelDef(DRW_NavisworksModelDef *ent) {
    if (!preflightTableEntry(ent))
        return false;
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("NAVISWORKSMODELDEF");
    if (ent->m_flags < 0 || ent->m_flags > DRW_NavisworksModelDef::kMaxFlags
        || ent->m_path.size() > DRW_NavisworksModelDef::kMaxPathLength) {
        m_writeError = true;
        return false;
    }
    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (!reserveDxfObjectRecordHandle(sourceHandle, emittedHandle))
        return false;
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "NAVISWORKSMODELDEF");
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbNavisworksModelDef");
    writer->writeInt16(70, static_cast<std::int16_t>(ent->m_flags));
    writer->writeUtf8String(1, ent->m_path);
    writer->writeBool(290, ent->m_status);
    writer->writeDouble(10, ent->m_minExtent.x);
    writer->writeDouble(20, ent->m_minExtent.y);
    writer->writeDouble(30, ent->m_minExtent.z);
    writer->writeDouble(11, ent->m_maxExtent.x);
    writer->writeDouble(21, ent->m_maxExtent.y);
    writer->writeDouble(31, ent->m_maxExtent.z);
    writer->writeBool(291, ent->m_hostDrawingVisibility);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return commitDxfObjectRecord(record, state, sourceHandle, emittedHandle);
}

bool dxfRW::writePointCloudColorMap(DRW_PointCloudColorMap *ent) {
    if (!preflightTableEntry(ent))
        return false;
    if (version <= DRW::AC1009)
        return rejectUnsupportedDxfWrite("POINTCLOUDCOLORMAP");
    if (ent->m_classVersion < 0
        || ent->m_classVersion > DRW_PointCloudColorMap::kMaxClassVersion
        || ent->m_colorRamps.size() > DRW_PointCloudColorMap::kMaxRamps
        || ent->m_classificationColorRamps.size() > DRW_PointCloudColorMap::kMaxRamps
        || ent->m_colorRampCount != ent->m_colorRamps.size()
        || ent->m_classificationColorRampCount
               != ent->m_classificationColorRamps.size())
    {
        m_writeError = true;
        return false;
    }
    const auto validScheme = [](const UTF8STRING& scheme) {
        return scheme.size() <= DRW_PointCloudColorMap::kMaxColorSchemeLength;
    };
    if (!validScheme(ent->m_defaultIntensityColorScheme)
        || !validScheme(ent->m_defaultElevationColorScheme)
        || !validScheme(ent->m_defaultClassificationColorScheme)) {
        m_writeError = true;
        return false;
    }

    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t emittedHandle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (!drw_detail::validDxfObjectHandle(sourceHandle, emittedHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    if (!reserveDxfObjectRecordHandle(sourceHandle, emittedHandle))
        return false;
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "POINTCLOUDCOLORMAP");
    writer->writeString(5, toHexStr(emittedHandle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbPointCloudColorMap");
    writer->writeInt32(90, ent->m_classVersion);
    writer->writeUtf8String(1, ent->m_defaultIntensityColorScheme);
    writer->writeUtf8String(1, ent->m_defaultElevationColorScheme);
    writer->writeUtf8String(1, ent->m_defaultClassificationColorScheme);
    const auto writeRamps = [&](const std::vector<DRW_PointCloudColorMapRamp>& ramps) {
        for (const auto& ramp : ramps) {
            if (ramp.m_classVersion < 0
                || ramp.m_classVersion > DRW_PointCloudColorMap::kMaxClassVersion
                || ramp.m_rampCount < ramp.m_colorSchemes.size()
                || ramp.m_rampCount > DRW_PointCloudColorMap::kMaxColorsPerRamp)
            {
                m_writeError = true;
                return false;
            }
            writer->writeInt32(91, static_cast<std::int32_t>(ramp.m_rampCount));
            writer->writeInt32(90, ramp.m_classVersion);
            for (const UTF8STRING& scheme : ramp.m_colorSchemes) {
                if (!validScheme(scheme)) {
                    m_writeError = true;
                    return false;
                }
                writer->writeUtf8String(1, scheme);
            }
        }
        return true;
    };
    if (!writeRamps(ent->m_colorRamps))
        return false;
    if (!ent->m_classificationColorRamps.empty()) {
        writer->writeInt16(70, 1);
        if (!writeRamps(ent->m_classificationColorRamps))
            return false;
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return commitDxfObjectRecord(record, state, sourceHandle, emittedHandle);
}

bool dxfRW::writeNavisworksModel(DRW_NavisworksModel *ent) {
    if (!preflightEntity(ent))
        return false;
    if (version < DRW::AC1015)
        return rejectUnsupportedDxfWrite("NAVISWORKSMODEL");
    if (!std::isfinite(ent->unitFactor)
        || !std::all_of(ent->transform.begin(), ent->transform.end(),
                        [](double value) { return std::isfinite(value); })) {
        m_writeError = true;
        return false;
    }
    std::uint32_t definitionHandle = 0u;
    if (ent->definitionHandle != 0u) {
        definitionHandle = m_referenceResolver
            ? resolveReference(ent->definitionHandle)
            : remapObjectHandle(ent->definitionHandle);
    }
    EntityRecordScope scope(*this, ent);
    writer->writeString(0, "NAVISWORKSMODEL");
    if (!writeEntity(ent))
        return false;
    writer->writeString(100, "AcDbNavisworksModel");
    writer->writeInt16(70, ent->flags);
    if (definitionHandle != 0u)
        writer->writeString(340, toHexStr(definitionHandle));
    for (double value : ent->transform)
        writer->writeDouble(40, value);
    writer->writeDouble(40, ent->unitFactor);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    return !writer->hasWriteError();
}
