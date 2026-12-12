#line 1 "tests/dxf_write_allocation_transaction_tests.cpp"
// SPDX-License-Identifier: GPL-2.0-or-later
// Generated whole-operation DXF write allocation rollback/retry control.
#include "dx_iface.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <memory>
#include <new>
#include <string>
#include <utility>

class DxfDimensionDstyleTestAccess {
public:
    static void setOverrides(DRW_Dimension& dimension) {
        dimension.tolPlus = 0.25;
        dimension.tolMinus = 0.125;
        dimension.genTol = true;
        dimension.limGen = true;
        dimension.tolScale = 1.5;
        dimension.tolDecimals = 2;
        dimension.altTolDecimals = 3;
        dimension.textMove = 1;
        dimension.tolAlign = 2;
        dimension.tolZero = 4;
        dimension.altZero = 5;
        dimension.altTolZero = 6;
    }

    static bool matchesOverrides(const DRW_Dimension& dimension) {
        return dimension.tolPlus == 0.25
            && dimension.tolMinus == 0.125 && dimension.genTol
            && dimension.limGen && dimension.tolScale == 1.5
            && dimension.tolDecimals == 2
            && dimension.altTolDecimals == 3 && dimension.textMove == 1
            && dimension.tolAlign == 2 && dimension.tolZero == 4
            && dimension.altZero == 5 && dimension.altTolZero == 6;
    }

    static void printOverrides(const DRW_Dimension& dimension) {
        std::cerr << " dstyle=" << dimension.tolPlus << ','
                  << dimension.tolMinus << ',' << dimension.genTol << ','
                  << dimension.limGen << ',' << dimension.tolScale << ','
                  << dimension.tolDecimals << ','
                  << dimension.altTolDecimals << ',' << dimension.textMove
                  << ',' << dimension.tolAlign << ',' << dimension.tolZero
                  << ',' << dimension.altZero << ',' << dimension.altTolZero;
    }
};

namespace {
constexpr std::uint32_t kNodHandle = 0xD910u;
constexpr std::uint32_t kGroupDictionaryHandle = 0xD911u;
constexpr std::uint32_t kGroupHandle = 0xD912u;
constexpr std::uint32_t kImageDefHandle = 0xD913u;
constexpr std::uint32_t kCustomDictionaryHandle = 0xD914u;
constexpr std::uint32_t kMainDataLinkHandle = 0xD915u;
constexpr std::uint32_t kTargetAlphaHandle = 0xD916u;
constexpr std::uint32_t kTargetBetaHandle = 0xD917u;
constexpr std::uint32_t kPolylineHandle = 0xD918u;
constexpr std::uint32_t kMeshHandle = 0xD919u;
constexpr std::uint32_t kSplineHandle = 0xD91Au;
constexpr std::uint32_t kHatchHandle = 0xD91Bu;
constexpr std::uint32_t kLeaderHandle = 0xD91Cu;
constexpr std::uint32_t kMLineHandle = 0xD91Du;
constexpr std::uint32_t kMLineStyleHandle = 0xD91Eu;
constexpr std::uint32_t kPolyline3Handle = 0xD91Fu;
constexpr std::uint32_t kInsertHandle = 0xD922u;
constexpr std::uint32_t kInsertBlockPointHandle = 0xD923u;
constexpr std::uint32_t kInsertAttribHandle = 0xD924u;
constexpr std::uint32_t kInsertBlockHandle = 0xD925u;
constexpr std::uint32_t kFaceHandle = 0xD926u;
constexpr std::uint32_t kArcHandle = 0xD927u;
constexpr std::uint32_t kEllipseHandle = 0xD928u;
constexpr std::uint32_t kPointHandle = 0xD929u;
constexpr std::uint32_t k3DLineHandle = 0xD92Au;
constexpr std::uint32_t kSolidHandle = 0xD92Bu;
constexpr std::uint32_t kTraceHandle = 0xD92Cu;
constexpr std::uint32_t kTextHandle = 0xD92Du;
constexpr std::uint32_t kMTextHandle = 0xD92Eu;
constexpr std::uint32_t kRayHandle = 0xD92Fu;
constexpr std::uint32_t kXlineHandle = 0xD930u;
constexpr std::uint32_t kAttdefHandle = 0xD931u;
constexpr std::uint32_t kHelixHandle = 0xD933u;
constexpr std::uint32_t kMaterialHandle = 0xD934u;
constexpr std::uint32_t kLoftedSurfaceHandle = 0xD935u;
constexpr std::uint32_t kSweptSurfaceHandle = 0xD936u;
constexpr std::uint32_t kPlaneSurfaceHandle = 0xD937u;
constexpr std::uint32_t kExtrudedSurfaceHandle = 0xD938u;
constexpr std::uint32_t kRevolvedSurfaceHandle = 0xD939u;
constexpr std::uint32_t kNurbsSurfaceHandle = 0xD93Au;
constexpr std::uint32_t kScaleHandle = 0xD93Bu;
constexpr std::uint32_t kBackgroundHandle = 0xD93Cu;
constexpr std::uint32_t kPlotSettingsHandle = 0xD93Du;
constexpr std::uint32_t kWipeoutVariablesHandle = 0xD93Eu;
constexpr std::uint32_t kSunHandle = 0xD93Fu;
constexpr std::uint32_t kOle2FrameHandle = 0xD940u;
constexpr std::uint32_t kOleFrameHandle = 0xD941u;
constexpr std::uint32_t kShapeHandle = 0xD942u;
constexpr std::uint32_t kRasterVariablesHandle = 0xD943u;
constexpr std::uint32_t kDictionaryVarHandle = 0xD944u;
constexpr std::uint32_t kDbColorHandle = 0xD945u;
constexpr std::uint32_t kUnderlayDefinitionHandle = 0xD946u;
constexpr std::uint32_t kUnderlayHandle = 0xD947u;
constexpr std::uint32_t kLineTypeHandle = 0xD948u;
constexpr std::uint32_t kTypedXRecordHandle = 0xD949u;
constexpr std::uint32_t kMultiLeaderHandle = 0xD94Au;
constexpr std::uint32_t kDynamicConstraintDimensionHandle = 0xD94Bu;
constexpr std::uint32_t kLegacyDynamicConstraintDimensionHandle = 0xD94Cu;
constexpr std::uint32_t kDirectAttdefHandle = 0xD94Du;
constexpr std::uint32_t kPointCloudColorMapHandle = 0xD94Eu;
constexpr std::uint32_t kNavisworksModelDefHandle = 0xD94Fu;
constexpr std::uint32_t kPointCloudDefinitionHandle = 0xD950u;
constexpr std::uint32_t kPointCloudDefinitionExHandle = 0xD951u;
constexpr std::uint32_t kPointCloudReactorHandle = 0xD952u;
constexpr std::uint32_t kPointCloudReactorExHandle = 0xD953u;
constexpr std::uint32_t kPointCloudHandle = 0xD954u;
constexpr std::uint32_t kPointCloudExHandle = 0xD955u;
constexpr std::uint32_t kNavisworksModelHandle = 0xD956u;
constexpr std::uint32_t kTableStyleTextHandle = 0xD957u;
constexpr std::uint32_t kTableStyleHandle = 0xD958u;
constexpr std::uint32_t kCellStyleMapHandle = 0xD959u;
constexpr std::uint32_t kDirectViewHandle = 0xD974u;
constexpr std::uint32_t kDirectUcsHandle = 0xD975u;
constexpr std::uint32_t kDirectAppIdHandle = 0xD976u;
constexpr std::uint32_t kDirectVportHandle = 0xD977u;
constexpr std::uint32_t kDirectLayerHandle = 0xD978u;
constexpr std::uint32_t kDirectTextstyleHandle = 0xD979u;
constexpr std::uint32_t kDirectDimstyleHandle = 0xD97Au;
constexpr std::uint32_t kDirectWipeoutHandle = 0xD97Bu;
constexpr std::uint32_t kDirectPlaceholderHandle = 0xD97Cu;
constexpr std::uint32_t kDirectMLeaderStyleHandle = 0xD97Du;
constexpr std::uint32_t kDirectGeoDataHandle = 0xD97Eu;
constexpr std::uint32_t kDirectLayoutHandle = 0xD97Fu;
constexpr std::uint32_t kDirectRawEntityHandle = 0xD980u;
constexpr std::uint32_t kBlockMLeaderHandle = 0xD981u;
constexpr std::uint32_t kBlockMLeaderStyleHandle = 0xD982u;
const std::string kGroupName = "WHOLE_OPERATION_ALLOCATION_GROUP";
const std::string kCustomDictionaryName = "WHOLE_OPERATION_CUSTOM";
const std::string kInsertBlockName = "WHOLE_OPERATION_INSERT_BLOCK";
const std::string kNestedXrecordName = "NESTED_XRECORD";
using DictionaryEdge = DRW_Dictionary::Entry::DxfHandleCode;

bool installGeneratedGroupGraph(dxfRW& writer, std::uint32_t lineHandle,
                                std::uint32_t circleHandle) {
    DRW_Group group;
    group.handle = kGroupHandle;
    group.name = kGroupName;
    group.m_entityHandles = {lineHandle, circleHandle};
    writer.setGroups({group});
    writer.setHandleRemap({{kNodHandle, 0xCu},
                           {kGroupDictionaryHandle, 0xDu}});

    auto nod = std::make_unique<DRW_Dictionary>();
    nod->handle = kNodHandle;
    nod->m_entries.push_back(
        {"ACAD_GROUP", kGroupDictionaryHandle, DictionaryEdge::SoftOwner});
    auto groupDictionary = std::make_unique<DRW_Dictionary>();
    groupDictionary->handle = kGroupDictionaryHandle;
    groupDictionary->parentHandle = kNodHandle;
    groupDictionary->m_entries.push_back(
        {kGroupName, kGroupHandle, DictionaryEdge::SoftOwner});
    if (!writer.setGeneratedDictionarySourceRecords(
            std::move(nod), std::move(groupDictionary)))
        return false;

    writer.setRootDictEntries(
        {{kCustomDictionaryName, "D914"},
         {"WHOLE_OPERATION_DICTIONARYVAR", "D944"},
         {"WHOLE_OPERATION_DBCOLOR", "D945"}});
    DRW_Dictionary custom;
    custom.handle = kCustomDictionaryHandle;
    custom.parentHandle = kNodHandle;
    custom.m_entries.push_back(
        {kNestedXrecordName, 0xD901u, DictionaryEdge::SoftOwner});
    custom.m_entries.push_back(
        {"MAIN_DATALINK", kMainDataLinkHandle, DictionaryEdge::SoftOwner});
    custom.m_entries.push_back(
        {"TARGET_ALPHA", kTargetAlphaHandle, DictionaryEdge::SoftOwner});
    custom.m_entries.push_back(
        {"TARGET_BETA", kTargetBetaHandle, DictionaryEdge::SoftOwner});
    custom.m_entries.push_back(
        {"WHOLE_OPERATION_TYPED_XRECORD", kTypedXRecordHandle,
         DictionaryEdge::SoftOwner});
    custom.m_entries.push_back(
        {"WHOLE_OPERATION_MLEADERSTYLE", kDirectMLeaderStyleHandle,
         DictionaryEdge::SoftOwner});
    custom.m_entries.push_back(
        {"WHOLE_OPERATION_BLOCK_MLEADERSTYLE", kBlockMLeaderStyleHandle,
         DictionaryEdge::SoftOwner});
    custom.m_entries.push_back(
        {"WHOLE_OPERATION_LAYOUT", kDirectLayoutHandle,
         DictionaryEdge::SoftOwner});
    writer.setNamedDictObjects({custom});
    return true;
}

bool installGeneratedImageDefinition(dxfRW& writer) {
    dxfRW::ImageDefinitionPlanEntry plan;
    plan.importGeneration = 7u;
    plan.sourceHandle = kImageDefHandle;
    plan.definition.handle = kImageDefHandle;
    plan.definition.name = "whole-operation-image.png";
    plan.definition.imgVersion = 2;
    plan.definition.u = 640.0;
    plan.definition.v = 480.0;
    plan.definition.loaded = 1;
    plan.definition.resolution = 5;
    return writer.setImageDefinitionPlan({plan});
}
} // namespace

