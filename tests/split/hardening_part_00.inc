#line 1 "tests/hardening_tests.cpp"
#include <array>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "drw_acis.h"
#include "drw_base.h"
#include "drw_datastorage.h"
#include "intern/dwgsafety.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgreader15.h"
#include "intern/dwgreader27.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "intern/proxygraphicdecoder.h"
#define private public
#include "libdxfrw.h"
#undef private
#include "libdwgr.h"

class DxfAcisCarrierTestAccess {
public:
    static std::size_t retainedBytes(const DRW_Entity& entity) noexcept {
        return entity.m_dxfRetainedStringLease != nullptr
            ? entity.m_dxfRetainedStringLease->bytes() : 0u;
    }
};

class DwgModelerHistoryFieldTestAccess {
public:
    static bool parse(DRW::Version version, dwgBuffer& buffer,
                      std::uint64_t endBit, bool& present,
                      dwgHandle& field, DRW_DwgSubrecordRange& span) {
        return DRW_ModelerGeometry::parseDwgHistoryHandleField(
            version, buffer, endBit, present, field, span);
    }
};

class DRW_AcShHistoryTestAccess {
public:
    static bool parseSweepActionBody(
        DRW::Version version, dwgBuffer& buffer, std::uint32_t bodyEndBit,
        DRW_AcShHistoryObject::SweepActionBodyCapture& output,
        std::uint64_t& parsedEndBit) {
        return DRW_AcShHistoryObject::parseSweepActionBody(
            version, &buffer, bodyEndBit, output, parsedEndBit);
    }
};

namespace {

struct TestContext {
    int failures {0};

    void expect(bool condition, const char* label) {
        expect(condition, std::string(label));
    }

    void expect(bool condition, const std::string& label) {
        if (!condition) {
            ++failures;
            std::cerr << "FAIL: " << label << '\n';
        }
    }
};

// Expose the protected DXF record hooks for parser-state copy regressions.
// These wrappers stay local to the hardening executable and do not alter the
// installed API surface.
class ExposedText : public DRW_Text {
public:
    using DRW_Text::parseCode;
};

class ExposedAttrib : public DRW_Attrib {
public:
    using DRW_Attrib::parseCode;
};

class ExposedAttdef : public DRW_Attdef {
public:
    using DRW_Attdef::parseCode;
};

class ExposedLType : public DRW_LType {
public:
    using DRW_LType::parseCode;
    using DRW_LType::validateDxf;
};

class ExposedHeader : public DRW_Header {
public:
    using DRW_Header::parseCode;
    using DRW_Header::encodeDwg;
};

class ExposedMLineStyle : public DRW_MLineStyle {
public:
    using DRW_MLineStyle::parseCode;
};

class ExposedMLeaderStyle : public DRW_MLeaderStyle {
public:
    using DRW_MLeaderStyle::parseCode;
};

class ExposedVisualStyle : public DRW_VisualStyle {
public:
    using DRW_VisualStyle::parseCode;
};

class ExposedHelix : public DRW_Helix {
public:
    using DRW_Helix::parseCode;
};

class ExposedGroup : public DRW_Group {
public:
    using DRW_Group::parseCode;
};

class ExposedPlotSettings : public DRW_PlotSettings {
public:
    using DRW_PlotSettings::parseCode;
};

class ExposedTextstyle : public DRW_Textstyle {
public:
    using DRW_Textstyle::parseCode;
};

class ExposedDimstyle : public DRW_Dimstyle {
public:
    using DRW_Dimstyle::parseCode;
};

class ExposedImageDef : public DRW_ImageDef {
public:
    using DRW_ImageDef::parseCode;
};

class ExposedDbColor : public DRW_DbColor {
public:
    using DRW_DbColor::parseCode;
};

class ExposedMaterial : public DRW_Material {
public:
    using DRW_Material::parseCode;
};

class ExposedUnderlayDefinition : public DRW_UnderlayDefinition {
public:
    using DRW_UnderlayDefinition::parseCode;
};

class ExposedScale : public DRW_Scale {
public:
    using DRW_Scale::parseCode;
    using DRW_TableEntry::reset;
};

class ExposedPointCloudDef : public DRW_PointCloudDef {
public:
    using DRW_PointCloudDef::parseCode;
};

class ExposedPoint : public DRW_Point {
public:
    using DRW_Point::parseCode;
};

class ExposedGeoPositionMarker : public DRW_GeoPositionMarker {
public:
    using DRW_GeoPositionMarker::parseCode;
    using DRW_GeoPositionMarker::resetDwgState;
};

class ExposedLWPolyline : public DRW_LWPolyline {
public:
    using DRW_LWPolyline::parseCode;
};

class ExposedLeader : public DRW_Leader {
public:
    using DRW_Leader::parseCode;
    using DRW_Leader::resetDwgState;
    using DRW_Leader::validateDxf;
};

class ExposedMLine : public DRW_MLine {
public:
    using DRW_MLine::parseCode;
};

class ExposedMText : public DRW_MText {
public:
    using DRW_MText::parseCode;
    using DRW_MText::updateAngle;
    using DRW_MText::resetDwgState;
};

class ExposedTable : public DRW_Table {
public:
    using DRW_Table::parseCode;
    using DRW_Table::resetDwgState;
};

class ExposedMesh : public DRW_Mesh {
public:
    using DRW_Mesh::parseCode;
    using DRW_Mesh::encodeDwg;
};

class ExposedHatch : public DRW_Hatch {
public:
    using DRW_Hatch::parseCode;
};

class ExposedMPolygon : public DRW_MPolygon {
public:
    using DRW_MPolygon::parseCode;
};

class ExposedNavisworksModel : public DRW_NavisworksModel {
public:
    using DRW_NavisworksModel::parseCode;
};

class ExposedPointCloud : public DRW_PointCloud {
public:
    using DRW_PointCloud::parseCode;
    using DRW_PointCloud::finalizeDxf;
    using DRW_PointCloud::resetDwgState;
};

class ExposedPointCloudEx : public DRW_PointCloudEx {
public:
    using DRW_PointCloudEx::parseCode;
    using DRW_PointCloudEx::finalizeDxf;
    using DRW_PointCloudEx::resetDwgState;
};

class ExposedNurbsSurface : public DRW_NurbsSurface {
public:
    using DRW_NurbsSurface::parseCode;
    using DRW_NurbsSurface::finalizeDxf;
};

class ExposedRevolvedSurface : public DRW_RevolvedSurface {
public:
    using DRW_RevolvedSurface::parseCode;
    using DRW_RevolvedSurface::finalizeDxf;
};

class ExposedExtrudedSurface : public DRW_ExtrudedSurface {
public:
    using DRW_ExtrudedSurface::parseCode;
    using DRW_ExtrudedSurface::finalizeDxf;
};

class ExposedSweptSurface : public DRW_SweptSurface {
public:
    using DRW_SweptSurface::parseCode;
    using DRW_SweptSurface::finalizeDxf;
};

class ExposedLoftedSurface : public DRW_LoftedSurface {
public:
    using DRW_LoftedSurface::parseCode;
    using DRW_LoftedSurface::finalizeDxf;
};

class ExposedImage : public DRW_Image {
public:
    using DRW_Image::parseCode;
};

class ExposedSectionObject : public DRW_SectionObject {
public:
    using DRW_SectionObject::parseCode;
    using DRW_SectionObject::resetDwgState;
};

class ExposedShape final : public DRW_Shape {
public:
    using DRW_Shape::parseCode;
    using DRW_Shape::resetDwgState;
};

class ExposedOle2Frame : public DRW_Ole2Frame {
public:
    using DRW_Ole2Frame::parseCode;
};

class ExposedOleFrame : public DRW_OleFrame {
public:
    using DRW_OleFrame::parseCode;
};

class ExposedBreakData : public DRW_BreakData {
public:
    using DRW_BreakData::parseCode;
};

class ExposedDictionary : public DRW_Dictionary {
public:
    using DRW_Dictionary::parseCode;
};

class ExposedDictionaryWithDefault : public DRW_DictionaryWithDefault {
public:
    using DRW_DictionaryWithDefault::parseCode;
};

class ExposedXRecord : public DRW_XRecord {
public:
    using DRW_XRecord::parseCode;
};

class ExposedSortEntsTable : public DRW_SortEntsTable {
public:
    using DRW_SortEntsTable::parseCode;
};

class ExposedIndex : public DRW_Index {
public:
    using DRW_Index::parseCode;
};

class ExposedIdBuffer : public DRW_IDBuffer {
public:
    using DRW_IDBuffer::parseCode;
};

class ExposedLayerIndex : public DRW_LayerIndex {
public:
    using DRW_LayerIndex::parseCode;
    using DRW_LayerIndex::finalizeDxf;
};

class ExposedSpatialIndex : public DRW_SpatialIndex {
public:
    using DRW_SpatialIndex::parseCode;
};

class ExposedLightList : public DRW_LightList {
public:
    using DRW_LightList::parseCode;
};

class ExposedGeoMapImage : public DRW_GeoMapImage {
public:
    using DRW_GeoMapImage::parseCode;
};

class ExposedDataLink : public DRW_DataLink {
public:
    using DRW_DataLink::parseCode;
};

class ExposedGeoData : public DRW_GeoData {
public:
    using DRW_GeoData::parseCode;
};

class ExposedSpatialFilter : public DRW_SpatialFilter {
public:
    using DRW_SpatialFilter::parseCode;
};

class ExposedEvaluationGraph : public DRW_EvaluationGraph {
public:
    using DRW_EvaluationGraph::parseCode;
    using DRW_EvaluationGraph::finalizeDxf;
};

class ExposedDimensionAssociation : public DRW_DimensionAssociation {
public:
    using DRW_DimensionAssociation::parseCode;
    using DRW_DimensionAssociation::encodeDwg;
};

class ExposedPointCloudColorMap : public DRW_PointCloudColorMap {
public:
    using DRW_PointCloudColorMap::parseCode;
};

class ExposedSunStudy : public DRW_SunStudy {
public:
    using DRW_SunStudy::parseCode;
};

class ExposedVport : public DRW_Vport {
public:
    using DRW_Vport::parseCode;
};

class ExposedView : public DRW_View {
public:
    using DRW_View::parseCode;
};

class ExposedMotionPath : public DRW_MotionPath {
public:
    using DRW_MotionPath::parseCode;
};

class ExposedCurvePath : public DRW_CurvePath {
public:
    using DRW_CurvePath::parseCode;
};

class ExposedPointPath : public DRW_PointPath {
public:
    using DRW_PointPath::parseCode;
};

class ExposedPartialViewingIndex : public DRW_PartialViewingIndex {
public:
    using DRW_PartialViewingIndex::parseCode;
    using DRW_PartialViewingIndex::finalizeDxf;
};

class ExposedSection : public DRW_Section {
public:
    using DRW_Section::parseCode;
};

class ExposedBackground : public DRW_Background {
public:
    using DRW_Background::parseCode;
};

class ExposedNavisworksModelDef : public DRW_NavisworksModelDef {
public:
    using DRW_NavisworksModelDef::parseCode;
};

class ExposedLayout : public DRW_Layout {
public:
    using DRW_Layout::parseCode;
};

class ExposedDetailViewStyle : public DRW_DetailViewStyle {
public:
    using DRW_DetailViewStyle::parseCode;
};

class ExposedSectionViewStyle : public DRW_SectionViewStyle {
public:
    using DRW_SectionViewStyle::parseCode;
};

class ExposedAssociativeObject : public DRW_AssociativeObject {
public:
    using DRW_AssociativeObject::DRW_AssociativeObject;
    using DRW_AssociativeObject::parseCode;
};

template <typename Entity>
bool parseDxfRecords(Entity& entity, const std::string& source) {
    std::stringstream records(source);
    std::unique_ptr<dxfReader> reader =
        std::make_unique<dxfReaderAscii>(&records);
    int code = 0;
    bool ok = true;
    while (reader->readRec(&code))
        ok = entity.parseCode(code, reader) && ok;
    return ok;
}

void testDxfEntitySpaceRawValidation(TestContext& t) {
    ExposedAttrib parsed;
    parsed.space = DRW::PaperSpace;
    t.expect(!parseDxfRecords(parsed, "67\n2\n")
                 && parsed.space == DRW::PaperSpace,
             "typed entity rejects invalid raw space before enum conversion");
}

template <typename Entity>
bool parseGeneratedDxfUntilFollowing(Entity& entity,
                                    const std::string& source,
                                    bool binary) {
    std::istringstream records(source, std::ios::in | std::ios::binary);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&records))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&records));
    reader->setVersion("AC1024", true);
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0)
            return reader->getRawValue() == "FOLLOWING";
        if (!entity.parseCode(code, reader))
            return false;
    }
    return false;
}