namespace {
long allocationsBeforeFailure = -1;
std::size_t allocationAttempts = 0u;
bool allocationFailed = false;
bool allocationTracking = false;

bool failAllocation() noexcept {
    if (!allocationTracking || allocationsBeforeFailure < 0)
        return false;
    ++allocationAttempts;
    if (allocationsBeforeFailure == 0) {
        allocationsBeforeFailure = -1;
        allocationFailed = true;
        return true;
    }
    --allocationsBeforeFailure;
    return false;
}

void armAllocationFailure(long offset) noexcept {
    allocationsBeforeFailure = offset;
    allocationAttempts = 0u;
    allocationFailed = false;
    allocationTracking = true;
}

void disarmAllocationFailure() noexcept {
    allocationTracking = false;
    allocationsBeforeFailure = -1;
}

class Export final : public dx_iface {
public:
    explicit Export(dxfRW& output) : output(output) {
        cData = &storage;
        currentBlock = storage.mBlock;
        dxfW = &output;
        initializePrimaryRecords();
        initializeDimensionsAndAnnotations();
        initializeLightingAndViewTables();
        initializeSectionAndTextRecords();
        initializeHelixMaterialPointCloudAndSurfaceRecords();
        initializeOleAndUnderlayRecords();
        initializeRemainingObjectRecords();
    }

private:
    void initializePrimaryRecords() {
        line.handle = 0xD900u;
        line.layer = "WHOLE_OPERATION_LAYER";
        line.basePoint = DRW_Coord(1.25, -2.5, 3.75);
        line.secPoint = DRW_Coord(4.5, 5.25, -6.0);
        DRW_Layer directLayer;
        directLayer.handle = kDirectLayerHandle;
        directLayer.name = "WHOLE_OPERATION_LAYER";
        directLayer.color = 3;
        directLayer.lineType = "CONTINUOUS";
        directLayer.lWeight = DRW_LW_Conv::width07;
        storage.layers.push_back(directLayer);
        polyline.handle = kPolylineHandle;
        polyline.flags = 1;
        polyline.addVertex(DRW_Vertex2D(1.0, 1.5, 0.0));
        polyline.addVertex(DRW_Vertex2D(4.0, 5.5, 0.5));
        polyline.addVertex(DRW_Vertex2D(8.0, 9.5, 0.0));
        circle.handle = 0xD902u;
        circle.basePoint = DRW_Coord(-7.0, 8.5, 9.25);
        circle.radious = 2.75;
        image.handle = 0xD903u;
        image.ref = kImageDefHandle;
        image.basePoint = DRW_Coord(2.0, 3.0, 4.0);
        image.secPoint = DRW_Coord(1.0, 0.0, 0.0);
        image.vVector = DRW_Coord(0.0, 1.0, 0.0);
        image.sizeu = 640.0;
        image.sizev = 480.0;
        wipeout.handle = kDirectWipeoutHandle;
        wipeout.basePoint = DRW_Coord(21.0, 22.0, 23.0);
        wipeout.secPoint = DRW_Coord(4.0, 0.0, 0.0);
        wipeout.vVector = DRW_Coord(0.0, 3.0, 0.0);
        wipeout.sizeu = 320.0;
        wipeout.sizev = 240.0;
        wipeout.clip = 1;
        wipeout.brightness = 60;
        wipeout.contrast = 70;
        wipeout.fade = 10;
        wipeout.m_clipBoundaryType = 2;
        wipeout.clipPath = {DRW_Coord(0.0, 0.0), DRW_Coord(32.0, 0.0),
            DRW_Coord(24.0, 18.0), DRW_Coord(0.0, 16.0)};
        wipeout.clipMode = true;
        mesh.handle = kMeshHandle;
        mesh.vertices = {DRW_Coord(0.0, 0.0, 0.0),
                         DRW_Coord(2.0, 0.0, 0.0),
                         DRW_Coord(0.0, 3.0, 0.0)};
        mesh.faces = {{0, 1, 2}};
        mesh.edges = {{0, 1}, {1, 2}, {2, 0}};
        mesh.creases = {0.5};
        DRW_MeshPropertyOverride overrideData;
        overrideData.subEntityMarker = 7;
        overrideData.propertyTypes = {0, 2};
        mesh.propertyOverrides.push_back(overrideData);
        spline.handle = kSplineHandle;
        spline.degree = 1;
        spline.controllist = {
            std::make_shared<DRW_Coord>(DRW_Coord(-1.0, 0.0, 2.0)),
            std::make_shared<DRW_Coord>(DRW_Coord(3.0, 4.0, 5.0))};
        spline.knotslist = {0.0, 0.0, 1.0, 1.0};
        hatch.handle = kHatchHandle;
        hatch.name = "ANSI31";
        hatch.solid = 0;
        hatch.hpattern = 0;
        hatch.angle = 0.25;
        hatch.scale = 1.5;
        DRW_Hatch::PatternLine pattern;
        pattern.angle = 0.5;
        pattern.baseX = 0.25;
        pattern.baseY = -0.5;
        pattern.offsetX = 0.0;
        pattern.offsetY = 1.25;
        pattern.dashList = {0.5, -0.25, 1.0};
        hatch.patternLines.push_back(pattern);
        auto loop = std::make_shared<DRW_HatchLoop>(2);
        auto boundary = std::make_shared<DRW_LWPolyline>();
        boundary->flags = 1;
        boundary->addVertex(DRW_Vertex2D(0.0, 0.0, 0.0));
        boundary->addVertex(DRW_Vertex2D(2.0, 0.0, 0.0));
        boundary->addVertex(DRW_Vertex2D(2.0, 3.0, 0.0));
        boundary->addVertex(DRW_Vertex2D(0.0, 3.0, 0.0));
        loop->objlist.push_back(boundary);
        loop->update();
        hatch.appendLoop(loop);
        hatch.seedPoints.emplace_back(0.5, 0.5, 0.0);
        leader.handle = kLeaderHandle;
        leader.style = "STANDARD";
        leader.vertnum = 3;
        leader.vertexlist = {
            std::make_shared<DRW_Coord>(DRW_Coord(1.0, 2.0, 3.0)),
            std::make_shared<DRW_Coord>(DRW_Coord(4.0, 5.0, 6.0)),
            std::make_shared<DRW_Coord>(DRW_Coord(7.0, 8.0, 9.0))};
        leader.offsetblock = DRW_Coord(0.25, 0.5, 0.75);
        mlineStyle.handle = kMLineStyleHandle;
        mlineStyle.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        mlineStyle.name = "WHOLE_OPERATION_MLINESTYLE";
        DRW_MLineElement mlineElement;
        mlineElement.offset = 0.5;
        mlineElement.color = 256;
        mlineElement.linetypeIndex = -1;
        mlineStyle.elements.push_back(mlineElement);
        mline.handle = kMLineHandle;
        mline.styleName = mlineStyle.name;
        mline.styleHandle = kMLineStyleHandle;
        mline.numLines = 1;
        mline.numVerts = 2;
        mline.basePoint = DRW_Coord(2.0, 3.0, 0.0);
        mline.vertlist.resize(2);
        mline.vertlist[0].position = DRW_Coord(2.0, 3.0, 0.0);
        mline.vertlist[0].vertexDir = DRW_Coord(1.0, 0.0, 0.0);
        mline.vertlist[0].miterDir = DRW_Coord(0.0, 1.0, 0.0);
        mline.vertlist[0].segParms = {{0.25}};
        mline.vertlist[0].areaFillParms = {{0.0}};
        mline.vertlist[1].position = DRW_Coord(7.0, 3.0, 0.0);
        mline.vertlist[1].vertexDir = DRW_Coord(1.0, 0.0, 0.0);
        mline.vertlist[1].miterDir = DRW_Coord(0.0, 1.0, 0.0);
        mline.vertlist[1].segParms = {{-0.5, 0.75}};
        mline.vertlist[1].areaFillParms = {{0.125}};
        polyline3.handle = kPolyline3Handle;
        polyline3.flags = 0;
        polyline3.basePoint = DRW_Coord(0.0, 0.0, 2.5);
        DRW_Vertex polylineVertex0(1.0, 2.0, 0.0, 0.25);
        polylineVertex0.handle = 0xD920u;
        DRW_Vertex polylineVertex1(4.0, 6.0, 0.0, 0.0);
        polylineVertex1.handle = 0xD921u;
        polyline3.addVertex(polylineVertex0);
        polyline3.addVertex(polylineVertex1);
        object.name = "XRECORD";
        object.handle = 0xD901u;
        object.parentHandle = kCustomDictionaryHandle;
        object.m_version = DRW::AC1027;
        object.groups.emplace_back(5, std::string("D901"));
        object.groups.emplace_back(330, std::string("D914"));
        object.groups.emplace_back(100, std::string("AcDbXrecord"));
        object.groups.emplace_back(1, std::string("whole operation payload"));

        mainDataLink.handle = kMainDataLinkHandle;
        mainDataLink.parentHandle = kCustomDictionaryHandle;
        mainDataLink.m_dataAdapter = "EXCEL";
        mainDataLink.m_description = "whole operation data link";
        mainDataLink.m_tooltip = "allocation retry";
        mainDataLink.m_connectionString = "inert://whole-operation.xlsx";
        mainDataLink.m_customDataCount = 2;
        mainDataLink.m_customData.push_back(
            {kTargetAlphaHandle, "sheet alpha"});
        mainDataLink.m_customData.push_back(
            {kTargetBetaHandle, "sheet beta"});

        targetAlpha.handle = kTargetAlphaHandle;
        targetAlpha.parentHandle = kCustomDictionaryHandle;
        targetAlpha.m_dataAdapter = "EXCEL";
        targetAlpha.m_description = "alpha target";
        targetBeta.handle = kTargetBetaHandle;
        targetBeta.parentHandle = kCustomDictionaryHandle;
        targetBeta.m_dataAdapter = "EXCEL";
        targetBeta.m_description = "beta target";

        DRW_Block block;
        block.handle = kInsertBlockHandle;
        block.name = kInsertBlockName;
        addBlock(block);
        DRW_Point blockPoint;
        blockPoint.handle = kInsertBlockPointHandle;
        blockPoint.basePoint = DRW_Coord(6.0, 7.0, 8.0);
        addPoint(blockPoint);
        DRW_Attdef blockAttdef;
        blockAttdef.handle = kAttdefHandle;
        blockAttdef.tag = "BLOCK_TAG";
        blockAttdef.prompt = "Enter block value";
        blockAttdef.text = "Default value";
        blockAttdef.basePoint = DRW_Coord(2.0, 4.0, 0.0);
        blockAttdef.height = 1.75;
        blockAttdef.style = "STANDARD";
        addAttDef(blockAttdef);
        endBlock();

        directAttdef.handle = kDirectAttdefHandle;
        directAttdef.tag = "WHOLE_OPERATION_DIRECT_ATTDEF";
        directAttdef.prompt = "Long direct attribute prompt for allocation rollback";
        directAttdef.text = "Long direct attribute default value for retry";
        directAttdef.basePoint = DRW_Coord(3.0, 5.0, 0.0);
        directAttdef.height = 2.25;
        directAttdef.style = "STANDARD";
        directAttdef.attribFlags = 1;
        directAttdef.m_fieldLength = 48;

        DRW_Textstyle tableStyleText;
        tableStyleText.handle = kTableStyleTextHandle;
        tableStyleText.name = "WHOLE_OPERATION_TABLE_TEXT";
        storage.textStyles.push_back(tableStyleText);
        tableStyle.handle = kTableStyleHandle;
        tableStyle.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        tableStyle.m_name = "WHOLE_OPERATION_TABLE_STYLE";
        for (int rowIndex = 0; rowIndex < 3; ++rowIndex) {
            DRW_TableStyleRowStyle row;
            row.m_textStyleHandle = kTableStyleTextHandle;
            row.m_textHeight = 1.25 + rowIndex;
            row.m_textAlignment = 5;
            row.m_textColor = rowIndex + 1;
            row.m_fillColor = rowIndex + 4;
            row.m_hasBackgroundColor = rowIndex != 1;
            for (int borderIndex = 0; borderIndex < 6; ++borderIndex) {
                DRW_TableStyleBorder border;
                border.m_edgeFlags = 1 << borderIndex;
                border.m_lineWeight = borderIndex;
                border.m_visible = borderIndex % 2;
                border.m_color = borderIndex + 1;
                row.m_borders.push_back(border);
            }
            tableStyle.m_rowStyles.push_back(std::move(row));
        }
        cellStyleMap.handle = kCellStyleMapHandle;
        cellStyleMap.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        DRW_TableStyleCellStyle mappedStyle;
        mappedStyle.m_type = 5;
        mappedStyle.m_hasData = true;
        mappedStyle.m_id = 101;
        mappedStyle.m_styleClass = 2;
        mappedStyle.m_name = "WHOLE_OPERATION_CELL_STYLE";
        mappedStyle.m_contentFormat.m_cellAlignment = 1;
        mappedStyle.m_contentFormat.m_textStyleHandle = kTableStyleTextHandle;
        mappedStyle.m_contentFormat.m_textHeight = 1.75;
        DRW_TableStyleBorder mappedBorder;
        mappedBorder.m_edgeFlags = 1;
        mappedBorder.m_visible = 1;
        mappedStyle.m_borders.push_back(mappedBorder);
        cellStyleMap.m_cellStyles.push_back(std::move(mappedStyle));

        insert.handle = kInsertHandle;
        insert.name = kInsertBlockName;
        insert.basePoint = DRW_Coord(10.0, 20.0, 0.0);
        auto attribute = std::make_shared<DRW_Attrib>();
        attribute->handle = kInsertAttribHandle;
        attribute->tag = "WHOLE_OPERATION_TAG";
        attribute->text = "whole operation attribute";
        attribute->basePoint = DRW_Coord(11.0, 21.0, 0.0);
        attribute->height = 2.5;
        attribute->style = "STANDARD";
        insert.attlist.push_back(std::move(attribute));
        auto secondAttribute = std::make_shared<DRW_Attrib>();
        secondAttribute->handle = 0xD932u;
        secondAttribute->tag = "WHOLE_OPERATION_TAG2";
        secondAttribute->text = "second whole operation attribute";
        secondAttribute->basePoint = DRW_Coord(12.0, 22.0, 1.0);
        secondAttribute->height = 1.25;
        secondAttribute->style = "STANDARD";
        insert.attlist.push_back(std::move(secondAttribute));

        face.handle = kFaceHandle;
        face.basePoint = DRW_Coord(0.0, 0.0, 1.0);
        face.secPoint = DRW_Coord(3.0, 0.0, 2.0);
        face.thirdPoint = DRW_Coord(3.0, 4.0, 3.0);
        face.fourPoint = DRW_Coord(0.0, 4.0, 4.0);
        face.invisibleflag = DRW_3Dface::FirstEdge | DRW_3Dface::ThirdEdge;
        dimension.handle = 0xD960u;
        dimension.setDefPoint(DRW_Coord(-3.0, 4.0, 5.0));
        dimension.setTextPoint(DRW_Coord(1.5, 2.5, 0.0));
        dimension.setText("whole-operation dimension");
        dimension.setStyle("STANDARD");
        dynamicConstraintDimension.handle =
            kDynamicConstraintDimensionHandle;
        dynamicConstraintDimension.layer = "*ADSK_CONSTRAINTS";
        dynamicConstraintDimension.setDefPoint(DRW_Coord{15.0, 16.0, 17.0});
        dynamicConstraintDimension.setTextPoint(DRW_Coord{15.5, 16.5, 0.0});
        dynamicConstraintDimension.setText(
            "whole-operation dynamic constraint");
        dynamicConstraintDimension.setStyle("STANDARD");
        DxfDimensionDstyleTestAccess::setOverrides(
            dynamicConstraintDimension);
        legacyDynamicConstraintDimension.handle =
            kLegacyDynamicConstraintDimensionHandle;
        legacyDynamicConstraintDimension.layer =
            "*LayerNameForDynamicConstraint";
        legacyDynamicConstraintDimension.setDefPoint(
            DRW_Coord{18.0, 19.0, 20.0});
        legacyDynamicConstraintDimension.setTextPoint(
            DRW_Coord{18.5, 19.5, 0.0});
        legacyDynamicConstraintDimension.setText(
            "whole-operation legacy dynamic constraint");
        legacyDynamicConstraintDimension.setStyle("STANDARD");
    }

    void initializeDimensionsAndAnnotations() {
        const auto initDimension = [](DRW_Dimension& value,
                                      std::uint32_t handle,
                                      double coordinate) {
            value.handle = handle;
            value.setDefPoint(DRW_Coord(coordinate, coordinate + 1.0,
                                        coordinate + 2.0));
            value.setTextPoint(DRW_Coord(coordinate + 0.5,
                                         coordinate + 1.5, 0.0));
            value.setText("whole-operation subtype dimension");
            value.setStyle("STANDARD");
        };
        initDimension(linearDimension, 0xD961u, 10.0);
        linearDimension.setDef1Point(DRW_Coord(10.0, 11.0, 12.0));
        linearDimension.setDef2Point(DRW_Coord(13.0, 14.0, 15.0));
        initDimension(radialDimension, 0xD962u, 20.0);
        radialDimension.setDiameterPoint(DRW_Coord(22.0, 20.0, 20.0));
        radialDimension.setLeaderLength(3.0);
        initDimension(diametricDimension, 0xD963u, 30.0);
        diametricDimension.setDiameter1Point(DRW_Coord(32.0, 30.0, 30.0));
        diametricDimension.setLeaderLength(4.0);
        initDimension(angularDimension, 0xD964u, 40.0);
        angularDimension.setFirstLine1(DRW_Coord(40.0, 40.0, 0.0));
        angularDimension.setFirstLine2(DRW_Coord(41.0, 40.0, 0.0));
        angularDimension.setSecondLine1(DRW_Coord(40.0, 41.0, 0.0));
        angularDimension.setSecondLine2(DRW_Coord(41.0, 41.0, 0.0));
        angularDimension.setDimPoint(DRW_Coord(40.5, 40.5, 0.0));
        initDimension(angular3pDimension, 0xD965u, 50.0);
        angular3pDimension.setFirstLine(DRW_Coord(50.0, 50.0, 0.0));
        angular3pDimension.setSecondLine(DRW_Coord(51.0, 50.0, 0.0));
        angular3pDimension.SetVertexPoint(DRW_Coord(50.0, 51.0, 0.0));
        angular3pDimension.setDimPoint(DRW_Coord(50.5, 50.5, 0.0));
        initDimension(ordinateDimension, 0xD966u, 60.0);
        ordinateDimension.setFirstLine(DRW_Coord(61.0, 62.0, 63.0));
        ordinateDimension.setSecondLine(DRW_Coord(64.0, 65.0, 66.0));
        arcDimension.handle = 0xD967u;
        arcDimension.setArcDefPoint(DRW_Coord(70.0, 71.0, 72.0));
        arcDimension.setTextPoint(DRW_Coord(70.5, 71.5, 0.0));
        arcDimension.setText("whole-operation arc dimension");
        arcDimension.setStyle("STANDARD");
        arcDimension.setExtLine1(DRW_Coord(71.0, 70.0, 0.0));
        arcDimension.setExtLine2(DRW_Coord(71.0, 72.0, 0.0));
        arcDimension.setArcCenter(DRW_Coord(70.0, 71.0, 0.0));
        arcDimension.setLeaderPt1(DRW_Coord(72.0, 71.0, 0.0));
        arcDimension.leaderPt2 = DRW_Coord(73.0, 71.0, 0.0);
        arcDimension.arcStartAngle = 0.25;
        arcDimension.arcEndAngle = 1.75;
        arcDimension.isPartial = true;
        arcDimension.hasLeader = true;
        largeRadialDimension.handle = 0xD968u;
        largeRadialDimension.setCenterPoint(DRW_Coord(80.0, 81.0, 82.0));
        largeRadialDimension.setTextPoint(DRW_Coord(80.5, 81.5, 0.0));
        largeRadialDimension.setText("whole-operation large radial");
        largeRadialDimension.setStyle("STANDARD");
        largeRadialDimension.setChordPoint(DRW_Coord(83.0, 80.0, 82.0));
        largeRadialDimension.overrideCenterPoint = DRW_Coord(80.0, 81.0, 82.0);
        largeRadialDimension.jogPoint = DRW_Coord(84.0, 82.0, 0.0);
        largeRadialDimension.jogAngle = 0.375;
        tolerance.handle = 0xD969u;
        tolerance.dimStyleName = "STANDARD";
        tolerance.insertionPoint = DRW_Coord(90.0, 91.0, 92.0);
        tolerance.text = "whole-operation tolerance";
        tolerance.extPoint = DRW_Coord(0.0, 0.0, 1.0);
        tolerance.xAxisDirectionVector = DRW_Coord(1.0, 0.0, 0.0);
        rtext.handle = 0xD96Au;
        rtext.basePoint = DRW_Coord(95.0, 96.0, 0.0);
        rtext.text = "whole-operation RTEXT";
        rtext.height = 2.5;
        rtext.angle = 30.0;
        rtext.style = "STANDARD";
        rtext.m_rTextFlags = 1;
        rtext.extPoint = DRW_Coord(0.0, 0.0, 1.0);
        arcAlignedText.handle = 0xD96Bu;
        arcAlignedText.text = "whole-operation arc-aligned text";
        arcAlignedText.style = "STANDARD";
        arcAlignedText.m_fontName = "SIMPLEX.SHX";
        arcAlignedText.m_bigFontName = "BIGFONT.SHX";
        arcAlignedText.m_center = DRW_Coord(100.0, 101.0, 0.0);
        arcAlignedText.m_radius = 12.0;
        arcAlignedText.m_startAngle = 0.25;
        arcAlignedText.m_endAngle = 1.25;
        arcAlignedText.m_xScale = "1.2";
        arcAlignedText.m_textSize = "2.25";
        arcAlignedText.m_charSpacing = "0.75";
        arcAlignedText.m_offsetFromArc = "0.5";
        arcAlignedText.m_rightOffset = "0.25";
        arcAlignedText.m_leftOffset = "0.125";
        arcAlignedText.m_rawColor = 0x010203;
        arcAlignedText.m_characterSet = 1;
        arcAlignedText.m_pitchAndFamily = 2;
        arcAlignedText.m_isShx = 1;
        arcAlignedText.m_isBold = 1;
        arcAlignedText.m_isItalic = 1;
        arcAlignedText.m_isUnderlined = 1;
        arcAlignedText.m_alignment = 2;
        arcAlignedText.m_isReverse = 1;
        arcAlignedText.m_wizardFlag = 1;
        arcAlignedText.m_textPosition = 1;
        arcAlignedText.m_textDirection = 1;
    }

    void initializeLightingAndViewTables() {
        light.handle = 0xD96Cu;
        light.m_classVersion = 1;
        light.m_name = "WHOLE_OPERATION_LIGHT";
        light.m_type = 2;
        light.m_status = true;
        light.m_color = 3;
        light.m_plotGlyph = true;
        light.m_intensity = 2.5;
        light.m_position = DRW_Coord(110.0, 111.0, 112.0);
        light.m_target = DRW_Coord(113.0, 114.0, 115.0);
        light.m_attenuationType = 1;
        light.m_useAttenuationLimits = true;
        light.m_attenuationStartLimit = 0.5;
        light.m_attenuationEndLimit = 12.5;
        light.m_hotspotAngle = 0.25;
        light.m_falloffAngle = 0.75;
        light.m_castShadows = true;
        light.m_shadowType = 1;
        light.m_shadowMapSize = 512;
        light.m_shadowMapSoftness = 2;
        DRW_View cameraView;
        cameraView.handle = 0xD96Eu;
        cameraView.name = "WHOLE_OPERATION_CAMERA_VIEW";
        cameraView.size = DRW_Coord(640.0, 480.0, 0.0);
        cameraView.center = DRW_Coord(0.5, 0.5, 0.0);
        cameraView.viewDirectionFromTarget = DRW_Coord(0.0, 0.0, 1.0);
        cameraView.targetPoint = DRW_Coord(10.0, 20.0, 30.0);
        storage.views.push_back(cameraView);
        DRW_View directView;
        directView.handle = kDirectViewHandle;
        directView.name = "WHOLE_OPERATION_DIRECT_VIEW";
        directView.size = DRW_Coord(320.0, 200.0, 0.0);
        directView.center = DRW_Coord(12.0, 18.0, 0.0);
        directView.viewDirectionFromTarget = DRW_Coord(0.0, 0.0, 1.0);
        directView.targetPoint = DRW_Coord(-4.0, 8.0, 12.0);
        directView.lensLen = 42.0;
        directView.twistAngle = 15.0;
        directView.viewMode = 1;
        directView.renderMode = 2;
        directView.cameraPlottable = true;
        storage.views.push_back(directView);
        DRW_UCS directUcs;
        directUcs.handle = kDirectUcsHandle;
        directUcs.name = "WHOLE_OPERATION_DIRECT_UCS";
        directUcs.origin = DRW_Coord(4.0, 5.0, 6.0);
        directUcs.xAxisDirection = DRW_Coord(1.0, 0.0, 0.0);
        directUcs.yAxisDirection = DRW_Coord(0.0, 1.0, 0.0);
        directUcs.orthoOrigin = DRW_Coord(1.0, 2.0, 3.0);
        directUcs.elevation = 2.5;
        directUcs.orthographicOptions = {
            {2, DRW_Coord(1.0, 2.0, 3.0)},
            {5, DRW_Coord(4.0, 5.0, 6.0)}};
        storage.ucsList.push_back(directUcs);
        DRW_AppId directAppId;
        directAppId.handle = kDirectAppIdHandle;
        directAppId.name = "WHOLE_OPERATION_APPID";
        storage.appIds.push_back(directAppId);
        DRW_Vport activeVport;
        activeVport.name = "*ACTIVE";
        storage.VPorts.push_back(activeVport);
        DRW_Vport directVport;
        directVport.handle = kDirectVportHandle;
        directVport.name = "WHOLE_OPERATION_DIRECT_VPORT";
        directVport.center = DRW_Coord(12.0, 14.0, 0.0);
        directVport.snapBase = DRW_Coord(1.0, 2.0, 0.0);
        directVport.snapSpacing = DRW_Coord(3.0, 4.0, 0.0);
        directVport.gridSpacing = DRW_Coord(5.0, 6.0, 0.0);
        directVport.viewDir = DRW_Coord(0.0, 0.0, 1.0);
        directVport.viewTarget = DRW_Coord(7.0, 8.0, 9.0);
        directVport.height = 75.0;
        directVport.ratio = 1.6;
        directVport.twistAngle = 30.0;
        directVport.snap = 1;
        directVport.grid = 1;
        storage.VPorts.push_back(directVport);
        camera.handle = 0xD96Du;
        camera.m_viewHandle = cameraView.handle;
        geoPositionMarker.handle = 0xD96Fu;
        geoPositionMarker.m_classVersion = 1u;
        geoPositionMarker.m_position = DRW_Coord(120.0, 121.0, 122.0);
        geoPositionMarker.m_radius = 6.5;
        geoPositionMarker.m_notes = "whole-operation geo marker";
        geoPositionMarker.m_landingGap = 0.75;
        geoPositionMarker.m_mtextVisible = true;
        geoPositionMarker.m_textAlignment = 2u;
        geoPositionMarker.m_enableFrameText = false;
        geoPositionMarkerEmbedded.handle = 0xD970u;
        geoPositionMarkerEmbedded.m_classVersion = 1u;
        geoPositionMarkerEmbedded.m_position = DRW_Coord(123.0, 124.0, 125.0);
        geoPositionMarkerEmbedded.m_radius = 8.5;
        geoPositionMarkerEmbedded.m_notes = "whole-operation embedded geo marker";
        geoPositionMarkerEmbedded.m_landingGap = 1.25;
        geoPositionMarkerEmbedded.m_mtextVisible = true;
        geoPositionMarkerEmbedded.m_textAlignment = 1u;
        geoPositionMarkerEmbedded.m_enableFrameText = true;
        geoPositionMarkerEmbedded.mtext = std::make_unique<DRW_MText>();
        geoPositionMarkerEmbedded.mtext->text = "whole-operation embedded frame";
        geoPositionMarkerEmbedded.mtext->basePoint =
            DRW_Coord(123.0, 124.0, 125.0);
        geoPositionMarkerEmbedded.mtext->height = 1.75;
        geoPositionMarkerEmbedded.mtext->widthscale = 5.0;
        geoPositionMarkerEmbedded.mtext->style = "STANDARD";
    }