void testAssociativePersistentSubentityRawOnly(TestContext& t) {
    const std::string records =
        "330\n20\n100\nAcDbPersSubentManager\n90\n7\n330\nA1\n";
    ExposedAssociativeObject source("ACDBPERSSUBENTMANAGER");
    t.expect(parseDxfRecords(source, records)
                 && source.parentHandle == 0x20u
                 && source.m_classVersion == 0u
                 && source.m_persistentSubentityCount == 0u
                 && source.m_persistentSubentityHandles.empty()
                 && source.m_persistentSteps.empty()
                 && source.m_persistentSubentityIds.empty(),
             "unresolved PERSUBENTMGR DXF body stays untyped and preserves owner");

    ExposedAssociativeObject copied(source);
    t.expect(parseDxfRecords(copied, "330\nA2\n")
                 && copied.parentHandle == 0xA2u
                 && copied.m_persistentSubentityHandles.empty(),
             "PERSUBENTMGR copy clears opaque-body parser state");

    ExposedAssociativeObject assigned;
    assigned = source;
    t.expect(parseDxfRecords(assigned, "330\nA3\n")
                 && assigned.parentHandle == 0xA3u
                 && assigned.m_persistentSubentityHandles.empty(),
             "PERSUBENTMGR assignment clears opaque-body parser state");
}

void testImageAdjustmentCarrierDomains(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (int field = 0; field != 3; ++field) {
            for (const int value : {-1, 0, 100, 101, 255, 256}) {
                DRW_Image carrier;
                int& shared = field == 0 ? carrier.brightness
                    : field == 1 ? carrier.contrast : carrier.fade;
                shared = value;
                t.expect(carrier.validatePayloadFields() == (value >= 0 && value <= 255)
                             && shared == value,
                         "DXF admission does not narrow or clamp the shared DWG byte carrier");
                std::stringstream stream(std::ios::in | std::ios::out | std::ios::binary);
                std::unique_ptr<dxfWriter> output = binary
                    ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
                    : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
                t.expect(output->writeInt16(281 + field, value), "raster parser control emits an I16 tag");
                output.reset();
                stream.seekg(0);
                std::unique_ptr<dxfReader> input = binary
                    ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
                    : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
                ExposedImage image;
                int& parsed = field == 0 ? image.brightness
                    : field == 1 ? image.contrast : image.fade;
                const int initial = parsed;
                int code = 0;
                const bool valid = value >= 0 && value <= 100;
                t.expect(input->readRec(&code) && code == 281 + field
                             && image.parseCode(code, input) == valid
                             && parsed == (valid ? value : initial),
                         "unchanged ASCII/binary DXF reader accepts only 0..100 without partial assignment");
            }
        }
    }
}

std::string makeSpatialFilterDxfSource(bool clipFront, bool clipBack,
                                      std::size_t code40Count = 0u,
                                      std::int32_t declaredPointCount = 2,
                                      const std::vector<DRW_Coord>& boundary = {}) {
    if (code40Count == 0u)
        code40Count = clipFront ? 25u : 24u;
    std::ostringstream records;
    records << "70\n" << declaredPointCount << "\n";
    if (boundary.empty()) {
        records << "10\n1.25\n20\n-2.5\n"
                << "10\n4.75\n20\n6.5\n";
    } else {
        for (const DRW_Coord& point : boundary)
            records << "10\n" << point.x << "\n20\n" << point.y << "\n";
    }
    records << "210\n0\n220\n0\n230\n1\n"
            << "11\n3\n21\n4\n31\n5\n"
            << "71\n1\n72\n" << (clipFront ? 1 : 0) << "\n";
    if (clipFront)
        records << "40\n-7.25\n";
    records << "73\n" << (clipBack ? 1 : 0) << "\n";
    if (clipBack)
        records << "41\n8.5\n";
    std::size_t emitted40 = clipFront ? 1u : 0u;
    while (emitted40 < code40Count) {
        records << "40\n" << (100.0 + static_cast<double>(emitted40)) << "\n";
        ++emitted40;
    }
    return records.str();
}

void testSectionSettingsDxfColorCode(TestContext& t) {
    ExposedSection documented;
    documented.m_kind = DRW_Section::Settings;
    const bool documentedParsed = parseDxfRecords(
        documented,
        "100\nAcDbSectionSettings\n1\nSectionTypeSettings\n"
        "90\n1\n91\n0\n92\n0\n93\n1\n"
        "2\nSectionGeometrySettings\n90\n1\n91\n1\n92\n0\n"
        "63\n42\n3\nSectionGeometrySettingsEnd\n");
    t.expect(documentedParsed && documented.m_types.size() == 1u
                 && documented.m_types.front().m_geometry.size() == 1u
                 && documented.m_types.front().m_geometry.front().m_color == 42,
             "SECTION_SETTINGS parses Autodesk's documented group-63 color");

    ExposedSection legacy;
    legacy.m_kind = DRW_Section::Settings;
    const bool legacyParsed = parseDxfRecords(
        legacy,
        "100\nAcDbSectionSettings\n1\nSectionTypeSettings\n"
        "90\n1\n91\n0\n92\n0\n93\n1\n"
        "2\nSectionGeometrySettings\n90\n1\n91\n1\n92\n0\n"
        "62\n43\n3\nSectionGeometrySettingsEnd\n");
    t.expect(legacyParsed && legacy.m_types.size() == 1u
                 && legacy.m_types.front().m_geometry.size() == 1u
                 && legacy.m_types.front().m_geometry.front().m_color == 43,
             "SECTION_SETTINGS continues to read legacy local group-62 spelling");
}