    void initializeSectionAndTextRecords() {
        sectionObject.handle = 0xD971u;
        sectionObject.m_state = 3u;
        sectionObject.m_flags = 5u;
        sectionObject.m_name = "WHOLE_OPERATION_SECTION";
        sectionObject.m_vertDir = DRW_Coord(0.0, 0.0, 1.0);
        sectionObject.m_topHeight = 12.0;
        sectionObject.m_bottomHeight = -4.0;
        sectionObject.m_indicatorAlpha = 128u;
        sectionObject.m_indicatorColor = 6u;
        sectionObject.m_verts = {DRW_Coord(1.0, 2.0, 3.0),
                                 DRW_Coord(4.0, 5.0, 6.0)};
        sectionObject.m_blVerts = {DRW_Coord(-1.0, -2.0, -3.0)};
        mpolygon.handle = 0xD972u;
        mpolygon.dxfVersion = 1;
        mpolygon.name = "SOLID";
        mpolygon.solid = 1;
        mpolygon.basePoint.z = 2.0;
        mpolygon.fillColorAci = 5;
        mpolygon.annotatedBoundary = 1;
        mpolygon.xDirX = 1.0;
        auto mpolygonLoop = std::make_shared<DRW_HatchLoop>(2);
        auto mpolygonBoundary = std::make_shared<DRW_LWPolyline>();
        mpolygonBoundary->flags = 1;
        mpolygonBoundary->addVertex(DRW_Vertex2D(1.0, 1.0, 0.0));
        mpolygonBoundary->addVertex(DRW_Vertex2D(4.0, 1.0, 0.0));
        mpolygonBoundary->addVertex(DRW_Vertex2D(4.0, 3.0, 0.0));
        mpolygonBoundary->addVertex(DRW_Vertex2D(1.0, 3.0, 0.0));
        mpolygonLoop->objlist.push_back(mpolygonBoundary);
        mpolygonLoop->update();
        mpolygon.appendLoop(mpolygonLoop);
        viewport.handle = 0xD973u;
        viewport.pswidth = 210.0;
        viewport.psheight = 148.0;
        viewport.vpstatus = 1;
        viewport.vpID = 2;
        viewport.centerPX = 105.0;
        viewport.centerPY = 74.0;
        viewport.viewDir = DRW_Coord(0.0, 0.0, 1.0);
        viewport.viewTarget = DRW_Coord(10.0, 20.0, 30.0);
        viewport.viewHeight = 100.0;
        viewport.snapSpPX = 5.0;
        viewport.snapSpPY = 6.0;
        viewport.gridSpX = 10.0;
        viewport.gridSpY = 12.0;
        viewport.styleSheet = "WHOLE_OPERATION_STYLE";
        arc.handle = kArcHandle;
        arc.basePoint = DRW_Coord(-3.0, 2.0, 5.0);
        arc.radious = 6.5;
        arc.staangle = 0.25;
        arc.endangle = 2.75;
        arc.thickness = 1.25;
        ellipse.handle = kEllipseHandle;
        ellipse.basePoint = DRW_Coord(7.0, -4.0, 2.0);
        ellipse.secPoint = DRW_Coord(4.0, 1.0, 0.0);
        ellipse.ratio = 0.5;
        ellipse.staparam = 0.2;
        ellipse.endparam = 2.4;
        ellipse.extPoint = DRW_Coord(0.0, 0.0, 1.0);
        point.handle = kPointHandle;
        point.basePoint = DRW_Coord(-2.0, 3.0, 4.0);
        point.xAxisAngle = 0.75;
        line3d.handle = k3DLineHandle;
        line3d.basePoint = DRW_Coord(1.0, 2.0, 3.0);
        line3d.secPoint = DRW_Coord(4.0, 5.0, 6.0);
        solid.handle = kSolidHandle;
        solid.basePoint = DRW_Coord(0.0, 0.0, 1.5);
        solid.secPoint = DRW_Coord(3.0, 0.0, 1.5);
        solid.thirdPoint = DRW_Coord(3.0, 2.0, 1.5);
        solid.fourPoint = DRW_Coord(0.0, 2.0, 1.5);
        trace.handle = kTraceHandle;
        trace.basePoint = DRW_Coord(0.0, 0.0, 2.0);
        trace.secPoint = DRW_Coord(3.0, 0.0, 2.0);
        trace.thirdPoint = DRW_Coord(3.0, 2.0, 2.0);
        trace.fourPoint = DRW_Coord(0.0, 2.0, 2.0);
        text.handle = kTextHandle;
        text.basePoint = DRW_Coord(12.0, -3.0, 1.0);
        text.text = "whole-operation TEXT";
        text.height = 2.0;
        text.angle = 15.0;
        text.widthscale = 1.2;
        text.style = "STANDARD";
        mtext.handle = kMTextHandle;
        mtext.basePoint = DRW_Coord(4.0, 5.0, 6.0);
        mtext.text = "whole-operation MTEXT";
        mtext.height = 1.5;
        mtext.widthscale = 12.0;
        mtext.style = "STANDARD";
        mtext.m_definedHeight = 2.25;
        mtext.m_definedHeightPresent = true;
        mtext.m_backgroundFlags = 1;
        mtext.m_backgroundScale = 1.35;
        mtext.m_backgroundColor = 3;
        mtext.m_backgroundColorTrue = 0x123456;
        mtext.m_backgroundColorName = "WHOLE_OPERATION_BACKGROUND_COLOR";
        mtext.m_backgroundTransparency = 0x02000000;
        ray.handle = kRayHandle;
        ray.basePoint = DRW_Coord(-5.0, 7.0, 2.0);
        ray.secPoint = DRW_Coord(1.0, 2.0, 3.0);
        xline.handle = kXlineHandle;
        xline.basePoint = DRW_Coord(8.0, -6.0, 4.0);
        xline.secPoint = DRW_Coord(-2.0, 1.0, 0.5);
    }

    void initializeHelixMaterialPointCloudAndSurfaceRecords() {
        helix.handle = kHelixHandle;
        helix.m_majorVersion = 1;
        helix.m_maintVersion = 2;
        helix.degree = 2;
        helix.flags = 8;
        helix.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
        helix.controllist = {
            std::make_shared<DRW_Coord>(DRW_Coord(1.0, 0.0, 0.0)),
            std::make_shared<DRW_Coord>(DRW_Coord(0.0, 1.0, 2.0)),
            std::make_shared<DRW_Coord>(DRW_Coord(-1.0, 0.0, 4.0))};
        helix.axisBasePt = DRW_Coord(2.0, 3.0, 4.0);
        helix.startPt = DRW_Coord(3.0, 3.0, 4.0);
        helix.axisVector = DRW_Coord(0.0, 0.0, 1.0);
        helix.radius = 1.0;
        helix.turns = 2.5;
        helix.turnHeight = 3.0;
        helix.handedness = true;
        helix.constraintType = 1;
        material.handle = kMaterialHandle;
        material.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        material.m_name = "WHOLE_OPERATION_MATERIAL";
        material.m_description = "material allocation retry";
        pointCloudColorMap.handle = kPointCloudColorMapHandle;
        pointCloudColorMap.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        pointCloudColorMap.m_classVersion = 4;
        pointCloudColorMap.m_defaultIntensityColorScheme = "intensity ramp";
        pointCloudColorMap.m_defaultElevationColorScheme = "elevation ramp";
        pointCloudColorMap.m_defaultClassificationColorScheme = "classification ramp";
        pointCloudColorMap.m_colorRamps = {
            {2, 3u, {"ground", "canopy", "roof"}},
            {3, 2u, {"low", "high"}}};
        pointCloudColorMap.m_colorRampCount =
            static_cast<std::uint32_t>(pointCloudColorMap.m_colorRamps.size());
        pointCloudColorMap.m_classificationColorRamps = {
            {4, 2u, {"road", "rail"}}};
        pointCloudColorMap.m_classificationColorRampCount =
            static_cast<std::uint32_t>(pointCloudColorMap.m_classificationColorRamps.size());
        navisworksModelDef.handle = kNavisworksModelDefHandle;
        navisworksModelDef.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        navisworksModelDef.m_flags = 3;
        navisworksModelDef.m_path = "models/" + std::string(160u, 'n') + ".nwd";
        navisworksModelDef.m_status = true;
        navisworksModelDef.m_minExtent = DRW_Coord(-1.5, -2.5, -3.5);
        navisworksModelDef.m_maxExtent = DRW_Coord(4.5, 5.5, 6.5);
        navisworksModelDef.m_hostDrawingVisibility = true;
        pointCloudDefinition.handle = kPointCloudDefinitionHandle;
        pointCloudDefinition.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        pointCloudDefinition.m_kind = DRW_PointCloudDef::Definition;
        pointCloudDefinition.m_classVersion = 1;
        pointCloudDefinition.m_sourceFilename =
            "pointcloud/" + std::string(96u, 'a') + ".rcs";
        pointCloudDefinition.m_isLoaded = true;
        pointCloudDefinition.m_pointCount = 123456u;
        pointCloudDefinition.m_extentsMin = DRW_Coord(-1.0, -2.0, -3.0);
        pointCloudDefinition.m_extentsMax = DRW_Coord(4.0, 5.0, 6.0);
        pointCloudDefinitionEx.handle = kPointCloudDefinitionExHandle;
        pointCloudDefinitionEx.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        pointCloudDefinitionEx.m_kind = DRW_PointCloudDef::DefinitionEx;
        pointCloudDefinitionEx.m_classVersion = 2;
        pointCloudDefinitionEx.m_sourceFilename =
            "pointcloud-ex/" + std::string(80u, 'b') + ".rcs";
        pointCloudDefinitionEx.m_isLoaded = true;
        pointCloudDefinitionEx.m_pointCount = 654321u;
        pointCloudDefinitionEx.m_extentsMin = DRW_Coord(-7.0, -8.0, -9.0);
        pointCloudDefinitionEx.m_extentsMax = DRW_Coord(10.0, 11.0, 12.0);
        pointCloudReactor.handle = kPointCloudReactorHandle;
        pointCloudReactor.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        pointCloudReactor.m_kind = DRW_PointCloudDef::Reactor;
        pointCloudReactor.m_classVersion = 3;
        pointCloudReactorEx.handle = kPointCloudReactorExHandle;
        pointCloudReactorEx.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        pointCloudReactorEx.m_kind = DRW_PointCloudDef::ReactorEx;
        pointCloudReactorEx.m_classVersion = 4;
        pointCloud.handle = kPointCloudHandle;
        pointCloud.classVersion = 2u;
        pointCloud.origin = DRW_Coord(11.0, 12.0, 13.0);
        pointCloud.savedFilename = "clouds/whole-operation.rcs";
        pointCloud.sourceFileCount = 2;
        pointCloud.sourceFiles = {"clouds/part-a.rcs", "clouds/part-b.rcs"};
        pointCloud.extentsMin = DRW_Coord(-10.0, -20.0, -30.0);
        pointCloud.extentsMax = DRW_Coord(40.0, 50.0, 60.0);
        pointCloud.pointCount = 987654u;
        pointCloud.ucsName = "WHOLE_OPERATION_POINTCLOUD_UCS";
        pointCloud.ucsOrigin = DRW_Coord(1.0, 2.0, 3.0);
        pointCloud.ucsXDirection = DRW_Coord(0.0, 1.0, 0.0);
        pointCloud.ucsYDirection = DRW_Coord(-1.0, 0.0, 0.0);
        pointCloud.ucsZDirection = DRW_Coord(0.0, 0.0, 1.0);
        pointCloud.definitionHandle = kPointCloudDefinitionHandle;
        pointCloud.reactorHandle = kPointCloudReactorHandle;
        pointCloudEx.handle = kPointCloudExHandle;
        pointCloudEx.classVersion = 3u;
        pointCloudEx.extentsMin = DRW_Coord(-100.0, -200.0, -300.0);
        pointCloudEx.extentsMax = DRW_Coord(400.0, 500.0, 600.0);
        pointCloudEx.ucsOrigin = DRW_Coord(7.0, 8.0, 9.0);
        pointCloudEx.ucsXDirection = DRW_Coord(0.0, 1.0, 0.0);
        pointCloudEx.ucsYDirection = DRW_Coord(-1.0, 0.0, 0.0);
        pointCloudEx.ucsZDirection = DRW_Coord(0.0, 0.0, 1.0);
        pointCloudEx.isLocked = true;
        pointCloudEx.definitionHandle = kPointCloudDefinitionExHandle;
        pointCloudEx.reactorHandle = kPointCloudReactorExHandle;
        pointCloudEx.name = "whole-operation pointcloud-ex";
        pointCloudEx.showIntensity = true;
        pointCloudEx.showCropping = true;
        pointCloudEx.croppingCount = 1;
        pointCloudEx.stylizationType = 2;
        pointCloudEx.intensityColorScheme = "intensity";
        pointCloudEx.currentColorScheme = "current";
        pointCloudEx.classificationColorScheme = "classification";
        pointCloudEx.elevationMin = -5.5;
        pointCloudEx.elevationMax = 25.5;
        pointCloudEx.intensityMin = 0.0;
        pointCloudEx.intensityMax = 65535.0;
        pointCloudEx.intensityOutOfRangeBehavior = 1;
        pointCloudEx.elevationOutOfRangeBehavior = 2;
        pointCloudEx.elevationApplyToFixedRange = true;
        pointCloudEx.intensityAsGradient = true;
        pointCloudEx.elevationAsGradient = true;
        DRW_PointCloudExCropping cropping;
        cropping.type = 1;
        cropping.isInside = true;
        cropping.isInverted = false;
        cropping.cropPlane = DRW_Coord(1.0, 2.0, 3.0);
        cropping.cropXDirection = DRW_Coord(1.0, 0.0, 0.0);
        cropping.cropYDirection = DRW_Coord(0.0, 1.0, 0.0);
        cropping.pointCount = 3;
        cropping.points = {DRW_Coord(1.0, 2.0, 3.0),
            DRW_Coord(4.0, 5.0, 6.0), DRW_Coord(7.0, 8.0, 9.0)};
        pointCloudEx.croppings.push_back(cropping);
        navisworksModel.handle = kNavisworksModelHandle;
        navisworksModel.flags = 5u;
        navisworksModel.definitionHandle = kNavisworksModelDefHandle;
        navisworksModel.transform = {1.0, 0.0, 0.0, 2.0,
            0.0, 1.0, 0.0, 3.0, 0.0, 0.0, 1.0, 4.0,
            5.0, 6.0, 7.0, 1.0};
        navisworksModel.unitFactor = 0.25;
        loftedSurface.handle = kLoftedSurfaceHandle;
        loftedSurface.modelerFormatVersion = 1;
        loftedSurface.uIsolines = 10;
        loftedSurface.vIsolines = 11;
        loftedSurface.planeNormalLoftingType = 1;
        loftedSurface.startDraftAngle = 0.2;
        loftedSurface.endDraftAngle = 0.3;
        loftedSurface.startDraftMagnitude = 0.4;
        loftedSurface.endDraftMagnitude = 0.5;
        loftedSurface.arcLengthParameterization = true;
        loftedSurface.closedSurfaces = true;
        loftedSurface.solid = true;
        loftedSurface.ruledSurface = true;
        loftedSurface.virtualGuide = true;
        loftedSurface.loftEntityTransform[3] = 0.25;
        loftedSurface.loftEntityTransform[7] = 0.5;
        loftedSurface.loftEntityTransform[11] = 0.75;
        loftedSurface.dxfReferenceData.emplace_back(90, std::int32_t{2});
        loftedSurface.dxfReferenceData.emplace_back(
            310, std::vector<std::uint8_t>{0x12u, 0x34u});
        sweptSurface.handle = kSweptSurfaceHandle;
        sweptSurface.modelerFormatVersion = 1;
        sweptSurface.uIsolines = 12;
        sweptSurface.vIsolines = 13;
        sweptSurface.sweepEntityId = 101u;
        sweptSurface.sweepData = {0x21u, 0x22u};
        sweptSurface.pathEntityId = 202u;
        sweptSurface.pathData = {0x31u, 0x32u, 0x33u};
        sweptSurface.referenceVector = DRW_Coord(1.0, 2.0, 3.0);
        sweptSurface.sweepAlignmentFlags = 2;
        sweptSurface.pathFlags = 3;
        sweptSurface.draftAngle = 0.125;
        sweptSurface.draftStartDistance = 0.25;
        sweptSurface.draftEndDistance = 0.5;
        sweptSurface.twistAngle = 0.75;
        sweptSurface.scaleFactor = 1.25;
        sweptSurface.alignAngle = 0.875;
        sweptSurface.sweepEntityTransform[3] = 0.5;
        sweptSurface.pathEntityTransform[7] = 0.75;
        sweptSurface.sweepEntityTransformed[11] = 1.0;
        sweptSurface.pathEntityTransformed[15] = 1.25;
        sweptSurface.solid = true;
        sweptSurface.alignStart = true;
        sweptSurface.bank = true;
        sweptSurface.basePointSet = true;
        sweptSurface.sweepEntityTransformComputed = true;
        sweptSurface.pathEntityTransformComputed = true;
        planeSurface.handle = kPlaneSurfaceHandle;
        planeSurface.modelerFormatVersion = 1;
        planeSurface.uIsolines = 2;
        planeSurface.vIsolines = 3;
        extrudedSurface.handle = kExtrudedSurfaceHandle;
        extrudedSurface.modelerFormatVersion = 1;
        extrudedSurface.uIsolines = 4;
        extrudedSurface.vIsolines = 5;
        extrudedSurface.classId = 2;
        extrudedSurface.dxfBinaryData = {0x21u, 0x43u};
        extrudedSurface.sweepVector = DRW_Coord(0.0, 0.0, 1.0);
        extrudedSurface.referenceVector = DRW_Coord(1.0, 2.0, 3.0);
        extrudedSurface.sweepAlignmentFlags = 3;
        extrudedSurface.pathFlags = 7;
        extrudedSurface.draftAngle = 0.1;
        extrudedSurface.draftStartDistance = 0.25;
        extrudedSurface.draftEndDistance = 0.5;
        extrudedSurface.twistAngle = 0.75;
        extrudedSurface.scaleFactor = 1.25;
        extrudedSurface.alignAngle = 0.5;
        extrudedSurface.solid = true;
        extrudedSurface.alignStart = true;
        extrudedSurface.bank = true;
        extrudedSurface.basePointSet = true;
        extrudedSurface.sweepEntityTransformComputed = true;
        extrudedSurface.pathEntityTransformComputed = true;
        extrudedSurface.extrudedTransform[3] = 0.25;
        extrudedSurface.sweepEntityTransform[3] = 1.25;
        extrudedSurface.pathEntityTransform[7] = 1.5;
        revolvedSurface.handle = kRevolvedSurfaceHandle;
        revolvedSurface.modelerFormatVersion = 1;
        revolvedSurface.uIsolines = 6;
        revolvedSurface.vIsolines = 7;
        revolvedSurface.id = 2;
        revolvedSurface.dxfBinaryData = {0x65u, 0x87u};
        revolvedSurface.axisPoint = DRW_Coord(1.0, 2.0, 3.0);
        revolvedSurface.axisVector = DRW_Coord(0.0, 1.0, 2.0);
        revolvedSurface.revolveAngle = 1.5;
        revolvedSurface.startAngle = 0.25;
        revolvedSurface.draftAngle = 0.5;
        revolvedSurface.draftStartDistance = 0.75;
        revolvedSurface.draftEndDistance = 1.0;
        revolvedSurface.twistAngle = 1.25;
        revolvedSurface.solid = true;
        revolvedSurface.closeToAxis = true;
        revolvedSurface.transform[3] = 0.25;
        revolvedSurface.transform[7] = 0.5;
        revolvedSurface.transform[11] = 0.75;
        nurbsSurface.handle = kNurbsSurfaceHandle;
        nurbsSurface.modelerFormatVersion = 1;
        nurbsSurface.uIsolines = 14;
        nurbsSurface.vIsolines = 15;
        nurbsSurface.short170 = 16;
        nurbsSurface.cvHullDisplay = true;
        nurbsSurface.uvec1 = DRW_Coord(1.0, 0.0, 0.0);
        nurbsSurface.vvec1 = DRW_Coord(0.0, 1.0, 0.0);
        nurbsSurface.uvec2 = DRW_Coord(2.0, 0.0, 0.0);
        nurbsSurface.vvec2 = DRW_Coord(0.0, 2.0, 0.0);
        scale.handle = kScaleHandle;
        scale.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        scale.name = "WHOLE_OPERATION_SCALE";
        scale.paperUnits = 2.0;
        scale.drawingUnits = 5.0;
        scale.isUnitScale = false;
        background.handle = kBackgroundHandle;
        background.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        background.m_kind = DRW_Background::Solid;
        background.m_classVersion = 1;
        background.m_solidColor = 0x010203;
        plotSettings.handle = kPlotSettingsHandle;
        plotSettings.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        plotSettings.pageSetupName = "WHOLE_OPERATION_PAGE_SETUP";
        plotSettings.printerConfig = "WHOLE_OPERATION_PRINTER";
        plotSettings.paperSize = "ISO_A4_(210.00_x_297.00_MM)";
        plotSettings.paperWidth = 210.0;
        plotSettings.paperHeight = 297.0;
        plotSettings.marginLeft = 4.0;
        plotSettings.marginBottom = 5.0;
        plotSettings.marginRight = 6.0;
        plotSettings.marginTop = 7.0;
        plotSettings.plotOriginX = 1.0;
        plotSettings.plotOriginY = 2.0;
        plotSettings.paperUnits = 1;
        plotSettings.plotRotation = 2;
        plotSettings.plotType = 1;
        plotSettings.windowMinX = 10.0;
        plotSettings.windowMinY = 11.0;
        plotSettings.windowMaxX = 20.0;
        plotSettings.windowMaxY = 21.0;
        plotSettings.realWorldUnits = 1.0;
        plotSettings.drawingUnits = 2.0;
        plotSettings.currentStyleSheet = "WHOLE_OPERATION_STYLE";
        plotSettings.scaleType = 3;
        plotSettings.scaleFactor = 0.5;
        plotSettings.paperImageOriginX = 0.25;
        plotSettings.paperImageOriginY = 0.75;
        plotSettings.shadePlotMode = 1;
        plotSettings.shadePlotResLevel = 2;
        plotSettings.shadePlotCustomDPI = 150;
        wipeoutVariables.handle = kWipeoutVariablesHandle;
        wipeoutVariables.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        wipeoutVariables.m_classVersion = 0;
        wipeoutVariables.m_displayFrame = 1;
        sun.handle = kSunHandle;
        sun.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        sun.m_classVersion = 0;
        sun.m_isOn = true;
        sun.m_color = 7;
        sun.m_intensity = 0.625;
        sun.m_hasShadow = true;
        sun.m_julianDay = 2460000;
        sun.m_milliseconds = 43210000;
        sun.m_isDaylightSavings = true;
        sun.m_shadowType = 2;
        sun.m_shadowMapSize = 1024;
        sun.m_shadowSoftness = 3;
        geoData.handle = kDirectGeoDataHandle;
        geoData.parentHandle = 0x2Fu;
        geoData.m_version = 2;
        geoData.m_hostBlockHandle = 0x17u;
        geoData.m_designPoint = DRW_Coord(100.0, 200.0, 0.0);
        geoData.m_referencePoint = DRW_Coord(10.0, 20.0, 0.0);
        geoData.m_coordinateSystemDefinition = "LOCAL_GRID_PROFILE";
        geoData.m_geoRssTag = "LOCAL_GEODATA_TAG";
        layout.handle = kDirectLayoutHandle;
        layout.parentHandle = kCustomDictionaryHandle;
        layout.name = "WHOLE_OPERATION_LAYOUT";
        layout.tabOrder = 4;
        layout.layoutFlags = 1;
        layout.paperWidth = 210.0;
        layout.paperHeight = 297.0;
        layout.limMinX = -2.0;
        layout.limMinY = -3.0;
        layout.limMaxX = 20.0;
        layout.limMaxY = 30.0;
        layout.paperSize = "ISO_A4_(210.00_x_297.00_MM)";
        layout.currentStyleSheet = "WHOLE_OPERATION_STYLE";
        rawEntity.name = "WHOLE_OPERATION_RAW_ENTITY";
        rawEntity.handle = kDirectRawEntityHandle;
        rawEntity.parentHandle = DRW::DxfModelSpaceBlockRecordHandle;
        rawEntity.m_version = DRW::AC1027;
        rawEntity.groups.emplace_back(5, UTF8STRING("D980"));
        rawEntity.groups.emplace_back(330, UTF8STRING("1F"));
        rawEntity.groups.emplace_back(100, UTF8STRING("AcDbEntity"));
        rawEntity.groups.emplace_back(8, UTF8STRING("0"));
        rawEntity.groups.emplace_back(100, UTF8STRING("AcDbWholeOperation"));
        rawEntity.groups.emplace_back(90, std::int32_t{77});
    }

    void initializeOleAndUnderlayRecords() {
        ole2Frame.handle = kOle2FrameHandle;
        ole2Frame.m_oleVersion = 2u;
        ole2Frame.m_oleClient = "WHOLE_OPERATION_OLE2";
        ole2Frame.m_pt1 = DRW_Coord(1.0, 2.0, 0.0);
        ole2Frame.m_pt2 = DRW_Coord(7.0, 9.0, 0.0);
        ole2Frame.m_flags = 3u;
        ole2Frame.m_mode = 1u;
        ole2Frame.m_lockAspect = 1u;
        ole2Frame.m_payloadPresent = true;
        ole2Frame.m_payloadBytes = {0x00u, 0x1Fu, 0x80u, 0xFFu, 0x35u};
        ole2Frame.m_payloadByteCount = static_cast<std::uint32_t>(
            ole2Frame.m_payloadBytes.size());
        ole2Frame.m_declaredPayloadLength = ole2Frame.m_payloadByteCount;
        oleFrame.handle = kOleFrameHandle;
        oleFrame.m_flags = 2u;
        oleFrame.m_payloadPresent = true;
        oleFrame.m_payloadBytes = {0x80u, 0x00u, 0xFFu, 0xA5u};
        oleFrame.m_payloadByteCount = static_cast<std::uint32_t>(
            oleFrame.m_payloadBytes.size());
        oleFrame.m_declaredPayloadLength = oleFrame.m_payloadByteCount;
        shape.handle = kShapeHandle;
        shape.m_insertionPoint = DRW_Coord(8.0, 9.0, 10.0);
        shape.m_scale = 1.75;
        shape.m_rotation = 0.5;
        shape.m_widthFactor = 0.8;
        shape.m_oblique = 0.1;
        shape.m_thickness = 0.25;
        shape.m_extrusion = DRW_Coord(0.0, 0.0, 1.0);
        shape.m_styleName = "STANDARD";
        rasterVariables.handle = kRasterVariablesHandle;
        rasterVariables.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        rasterVariables.m_classVersion = 0;
        rasterVariables.m_imageFrame = 1;
        rasterVariables.m_imageQuality = 1;
        rasterVariables.m_units = 4;
        dictionaryVar.handle = kDictionaryVarHandle;
        dictionaryVar.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        dictionaryVar.m_schema = 1;
        dictionaryVar.m_value = "whole-operation dictionary value";
        dbColor.handle = kDbColorHandle;
        dbColor.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        dbColor.rgb = 0x123456;
        dbColor.setDxfColorIndex(7u);
        dbColor.bookName = "WHOLE_OPERATION_BOOK";
        dbColor.name = "ACCENT";
        underlayDefinition.handle = kUnderlayDefinitionHandle;
        underlayDefinition.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        underlayDefinition.kind = DRW_UnderlayDefinition::PDF;
        underlayDefinition.filename = "whole-operation-underlay.pdf";
        underlayDefinition.sheetName = "sheet-1";
        underlay.handle = kUnderlayHandle;
        underlay.kind = DRW_Underlay::PDF;
        underlay.position = DRW_Coord(141.0, 142.0, 143.0);
        underlay.scale = DRW_Coord(2.0, 3.0, 1.0);
        underlay.rotation = 0.25;
        underlay.flags = 2u;
        underlay.contrast = 80u;
        underlay.fade = 5u;
        underlay.definitionHandle = kUnderlayDefinitionHandle;
        underlay.clipBoundary = {DRW_Coord(0.0, 0.0), DRW_Coord(64.0, 0.0),
            DRW_Coord(64.0, 48.0), DRW_Coord(0.0, 48.0)};
        underlay.inverseClipBoundary = {DRW_Coord(8.0, 8.0),
            DRW_Coord(56.0, 8.0), DRW_Coord(56.0, 40.0),
            DRW_Coord(8.0, 40.0)};
        underlay.flags = static_cast<std::uint8_t>(underlay.flags | 0x10u);
        placeholder.handle = kDirectPlaceholderHandle;
        placeholder.parentHandle = kCustomDictionaryHandle;
    }