void testSpatialFilterDxfValidation(TestContext& t) {
    for (const bool clipFront : {false, true}) {
        for (const bool clipBack : {false, true}) {
            ExposedSpatialFilter parsed;
            const std::string source = makeSpatialFilterDxfSource(
                clipFront, clipBack);
            t.expect(parseDxfRecords(parsed, source)
                         && parsed.hasValidDxfFields()
                         && parsed.hasValidDxfSourceFields()
                         && parsed.m_boundaryPoints.size() == 2u
                         && parsed.m_inverseInsertTransform.size() == 12u
                         && parsed.m_insertTransform.size() == 12u
                         && parsed.m_clipFrontPlane == clipFront
                         && parsed.m_clipBackPlane == clipBack
                         && parsed.m_frontDistance == (clipFront ? -7.25 : 0.0)
                         && parsed.m_backDistance == (clipBack ? 8.5 : 0.0),
                     "SPATIAL_FILTER accepts exact conditional matrix and plane layouts");
        }
    }

    ExposedSpatialFilter partialMatrix;
    t.expect(parseDxfRecords(partialMatrix,
                             makeSpatialFilterDxfSource(false, false, 23u))
                 && !partialMatrix.hasValidDxfSourceFields(),
             "SPATIAL_FILTER rejects an incomplete 23-value matrix stream");
    ExposedSpatialFilter missingFrontDistance;
    t.expect(parseDxfRecords(missingFrontDistance,
                             makeSpatialFilterDxfSource(true, false, 24u))
                 && !missingFrontDistance.hasValidDxfSourceFields(),
             "SPATIAL_FILTER requires the front distance plus both matrices");
    ExposedSpatialFilter unexpectedFrontDistance;
    t.expect(parseDxfRecords(unexpectedFrontDistance,
                             makeSpatialFilterDxfSource(false, false, 25u))
                 && !unexpectedFrontDistance.hasValidDxfSourceFields(),
             "SPATIAL_FILTER rejects an unflagged extra group-40 value");
    ExposedSpatialFilter mismatchedPointCount;
    t.expect(parseDxfRecords(mismatchedPointCount,
                             makeSpatialFilterDxfSource(false, false, 24u, 3))
                 && !mismatchedPointCount.hasValidDxfSourceFields(),
             "SPATIAL_FILTER rejects a declared point-count mismatch");
    ExposedSpatialFilter missingPointY;
    t.expect(parseDxfRecords(missingPointY,
                             "70\n2\n10\n1\n10\n2\n20\n3\n")
                 && !missingPointY.hasValidDxfSourceFields(),
             "SPATIAL_FILTER rejects a boundary point with no Y coordinate");
    ExposedSpatialFilter duplicatePointY;
    t.expect(!parseDxfRecords(duplicatePointY, "10\n1\n20\n2\n20\n3\n"),
             "SPATIAL_FILTER rejects duplicate point-Y tags");
    ExposedSpatialFilter duplicatePointCount;
    t.expect(!parseDxfRecords(duplicatePointCount,
                              "70\n2\n70\n2\n"),
             "SPATIAL_FILTER rejects a duplicate group-70 point count");
    for (const int flagCode : {71, 72, 73}) {
        ExposedSpatialFilter nonBooleanFlag;
        const std::string invalidFlag = std::to_string(flagCode) + "\n2\n";
        t.expect(!parseDxfRecords(nonBooleanFlag, invalidFlag),
                 "SPATIAL_FILTER accepts only Boolean clip/display flags");
    }
    ExposedSpatialFilter missingBackDistance;
    std::string missingBackSource = makeSpatialFilterDxfSource(false, false);
    const std::size_t backFlag = missingBackSource.find("73\n0\n");
    if (backFlag != std::string::npos)
        missingBackSource.replace(backFlag, 5u, "73\n1\n");
    t.expect(backFlag != std::string::npos
                 && parseDxfRecords(missingBackDistance, missingBackSource)
                 && !missingBackDistance.hasValidDxfSourceFields(),
             "SPATIAL_FILTER source-field validation requires paired back state");

    const std::vector<DRW_Coord> concaveBoundary = {
        {0.0, 0.0, 0.0}, {5.0, 0.0, 0.0}, {5.0, 5.0, 0.0},
        {2.5, 2.0, 0.0}, {0.0, 5.0, 0.0}};
    ExposedSpatialFilter parsedConcave;
    t.expect(parseDxfRecords(parsedConcave,
                             makeSpatialFilterDxfSource(
                                 false, false, 24u, 5, concaveBoundary))
                 && parsedConcave.hasValidDxfSourceFields(),
             "SPATIAL_FILTER accepts a simple concave clipping polygon");

    const std::vector<DRW_Coord> closedConcaveBoundary = {
        {0.0, 0.0, 0.0}, {5.0, 0.0, 0.0}, {5.0, 5.0, 0.0},
        {2.5, 2.0, 0.0}, {0.0, 5.0, 0.0}, {0.0, 0.0, 0.0}};
    ExposedSpatialFilter parsedClosedConcave;
    t.expect(parseDxfRecords(parsedClosedConcave,
                             makeSpatialFilterDxfSource(
                                 false, false, 24u, 6,
                                 closedConcaveBoundary))
                 && parsedClosedConcave.hasValidDxfSourceFields(),
             "SPATIAL_FILTER accepts a simple explicitly closed polygon");

    const std::vector<DRW_Coord> crossingBoundary = {
        {0.0, 0.0, 0.0}, {5.0, 5.0, 0.0},
        {0.0, 5.0, 0.0}, {5.0, 0.0, 0.0}};
    ExposedSpatialFilter parsedCrossing;
    t.expect(parseDxfRecords(parsedCrossing,
                             makeSpatialFilterDxfSource(
                                 false, false, 24u, 4, crossingBoundary))
                 && !parsedCrossing.hasValidDxfSourceFields(),
             "SPATIAL_FILTER source-field validation rejects a self-intersecting polygon");

    const std::vector<DRW_Coord> overlappingAdjacentEdges = {
        {0.0, 0.0, 0.0}, {4.0, 0.0, 0.0},
        {2.0, 0.0, 0.0}, {2.0, 3.0, 0.0}};
    DRW_SpatialFilter overlappingBoundary;
    overlappingBoundary.m_boundaryPoints = overlappingAdjacentEdges;
    overlappingBoundary.m_inverseInsertTransform.resize(12u);
    overlappingBoundary.m_insertTransform.resize(12u);
    t.expect(!overlappingBoundary.hasValidDxfFields(),
             "SPATIAL_FILTER rejects adjacent polygon edges that retrace");

    DRW_SpatialFilter validTyped;
    validTyped.m_boundaryPoints = {{1.25, -2.5, 0.0}, {4.75, 6.5, 0.0}};
    validTyped.m_inverseInsertTransform.resize(12u);
    validTyped.m_insertTransform.resize(12u);
    for (std::size_t i = 0; i < 12u; ++i) {
        validTyped.m_inverseInsertTransform[i] = 100.0 + i;
        validTyped.m_insertTransform[i] = 200.0 + i;
    }
    t.expect(validTyped.hasValidDxfFields(),
             "SPATIAL_FILTER typed writer admission accepts complete matrices");
    validTyped.m_boundaryPoints = concaveBoundary;
    t.expect(validTyped.hasValidDxfFields(),
             "SPATIAL_FILTER typed writer admission accepts a simple concave polygon");
    validTyped.m_boundaryPoints = crossingBoundary;
    t.expect(!validTyped.hasValidDxfFields(),
             "SPATIAL_FILTER typed writer admission rejects self-intersection");
    validTyped.m_boundaryPoints = {{1.25, -2.5, 0.0}, {4.75, 6.5, 0.0}};
    validTyped.m_inverseInsertTransform.pop_back();
    t.expect(!validTyped.hasValidDxfFields(),
             "SPATIAL_FILTER typed writer admission rejects a short matrix");
    validTyped.m_inverseInsertTransform.push_back(111.0);
    validTyped.m_insertTransform[0] = std::numeric_limits<double>::infinity();
    t.expect(!validTyped.hasValidDxfFields(),
             "SPATIAL_FILTER typed writer admission rejects non-finite matrices");
    validTyped.m_insertTransform[0] = 200.0;
    validTyped.m_boundaryPoints[0].z = 1.0;
    t.expect(!validTyped.hasValidDxfFields(),
             "SPATIAL_FILTER typed writer admission requires a 2D boundary path");

    for (const bool binary : {false, true}) {
        for (const bool clipFront : {false, true}) {
            for (const bool clipBack : {false, true}) {
                std::ostringstream output(std::ios::out | std::ios::binary);
                dxfRW codec(nullptr);
                codec.version = DRW::AC1027;
                codec.binFile = binary;
                codec.writer = binary
                    ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                    : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
                codec.writer->setVersion("AC1027", true);
                DRW_SpatialFilter value;
                value.handle = 0x701u;
                value.parentHandle = 0x2u;
                value.m_boundaryPoints = {{1.25, -2.5, 0.0}, {4.75, 6.5, 0.0}};
                value.m_clipFrontPlane = clipFront;
                value.m_clipBackPlane = clipBack;
                value.m_frontDistance = -7.25;
                value.m_backDistance = 8.5;
                for (std::size_t i = 0; i < 12u; ++i) {
                    value.m_inverseInsertTransform.push_back(100.0 + i);
                    value.m_insertTransform.push_back(200.0 + i);
                }
                const bool written = codec.writeSpatialFilter(&value);
                t.expect(written && !codec.writer->hasWriteError(),
                         "SPATIAL_FILTER typed writer emits valid ASCII/Binary records");
                if (!written)
                    continue;
                std::istringstream input(output.str(),
                                         std::ios::in | std::ios::binary);
                std::unique_ptr<dxfReader> reader = binary
                    ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                    : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
                std::vector<double> actual40;
                std::vector<double> actual41;
                int code = 0;
                while (reader->readRec(&code)) {
                    if (code == 40)
                        actual40.push_back(reader->getDouble());
                    else if (code == 41)
                        actual41.push_back(reader->getDouble());
                    else
                        static_cast<void>(reader->getRawValue());
                }
                std::vector<double> expected40;
                if (clipFront)
                    expected40.push_back(-7.25);
                for (std::size_t i = 0; i < 12u; ++i)
                    expected40.push_back(100.0 + i);
                for (std::size_t i = 0; i < 12u; ++i)
                    expected40.push_back(200.0 + i);
                t.expect(actual40 == expected40
                             && actual41 == (clipBack
                                 ? std::vector<double>{8.5}
                                 : std::vector<double>{}),
                         "SPATIAL_FILTER writer preserves exact matrix order and conditional distances");
            }
        }

        std::ostringstream rejected(std::ios::out | std::ios::binary);
        dxfRW codec(nullptr);
        codec.version = DRW::AC1027;
        codec.binFile = binary;
        codec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&rejected))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&rejected));
        codec.writer->setVersion("AC1027", true);
        DRW_SpatialFilter invalid;
        invalid.handle = 0x702u;
        invalid.parentHandle = 0x2u;
        invalid.m_boundaryPoints = {{0.0, 0.0, 0.0}, {1.0, 1.0, 0.0}};
        t.expect(!codec.writeSpatialFilter(&invalid) && rejected.str().empty(),
                 "SPATIAL_FILTER writer refuses incomplete matrices before emitting bytes");

        std::ostringstream crossed(std::ios::out | std::ios::binary);
        dxfRW crossedCodec(nullptr);
        crossedCodec.version = DRW::AC1027;
        crossedCodec.binFile = binary;
        crossedCodec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&crossed))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&crossed));
        crossedCodec.writer->setVersion("AC1027", true);
        DRW_SpatialFilter crossedFilter;
        crossedFilter.handle = 0x703u;
        crossedFilter.parentHandle = 0x2u;
        crossedFilter.m_boundaryPoints = crossingBoundary;
        crossedFilter.m_inverseInsertTransform.resize(12u);
        crossedFilter.m_insertTransform.resize(12u);
        t.expect(!crossedCodec.writeSpatialFilter(&crossedFilter)
                     && crossed.str().empty(),
                 "SPATIAL_FILTER writer refuses a self-intersecting polygon atomically");
    }
}

void testHatchBooleanDxfDomain(TestContext& t) {
    const auto parseFlag = [](ExposedHatch& hatch, int code, int value,
                              bool binary) {
        std::ostringstream encoded(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&encoded))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&encoded));
        if (!writer->writeInt16(code, value) || writer->hasWriteError())
            return false;
        writer.reset();
        std::istringstream input(encoded.str(),
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        int parsedCode = 0;
        return reader->readRec(&parsedCode) && parsedCode == code
            && hatch.parseCode(parsedCode, reader);
    };

    for (const bool binary : {false, true}) {
        for (const int code : {70, 71}) {
            for (const int value : {0, 1}) {
                ExposedHatch hatch;
                t.expect(parseFlag(hatch, code, value, binary)
                             && (code == 70 ? hatch.solid : hatch.associative)
                                 == value,
                         "HATCH accepts documented Boolean group values in ASCII/Binary DXF");
            }
            for (const int value : {-1, 2}) {
                ExposedHatch hatch;
                const int prior = code == 70 ? hatch.solid : hatch.associative;
                t.expect(!parseFlag(hatch, code, value, binary)
                             && (code == 70 ? hatch.solid : hatch.associative)
                                 == prior,
                         "HATCH rejects invalid Boolean groups without changing the typed value");
            }
        }
    }

    ExposedMPolygon mpolygon;
    t.expect(parseDxfRecords(mpolygon, "70\n2\n71\n1\n")
                 && mpolygon.dxfVersion == 2 && mpolygon.solid == 1,
             "MPOLYGON retains its distinct group-70 version and group-71 fill meanings");
}

void testHatchPatternDxfDomains(TestContext& t) {
    const auto parseValue = [](ExposedHatch& hatch, int code, int value,
                               bool binary) {
        std::ostringstream encoded(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&encoded))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&encoded));
        writer->setVersion("AC1027", true);
        if (!writer->writeInt16(code, value) || writer->hasWriteError())
            return false;
        writer.reset();
        std::istringstream input(encoded.str(),
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        int parsedCode = 0;
        return reader->readRec(&parsedCode) && parsedCode == code
            && hatch.parseCode(parsedCode, reader);
    };
    const auto fieldValue = [](const ExposedHatch& hatch, int code) {
        return code == 75 ? hatch.hstyle
            : code == 76 ? hatch.hpattern : hatch.doubleflag;
    };
    for (const bool binary : {false, true}) {
        for (const int code : {75, 76, 77}) {
            const int maximum = code == 77 ? 1 : 2;
            for (int value = 0; value <= maximum; ++value) {
                ExposedHatch hatch;
                t.expect(parseValue(hatch, code, value, binary)
                             && fieldValue(hatch, code) == value,
                         "HATCH accepts documented pattern selector values in ASCII/Binary DXF");
            }
            for (const int value : {-1, maximum + 1}) {
                ExposedHatch hatch;
                const int prior = fieldValue(hatch, code);
                t.expect(!parseValue(hatch, code, value, binary)
                             && fieldValue(hatch, code) == prior,
                         "HATCH rejects out-of-domain pattern selectors without mutation");
            }
        }

        const auto writerAccepts = [binary](int invalidCode) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW codec(nullptr);
            codec.version = DRW::AC1027;
            codec.binFile = binary;
            codec.writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            codec.writer->setVersion("AC1027", true);
            DRW_Hatch hatch;
            hatch.handle = 0x711u;
            if (invalidCode == 75)
                hatch.hstyle = 3;
            else if (invalidCode == 76)
                hatch.hpattern = 3;
            else
                hatch.doubleflag = 2;
            return !codec.writeHatch(&hatch) && output.str().empty();
        };
        t.expect(writerAccepts(75),
                 "HATCH writer refuses an out-of-domain style before emitting a record");
        t.expect(writerAccepts(76),
                 "HATCH writer refuses an out-of-domain pattern type before emitting a record");
        t.expect(writerAccepts(77),
                 "HATCH writer refuses an out-of-domain double flag before emitting a record");
    }
}

void testLTypeAlignmentDxfDomain(TestContext& t) {
    const auto parseAlignment = [](ExposedLType& lineType, int value,
                                   bool binary) {
        std::ostringstream encoded(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&encoded))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&encoded));
        writer->setVersion("AC1027", true);
        if (!writer->writeInt16(72, value) || writer->hasWriteError())
            return false;
        writer.reset();
        std::istringstream input(encoded.str(),
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        int code = 0;
        return reader->readRec(&code) && code == 72
            && lineType.parseCode(code, reader);
    };

    for (const bool binary : {false, true}) {
        ExposedLType valid;
        valid.alignment = 64;
        t.expect(parseAlignment(valid, 'A', binary)
                     && valid.alignment == 'A' && valid.validateDxf(),
                 "LTYPE accepts the documented fixed-A alignment in ASCII/Binary DXF");

        for (const int value : {0, 64, 66, 32767}) {
            ExposedLType invalid;
            invalid.alignment = 67;
            t.expect(!parseAlignment(invalid, value, binary)
                         && invalid.alignment == 67,
                     "LTYPE rejects non-A alignment without mutating the typed value");
        }

        const auto writerAccepts = [binary](int alignment) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW codec(nullptr);
            codec.version = DRW::AC1027;
            codec.binFile = binary;
            codec.writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            codec.writer->setVersion("AC1027", true);

            ExposedLType lineType;
            lineType.name = "ALIGNMENT_TEST";
            lineType.alignment = alignment;
            lineType.size = 1;
            lineType.length = 1.0;
            lineType.path.push_back(1.0);
            DRW_LTypeSegment segment;
            segment.length = 1.0;
            lineType.segments.push_back(segment);
            const bool written = codec.writeLineType(&lineType);
            return std::make_pair(written, output.str());
        };

        const auto validWrite = writerAccepts('A');
        t.expect(validWrite.first && !validWrite.second.empty(),
                 "LTYPE writer emits a fixed-A alignment record");
        const auto invalidWrite = writerAccepts(64);
        t.expect(!invalidWrite.first && invalidWrite.second.empty(),
                 "LTYPE writer refuses non-A alignment before emitting bytes");
    }
}