    void initializeRemainingObjectRecords() {
        lineType.handle = kLineTypeHandle;
        lineType.name = "WHOLE_OPERATION_LTYPE";
        lineType.desc = "whole-operation line type";
        lineType.path = {10.0, -5.0};
        lineType.size = 2;
        lineType.length = 15.0;
        storage.lineTypes.push_back(lineType);
        DRW_Textstyle textstyle;
        textstyle.handle = kDirectTextstyleHandle;
        textstyle.name = "WHOLE_OPERATION_TEXT_STYLE";
        textstyle.font = "simplex.shx";
        textstyle.height = 0.0;
        textstyle.width = 0.9;
        textstyle.oblique = 0.1;
        textstyle.genFlag = 2;
        textstyle.lastHeight = 2.0;
        storage.textStyles.push_back(textstyle);
        DRW_Dimstyle dimstyle;
        dimstyle.handle = kDirectDimstyleHandle;
        dimstyle.name = "WHOLE_OPERATION_DIMSTYLE";
        dimstyle.dimtxsty = textstyle.name;
        dimstyle.dimtxstyH.ref = textstyle.handle;
        dimstyle.dimpost = "<> mm";
        dimstyle.dimscale = 2.0;
        dimstyle.dimasz = 2.75;
        dimstyle.dimtxt = 3.5;
        dimstyle.dimdec = 3;
        dimstyle.dimazin = 2;
        storage.dimStyles.push_back(dimstyle);
        multiLeaderStyle.handle = kDirectMLeaderStyleHandle;
        multiLeaderStyle.parentHandle = kCustomDictionaryHandle;
        multiLeaderStyle.contentType = 2;
        multiLeaderStyle.description = "whole-operation MLEADERSTYLE";
        multiLeaderStyle.textDefault = "callout";
        multiLeaderStyle.textStyleHandle.ref = kDirectTextstyleHandle;
        multiLeaderStyle.textHeight = 2.25;
        multiLeaderStyle.arrowHeadSize = 1.75;
        multiLeaderStyle.maxLeaderPoints = 5;
        blockMultiLeaderStyle.handle = kBlockMLeaderStyleHandle;
        blockMultiLeaderStyle.parentHandle = kCustomDictionaryHandle;
        blockMultiLeaderStyle.contentType = 1;
        blockMultiLeaderStyle.description =
            "whole-operation block MLEADERSTYLE";
        blockMultiLeaderStyle.blockHandle.ref = kInsertBlockHandle;
        blockMultiLeaderStyle.blockScale = DRW_Coord{1.25, 1.5, 1.75};
        blockMultiLeaderStyle.blockScaleEnabled = true;
        typedXRecord.handle = kTypedXRecordHandle;
        typedXRecord.parentHandle = kCustomDictionaryHandle;
        typedXRecord.m_values.emplace_back(
            1, UTF8STRING("whole-operation typed XRECORD"));
        typedXRecord.m_values.emplace_back(90, std::int32_t{42});
        multiLeader.handle = kMultiLeaderHandle;
        multiLeader.styleHandle.ref = kDirectMLeaderStyleHandle;
        multiLeader.styleContentType = 2u;
        multiLeader.context.hasTextContents = true;
        multiLeader.context.textLabel = "whole-operation multi-leader text";
        multiLeader.context.contentBasePoint = DRW_Coord{2.0, 3.0, 4.0};
        multiLeader.context.textLocation = DRW_Coord{5.0, 6.0, 7.0};
        multiLeader.context.textHeight = 1.5;
        DRW_MLeaderRoot multiLeaderRoot;
        multiLeaderRoot.connectionPoint = DRW_Coord{1.0, 2.0, 3.0};
        multiLeaderRoot.direction = DRW_Coord{0.0, 1.0, 0.0};
        multiLeaderRoot.leaderIndex = 2;
        multiLeaderRoot.landingDistance = 4.5;
        DRW_MLeaderLeaderLine multiLeaderLine;
        multiLeaderLine.points = {DRW_Coord{1.0, 2.0, 3.0},
            DRW_Coord{4.0, 5.0, 6.0}, DRW_Coord{7.0, 8.0, 9.0}};
        multiLeaderLine.segmentIndex = 1;
        multiLeaderLine.leaderLineIndex = 3;
        multiLeaderLine.leaderType = 1;
        multiLeaderLine.color = 4;
        multiLeaderLine.lineWeight = 25;
        multiLeaderLine.arrowSize = 2.25;
        multiLeaderRoot.leaderLines.push_back(multiLeaderLine);
        multiLeader.context.roots.push_back(multiLeaderRoot);
        blockMultiLeader.handle = kBlockMLeaderHandle;
        blockMultiLeader.styleHandle.ref = kBlockMLeaderStyleHandle;
        blockMultiLeader.styleContentType = 1u;
        blockMultiLeader.context.hasContentsBlock = true;
        blockMultiLeader.context.blockTableRecordHandle.ref =
            kInsertBlockHandle;
        blockMultiLeader.context.blockNormal = DRW_Coord{0.0, 0.0, 1.0};
        blockMultiLeader.context.blockLocation =
            DRW_Coord{21.0, 22.0, 23.0};
        blockMultiLeader.context.blockScale =
            DRW_Coord{1.25, 1.5, 1.75};
        blockMultiLeader.context.blockRotation = 0.625;
        blockMultiLeader.context.blockColor = 4;
        blockMultiLeader.context.blockTransform = {
            1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0,
            0.0, 0.0, 1.0, 0.0, 21.0, 22.0, 23.0, 1.0};
        DRW_MLeaderRoot blockMultiLeaderRoot;
        blockMultiLeaderRoot.connectionPoint =
            DRW_Coord{24.0, 25.0, 26.0};
        blockMultiLeaderRoot.direction = DRW_Coord{0.0, 0.0, 1.0};
        blockMultiLeaderRoot.leaderIndex = 4;
        DRW_MLeaderLeaderLine blockMultiLeaderLine;
        blockMultiLeaderLine.points = {
            DRW_Coord{24.0, 25.0, 26.0}, DRW_Coord{27.0, 28.0, 29.0}};
        blockMultiLeaderLine.segmentIndex = 2;
        blockMultiLeaderLine.leaderLineIndex = 5;
        blockMultiLeaderLine.leaderType = 1;
        blockMultiLeaderLine.breaks.push_back({
            DRW_Coord{30.0, 31.0, 32.0}, DRW_Coord{33.0, 34.0, 35.0}});
        blockMultiLeaderRoot.leaderLines.push_back(blockMultiLeaderLine);
        blockMultiLeaderRoot.breaks.push_back({
            DRW_Coord{36.0, 37.0, 38.0}, DRW_Coord{39.0, 40.0, 41.0}});
        blockMultiLeader.context.roots.push_back(blockMultiLeaderRoot);
        DRW_MLeaderRoot blockMultiLeaderSecondRoot;
        blockMultiLeaderSecondRoot.connectionPoint =
            DRW_Coord{42.0, 43.0, 44.0};
        blockMultiLeaderSecondRoot.direction = DRW_Coord{1.0, 0.0, 0.0};
        blockMultiLeaderSecondRoot.leaderIndex = 6;
        DRW_MLeaderLeaderLine blockMultiLeaderSecondLine;
        blockMultiLeaderSecondLine.points = {
            DRW_Coord{42.0, 43.0, 44.0}, DRW_Coord{45.0, 46.0, 47.0}};
        blockMultiLeaderSecondLine.segmentIndex = 3;
        blockMultiLeaderSecondLine.leaderLineIndex = 7;
        blockMultiLeaderSecondLine.leaderType = 1;
        blockMultiLeaderSecondRoot.leaderLines.push_back(
            blockMultiLeaderSecondLine);
        blockMultiLeader.context.roots.push_back(blockMultiLeaderSecondRoot);
    }

public:
    void writeEntities() override {
        const auto check = [](const char* name, bool result) {
            if (!result && !allocationTracking)
                std::cerr << "whole-write entity failed: " << name << '\n';
            return result;
        };
        entitiesWritten = check("LINE", output.writeLine(&line))
            && check("CIRCLE", output.writeCircle(&circle))
            && check("LWPOLYLINE", output.writeLWPolyline(&polyline))
            && check("IMAGE", output.writeImage(
                &image, "whole-operation-image.png", 7u, image.ref) != nullptr)
            && check("WIPEOUT", output.writeWipeout(&wipeout))
            && check("MESH", output.writeMesh(&mesh))
            && check("SPLINE", output.writeSpline(&spline))
            && check("HATCH", output.writeHatch(&hatch))
            && check("LEADER", output.writeLeader(&leader))
            && check("MLINE", output.writeMLine(&mline))
            && check("POLYLINE", output.writePolyline(&polyline3))
            && check("INSERT", output.writeInsert(&insert))
            && check("block MULTILEADER",
                     output.writeMultiLeader(&blockMultiLeader))
            && check("POINTCLOUD", output.writePointCloud(&pointCloud))
            && check("POINTCLOUDEX", output.writePointCloudEx(&pointCloudEx))
            && check("NAVISWORKSMODEL", output.writeNavisworksModel(&navisworksModel))
            && check("ATTDEF", output.writeAttdef(
                &directAttdef, DRW::DxfModelSpaceBlockRecordHandle))
            && check("3DFACE", output.write3dface(&face))
            && check("DIMENSION", output.writeDimension(&dimension))
            && check("DYNAMIC_CONSTRAINT_DIMENSION",
                     output.writeDimension(&dynamicConstraintDimension))
            && check("LEGACY_DYNAMIC_CONSTRAINT_DIMENSION",
                     output.writeDimension(&legacyDynamicConstraintDimension))
            && check("DIMLINEAR", output.writeDimension(&linearDimension))
            && check("DIMRADIAL", output.writeDimension(&radialDimension))
            && check("DIMDIAMETRIC", output.writeDimension(&diametricDimension))
            && check("DIMANGULAR", output.writeDimension(&angularDimension))
            && check("DIMANGULAR3P", output.writeDimension(&angular3pDimension))
            && check("DIMORDINATE", output.writeDimension(&ordinateDimension))
            && check("ARC_DIMENSION", output.writeDimension(&arcDimension))
            && check("LARGE_RADIAL_DIMENSION", output.writeDimension(&largeRadialDimension))
            && check("TOLERANCE", output.writeTolerance(&tolerance))
            && check("RTEXT", output.writeRText(&rtext))
            && check("ARCALIGNEDTEXT", output.writeArcAlignedText(&arcAlignedText))
            && check("LIGHT", output.writeLight(&light))
            && check("CAMERA", output.writeCamera(&camera))
            && check("GEOPOSITIONMARKER", output.writeGeoPositionMarker(&geoPositionMarker))
            && check("GEOPOSITIONMARKER_EMBEDDED", output.writeGeoPositionMarker(&geoPositionMarkerEmbedded))
            && check("SECTIONOBJECT", output.writeSectionObject(&sectionObject))
            && check("MPOLYGON", output.writeMPolygon(&mpolygon))
            && check("VIEWPORT", output.writeViewport(&viewport))
            && check("ARC", output.writeArc(&arc))
            && check("ELLIPSE", output.writeEllipse(&ellipse))
            && check("POINT", output.writePoint(&point))
            && check("3DLINE", output.write3DLine(&line3d))
            && check("SOLID", output.writeSolid(&solid))
            && check("TRACE", output.writeTrace(&trace))
            && check("TEXT", output.writeText(&text))
            && check("MTEXT", output.writeMText(&mtext))
            && check("RAY", output.writeRay(&ray))
            && check("XLINE", output.writeXline(&xline))
            && check("HELIX", output.writeHelix(&helix))
            && check("MULTILEADER", output.writeMultiLeader(&multiLeader))
            && check("OLE2FRAME", output.writeOle2Frame(&ole2Frame))
            && check("OLEFRAME", output.writeOleFrame(&oleFrame))
            && check("SHAPE", output.writeShape(&shape))
            && check("UNDERLAY", output.writeUnderlay(&underlay))
            && check("LOFTEDSURFACE", output.writeSurface(&loftedSurface))
            && check("SWEPTSURFACE", output.writeSurface(&sweptSurface))
            && check("PLANESURFACE", output.writeSurface(&planeSurface))
            && check("EXTRUDEDSURFACE", output.writeSurface(&extrudedSurface))
            && check("REVOLVEDSURFACE", output.writeSurface(&revolvedSurface))
            && check("NURBSSURFACE", output.writeSurface(&nurbsSurface))
            && check("RAW_ENTITY", output.writeRawDxfEntity(
                &rawEntity, DRW::DxfModelSpaceBlockRecordHandle));
    }

    void writeObjects() override {
        dx_iface::writeObjects();
        objectsWritten = output.writeMLineStyle(&mlineStyle)
            && output.writeScale(&scale)
            && output.writeBackground(&background, "SOLIDBACKGROUND")
            && output.writePlotSettings(&plotSettings)
            && output.writeRasterVariables(&rasterVariables)
            && output.writeDictionaryVar(&dictionaryVar)
            && output.writeDbColor(&dbColor)
            && output.writeXRecord(&typedXRecord)
            && output.writeUnderlayDefinition(&underlayDefinition)
            && output.writeWipeoutVariables(&wipeoutVariables)
            && output.writeSun(&sun)
            && output.writeGeoData(&geoData)
            && output.writeMaterial(&material)
            && output.writePointCloudColorMap(&pointCloudColorMap)
            && output.writeNavisworksModelDef(&navisworksModelDef)
            && output.writePointCloudDef(&pointCloudDefinition)
            && output.writePointCloudDef(&pointCloudDefinitionEx)
            && output.writePointCloudDef(&pointCloudReactor)
            && output.writePointCloudDef(&pointCloudReactorEx)
            && output.writeRawDxfObject(&object)
            && output.writeDataLink(&mainDataLink)
            && output.writeDataLink(&targetAlpha)
            && output.writeDataLink(&targetBeta);
        const bool tableStyleWritten = objectsWritten
            && output.writeTableStyle(&tableStyle, storage.textStyles);
        const bool cellStyleMapWritten = tableStyleWritten
            && output.writeCellStyleMap(&cellStyleMap);
        const bool mleaderStyleWritten = cellStyleMapWritten
            && output.writeMLeaderStyle(&multiLeaderStyle)
            && output.writeMLeaderStyle(&blockMultiLeaderStyle);
        const bool layoutWritten = mleaderStyleWritten
            && output.writeLayout(&layout);
        objectsWritten = layoutWritten
            && output.writeAcDbPlaceholder(&placeholder);
    }

    bool finalizeDxfWrite() override {
        return entitiesWritten && objectsWritten
            && (!finalizeHook || finalizeHook());
    }