void testLTypeShapeNumberDxfWidth(TestContext& t) {
    const auto makeLineType = [](int shapeNumber) {
        ExposedLType lineType;
        lineType.name = "SHAPE_LIMIT";
        lineType.size = 1;
        lineType.length = 1.0;
        lineType.path.push_back(1.0);
        DRW_LTypeSegment segment;
        segment.length = 1.0;
        segment.shapeFlags = 0x04;
        segment.complexShapeCode = shapeNumber;
        lineType.segments.push_back(segment);
        return lineType;
    };

    const auto parseShapeNumber = [](ExposedLType& lineType, int value,
                                     bool binary) {
        std::ostringstream encoded(std::ios::out | std::ios::binary);
        if (binary) {
            dxfWriterBinary writer(&encoded);
            writer.setVersion("AC1027", true);
            if (!writer.writeInt16(75, value) || writer.hasWriteError())
                return false;
        } else {
            encoded << "75\n" << value << '\n';
        }
        std::istringstream input(encoded.str(),
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        int code = 0;
        return reader->readRec(&code) && code == 75
            && lineType.parseCode(code, reader);
    };

    for (const bool binary : {false, true}) {
        ExposedLType valid = makeLineType(123);
        t.expect(parseShapeNumber(valid, 32767, binary)
                     && valid.segments.back().complexShapeCode == 32767
                     && valid.validateDxf(),
                 "LTYPE accepts the largest signed 16-bit shape number in ASCII/Binary DXF");

        for (const int value : {-1, -32768}) {
            ExposedLType invalid = makeLineType(123);
            t.expect(!parseShapeNumber(invalid, value, binary)
                         && invalid.segments.back().complexShapeCode == 123,
                     "LTYPE rejects negative signed group-75 values without mutation");
        }
        if (!binary) {
            ExposedLType oversized = makeLineType(123);
            t.expect(!parseShapeNumber(oversized, 32768, false)
                         && oversized.segments.back().complexShapeCode == 123,
                     "ASCII LTYPE parser rejects group-75 values beyond signed 16-bit range");
        }

        const auto writerResult = [binary](int shapeNumber) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW codec(nullptr);
            codec.version = DRW::AC1027;
            codec.binFile = binary;
            codec.writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            codec.writer->setVersion("AC1027", true);
            ExposedLType lineType;
            lineType.name = "SHAPE_LIMIT";
            lineType.size = 1;
            lineType.length = 1.0;
            lineType.path.push_back(1.0);
            DRW_LTypeSegment segment;
            segment.length = 1.0;
            segment.shapeFlags = 0x04;
            segment.complexShapeCode = shapeNumber;
            lineType.segments.push_back(segment);
            const bool modelValid = lineType.validateDxf();
            const bool written = codec.writeLineType(&lineType);
            return std::make_tuple(modelValid, written, output.str());
        };
        const auto validWrite = writerResult(32767);
        t.expect(std::get<0>(validWrite) && std::get<1>(validWrite)
                     && !std::get<2>(validWrite).empty(),
                 "LTYPE writer emits the largest signed 16-bit shape number");
        const auto invalidWrite = writerResult(32768);
        t.expect(!std::get<0>(invalidWrite) && !std::get<1>(invalidWrite)
                     && std::get<2>(invalidWrite).empty(),
                 "LTYPE writer refuses an oversized shape number before output");
    }
}

void testLTypeStandardFlagDxfDomain(TestContext& t) {
    const auto parseFlags = [](ExposedLType& lineType, int flags,
                               bool binary) {
        std::ostringstream encoded(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&encoded))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&encoded));
        writer->setVersion("AC1027", true);
        if (!writer->writeInt16(70, flags) || writer->hasWriteError())
            return false;
        writer.reset();
        std::istringstream input(encoded.str(),
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        int code = 0;
        return reader->readRec(&code) && code == 70
            && lineType.parseCode(code, reader);
    };

    const auto makeLineType = [](int flags) {
        ExposedLType lineType;
        lineType.name = "LTYPE_FLAGS_TEST";
        lineType.flags = flags;
        lineType.size = 1;
        lineType.length = 1.0;
        lineType.path.push_back(1.0);
        DRW_LTypeSegment segment;
        segment.length = 1.0;
        lineType.segments.push_back(segment);
        return lineType;
    };

    for (const bool binary : {false, true}) {
        for (const int flags : {0, 0x10, 0x30, 0x40, 0x70}) {
            ExposedLType parsed;
            t.expect(parseFlags(parsed, flags, binary)
                         && parsed.flags == flags,
                     "LTYPE parser retains documented standard flags in ASCII/Binary DXF");
            ExposedLType candidate = makeLineType(flags);
            t.expect(candidate.validateDxf(),
                     "LTYPE admits documented standard flag combinations");
        }
        for (const int flags : {1, 0x20, 0x80, -1}) {
            ExposedLType parsed;
            t.expect(parseFlags(parsed, flags, binary)
                         && parsed.flags == flags,
                     "LTYPE parser preserves unsupported flag values for tolerant reading");
            ExposedLType candidate = makeLineType(flags);
            t.expect(!candidate.validateDxf(),
                     "LTYPE typed validation rejects undocumented or inconsistent flags");
        }

        const auto writeFlags = [binary, &makeLineType](int flags) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW codec(nullptr);
            codec.version = DRW::AC1027;
            codec.binFile = binary;
            codec.writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            codec.writer->setVersion("AC1027", true);
            ExposedLType lineType = makeLineType(flags);
            const bool written = codec.writeLineType(&lineType);
            return std::make_pair(written, output.str());
        };
        for (const int flags : {0, 0x10, 0x30, 0x40, 0x70}) {
            const auto result = writeFlags(flags);
            t.expect(result.first && !result.second.empty(),
                     "LTYPE writer emits documented standard flag combinations");
        }
        for (const int flags : {1, 0x20, 0x80, -1}) {
            const auto result = writeFlags(flags);
            t.expect(!result.first && result.second.empty(),
                     "LTYPE writer refuses unsupported flags before emitting a record");
        }
    }
}

void testLTypeElementFlagReadTolerance(TestContext& t) {
    const auto makeLineType = [](int shapeFlags) {
        ExposedLType lineType;
        lineType.name = "ELEMENT_FLAG_READ";
        lineType.size = 1;
        lineType.length = 1.0;
        lineType.path.push_back(1.0);
        DRW_LTypeSegment segment;
        segment.length = 1.0;
        segment.shapeFlags = shapeFlags;
        lineType.segments.push_back(segment);
        return lineType;
    };

    const auto parseShapeFlags = [](ExposedLType& lineType, int value,
                                    bool binary) {
        std::ostringstream encoded(std::ios::out | std::ios::binary);
        if (binary) {
            dxfWriterBinary writer(&encoded);
            writer.setVersion("AC1027", true);
            if (!writer.writeInt16(74, value) || writer.hasWriteError())
                return false;
        } else {
            encoded << "74\n" << value << '\n';
        }
        std::istringstream input(encoded.str(),
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        int code = 0;
        return reader->readRec(&code) && code == 74
            && lineType.parseCode(code, reader);
    };

    for (const bool binary : {false, true}) {
        for (const int flags : {0, 8, 15, 16, 0x7FFF}) {
            ExposedLType parsed = makeLineType(3);
            t.expect(parseShapeFlags(parsed, flags, binary)
                         && parsed.segments.back().shapeFlags == flags,
                     "LTYPE parser retains nonnegative signed-16-bit element flags in ASCII/Binary DXF");
            t.expect(parsed.validateDxf() == (flags <= 0x0F),
                     "LTYPE writer admission remains limited to the modeled element-flag range");

            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW codec(nullptr);
            codec.version = DRW::AC1027;
            codec.binFile = binary;
            codec.writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            codec.writer->setVersion("AC1027", true);
            ExposedLType candidate = makeLineType(flags);
            const bool written = codec.writeLineType(&candidate);
            if (flags <= 0x0F) {
                t.expect(written && !output.str().empty(),
                         "LTYPE writer retains modeled element-flag output behavior");
            } else {
                t.expect(!written && output.str().empty(),
                         "LTYPE writer refuses unmodeled element flags before emitting bytes");
            }
        }

        ExposedLType negative = makeLineType(5);
        t.expect(!parseShapeFlags(negative, -1, binary)
                     && negative.segments.back().shapeFlags == 5,
                 "LTYPE parser rejects negative element flags without mutating prior state");
    }

    ExposedLType oversized = makeLineType(5);
    std::istringstream input("74\n32768\n");
    std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
    reader->setVersion("AC1027", true);
    int code = 0;
    t.expect(reader->readRec(&code) && code == 74
                 && !oversized.parseCode(code, reader)
                 && oversized.segments.back().shapeFlags == 5,
             "ASCII LTYPE parser rejects values beyond signed-16-bit width without mutation");
}

void testLTypeGroup9EncodedLength(TestContext& t) {
    struct TargetProfile {
        const char* versionName;
        DRW::Version version;
        const char* codePage;
    };
    const TargetProfile targets[] = {
        {"AC1012", DRW::AC1012, "ANSI_1252"},
        {"AC1015", DRW::AC1015, "ANSI_1252"},
        {"AC1021", DRW::AC1021, "ANSI_1252"},
    };

    const auto makeLineType = [](const std::string& text) {
        ExposedLType lineType;
        lineType.name = "GROUP9_LIMIT";
        lineType.size = 1;
        lineType.length = 1.0;
        lineType.path.push_back(1.0);
        DRW_LTypeSegment segment;
        segment.length = 1.0;
        segment.shapeFlags = 0x02;
        segment.text = text;
        lineType.segments.push_back(std::move(segment));
        return lineType;
    };

    const auto writeLineType = [&](const TargetProfile& target, bool binary,
                                   const std::string& text) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        dxfRW codec(nullptr);
        codec.version = target.version;
        codec.binFile = binary;
        codec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        codec.writer->setVersion(target.versionName, true);
        codec.writer->setCodePage(target.codePage);
        ExposedLType lineType = makeLineType(text);
        const bool written = codec.writeLineType(&lineType);
        return std::make_pair(written, output.str());
    };

    const auto readsBackText = [&](const TargetProfile& target, bool binary,
                                   const std::string& bytes,
                                   const std::string& expected) {
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion(target.versionName, true);
        reader->setCodePage(target.codePage);
        ExposedLType parsed;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!parsed.parseCode(code, reader))
                return false;
        }
        return parsed.segments.size() == 1u
            && parsed.segments.front().text == expected
            && parsed.validateDxf();
    };

    const std::string atLimit(255u, 'x');
    const std::string overLimit(256u, 'x');
    for (const TargetProfile& target : targets) {
        for (const bool binary : {false, true}) {
            const auto accepted = writeLineType(target, binary, atLimit);
            t.expect(accepted.first && !accepted.second.empty()
                         && readsBackText(target, binary, accepted.second,
                                          atLimit),
                     "LTYPE group-9 255-byte text writes and reads back in ASCII/Binary DXF");

            const auto refused = writeLineType(target, binary, overLimit);
            t.expect(!refused.first && refused.second.empty(),
                     "LTYPE group-9 text above the conservative 255-byte bound is atomically refused");
        }
    }

    const std::string latin1AtLimit = std::string(254u, 'x') + u8"é";
    const std::string latin1OverLimit = std::string(255u, 'x') + u8"é";
    const std::string utf8AtLimit = std::string(253u, 'x') + u8"é";
    const std::string utf8OverLimit = std::string(254u, 'x') + u8"é";
    for (const bool binary : {false, true}) {
        const auto legacyAccepted = writeLineType(
            targets[0], binary, latin1AtLimit);
        t.expect(legacyAccepted.first
                     && readsBackText(targets[0], binary,
                                      legacyAccepted.second, latin1AtLimit),
                 "LTYPE group-9 bound uses ANSI code-page bytes and round-trips Unicode");
        const auto legacyRefused = writeLineType(
            targets[0], binary, latin1OverLimit);
        t.expect(!legacyRefused.first && legacyRefused.second.empty(),
                 "LTYPE group-9 refusal measures the converted legacy code-page value");

        const auto modernAccepted = writeLineType(
            targets[2], binary, utf8AtLimit);
        t.expect(modernAccepted.first
                     && readsBackText(targets[2], binary,
                                      modernAccepted.second, utf8AtLimit),
                 "R2007+ LTYPE group-9 bound measures emitted UTF-8 bytes");
        const auto modernRefused = writeLineType(
            targets[2], binary, utf8OverLimit);
        t.expect(!modernRefused.first && modernRefused.second.empty(),
                 "R2007+ LTYPE group-9 refuses UTF-8 over the encoded-byte bound");
    }

    const std::string asciiEscapedAtLimit = std::string(253u, 'x') + '^';
    const auto asciiEscaped = writeLineType(
        targets[2], false, asciiEscapedAtLimit);
    t.expect(asciiEscaped.first && !asciiEscaped.second.empty(),
             "ASCII DXF group-9 bound is measured after caret-control escaping");
    const std::string encodedCaretGroup = "9\n"
        + std::string(253u, 'x') + "^ \n";
    t.expect(asciiEscaped.second.find(encodedCaretGroup)
                 != std::string::npos,
             "ASCII DXF group-9 counts the emitted caret escape bytes");
    const auto asciiEscapedOver = writeLineType(
        targets[2], false, std::string(254u, 'x') + '^');
    t.expect(!asciiEscapedOver.first && asciiEscapedOver.second.empty(),
             "ASCII DXF refuses group-9 text whose caret escaping exceeds the byte bound");

    // A rejected write must roll back the writer's sticky failure state so a
    // corrected record can be committed through the same writer.
    std::ostringstream retryOutput(std::ios::out | std::ios::binary);
    dxfWriterAscii retryWriter(&retryOutput);
    retryWriter.setVersion("AC1027", true);
    bool rejectedOverLimit = false;
    {
        DxfWriterRecordScope record(retryWriter);
        rejectedOverLimit = retryWriter.writeString(0, "LTYPE")
            && !retryWriter.writeUtf8StringBounded(9, overLimit, 255u);
    }
    t.expect(rejectedOverLimit && retryOutput.str().empty()
                 && !retryWriter.hasWriteError(),
             "LTYPE group-9 length failure rolls back staged bytes and writer error state");
    {
        DxfWriterRecordScope record(retryWriter);
        const bool corrected = retryWriter.writeString(0, "LTYPE")
            && retryWriter.writeUtf8StringBounded(9, atLimit, 255u)
            && record.commit();
        t.expect(corrected && !retryOutput.str().empty()
                     && !retryWriter.hasWriteError(),
                 "same writer commits a corrected group-9 record after rollback");
    }
}