    std::function<bool()> finalizeHook;
    dxfRW& output;
    dx_data storage;
    DRW_Line line;
    DRW_Circle circle;
    DRW_LWPolyline polyline;
    DRW_Image image;
    DRW_Wipeout wipeout;
    DRW_AcDbPlaceholder placeholder;
    DRW_MLeaderStyle multiLeaderStyle;
    DRW_MLeaderStyle blockMultiLeaderStyle;
    DRW_GeoData geoData;
    DRW_Layout layout;
    DRW_RawDxfObject rawEntity;
    DRW_Mesh mesh;
    DRW_Spline spline;
    DRW_Hatch hatch;
    DRW_Leader leader;
    DRW_MLine mline;
    DRW_MLineStyle mlineStyle;
    DRW_Polyline polyline3;
    DRW_Insert insert;
    DRW_3Dface face;
    DRW_DimAligned dimension;
    DRW_Attdef directAttdef;
    DRW_TableStyle tableStyle;
    DRW_CellStyleMap cellStyleMap;
    DRW_Dimension dynamicConstraintDimension;
    DRW_Dimension legacyDynamicConstraintDimension;
    DRW_DimLinear linearDimension;
    DRW_DimRadial radialDimension;
    DRW_DimDiametric diametricDimension;
    DRW_DimAngular angularDimension;
    DRW_DimAngular3p angular3pDimension;
    DRW_DimOrdinate ordinateDimension;
    DRW_DimArc arcDimension;
    DRW_DimLargeRadial largeRadialDimension;
    DRW_Tolerance tolerance;
    DRW_RText rtext;
    DRW_ArcAlignedText arcAlignedText;
    DRW_Light light;
    DRW_Camera camera;
    DRW_GeoPositionMarker geoPositionMarker;
    DRW_GeoPositionMarker geoPositionMarkerEmbedded;
    DRW_SectionObject sectionObject;
    DRW_MPolygon mpolygon;
    DRW_Viewport viewport;
    DRW_Arc arc;
    DRW_Ellipse ellipse;
    DRW_Point point;
    DRW_3DLine line3d;
    DRW_Solid solid;
    DRW_Trace trace;
    DRW_Text text;
    DRW_MText mtext;
    DRW_Ray ray;
    DRW_Xline xline;
    DRW_Helix helix;
    DRW_Ole2Frame ole2Frame;
    DRW_OleFrame oleFrame;
    DRW_Shape shape;
    DRW_RasterVariables rasterVariables;
    DRW_DictionaryVar dictionaryVar;
    DRW_DbColor dbColor;
    DRW_UnderlayDefinition underlayDefinition;
    DRW_Underlay underlay;
    DRW_LType lineType;
    DRW_XRecord typedXRecord;
    DRW_MLeader multiLeader;
    DRW_MLeader blockMultiLeader;
    DRW_Material material;
    DRW_PointCloudColorMap pointCloudColorMap;
    DRW_NavisworksModelDef navisworksModelDef;
    DRW_PointCloudDef pointCloudDefinition;
    DRW_PointCloudDef pointCloudDefinitionEx;
    DRW_PointCloudDef pointCloudReactor;
    DRW_PointCloudDef pointCloudReactorEx;
    DRW_PointCloud pointCloud;
    DRW_PointCloudEx pointCloudEx;
    DRW_NavisworksModel navisworksModel;
    DRW_LoftedSurface loftedSurface;
    DRW_SweptSurface sweptSurface;
    DRW_PlaneSurface planeSurface;
    DRW_ExtrudedSurface extrudedSurface;
    DRW_RevolvedSurface revolvedSurface;
    DRW_NurbsSurface nurbsSurface;
    DRW_Scale scale;
    DRW_Background background;
    DRW_PlotSettings plotSettings;
    DRW_WipeoutVariables wipeoutVariables;
    DRW_Sun sun;
    DRW_RawDxfObject object;
    DRW_DataLink mainDataLink;
    DRW_DataLink targetAlpha;
    DRW_DataLink targetBeta;
    bool entitiesWritten = false;
    bool objectsWritten = false;
};

class EmbeddedAttributeMTextExport final : public dx_iface {
public:
    explicit EmbeddedAttributeMTextExport(dxfRW& output) {
        cData = &storage;
        currentBlock = storage.mBlock;
        dxfW = &output;
        insert.handle = 0xDA01u;
        insert.name = "WHOLE_OPERATION_ATTRIBUTE_MTEXT_BLOCK";
        insert.basePoint = DRW_Coord{1.0, 2.0, 0.0};
        auto attribute = std::make_shared<DRW_Attrib>();
        attribute->handle = 0xDA02u;
        attribute->tag = "R2018_MULTILINE_ATTRIBUTE";
        attribute->text = "attribute fallback";
        attribute->basePoint = DRW_Coord{3.0, 4.0, 0.0};
        attribute->secPoint = DRW_Coord{5.0, 6.0, 0.0};
        attribute->height = 2.5;
        attribute->style = "STANDARD";
        attribute->m_attributeType = 2;
        attribute->mtext = std::make_unique<DRW_MText>();
        attribute->mtext->text = "embedded attribute first paragraph\\Psecond paragraph";
        attribute->mtext->basePoint = DRW_Coord{3.0, 4.0, 0.0};
        attribute->mtext->height = 2.5;
        attribute->mtext->style = "STANDARD";
        insert.attlist.push_back(std::move(attribute));

        attdef.handle = 0xDA03u;
        attdef.tag = "WHOLE_OPERATION_R2018_MULTILINE_ATTDEF";
        attdef.prompt = "R2018 multiline definition prompt";
        attdef.text = "definition fallback";
        attdef.basePoint = DRW_Coord{7.0, 8.0, 0.0};
        attdef.secPoint = DRW_Coord{9.0, 10.0, 0.0};
        attdef.height = 3.5;
        attdef.style = "STANDARD";
        attdef.mtext = std::make_unique<DRW_MText>();
        attdef.mtext->text = "definition first paragraph\\Psecond paragraph";
        attdef.mtext->basePoint = DRW_Coord{7.0, 8.0, 0.0};
        attdef.mtext->height = 3.5;
        attdef.mtext->style = "STANDARD";
    }

    void writeEntities() override {
        entitiesWritten = dxfW != nullptr && dxfW->writeInsert(&insert)
            && dxfW->writeAttdef(
                &attdef, DRW::DxfModelSpaceBlockRecordHandle);
    }

    DRW_Insert insert;
    DRW_Attdef attdef;
    bool entitiesWritten = false;
    dx_data storage;
};

class LegacyCompoundEntitiesExport final : public dx_iface {
public:
    explicit LegacyCompoundEntitiesExport(dxfRW& output) {
        cData = &storage;
        currentBlock = storage.mBlock;
        dxfW = &output;
        polyline.handle = 0xDA30u;
        polyline.flags = 0;
        polyline.basePoint = DRW_Coord{0.0, 0.0, 2.5};
        DRW_Vertex firstVertex(19.0, 20.0, 0.0, 0.375);
        firstVertex.handle = 0xDA31u;
        DRW_Vertex secondVertex(22.0, 24.0, 0.0, 0.0);
        secondVertex.handle = 0xDA32u;
        polyline.addVertex(firstVertex);
        polyline.addVertex(secondVertex);
        insert.handle = 0xDA20u;
        insert.name = "LEGACY_ATTRIBUTED_INSERT_BLOCK";
        insert.basePoint = DRW_Coord{11.0, 12.0, 0.0};
        insert.colcount = 2;
        insert.rowcount = 3;
        insert.colspace = 4.5;
        insert.rowspace = 5.5;
        for (unsigned i = 0; i < 2u; ++i) {
            auto attribute = std::make_shared<DRW_Attrib>();
            attribute->handle = 0xDA21u + i;
            attribute->tag = i == 0u ? "LEGACY_TAG_A" : "LEGACY_TAG_B";
            attribute->text = i == 0u ? "legacy value alpha" : "legacy value beta";
            attribute->basePoint = DRW_Coord{13.0 + i, 14.0 + i, 0.0};
            attribute->secPoint = DRW_Coord{15.0 + i, 16.0 + i, 0.0};
            attribute->height = 2.0 + i;
            attribute->style = "STANDARD";
            insert.attlist.push_back(std::move(attribute));
        }
    }

    void writeEntities() override {
        entitiesWritten = dxfW != nullptr && dxfW->writePolyline(&polyline)
            && dxfW->writeInsert(&insert);
    }

    DRW_Polyline polyline;
    DRW_Insert insert;
    bool entitiesWritten = false;
    dx_data storage;
};

class PolylineTopologyExport final : public dx_iface {
public:
    enum class Topology {
        ThreeDimensional,
        ThreeDimensionalWithIdentifiers,
        PolygonMesh,
        RectangularPolygonMesh,
        Polyface
    };

    PolylineTopologyExport(dxfRW& output, Topology topology)
        : topology(topology) {
        cData = &storage;
        currentBlock = storage.mBlock;
        dxfW = &output;
        polyline.handle = 0xDB00u;
        polyline.basePoint = DRW_Coord{0.0, 0.0, 2.5};
        if (topology == Topology::ThreeDimensional
            || topology == Topology::ThreeDimensionalWithIdentifiers) {
            const bool identifiers =
                topology == Topology::ThreeDimensionalWithIdentifiers;
            polyline.flags = 8;
            addVertex(0xDB01u, 1.0, 2.0, 3.0,
                      DRW_Vertex::DwgSubtype::Vertex3D, 32,
                      identifiers ? 101 : 0);
            addVertex(0xDB02u, 4.0, 5.0, 6.0,
                      DRW_Vertex::DwgSubtype::Vertex3D, 32,
                      identifiers ? 202 : 0);
        } else if (topology == Topology::PolygonMesh
                   || topology == Topology::RectangularPolygonMesh) {
            polyline.flags = 16 | 32;
            polyline.vertexcount = topology == Topology::PolygonMesh ? 2 : 3;
            polyline.facecount = 2;
            if (topology == Topology::RectangularPolygonMesh)
                polyline.flags |= 1;
            const unsigned vertexCount = topology == Topology::PolygonMesh
                ? 4u : 6u;
            for (unsigned i = 0; i != vertexCount; ++i) {
                const double column = i % static_cast<unsigned>(polyline.vertexcount);
                const double row = i / static_cast<unsigned>(polyline.vertexcount);
                addVertex(0xDB01u + i, 1.0 + column, 2.0 + row,
                          3.0 + 3.0 * i,
                          DRW_Vertex::DwgSubtype::Mesh, 64);
            }
        } else {
            polyline.flags = 64;
            polyline.vertexcount = 5;
            polyline.facecount = 2;
            for (unsigned i = 0; i != 5; ++i)
                addVertex(0xDB01u + i, 1.0 + i, 2.0 + i, 3.0 + i,
                          DRW_Vertex::DwgSubtype::Polyface, 64);
            DRW_Vertex firstFace;
            firstFace.handle = 0xDB06u;
            firstFace.setDwgSubtype(DRW_Vertex::DwgSubtype::PolyfaceFace);
            firstFace.vindex1 = -1;
            firstFace.vindex2 = 2;
            firstFace.vindex3 = -3;
            polyline.addVertex(firstFace);
            DRW_Vertex secondFace;
            secondFace.handle = 0xDB07u;
            secondFace.setDwgSubtype(DRW_Vertex::DwgSubtype::PolyfaceFace);
            secondFace.vindex1 = 2;
            secondFace.vindex2 = -4;
            secondFace.vindex3 = 5;
            polyline.addVertex(secondFace);
        }
    }

    void writeEntities() override {
        written = dxfW != nullptr && dxfW->writePolyline(&polyline);
    }
    bool finalizeDxfWrite() override { return written; }