void testDxfLinetypeScaleHeaderDomain(TestContext& t) {
    const auto makeWriter = [](bool binary, std::ostream* output) {
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(output));
        writer->setVersion("AC1027", true);
        return writer;
    };
    const auto emitHeader = [](const std::unique_ptr<dxfWriter>& writer,
                               DRW_Header& header) {
        DxfWriterRecordScope record(*writer);
        header.write(writer, DRW::AC1027);
        return !writer->hasWriteError() && record.commit();
    };
    const auto readHeaderScale = [](const std::string& bytes, bool binary,
                                    const std::string& variable,
                                    double& value) {
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        bool expectingValue = false;
        int code = 0;
        while (reader->readRec(&code)) {
            if (expectingValue) {
                if (code != 40)
                    return false;
                value = reader->getDouble();
                return std::isfinite(value);
            }
            if (code == 9)
                expectingValue = reader->getString() == variable;
        }
        return false;
    };

    for (const bool binary : {false, true}) {
        std::ostringstream validOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> validWriter = makeWriter(
            binary, &validOutput);
        DRW_Header validHeader;
        validHeader.addDouble("$LTSCALE", 0.5, 40);
        const bool valid = emitHeader(validWriter, validHeader);
        double parsedScale = 0.0;
        t.expect(valid && readHeaderScale(validOutput.str(), binary,
                                          "$LTSCALE", parsedScale)
                     && parsedScale == 0.5,
                 "DXF HEADER preserves a nonzero LTSCALE in ASCII/Binary output");

        std::ostringstream absentOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> absentWriter = makeWriter(
            binary, &absentOutput);
        DRW_Header absentHeader;
        const bool absent = emitHeader(absentWriter, absentHeader);
        parsedScale = 0.0;
        t.expect(absent && readHeaderScale(absentOutput.str(), binary,
                                           "$LTSCALE", parsedScale)
                     && parsedScale == 1.0,
                 "absent LTSCALE retains the existing unit default in ASCII/Binary output");

        for (const double invalid : {0.0,
                                     std::numeric_limits<double>::infinity(),
                                     -std::numeric_limits<double>::infinity(),
                                     std::numeric_limits<double>::quiet_NaN()}) {
            std::ostringstream invalidOutput(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> invalidWriter = makeWriter(
                binary, &invalidOutput);
            DRW_Header invalidHeader;
            invalidHeader.addDouble("$LTSCALE", invalid, 40);
            t.expect(!emitHeader(invalidWriter, invalidHeader)
                         && invalidOutput.str().empty(),
                     "DXF HEADER atomically refuses zero or non-finite LTSCALE");
        }

        const auto refusesHeader = [&](DRW_Header& header) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter(binary, &output);
            return !emitHeader(writer, header) && output.str().empty();
        };
        DRW_Header wrongType;
        wrongType.addInt("$LTSCALE", 1, 70);
        t.expect(refusesHeader(wrongType),
                 "DXF HEADER refuses LTSCALE supplied with a non-real DXF type");
        DRW_Header wrongGroup;
        wrongGroup.addDouble("$LTSCALE", 1.0, 41);
        t.expect(refusesHeader(wrongGroup),
                 "DXF HEADER refuses LTSCALE supplied with a noncanonical group code");
        DRW_Header conflictingAliases;
        conflictingAliases.addDouble("$LTSCALE", 1.0, 40);
        conflictingAliases.addDouble("LTSCALE", 2.0, 40);
        t.expect(refusesHeader(conflictingAliases),
                 "DXF HEADER refuses conflicting dollar and bare LTSCALE aliases");

        // Source parsing is intentionally tolerant: invalid saved values are
        // retained for diagnosis, while typed output refuses them.
        std::ostringstream source(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> sourceWriter = makeWriter(binary, &source);
        t.expect(sourceWriter->writeString(9, "$LTSCALE")
                     && sourceWriter->writeDouble(40, 0.0),
                 "zero LTSCALE source control is encoded");
        std::istringstream sourceInput(source.str(),
                                      std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> sourceReader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&sourceInput))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&sourceInput));
        sourceReader->setVersion("AC1027", true);
        ExposedHeader parsedHeader;
        int code = 0;
        bool parsed = true;
        while (sourceReader->readRec(&code))
            parsed = parsedHeader.parseCode(code, sourceReader) && parsed;
        const auto parsedValue = parsedHeader.vars.find("$LTSCALE");
        t.expect(parsed && parsedValue != parsedHeader.vars.end()
                     && parsedValue->second != nullptr
                     && parsedValue->second->type() == DRW_Variant::DOUBLE
                     && parsedValue->second->content.d == 0.0,
                 "DXF HEADER parser retains an explicit zero LTSCALE for tolerant reading");

        std::ostringstream retryOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> retryWriter = makeWriter(
            binary, &retryOutput);
        DRW_Header invalidHeader;
        invalidHeader.addDouble("$LTSCALE", 0.0, 40);
        t.expect(!emitHeader(retryWriter, invalidHeader)
                     && retryOutput.str().empty()
                     && !retryWriter->hasWriteError(),
                 "invalid LTSCALE rollback restores writer state before retry");
        DRW_Header correctedHeader;
        correctedHeader.addDouble("$LTSCALE", 1.25, 40);
        t.expect(emitHeader(retryWriter, correctedHeader)
                     && readHeaderScale(retryOutput.str(), binary,
                                        "$LTSCALE", parsedScale)
                     && parsedScale == 1.25,
                 "same writer accepts corrected LTSCALE after atomic rollback");

        for (const double scale : {0.5, 0.0, -2.0}) {
            std::ostringstream celtscaleOutput(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> celtscaleWriter = makeWriter(
                binary, &celtscaleOutput);
            DRW_Header celtscaleHeader;
            celtscaleHeader.addDouble("$CELTSCALE", scale, 40);
            double parsedCeltscale = 0.0;
            t.expect(emitHeader(celtscaleWriter, celtscaleHeader)
                         && readHeaderScale(celtscaleOutput.str(), binary,
                                            "$CELTSCALE", parsedCeltscale)
                         && parsedCeltscale == scale,
                     "finite CELTSCALE values round-trip without an inferred sign/zero range");
        }

        std::ostringstream absentCeltscaleOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> absentCeltscaleWriter = makeWriter(
            binary, &absentCeltscaleOutput);
        DRW_Header absentCeltscaleHeader;
        double parsedCeltscale = 0.0;
        t.expect(emitHeader(absentCeltscaleWriter, absentCeltscaleHeader)
                     && readHeaderScale(absentCeltscaleOutput.str(), binary,
                                        "$CELTSCALE", parsedCeltscale)
                     && parsedCeltscale == 1.0,
                 "absent CELTSCALE keeps the existing default in ASCII/Binary output");

        const auto refusesCeltscale = [&](DRW_Header& header) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter(binary, &output);
            return !emitHeader(writer, header) && output.str().empty();
        };
        for (const double invalid : {
                 std::numeric_limits<double>::infinity(),
                 -std::numeric_limits<double>::infinity(),
                 std::numeric_limits<double>::quiet_NaN()}) {
            DRW_Header invalidCeltscale;
            invalidCeltscale.addDouble("$CELTSCALE", invalid, 40);
            t.expect(refusesCeltscale(invalidCeltscale),
                     "non-finite CELTSCALE is refused before HEADER publication");
        }
        DRW_Header wrongCeltscaleType;
        wrongCeltscaleType.addInt("$CELTSCALE", 7, 70);
        t.expect(refusesCeltscale(wrongCeltscaleType),
                 "wrong CELTSCALE type is not silently replaced with default 1.0");
        DRW_Header wrongCeltscaleGroup;
        wrongCeltscaleGroup.addDouble("$CELTSCALE", 2.0, 41);
        t.expect(refusesCeltscale(wrongCeltscaleGroup),
                 "wrong CELTSCALE group code is refused instead of defaulted");
        DRW_Header duplicateCeltscaleAliases;
        duplicateCeltscaleAliases.addDouble("$CELTSCALE", 1.0, 40);
        duplicateCeltscaleAliases.addDouble("CELTSCALE", 2.0, 40);
        t.expect(refusesCeltscale(duplicateCeltscaleAliases),
                 "conflicting CELTSCALE key aliases are refused");
        DRW_Header caseFoldedCeltscaleAlias;
        caseFoldedCeltscaleAlias.addDouble("$CELTSCALE", 1.0, 40);
        caseFoldedCeltscaleAlias.addDouble("$celtscale", 2.0, 40);
        t.expect(refusesCeltscale(caseFoldedCeltscaleAlias),
                 "case-folded CELTSCALE alias is refused as ambiguous");

        std::ostringstream malformedCeltscaleSource(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> malformedCeltscaleWriter = makeWriter(
            binary, &malformedCeltscaleSource);
        const bool malformedSourceWritten =
            malformedCeltscaleWriter->writeString(9, "$CELTSCALE")
            && malformedCeltscaleWriter->writeInt16(70, 7);
        std::istringstream malformedCeltscaleInput(
            malformedCeltscaleSource.str(), std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> malformedCeltscaleReader = binary
            ? std::unique_ptr<dxfReader>(
                  new dxfReaderBinary(&malformedCeltscaleInput))
            : std::unique_ptr<dxfReader>(
                  new dxfReaderAscii(&malformedCeltscaleInput));
        malformedCeltscaleReader->setVersion("AC1027", true);
        ExposedHeader retainedMalformedCeltscale;
        bool malformedCeltscaleParsed = malformedSourceWritten;
        while (malformedCeltscaleReader->readRec(&code))
            malformedCeltscaleParsed = retainedMalformedCeltscale.parseCode(
                code, malformedCeltscaleReader) && malformedCeltscaleParsed;
        const auto retainedCeltscale =
            retainedMalformedCeltscale.vars.find("$CELTSCALE");
        t.expect(malformedCeltscaleParsed
                     && retainedCeltscale
                            != retainedMalformedCeltscale.vars.end()
                     && retainedCeltscale->second != nullptr
                     && retainedCeltscale->second->type()
                            == DRW_Variant::INTEGER
                     && retainedCeltscale->second->content.i == 7
                     && refusesCeltscale(retainedMalformedCeltscale),
                 "tolerant input retains malformed CELTSCALE while typed output refuses it");

        std::ostringstream celtscaleRetryOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> celtscaleRetryWriter = makeWriter(
            binary, &celtscaleRetryOutput);
        DRW_Header invalidCeltscaleRetry;
        invalidCeltscaleRetry.addInt("$CELTSCALE", 7, 70);
        t.expect(!emitHeader(celtscaleRetryWriter, invalidCeltscaleRetry)
                     && celtscaleRetryOutput.str().empty()
                     && !celtscaleRetryWriter->hasWriteError(),
                 "wrong CELTSCALE type rolls back HEADER bytes before retry");
        DRW_Header correctedCeltscaleRetry;
        correctedCeltscaleRetry.addDouble("$CELTSCALE", -1.5, 40);
        t.expect(emitHeader(celtscaleRetryWriter, correctedCeltscaleRetry)
                     && readHeaderScale(celtscaleRetryOutput.str(), binary,
                                        "$CELTSCALE", parsedCeltscale)
                     && parsedCeltscale == -1.5,
                 "same writer accepts corrected finite CELTSCALE after rollback");
    }
}

void testDxfLinetypeDisplayScaleDomains(TestContext& t) {
    const auto makeWriter = [](bool binary, std::ostream* output,
                               const char* version = "AC1027") {
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(output));
        writer->setVersion(version, true);
        return writer;
    };
    const auto emitHeader = [](const std::unique_ptr<dxfWriter>& writer,
                               DRW_Header& header,
                               DRW::Version target = DRW::AC1027) {
        DxfWriterRecordScope record(*writer);
        header.write(writer, target);
        return !writer->hasWriteError() && record.commit();
    };
    const auto findHeaderInteger = [](const std::string& bytes, bool binary,
                                      const std::string& variable,
                                      bool& found, int& value) {
        found = false;
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        bool expectingValue = false;
        int code = 0;
        while (reader->readRec(&code)) {
            if (expectingValue) {
                if (code != 70)
                    return false;
                value = reader->getInt32();
                found = true;
                return true;
            }
            if (code == 9)
                expectingValue = reader->getString() == variable;
        }
        return true;
    };

    const std::array<const char*, 2> variables{{
        "$PSLTSCALE", "$MSLTSCALE"}};
    for (const bool binary : {false, true}) {
        for (const char* variable : variables) {
            const bool isPaperScale = std::string(variable) == "$PSLTSCALE";
            for (const int validValue : {0, 1}) {
                std::ostringstream output(std::ios::out | std::ios::binary);
                std::unique_ptr<dxfWriter> writer = makeWriter(
                    binary, &output);
                DRW_Header header;
                header.addInt(variable, validValue, 70);
                const bool written = emitHeader(writer, header);
                bool found = false;
                int parsedValue = -1;
                t.expect(written
                             && findHeaderInteger(output.str(), binary,
                                                  variable, found,
                                                  parsedValue)
                             && found && parsedValue == validValue,
                         "PSLTSCALE/MSLTSCALE documented 0/1 values round-trip in ASCII/Binary DXF");
            }

            for (const int invalidValue : {-1, 2}) {
                std::ostringstream output(std::ios::out | std::ios::binary);
                std::unique_ptr<dxfWriter> writer = makeWriter(
                    binary, &output);
                DRW_Header header;
                header.addInt(variable, invalidValue, 70);
                t.expect(!emitHeader(writer, header) && output.str().empty(),
                         "PSLTSCALE/MSLTSCALE values outside 0/1 fail before HEADER publication");
            }

            if (isPaperScale) {
                std::ostringstream absentOutput(std::ios::out | std::ios::binary);
                std::unique_ptr<dxfWriter> absentWriter = makeWriter(
                    binary, &absentOutput);
                DRW_Header absent;
                const bool written = emitHeader(absentWriter, absent);
                bool found = false;
                int value = -1;
                t.expect(written
                             && findHeaderInteger(absentOutput.str(), binary,
                                                  variable, found, value)
                             && found && value == 1,
                         "absent PSLTSCALE preserves the canonical default value 1");
            } else {
                std::ostringstream absentOutput(std::ios::out | std::ios::binary);
                std::unique_ptr<dxfWriter> absentWriter = makeWriter(
                    binary, &absentOutput);
                DRW_Header absent;
                const bool written = emitHeader(absentWriter, absent);
                bool found = true;
                int value = -1;
                t.expect(written
                             && findHeaderInteger(absentOutput.str(), binary,
                                                  variable, found, value)
                             && !found,
                         "absent MSLTSCALE remains absent rather than being synthesized");
            }

            std::ostringstream wrongTypeOutput(
                std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> wrongTypeWriter = makeWriter(
                binary, &wrongTypeOutput);
            DRW_Header wrongType;
            wrongType.addDouble(variable, 1.0, 40);
            t.expect(!emitHeader(wrongTypeWriter, wrongType)
                         && wrongTypeOutput.str().empty(),
                     "PSLTSCALE/MSLTSCALE wrong variant type is atomically refused");

            std::ostringstream wrongGroupOutput(
                std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> wrongGroupWriter = makeWriter(
                binary, &wrongGroupOutput);
            DRW_Header wrongGroup;
            wrongGroup.addInt(variable, 1, 90);
            t.expect(!emitHeader(wrongGroupWriter, wrongGroup)
                         && wrongGroupOutput.str().empty(),
                     "PSLTSCALE/MSLTSCALE wrong group code is atomically refused");

            std::ostringstream aliasOutput(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> aliasWriter = makeWriter(
                binary, &aliasOutput);
            DRW_Header aliases;
            aliases.addInt(variable, 0, 70);
            const std::string bareName = std::string(variable).substr(1u);
            aliases.addInt(bareName, 1, 70);
            t.expect(!emitHeader(aliasWriter, aliases)
                         && aliasOutput.str().empty(),
                     "PSLTSCALE/MSLTSCALE conflicting key aliases are refused");

            std::ostringstream lowercaseOutput(
                std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> lowercaseWriter = makeWriter(
                binary, &lowercaseOutput);
            DRW_Header lowercase;
            std::string lowercaseName(variable);
            std::transform(lowercaseName.begin(), lowercaseName.end(),
                           lowercaseName.begin(), [](unsigned char value) {
                               return static_cast<char>(std::tolower(value));
                           });
            lowercase.addInt(lowercaseName, 1, 70);
            t.expect(!emitHeader(lowercaseWriter, lowercase)
                         && lowercaseOutput.str().empty(),
                     "case-folded linetype scale aliases cannot create duplicate HEADER variables");

            std::ostringstream source(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> sourceWriter = makeWriter(
                binary, &source);
            t.expect(sourceWriter->writeString(9, variable)
                         && sourceWriter->writeInt16(70, 2),
                     "out-of-domain linetype display scale source is encoded");
            std::istringstream sourceInput(source.str(),
                                           std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> sourceReader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&sourceInput))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&sourceInput));
            sourceReader->setVersion("AC1027", true);
            ExposedHeader parsedHeader;
            int code = 0;
            bool parsed = true;
            while (sourceReader->readRec(&code))
                parsed = parsedHeader.parseCode(code, sourceReader) && parsed;
            const auto value = parsedHeader.vars.find(variable);
            t.expect(parsed && value != parsedHeader.vars.end()
                         && value->second != nullptr
                         && value->second->type() == DRW_Variant::INTEGER
                         && value->second->content.i == 2,
                     "PSLTSCALE/MSLTSCALE parser preserves unsupported values for tolerant reading");

            std::ostringstream retryOutput(
                std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> retryWriter = makeWriter(
                binary, &retryOutput);
            DRW_Header invalidRetry;
            invalidRetry.addInt(variable, 2, 70);
            t.expect(!emitHeader(retryWriter, invalidRetry)
                         && retryOutput.str().empty()
                         && !retryWriter->hasWriteError(),
                     "invalid linetype display scale rolls back the HEADER writer transaction");
            DRW_Header correctedRetry;
            correctedRetry.addInt(variable, 1, 70);
            bool retryFound = false;
            int retryValue = -1;
            t.expect(emitHeader(retryWriter, correctedRetry)
                         && findHeaderInteger(retryOutput.str(), binary,
                                              variable, retryFound,
                                              retryValue)
                         && retryFound && retryValue == 1,
                     "same writer accepts corrected PSLTSCALE/MSLTSCALE after rollback");
        }

        std::ostringstream oldVersionOutput(
            std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> oldVersionWriter = makeWriter(
            binary, &oldVersionOutput, "AC1018");
        DRW_Header oldVersionHeader;
        oldVersionHeader.addInt("$MSLTSCALE", 1, 70);
        t.expect(!emitHeader(oldVersionWriter, oldVersionHeader,
                             DRW::AC1018)
                     && oldVersionOutput.str().empty(),
                 "MSLTSCALE is refused for targets older than its AutoCAD 2008 introduction");

        std::ostringstream earliestVersionOutput(
            std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> earliestVersionWriter = makeWriter(
            binary, &earliestVersionOutput, "AC1021");
        DRW_Header earliestVersionHeader;
        earliestVersionHeader.addInt("$MSLTSCALE", 1, 70);
        bool earliestFound = false;
        int earliestValue = -1;
        t.expect(emitHeader(earliestVersionWriter, earliestVersionHeader,
                            DRW::AC1021)
                     && findHeaderInteger(earliestVersionOutput.str(), binary,
                                          "$MSLTSCALE", earliestFound,
                                          earliestValue)
                     && earliestFound && earliestValue == 1,
                 "MSLTSCALE is writable at the earliest DXF target revision that can carry it");
    }
}
}