    DRW_Polyline polyline;
    Topology topology;
    bool written = false;
    dx_data storage;

private:
    void addVertex(std::uint32_t handle, double x, double y, double z,
                   DRW_Vertex::DwgSubtype subtype, int flags,
                   int identifier = 0) {
        DRW_Vertex vertex(x, y, z, 0.0);
        vertex.handle = handle;
        vertex.setDwgSubtype(subtype);
        vertex.flags = flags;
        vertex.identifier = identifier;
        polyline.addVertex(vertex);
    }
};

class PolylineTopologyReadback final : public dx_iface {
public:
    PolylineTopologyReadback() {
        cData = &storage;
        currentBlock = storage.mBlock;
    }
    void addPolyline(const DRW_Polyline& value) override {
        polylines.push_back(value);
    }
    dx_data storage;
    std::vector<DRW_Polyline> polylines;
};

class DimensionVersionExport final : public dx_iface {
public:
    explicit DimensionVersionExport(dxfRW& output) {
        cData = &storage;
        currentBlock = storage.mBlock;
        dxfW = &output;

        DRW_Textstyle textStyle;
        textStyle.handle = 0xDC01u;
        textStyle.name = "DIM_MATRIX_TEXT";
        textStyle.font = "simplex.shx";
        storage.textStyles.push_back(textStyle);

        DRW_Dimstyle dimStyle;
        dimStyle.handle = 0xDC02u;
        dimStyle.name = "DIM_MATRIX_STYLE";
        dimStyle.dimtxsty = textStyle.name;
        dimStyle.dimtxstyH.ref = textStyle.handle;
        dimStyle.dimscale = 1.25;
        dimStyle.dimasz = 2.5;
        dimStyle.dimtxt = 3.0;
        dimStyle.dimdec = 3;
        storage.dimStyles.push_back(dimStyle);

        aligned.handle = 0xDC10u;
        aligned.setStyle(dimStyle.name);
        aligned.setDefPoint(DRW_Coord{1.25, 2.5, 3.75});
        aligned.setTextPoint(DRW_Coord{4.5, 5.75, 0.0});
        aligned.setText("version matrix aligned");

        linear.handle = 0xDC11u;
        linear.setStyle(dimStyle.name);
        linear.setDefPoint(DRW_Coord{10.0, 11.0, 12.0});
        linear.setDef1Point(DRW_Coord{10.0, 11.0, 12.0});
        linear.setDef2Point(DRW_Coord{14.0, 16.0, 18.0});
        linear.setTextPoint(DRW_Coord{12.0, 13.0, 0.0});
        linear.setText("version matrix linear");

        const auto initDimension = [](DRW_Dimension& value,
                                      std::uint32_t handle,
                                      double coordinate,
                                      const char* text) {
            value.handle = handle;
            value.setStyle("DIM_MATRIX_STYLE");
            value.setDefPoint(DRW_Coord{coordinate, coordinate + 1.0,
                                        coordinate + 2.0});
            value.setTextPoint(DRW_Coord{coordinate + 0.5,
                                         coordinate + 1.5, 0.0});
            value.setText(text);
        };
        initDimension(radial, 0xDC12u, 20.0, "version matrix radial");
        radial.setDiameterPoint(DRW_Coord{22.0, 20.0, 20.0});
        radial.setLeaderLength(3.0);
        initDimension(diametric, 0xDC13u, 30.0,
                      "version matrix diametric");
        diametric.setDiameter1Point(DRW_Coord{32.0, 30.0, 30.0});
        diametric.setLeaderLength(4.0);
        initDimension(angular, 0xDC14u, 40.0, "version matrix angular");
        angular.setFirstLine1(DRW_Coord{40.0, 40.0, 0.0});
        angular.setFirstLine2(DRW_Coord{41.0, 40.0, 0.0});
        angular.setSecondLine1(DRW_Coord{40.0, 41.0, 0.0});
        angular.setSecondLine2(DRW_Coord{41.0, 41.0, 0.0});
        angular.setDimPoint(DRW_Coord{40.5, 40.5, 0.0});
        initDimension(angular3p, 0xDC15u, 50.0,
                      "version matrix angular 3p");
        angular3p.setFirstLine(DRW_Coord{50.0, 50.0, 0.0});
        angular3p.setSecondLine(DRW_Coord{51.0, 50.0, 0.0});
        angular3p.SetVertexPoint(DRW_Coord{50.0, 51.0, 0.0});
        angular3p.setDimPoint(DRW_Coord{50.5, 50.5, 0.0});
        initDimension(ordinate, 0xDC16u, 60.0,
                      "version matrix ordinate");
        ordinate.setFirstLine(DRW_Coord{61.0, 62.0, 63.0});
        ordinate.setSecondLine(DRW_Coord{64.0, 65.0, 66.0});

        dynamicConstraint.handle = 0xDC17u;
        dynamicConstraint.layer = "*ADSK_CONSTRAINTS";
        dynamicConstraint.setStyle("DIM_MATRIX_STYLE");
        dynamicConstraint.setDefPoint(DRW_Coord{70.0, 71.0, 72.0});
        dynamicConstraint.setTextPoint(DRW_Coord{70.5, 71.5, 0.0});
        dynamicConstraint.setText("version matrix dynamic constraint");
        DxfDimensionDstyleTestAccess::setOverrides(dynamicConstraint);

        legacyDynamicConstraint.handle = 0xDC18u;
        legacyDynamicConstraint.layer = "*LayerNameForDynamicConstraint";
        legacyDynamicConstraint.setStyle("DIM_MATRIX_STYLE");
        legacyDynamicConstraint.setDefPoint(DRW_Coord{80.0, 81.0, 82.0});
        legacyDynamicConstraint.setTextPoint(DRW_Coord{80.5, 81.5, 0.0});
        legacyDynamicConstraint.setText("version matrix legacy constraint");

        genericDimension.handle = 0xDC1Bu;
        genericDimension.setStyle("DIM_MATRIX_STYLE");
        genericDimension.setDefPoint(DRW_Coord{85.0, 86.0, 87.0});
        genericDimension.setTextPoint(DRW_Coord{85.5, 86.5, 0.0});
        genericDimension.setText("version matrix generic dimension");

        arcDimension.handle = 0xDC19u;
        arcDimension.setArcDefPoint(DRW_Coord{90.0, 91.0, 92.0});
        arcDimension.setTextPoint(DRW_Coord{90.5, 91.5, 0.0});
        arcDimension.setText("version matrix arc dimension");
        arcDimension.setStyle("DIM_MATRIX_STYLE");
        arcDimension.setExtLine1(DRW_Coord{91.0, 90.0, 0.0});
        arcDimension.setExtLine2(DRW_Coord{91.0, 92.0, 0.0});
        arcDimension.setArcCenter(DRW_Coord{90.0, 91.0, 0.0});
        arcDimension.setLeaderPt1(DRW_Coord{92.0, 91.0, 0.0});
        arcDimension.leaderPt2 = DRW_Coord{93.0, 91.0, 0.0};
        arcDimension.arcStartAngle = 0.25;
        arcDimension.arcEndAngle = 1.75;
        arcDimension.isPartial = true;
        arcDimension.hasLeader = true;

        largeRadialDimension.handle = 0xDC1Au;
        largeRadialDimension.setCenterPoint(DRW_Coord{100.0, 101.0, 102.0});
        largeRadialDimension.setTextPoint(DRW_Coord{100.5, 101.5, 0.0});
        largeRadialDimension.setText("version matrix large radial");
        largeRadialDimension.setStyle("DIM_MATRIX_STYLE");
        largeRadialDimension.setChordPoint(DRW_Coord{103.0, 100.0, 102.0});
        largeRadialDimension.overrideCenterPoint =
            DRW_Coord{100.0, 101.0, 102.0};
        largeRadialDimension.jogPoint = DRW_Coord{104.0, 102.0, 0.0};
        largeRadialDimension.jogAngle = 0.375;
    }

    void writeEntities() override {
        written = dxfW != nullptr && dxfW->writeDimension(&aligned)
            && dxfW->writeDimension(&linear)
            && dxfW->writeDimension(&radial)
            && dxfW->writeDimension(&diametric)
            && dxfW->writeDimension(&angular)
            && dxfW->writeDimension(&angular3p)
            && dxfW->writeDimension(&ordinate)
            && dxfW->writeDimension(&dynamicConstraint)
            && dxfW->writeDimension(&legacyDynamicConstraint)
            && dxfW->writeDimension(&genericDimension)
            && dxfW->writeDimension(&arcDimension)
            && dxfW->writeDimension(&largeRadialDimension);
    }
    bool finalizeDxfWrite() override { return written; }

    bool sourceUnchanged() const {
        return aligned.handle == 0xDC10u
            && aligned.getStyle() == "DIM_MATRIX_STYLE"
            && aligned.getDefPoint().x == 1.25
            && aligned.getDefPoint().y == 2.5
            && aligned.getDefPoint().z == 3.75
            && aligned.getTextPoint().x == 4.5
            && aligned.getTextPoint().y == 5.75
            && aligned.getText() == "version matrix aligned"
            && linear.handle == 0xDC11u
            && linear.getStyle() == "DIM_MATRIX_STYLE"
            && linear.getDefPoint().x == 10.0
            && linear.getDefPoint().y == 11.0
            && linear.getDefPoint().z == 12.0
            && linear.getDef1Point().x == 10.0
            && linear.getDef1Point().y == 11.0
            && linear.getDef1Point().z == 12.0
            && linear.getDef2Point().x == 14.0
            && linear.getDef2Point().y == 16.0
            && linear.getDef2Point().z == 18.0
            && linear.getTextPoint().x == 12.0
            && linear.getTextPoint().y == 13.0
            && linear.getText() == "version matrix linear"
            && radial.handle == 0xDC12u
            && radial.getDefPoint().x == 20.0
            && radial.getDefPoint().y == 21.0
            && radial.getDefPoint().z == 22.0
            && radial.getDiameterPoint().x == 22.0
            && radial.getLeaderLength() == 3.0
            && radial.getText() == "version matrix radial"
            && diametric.handle == 0xDC13u
            && diametric.getDefPoint().x == 30.0
            && diametric.getDiameter1Point().x == 32.0
            && diametric.getLeaderLength() == 4.0
            && diametric.getText() == "version matrix diametric"
            && angular.handle == 0xDC14u
            && angular.getFirstLine1().x == 40.0
            && angular.getFirstLine2().x == 41.0
            && angular.getSecondLine1().y == 41.0
            && angular.getSecondLine2().y == 41.0
            && angular.getDimPoint().x == 40.5
            && angular.getText() == "version matrix angular"
            && angular3p.handle == 0xDC15u
            && angular3p.getFirstLine().x == 50.0
            && angular3p.getSecondLine().x == 51.0
            && angular3p.getVertexPoint().y == 51.0
            && angular3p.getDimPoint().x == 50.5
            && angular3p.getText() == "version matrix angular 3p"
            && ordinate.handle == 0xDC16u
            && ordinate.getFirstLine().x == 61.0
            && ordinate.getSecondLine().x == 64.0
            && ordinate.getText() == "version matrix ordinate"
            && dynamicConstraint.handle == 0xDC17u
            && dynamicConstraint.layer == "*ADSK_CONSTRAINTS"
            && dynamicConstraint.getDefPoint().x == 70.0
            && dynamicConstraint.getDefPoint().y == 71.0
            && dynamicConstraint.getDefPoint().z == 72.0
            && dynamicConstraint.getText() == "version matrix dynamic constraint"
            && DxfDimensionDstyleTestAccess::matchesOverrides(
                dynamicConstraint)
            && legacyDynamicConstraint.handle == 0xDC18u
            && legacyDynamicConstraint.layer
                == "*LayerNameForDynamicConstraint"
            && legacyDynamicConstraint.getDefPoint().x == 80.0
            && legacyDynamicConstraint.getText()
                == "version matrix legacy constraint"
            && genericDimension.handle == 0xDC1Bu
            && genericDimension.getDefPoint().x == 85.0
            && genericDimension.getDefPoint().y == 86.0
            && genericDimension.getDefPoint().z == 87.0
            && genericDimension.getTextPoint().x == 85.5
            && genericDimension.getTextPoint().y == 86.5
            && genericDimension.getText() == "version matrix generic dimension"
            && arcDimension.handle == 0xDC19u
            && arcDimension.getArcDefPoint().x == 90.0
            && arcDimension.getArcDefPoint().y == 91.0
            && arcDimension.getArcDefPoint().z == 92.0
            && arcDimension.getExtLine1().x == 91.0
            && arcDimension.getExtLine2().y == 92.0
            && arcDimension.getArcCenter().x == 90.0
            && arcDimension.getLeaderPt1().x == 92.0
            && arcDimension.leaderPt2.x == 93.0
            && arcDimension.arcStartAngle == 0.25
            && arcDimension.arcEndAngle == 1.75
            && arcDimension.isPartial && arcDimension.hasLeader
            && arcDimension.getText() == "version matrix arc dimension"
            && largeRadialDimension.handle == 0xDC1Au
            && largeRadialDimension.getCenterPoint().x == 100.0
            && largeRadialDimension.getCenterPoint().y == 101.0
            && largeRadialDimension.getCenterPoint().z == 102.0
            && largeRadialDimension.getChordPoint().x == 103.0
            && largeRadialDimension.overrideCenterPoint.x == 100.0
            && largeRadialDimension.jogPoint.x == 104.0
            && largeRadialDimension.jogAngle == 0.375
            && largeRadialDimension.getText() == "version matrix large radial";
    }

    DRW_DimAligned aligned;
    DRW_DimLinear linear;
    DRW_DimRadial radial;
    DRW_DimDiametric diametric;
    DRW_DimAngular angular;
    DRW_DimAngular3p angular3p;
    DRW_DimOrdinate ordinate;
    DRW_DimLinear dynamicConstraint;
    DRW_DimLinear legacyDynamicConstraint;
    DRW_Dimension genericDimension;
    DRW_DimArc arcDimension;
    DRW_DimLargeRadial largeRadialDimension;
    bool written = false;
    dx_data storage;
};

class DimensionVersionReadback final : public dx_iface {
public:
    DimensionVersionReadback() {
        cData = &storage;
        currentBlock = storage.mBlock;
    }
    void addDimAlign(const DRW_DimAligned* value) override {
        if (value != nullptr) {
            ++alignedCount;
            aligned = *value;
        }
    }
    void addDimLinear(const DRW_DimLinear* value) override {
        if (value != nullptr) {
            if (value->getText() == "version matrix dynamic constraint") {
                ++dynamicConstraintCount;
                dynamicConstraint = *value;
            } else if (value->getText()
                       == "version matrix legacy constraint") {
                ++legacyDynamicConstraintCount;
                legacyDynamicConstraint = *value;
            } else if (value->getText()
                       == "version matrix generic dimension") {
                ++genericDimensionCount;
                genericDimension = *value;
            } else {
                ++linearCount;
                linear = *value;
            }
        }
    }
    void addDimRadial(const DRW_DimRadial* value) override {
        if (value != nullptr) {
            if (const auto* large =
                    dynamic_cast<const DRW_DimLargeRadial*>(value)) {
                ++largeRadialCount;
                largeRadial = *large;
            } else {
                ++radialCount;
                radial = *value;
            }
        }
    }
    void addDimDiametric(const DRW_DimDiametric* value) override {
        if (value != nullptr) {
            ++diametricCount;
            diametric = *value;
        }
    }
    void addDimAngular(const DRW_DimAngular* value) override {
        if (value != nullptr) {
            ++angularCount;
            angular = *value;
        }
    }
    void addDimAngular3P(const DRW_DimAngular3p* value) override {
        if (value != nullptr) {
            ++angular3pCount;
            angular3p = *value;
        }
    }
    void addDimOrdinate(const DRW_DimOrdinate* value) override {
        if (value != nullptr) {
            ++ordinateCount;
            ordinate = *value;
        }
    }
    void addDimArc(const DRW_DimArc* value) override {
        if (value != nullptr) {
            ++arcDimensionCount;
            arcDimension = *value;
        }
    }

    unsigned alignedCount{0};
    unsigned linearCount{0};
    unsigned radialCount{0};
    unsigned diametricCount{0};
    unsigned angularCount{0};
    unsigned angular3pCount{0};
    unsigned ordinateCount{0};
    unsigned dynamicConstraintCount{0};
    unsigned legacyDynamicConstraintCount{0};
    unsigned genericDimensionCount{0};
    unsigned arcDimensionCount{0};
    unsigned largeRadialCount{0};
    DRW_DimAligned aligned;
    DRW_DimLinear linear;
    DRW_DimRadial radial;
    DRW_DimDiametric diametric;
    DRW_DimAngular angular;
    DRW_DimAngular3p angular3p;
    DRW_DimOrdinate ordinate;
    DRW_DimLinear dynamicConstraint;
    DRW_DimLinear legacyDynamicConstraint;
    DRW_DimLinear genericDimension;
    DRW_DimArc arcDimension;
    DRW_DimLargeRadial largeRadial;
    dx_data storage;
};
}
