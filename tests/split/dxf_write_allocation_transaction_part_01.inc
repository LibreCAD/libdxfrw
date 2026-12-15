#line 2126 "tests/dxf_write_allocation_transaction_tests.cpp"
namespace {
const std::string& longMTextPayload() {
    static const std::string payload = std::string(249u, 'A') + "€"
        + std::string(300u, 'B');
    return payload;
}

class LongMTextExport final : public dx_iface {
public:
    explicit LongMTextExport(dxfRW& output) {
        cData = &storage;
        currentBlock = storage.mBlock;
        dxfW = &output;
        mtext.handle = 0xDA10u;
        mtext.text = longMTextPayload();
        mtext.basePoint = DRW_Coord{12.0, -4.0, 3.0};
        mtext.height = 2.25;
        mtext.style = "STANDARD";
    }

    void writeEntities() override {
        entityWritten = dxfW != nullptr && dxfW->writeMText(&mtext);
    }

    DRW_MText mtext;
    bool entityWritten = false;
    dx_data storage;
};

class Readback final : public dx_iface {
public:
    Readback() {
        cData = &storage;
        currentBlock = storage.mBlock;
    }
    void addLine(const DRW_Line& value) override { ++lineCount; line = value; }
    void addCircle(const DRW_Circle& value) override {
        ++circleCount;
        circle = value;
    }
    void addLWPolyline(const DRW_LWPolyline& value) override {
        ++polylineCount;
        polyline = value;
    }
    void addImage(const DRW_Image* value) override {
        if (value != nullptr) {
            ++imageCount;
            image = *value;
        }
    }
    void addWipeout(const DRW_Wipeout* value) override {
        if (value != nullptr) {
            ++wipeoutCount;
            wipeout = *value;
        }
    }
    void addPointCloud(const DRW_PointCloud* value) override {
        if (value != nullptr) {
            ++pointCloudCount;
            pointCloud = *value;
        }
    }
    void addPointCloudEx(const DRW_PointCloudEx* value) override {
        if (value != nullptr) {
            ++pointCloudExCount;
            pointCloudEx = *value;
        }
    }
    void addNavisworksModel(const DRW_NavisworksModel* value) override {
        if (value != nullptr) {
            ++navisworksModelCount;
            navisworksModel = *value;
        }
    }
    void addOle2Frame(const DRW_Ole2Frame& value) override {
        ++ole2FrameCount;
        ole2Frame = value;
    }
    void addOleFrame(const DRW_OleFrame& value) override {
        ++oleFrameCount;
        oleFrame = value;
    }
    void addShape(const DRW_Shape& value) override {
        ++shapeCount;
        shape = value;
    }
    void addRasterVariables(const DRW_RasterVariables& value) override {
        ++rasterVariablesCount;
        rasterVariables = value;
    }
    void addDictionaryVar(const DRW_DictionaryVar& value) override {
        ++dictionaryVarCount;
        dictionaryVar = value;
    }
    void addDbColor(const DRW_DbColor& value) override {
        ++dbColorCount;
        dbColor = value;
    }
    void addMLeader(const DRW_MLeader* value) override {
        dx_iface::addMLeader(value);
        if (value != nullptr) {
            ++multiLeaderCount;
            if (value->context.hasContentsBlock)
                blockMultiLeader = *value;
            else
                multiLeader = *value;
        }
    }
    void addMLeaderStyle(const DRW_MLeaderStyle* value) override {
        dx_iface::addMLeaderStyle(value);
        if (value != nullptr) {
            ++multiLeaderStyleCount;
            if (value->contentType == 1)
                blockMultiLeaderStyle = *value;
            else
                multiLeaderStyle = *value;
        }
    }
    void addXRecord(const DRW_XRecord& value) override {
        dx_iface::addXRecord(value);
        const bool isGeneratedTypedXRecord = std::any_of(
            value.m_values.begin(), value.m_values.end(),
            [](const DRW_Variant& item) {
                return item.stringEquals("whole-operation typed XRECORD");
            });
        if (isGeneratedTypedXRecord) {
            ++typedXRecordCount;
            typedXRecord = value;
        }
    }
    void addUnderlay(const DRW_Underlay* value) override {
        if (value != nullptr) {
            ++underlayCount;
            underlay = *value;
        }
    }
    void linkUnderlay(const DRW_UnderlayDefinition* value) override {
        if (value != nullptr) {
            ++underlayDefinitionCount;
            underlayDefinition = *value;
        }
    }
    void addMesh(const DRW_Mesh& value) override {
        ++meshCount;
        mesh = value;
    }
    void addSpline(const DRW_Spline* value) override {
        if (value != nullptr) {
            ++splineCount;
            spline = *value;
        }
    }
    void addHatch(const DRW_Hatch* value) override {
        if (value != nullptr) {
            ++hatchCount;
            hatch = *value;
        }
    }
    void addLeader(const DRW_Leader* value) override {
        if (value != nullptr) {
            ++leaderCount;
            leader = *value;
        }
    }
    void addMLine(const DRW_MLine* value) override {
        if (value != nullptr) {
            ++mlineCount;
            mline = *value;
        }
    }
    void addMLineStyle(const DRW_MLineStyle& value) override {
        ++mlineStyleCount;
        mlineStyle = value;
    }
    void addPolyline(const DRW_Polyline& value) override {
        ++polyline3Count;
        polyline3 = value;
    }
    void addInsert(const DRW_Insert& value) override {
        ++insertCount;
        insert = value;
    }
    void add3dFace(const DRW_3Dface& value) override {
        ++faceCount;
        face = value;
    }
    void addDimAlign(const DRW_DimAligned* value) override {
        if (value == nullptr)
            return;
        dx_iface::addDimAlign(value);
        ++dimensionCount;
        dimension = *value;
    }
    void addDimLinear(const DRW_DimLinear* value) override {
        if (value == nullptr)
            return;
        dx_iface::addDimLinear(value);
        if (value->getText()
            == "whole-operation legacy dynamic constraint") {
            ++legacyDynamicConstraintDimensionCount;
            legacyDynamicConstraintDimension = *value;
        } else if (value->layer == "*ADSK_CONSTRAINTS") {
            ++dynamicConstraintDimensionCount;
            dynamicConstraintDimension = *value;
        } else {
            ++linearDimensionCount;
            linearDimension = *value;
        }
    }
    void addDimRadial(const DRW_DimRadial* value) override {
        if (value == nullptr)
            return;
        dx_iface::addDimRadial(value);
        if (const auto* large =
                dynamic_cast<const DRW_DimLargeRadial*>(value)) {
            ++largeRadialDimensionCount;
            largeRadialDimension = *large;
        } else {
            ++radialDimensionCount;
            radialDimension = *value;
        }
    }
    void addTolerance(const DRW_Tolerance& value) override {
        ++toleranceCount;
        tolerance = value;
    }
    void addDimDiametric(const DRW_DimDiametric* value) override {
        if (value == nullptr)
            return;
        dx_iface::addDimDiametric(value);
        ++diametricDimensionCount;
        diametricDimension = *value;
    }
    void addDimAngular(const DRW_DimAngular* value) override {
        if (value == nullptr)
            return;
        dx_iface::addDimAngular(value);
        ++angularDimensionCount;
        angularDimension = *value;
    }
    void addDimAngular3P(const DRW_DimAngular3p* value) override {
        if (value == nullptr)
            return;
        dx_iface::addDimAngular3P(value);
        ++angular3pDimensionCount;
        angular3pDimension = *value;
    }
    void addDimOrdinate(const DRW_DimOrdinate* value) override {
        if (value == nullptr)
            return;
        dx_iface::addDimOrdinate(value);
        ++ordinateDimensionCount;
        ordinateDimension = *value;
    }
    void addDimArc(const DRW_DimArc* value) override {
        if (value == nullptr)
            return;
        dx_iface::addDimArc(value);
        ++arcDimensionCount;
        arcDimension = *value;
    }
    void addArc(const DRW_Arc& value) override {
        ++arcCount;
        arc = value;
    }
    void addEllipse(const DRW_Ellipse& value) override {
        ++ellipseCount;
        ellipse = value;
    }
    void addPoint(const DRW_Point& value) override {
        dx_iface::addPoint(value);
        ++pointCount;
        point = value;
    }
    void add3DLine(const DRW_3DLine& value) override {
        dx_iface::add3DLine(value);
        ++line3dCount;
        line3d = value;
    }
    void addSolid(const DRW_Solid& value) override {
        dx_iface::addSolid(value);
        ++solidCount;
        solid = value;
    }
    void addTrace(const DRW_Trace& value) override {
        dx_iface::addTrace(value);
        ++traceCount;
        trace = value;
    }
    void addText(const DRW_Text& value) override {
        dx_iface::addText(value);
        if (const auto* arcAligned =
                dynamic_cast<const DRW_ArcAlignedText*>(&value)) {
            ++arcAlignedTextCount;
            arcAlignedText = *arcAligned;
        } else if (const auto* reactive =
                       dynamic_cast<const DRW_RText*>(&value)) {
            ++rtextCount;
            rtext = *reactive;
        } else {
            ++textCount;
            text = value;
        }
    }
    void addLight(const DRW_Light& value) override {
        ++lightCount;
        light = value;
    }
    void addCamera(const DRW_Camera& value) override {
        ++cameraCount;
        camera = value;
    }
    void addView(const DRW_View& value) override {
        dx_iface::addView(value);
        ++viewCount;
        if (value.name == "WHOLE_OPERATION_CAMERA_VIEW")
            view = value;
        else if (value.name == "WHOLE_OPERATION_DIRECT_VIEW") {
            ++directViewCount;
            directView = value;
        }
    }
    void addUCS(const DRW_UCS& value) override {
        dx_iface::addUCS(value);
        ++ucsCount;
        if (value.name == "WHOLE_OPERATION_DIRECT_UCS")
            directUcs = value;
    }
    void addAppId(const DRW_AppId& value) override {
        dx_iface::addAppId(value);
        if (value.name == "WHOLE_OPERATION_APPID") {
            ++directAppIdCount;
            directAppId = value;
        }
    }
    void addVport(const DRW_Vport& value) override {
        dx_iface::addVport(value);
        if (value.name == "WHOLE_OPERATION_DIRECT_VPORT") {
            ++directVportCount;
            directVport = value;
        }
    }
    void addGeoPositionMarker(const DRW_GeoPositionMarker& value) override {
        ++geoPositionMarkerCount;
        if (value.m_notes == "whole-operation embedded geo marker")
            geoPositionMarkerEmbedded = value;
        else
            geoPositionMarker = value;
    }
    void addSectionObject(const DRW_SectionObject& value) override {
        ++sectionObjectCount;
        sectionObject = value;
    }
    void addMPolygon(const DRW_MPolygon* value) override {
        if (value == nullptr)
            return;
        ++mpolygonCount;
        mpolygon = *value;
    }
    void addViewport(const DRW_Viewport& value) override {
        ++viewportCount;
        viewport = value;
    }
    void addMText(const DRW_MText& value) override {
        dx_iface::addMText(value);
        ++mtextCount;
        mtext = value;
    }
    void addRay(const DRW_Ray& value) override {
        dx_iface::addRay(value);
        ++rayCount;
        ray = value;
    }
    void addXline(const DRW_Xline& value) override {
        dx_iface::addXline(value);
        ++xlineCount;
        xline = value;
    }
    void addHelix(const DRW_Helix* value) override {
        if (value != nullptr) {
            ++helixCount;
            helix = *value;
        }
    }
    void addMaterial(const DRW_Material& value) override {
        ++materialCount;
        material = value;
    }
    void addPointCloudColorMap(const DRW_PointCloudColorMap& value) override {
        ++pointCloudColorMapCount;
        pointCloudColorMap = value;
    }
    void addNavisworksModelDef(const DRW_NavisworksModelDef& value) override {
        ++navisworksModelDefCount;
        navisworksModelDef = value;
    }
    void addPointCloudDef(const DRW_PointCloudDef& value) override {
        pointCloudDefs.push_back(value);
    }
    void addScale(const DRW_Scale& value) override {
        dx_iface::addScale(value);
        ++scaleCount;
        scale = value;
    }
    void addBackground(const DRW_Background& value) override {
        ++backgroundCount;
        background = value;
    }
    void addPlotSettings(const DRW_PlotSettings* value) override {
        if (value == nullptr)
            return;
        ++plotSettingsCount;
        plotSettings = *value;
    }
    void addWipeoutVariables(const DRW_WipeoutVariables& value) override {
        ++wipeoutVariablesCount;
        wipeoutVariables = value;
    }
    void addSun(const DRW_Sun& value) override {
        ++sunCount;
        sun = value;
    }
    void addGeoData(const DRW_GeoData& value) override {
        ++geoDataCount;
        geoData = value;
    }
    void addSurface(const DRW_Surface* value) override {
        if (value == nullptr)
            return;
        if (value->eType == DRW::LOFTEDSURFACE) {
            ++loftedSurfaceCount;
            loftedSurface = *static_cast<const DRW_LoftedSurface*>(value);
        } else if (value->eType == DRW::SWEPTSURFACE) {
            ++sweptSurfaceCount;
            sweptSurface = *static_cast<const DRW_SweptSurface*>(value);
        } else if (value->eType == DRW::PLANESURFACE) {
            ++planeSurfaceCount;
            planeSurface = *static_cast<const DRW_PlaneSurface*>(value);
        } else if (value->eType == DRW::EXTRUDEDSURFACE) {
            ++extrudedSurfaceCount;
            extrudedSurface = *static_cast<const DRW_ExtrudedSurface*>(value);
        } else if (value->eType == DRW::REVOLVEDSURFACE) {
            ++revolvedSurfaceCount;
            revolvedSurface = *static_cast<const DRW_RevolvedSurface*>(value);
        } else if (value->eType == DRW::NURBSURFACE) {
            ++nurbsSurfaceCount;
            nurbsSurface = *static_cast<const DRW_NurbsSurface*>(value);
        }
    }
    void addAttDef(const DRW_Attdef& value) override {
        dx_iface::addAttDef(value);
        if (value.tag == "WHOLE_OPERATION_DIRECT_ATTDEF"
            || value.tag == "WHOLE_OPERATION_R2018_MULTILINE_ATTDEF") {
            ++directAttdefCount;
            directAttdef = value;
        } else {
            ++attdefCount;
            attdef = value;
        }
    }
    void addTableStyle(const DRW_TableStyle& value) override {
        ++tableStyleCount;
        tableStyle = value;
    }
    void addCellStyleMap(const DRW_CellStyleMap& value) override {
        ++cellStyleMapCount;
        cellStyleMap = value;
    }
    void addDictionary(const DRW_Dictionary& value) override {
        dictionaries.push_back(value);
    }
    void addGroup(const DRW_Group& value) override { groups.push_back(value); }
    void addRawDxfObject(const DRW_RawDxfObject& value) override {
        ++objectCount;
        objects.push_back(value);
    }
    void addDataLink(const DRW_DataLink& value) override {
        dataLinks.push_back(value);
    }
    dx_data storage;
    DRW_Line line;
    DRW_Circle circle;
    DRW_LWPolyline polyline;
    DRW_Image image;
    DRW_Wipeout wipeout;
    DRW_PointCloud pointCloud;
    DRW_PointCloudEx pointCloudEx;
    DRW_NavisworksModel navisworksModel;
    DRW_Ole2Frame ole2Frame;
    DRW_OleFrame oleFrame;
    DRW_Shape shape;
    DRW_RasterVariables rasterVariables;
    DRW_DictionaryVar dictionaryVar;
    DRW_DbColor dbColor;
    DRW_XRecord typedXRecord;
    DRW_MLeader multiLeader;
    DRW_MLeader blockMultiLeader;
    DRW_MLeaderStyle multiLeaderStyle;
    DRW_MLeaderStyle blockMultiLeaderStyle;
    DRW_UnderlayDefinition underlayDefinition;
    DRW_Underlay underlay;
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
    DRW_DimLinear dynamicConstraintDimension;
    DRW_DimLinear legacyDynamicConstraintDimension;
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
    DRW_View view;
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
    DRW_Material material;
    DRW_PointCloudColorMap pointCloudColorMap;
    DRW_NavisworksModelDef navisworksModelDef;
    std::vector<DRW_PointCloudDef> pointCloudDefs;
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
    DRW_GeoData geoData;
    DRW_Attdef attdef;
    DRW_Attdef directAttdef;
    DRW_TableStyle tableStyle;
    DRW_CellStyleMap cellStyleMap;
    DRW_View directView;
    DRW_UCS directUcs;
    DRW_AppId directAppId;
    DRW_Vport directVport;
    std::vector<DRW_RawDxfObject> objects;
    std::vector<DRW_DataLink> dataLinks;
    std::vector<DRW_Dictionary> dictionaries;
    std::vector<DRW_Group> groups;
    unsigned lineCount = 0u;
    unsigned circleCount = 0u;
    unsigned polylineCount = 0u;
    unsigned imageCount = 0u;
    unsigned wipeoutCount = 0u;
    unsigned pointCloudCount = 0u;
    unsigned pointCloudExCount = 0u;
    unsigned navisworksModelCount = 0u;
    unsigned ole2FrameCount = 0u;
    unsigned oleFrameCount = 0u;
    unsigned shapeCount = 0u;
    unsigned rasterVariablesCount = 0u;
    unsigned dictionaryVarCount = 0u;
    unsigned dbColorCount = 0u;
    unsigned typedXRecordCount = 0u;
    unsigned multiLeaderCount = 0u;
    unsigned multiLeaderStyleCount = 0u;
    unsigned underlayDefinitionCount = 0u;
    unsigned underlayCount = 0u;
    unsigned meshCount = 0u;
    unsigned splineCount = 0u;
    unsigned hatchCount = 0u;
    unsigned leaderCount = 0u;
    unsigned mlineCount = 0u;
    unsigned mlineStyleCount = 0u;
    unsigned polyline3Count = 0u;
    unsigned insertCount = 0u;
    unsigned faceCount = 0u;
    unsigned dimensionCount = 0u;
    unsigned linearDimensionCount = 0u;
    unsigned dynamicConstraintDimensionCount = 0u;
    unsigned legacyDynamicConstraintDimensionCount = 0u;
    unsigned radialDimensionCount = 0u;
    unsigned diametricDimensionCount = 0u;
    unsigned angularDimensionCount = 0u;
    unsigned angular3pDimensionCount = 0u;
    unsigned ordinateDimensionCount = 0u;
    unsigned arcDimensionCount = 0u;
    unsigned largeRadialDimensionCount = 0u;
    unsigned toleranceCount = 0u;
    unsigned rtextCount = 0u;
    unsigned arcAlignedTextCount = 0u;
    unsigned lightCount = 0u;
    unsigned cameraCount = 0u;
    unsigned viewCount = 0u;
    unsigned geoPositionMarkerCount = 0u;
    unsigned sectionObjectCount = 0u;
    unsigned mpolygonCount = 0u;
    unsigned viewportCount = 0u;
    unsigned arcCount = 0u;
    unsigned ellipseCount = 0u;
    unsigned pointCount = 0u;
    unsigned line3dCount = 0u;
    unsigned solidCount = 0u;
    unsigned traceCount = 0u;
    unsigned textCount = 0u;
    unsigned mtextCount = 0u;
    unsigned rayCount = 0u;
    unsigned xlineCount = 0u;
    unsigned helixCount = 0u;
    unsigned materialCount = 0u;
    unsigned pointCloudColorMapCount = 0u;
    unsigned navisworksModelDefCount = 0u;
    unsigned loftedSurfaceCount = 0u;
    unsigned sweptSurfaceCount = 0u;
    unsigned planeSurfaceCount = 0u;
    unsigned extrudedSurfaceCount = 0u;
    unsigned revolvedSurfaceCount = 0u;
    unsigned nurbsSurfaceCount = 0u;
    unsigned scaleCount = 0u;
    unsigned backgroundCount = 0u;
    unsigned plotSettingsCount = 0u;
    unsigned wipeoutVariablesCount = 0u;
    unsigned sunCount = 0u;
    unsigned geoDataCount = 0u;
    unsigned attdefCount = 0u;
    unsigned directAttdefCount = 0u;
    unsigned tableStyleCount = 0u;
    unsigned cellStyleMapCount = 0u;
    unsigned directViewCount = 0u;
    unsigned ucsCount = 0u;
    unsigned directAppIdCount = 0u;
    unsigned directVportCount = 0u;
    unsigned objectCount = 0u;
};

bool readBytes(const std::filesystem::path& path, std::string& bytes) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    bytes.assign(std::istreambuf_iterator<char>{input},
                 std::istreambuf_iterator<char>{});
    return !input.bad();
}

bool hasStagedOutput(const std::filesystem::path& target) {
    const std::filesystem::path directory = target.parent_path().empty()
        ? std::filesystem::path(".") : target.parent_path();
    const std::string prefix = target.filename().string() + ".libdxfrw-";
    std::error_code error;
    std::filesystem::directory_iterator entry(directory, error);
    if (error)
        return true;
    const std::filesystem::directory_iterator end;
    while (entry != end) {
        if (entry->path().filename().string().rfind(prefix, 0u) == 0u)
            return true;
        entry.increment(error);
        if (error)
            return true;
    }
    return false;
}

bool clearStagedOutput(const std::filesystem::path& target) {
    const std::filesystem::path directory = target.parent_path().empty()
        ? std::filesystem::path(".") : target.parent_path();
    const std::string prefix = target.filename().string() + ".libdxfrw-";
    std::error_code error;
    std::filesystem::directory_iterator entry(directory, error);
    if (error)
        return false;
    const std::filesystem::directory_iterator end;
    while (entry != end) {
        if (entry->path().filename().string().rfind(prefix, 0u) == 0u) {
            std::filesystem::remove(entry->path(), error);
            if (error)
                return false;
        }
        entry.increment(error);
        if (error)
            return false;
    }
    return true;
}

bool pointCloudDefinitionMatches(
    const DRW_PointCloudDef& value, std::uint32_t handle,
    DRW_PointCloudDef::Kind kind, std::int32_t classVersion,
    const std::string& filename, bool loaded, std::uint64_t pointCount,
    const DRW_Coord& minimum, const DRW_Coord& maximum) {
    return value.handle == handle
        && value.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
        && value.m_kind == kind && value.m_classVersion == classVersion
        && value.m_sourceFilename == filename && value.m_isLoaded == loaded
        && value.m_pointCount == pointCount
        && value.m_extentsMin.x == minimum.x
        && value.m_extentsMin.y == minimum.y
        && value.m_extentsMin.z == minimum.z
        && value.m_extentsMax.x == maximum.x
        && value.m_extentsMax.y == maximum.y
        && value.m_extentsMax.z == maximum.z;
}

bool callerSubtypeDimensionUnchanged(
    const DRW_Dimension& value, std::uint32_t handle, double coordinate,
    bool checkDefinition = true) {
    const DRW_Coord definition = value.getDefPoint();
    const DRW_Coord text = value.getTextPoint();
    return value.handle == handle
        && (!checkDefinition
            || (definition.x == coordinate
                && definition.y == coordinate + 1.0
                && definition.z == coordinate + 2.0))
        && text.x == coordinate + 0.5
        && text.y == coordinate + 1.5
        && value.getText() == "whole-operation subtype dimension"
        && value.getStyle() == "STANDARD";
}

bool callerTableAndDirectRecordFieldsUnchanged(const Export& adapter) {
    const auto unchangedTableStyle = [](const DRW_TableStyle& value) {
        if (value.handle != kTableStyleHandle
            || value.parentHandle != DRW::DwgNamedObjectsDictionaryHandle
            || value.m_name != "WHOLE_OPERATION_TABLE_STYLE"
            || value.m_rowStyles.size() != 3u)
            return false;
        for (std::size_t rowIndex = 0; rowIndex < 3u; ++rowIndex) {
            const DRW_TableStyleRowStyle& row = value.m_rowStyles[rowIndex];
            if (row.m_textStyleHandle != kTableStyleTextHandle
                || row.m_textHeight != 1.25 + rowIndex
                || row.m_textAlignment != 5
                || row.m_textColor != static_cast<int>(rowIndex + 1u)
                || row.m_fillColor != static_cast<int>(rowIndex + 4u)
                || row.m_hasBackgroundColor != (rowIndex != 1u)
                || row.m_borders.size() != 6u)
                return false;
            for (std::size_t borderIndex = 0; borderIndex < 6u;
                 ++borderIndex) {
                const DRW_TableStyleBorder& border = row.m_borders[borderIndex];
                if (border.m_edgeFlags != (1 << borderIndex)
                    || border.m_lineWeight != static_cast<int>(borderIndex)
                    || border.m_visible != static_cast<int>(borderIndex % 2u)
                    || border.m_color != static_cast<int>(borderIndex + 1u))
                    return false;
            }
        }
        return true;
    };
    const auto unchangedCellStyleMap = [](const DRW_CellStyleMap& value) {
        if (value.handle != kCellStyleMapHandle
            || value.parentHandle != DRW::DwgNamedObjectsDictionaryHandle
            || value.m_cellStyles.size() != 1u)
            return false;
        const DRW_TableStyleCellStyle& style = value.m_cellStyles.front();
        return style.m_type == 5 && style.m_hasData
            && style.m_id == 101 && style.m_styleClass == 2
            && style.m_name == "WHOLE_OPERATION_CELL_STYLE"
            && style.m_contentFormat.m_cellAlignment == 1
            && style.m_contentFormat.m_textStyleHandle == kTableStyleTextHandle
            && style.m_contentFormat.m_textHeight == 1.75
            && style.m_borders.size() == 1u
            && style.m_borders.front().m_edgeFlags == 1
            && style.m_borders.front().m_visible == 1;
    };
    const auto directView = std::find_if(
        adapter.storage.views.begin(), adapter.storage.views.end(),
        [](const DRW_View& value) {
            return value.handle == kDirectViewHandle;
        });
    const auto directUcs = std::find_if(
        adapter.storage.ucsList.begin(), adapter.storage.ucsList.end(),
        [](const DRW_UCS& value) {
            return value.handle == kDirectUcsHandle;
        });
    const auto directAppId = std::find_if(
        adapter.storage.appIds.begin(), adapter.storage.appIds.end(),
        [](const DRW_AppId& value) {
            return value.handle == kDirectAppIdHandle;
        });
    const auto directVport = std::find_if(
        adapter.storage.VPorts.begin(), adapter.storage.VPorts.end(),
        [](const DRW_Vport& value) {
            return value.handle == kDirectVportHandle;
        });
    const auto directLayer = std::find_if(
        adapter.storage.layers.begin(), adapter.storage.layers.end(),
        [](const DRW_Layer& value) {
            return value.handle == kDirectLayerHandle;
        });
    const auto directDimstyle = std::find_if(
        adapter.storage.dimStyles.begin(), adapter.storage.dimStyles.end(),
        [](const DRW_Dimstyle& value) {
            return value.handle == kDirectDimstyleHandle;
        });
    const auto directTextstyle = std::find_if(
        adapter.storage.textStyles.begin(), adapter.storage.textStyles.end(),
        [](const DRW_Textstyle& value) {
            return value.handle == kDirectTextstyleHandle;
        });
    return unchangedTableStyle(adapter.tableStyle)
        && unchangedCellStyleMap(adapter.cellStyleMap)
        && adapter.storage.views.size() == 2u
        && directView != adapter.storage.views.end()
        && directView->name == "WHOLE_OPERATION_DIRECT_VIEW"
        && directView->size.x == 320.0 && directView->size.y == 200.0
        && directView->center.x == 12.0 && directView->center.y == 18.0
        && directView->targetPoint.x == -4.0
        && directView->targetPoint.y == 8.0
        && directView->targetPoint.z == 12.0
        && directView->lensLen == 42.0
        && directView->twistAngle == 15.0
        && directView->viewMode == 1 && directView->renderMode == 2u
        && directView->cameraPlottable
        && adapter.storage.ucsList.size() == 1u
        && directUcs != adapter.storage.ucsList.end()
        && directUcs->name == "WHOLE_OPERATION_DIRECT_UCS"
        && directUcs->origin.x == 4.0 && directUcs->origin.y == 5.0
        && directUcs->origin.z == 6.0
        && directUcs->xAxisDirection.x == 1.0
        && directUcs->xAxisDirection.y == 0.0
        && directUcs->yAxisDirection.x == 0.0
        && directUcs->yAxisDirection.y == 1.0
        && directUcs->orthoOrigin.x == 1.0
        && directUcs->orthoOrigin.y == 2.0
        && directUcs->orthoOrigin.z == 3.0
        && directUcs->elevation == 2.5
        && directUcs->orthographicOptions.size() == 2u
        && directUcs->orthographicOptions[0].type == 2
        && directUcs->orthographicOptions[0].point.x == 1.0
        && directUcs->orthographicOptions[1].type == 5
        && directUcs->orthographicOptions[1].point.z == 6.0
        && directAppId != adapter.storage.appIds.end()
        && directAppId->name == "WHOLE_OPERATION_APPID"
        && directAppId->flags == 0
        && directVport != adapter.storage.VPorts.end()
        && adapter.storage.VPorts.size() == 2u
        && adapter.storage.VPorts.front().name == "*ACTIVE"
        && directVport->name == "WHOLE_OPERATION_DIRECT_VPORT"
        && directVport->center.x == 12.0 && directVport->center.y == 14.0
        && directVport->snapBase.x == 1.0 && directVport->snapBase.y == 2.0
        && directVport->snapSpacing.x == 3.0
        && directVport->snapSpacing.y == 4.0
        && directVport->gridSpacing.x == 5.0
        && directVport->gridSpacing.y == 6.0
        && directVport->viewTarget.x == 7.0
        && directVport->viewTarget.y == 8.0
        && directVport->viewTarget.z == 9.0
        && directVport->height == 75.0 && directVport->ratio == 1.6
        && directVport->twistAngle == 30.0
        && directVport->snap == 1 && directVport->grid == 1
        && adapter.line.layer == "WHOLE_OPERATION_LAYER"
        && directLayer != adapter.storage.layers.end()
        && directLayer->name == "WHOLE_OPERATION_LAYER"
        && directLayer->color == 3
        && directLayer->lineType == "CONTINUOUS"
        && directLayer->lWeight == DRW_LW_Conv::width07
        && directDimstyle != adapter.storage.dimStyles.end()
        && directDimstyle->name == "WHOLE_OPERATION_DIMSTYLE"
        && directDimstyle->dimtxsty == "WHOLE_OPERATION_TEXT_STYLE"
        && directDimstyle->dimtxstyH.ref == kDirectTextstyleHandle
        && directDimstyle->dimpost == "<> mm"
        && directDimstyle->dimscale == 2.0
        && directDimstyle->dimasz == 2.75
        && directDimstyle->dimtxt == 3.5
        && directDimstyle->dimdec == 3
        && directDimstyle->dimazin == 2
        && directTextstyle != adapter.storage.textStyles.end()
        && directTextstyle->font == "simplex.shx"
        && directTextstyle->width == 0.9
        && directTextstyle->oblique == 0.1
        && directTextstyle->genFlag == 2
        && directTextstyle->lastHeight == 2.0;
}

bool callerEarlyEntityRecordsUnchanged(const Export& adapter) {
    const auto lineType = std::find_if(
        adapter.storage.lineTypes.begin(), adapter.storage.lineTypes.end(),
        [](const DRW_LType& value) {
            return value.name == "WHOLE_OPERATION_LTYPE";
        });
    const std::size_t lineTypeCount = static_cast<std::size_t>(std::count_if(
        adapter.storage.lineTypes.begin(), adapter.storage.lineTypes.end(),
        [](const DRW_LType& value) {
            return value.name == "WHOLE_OPERATION_LTYPE";
        }));
        return adapter.line.handle == 0xD900u
        && lineTypeCount == 1u
        && adapter.line.basePoint.x == 1.25
        && adapter.line.basePoint.y == -2.5
        && adapter.line.basePoint.z == 3.75
        && adapter.line.secPoint.x == 4.5
        && adapter.line.secPoint.y == 5.25
        && adapter.line.secPoint.z == -6.0
        && adapter.directAttdef.handle == kDirectAttdefHandle
        && adapter.directAttdef.tag == "WHOLE_OPERATION_DIRECT_ATTDEF"
        && adapter.directAttdef.prompt
            == "Long direct attribute prompt for allocation rollback"
        && adapter.directAttdef.text
            == "Long direct attribute default value for retry"
        && adapter.directAttdef.basePoint.x == 3.0
        && adapter.directAttdef.basePoint.y == 5.0
        && adapter.directAttdef.height == 2.25
        && adapter.directAttdef.style == "STANDARD"
        && adapter.directAttdef.attribFlags == 1
        && adapter.directAttdef.m_fieldLength == 48
        && adapter.circle.handle == 0xD902u
        && adapter.circle.basePoint.x == -7.0
        && adapter.circle.basePoint.y == 8.5
        && adapter.circle.basePoint.z == 9.25
        && adapter.circle.radious == 2.75
        && adapter.polyline.handle == kPolylineHandle
        && adapter.polyline.flags == 1
        && adapter.polyline.vertlist.size() == 3u
        && adapter.polyline.vertlist[0]
        && adapter.polyline.vertlist[0]->x == 1.0
        && adapter.polyline.vertlist[0]->y == 1.5
        && adapter.polyline.vertlist[1]
        && adapter.polyline.vertlist[1]->x == 4.0
        && adapter.polyline.vertlist[1]->y == 5.5
        && adapter.polyline.vertlist[1]->bulge == 0.5
        && adapter.polyline.vertlist[2]
        && adapter.polyline.vertlist[2]->x == 8.0
        && adapter.polyline.vertlist[2]->y == 9.5
        && adapter.image.handle == 0xD903u
        && adapter.image.ref == kImageDefHandle
        && adapter.image.basePoint.x == 2.0
        && adapter.image.basePoint.y == 3.0
        && adapter.image.basePoint.z == 4.0
        && adapter.image.sizeu == 640.0
        && adapter.image.sizev == 480.0
        && adapter.wipeout.handle == kDirectWipeoutHandle
        && adapter.wipeout.clip == 1
        && adapter.wipeout.basePoint.x == 21.0
        && adapter.wipeout.basePoint.y == 22.0
        && adapter.wipeout.basePoint.z == 23.0
        && adapter.wipeout.clipPath.size() == 4u
        && adapter.wipeout.clipPath[2].x == 24.0
        && adapter.wipeout.clipPath[2].y == 18.0
        && adapter.wipeout.clipMode
        && adapter.wipeout.brightness == 60
        && adapter.wipeout.contrast == 70
        && adapter.wipeout.fade == 10
        && adapter.pointCloud.handle == kPointCloudHandle
        && adapter.pointCloud.classVersion == 2u
        && adapter.pointCloud.origin.x == 11.0
        && adapter.pointCloud.origin.y == 12.0
        && adapter.pointCloud.origin.z == 13.0
        && adapter.pointCloud.savedFilename == "clouds/whole-operation.rcs"
        && adapter.pointCloud.sourceFileCount == 2
        && adapter.pointCloud.sourceFiles
            == std::vector<UTF8STRING>{"clouds/part-a.rcs", "clouds/part-b.rcs"}
        && adapter.pointCloud.extentsMin.x == -10.0
        && adapter.pointCloud.extentsMin.y == -20.0
        && adapter.pointCloud.extentsMin.z == -30.0
        && adapter.pointCloud.extentsMax.x == 40.0
        && adapter.pointCloud.extentsMax.y == 50.0
        && adapter.pointCloud.extentsMax.z == 60.0
        && adapter.pointCloud.pointCount == 987654u
        && adapter.pointCloud.ucsName == "WHOLE_OPERATION_POINTCLOUD_UCS"
        && adapter.pointCloud.ucsOrigin.x == 1.0
        && adapter.pointCloud.ucsOrigin.y == 2.0
        && adapter.pointCloud.ucsOrigin.z == 3.0
        && adapter.pointCloud.ucsXDirection.y == 1.0
        && adapter.pointCloud.ucsYDirection.x == -1.0
        && adapter.pointCloud.ucsZDirection.z == 1.0
        && adapter.pointCloud.definitionHandle == kPointCloudDefinitionHandle
        && adapter.pointCloud.reactorHandle == kPointCloudReactorHandle
        && adapter.pointCloudEx.handle == kPointCloudExHandle
        && adapter.pointCloudEx.classVersion == 3u
        && adapter.pointCloudEx.extentsMin.x == -100.0
        && adapter.pointCloudEx.extentsMax.z == 600.0
        && adapter.pointCloudEx.ucsOrigin.x == 7.0
        && adapter.pointCloudEx.ucsYDirection.x == -1.0
        && adapter.pointCloudEx.isLocked
        && adapter.pointCloudEx.definitionHandle == kPointCloudDefinitionExHandle
        && adapter.pointCloudEx.reactorHandle == kPointCloudReactorExHandle
        && adapter.pointCloudEx.name == "whole-operation pointcloud-ex"
        && adapter.pointCloudEx.showIntensity
        && adapter.pointCloudEx.showCropping
        && adapter.pointCloudEx.croppingCount == 1
        && adapter.pointCloudEx.stylizationType == 2
        && adapter.pointCloudEx.intensityColorScheme == "intensity"
        && adapter.pointCloudEx.currentColorScheme == "current"
        && adapter.pointCloudEx.classificationColorScheme == "classification"
        && adapter.pointCloudEx.elevationMin == -5.5
        && adapter.pointCloudEx.elevationMax == 25.5
        && adapter.pointCloudEx.intensityMin == 0.0
        && adapter.pointCloudEx.intensityMax == 65535.0
        && adapter.pointCloudEx.intensityOutOfRangeBehavior == 1
        && adapter.pointCloudEx.elevationOutOfRangeBehavior == 2
        && adapter.pointCloudEx.elevationApplyToFixedRange
        && adapter.pointCloudEx.intensityAsGradient
        && adapter.pointCloudEx.elevationAsGradient
        && adapter.pointCloudEx.croppings.size() == 1u
        && adapter.pointCloudEx.croppings[0].pointCount == 3
        && adapter.pointCloudEx.croppings[0].points.size() == 3u
        && adapter.pointCloudEx.croppings[0].points[2].z == 9.0
        && adapter.navisworksModel.handle == kNavisworksModelHandle
        && adapter.navisworksModel.flags == 5u
        && adapter.navisworksModel.definitionHandle == kNavisworksModelDefHandle
        && adapter.navisworksModel.transform
            == std::array<double, 16>{1.0, 0.0, 0.0, 2.0,
                0.0, 1.0, 0.0, 3.0, 0.0, 0.0, 1.0, 4.0,
                5.0, 6.0, 7.0, 1.0}
        && adapter.navisworksModel.unitFactor == 0.25
        && lineType != adapter.storage.lineTypes.end()
        && lineType->handle == kLineTypeHandle
        && lineType->desc == "whole-operation line type"
        && lineType->path == std::vector<double>{10.0, -5.0}
        && lineType->size == 2
        && lineType->length == 15.0
        && adapter.typedXRecord.handle == kTypedXRecordHandle
        && adapter.typedXRecord.parentHandle == kCustomDictionaryHandle
        && adapter.typedXRecord.m_values.size() == 2u
        && adapter.typedXRecord.m_values[0].code() == 1
        && adapter.typedXRecord.m_values[0].type() == DRW_Variant::STRING
        && adapter.typedXRecord.m_values[0].stringEquals(
            "whole-operation typed XRECORD")
        && adapter.typedXRecord.m_values[1].code() == 90
        && adapter.typedXRecord.m_values[1].type() == DRW_Variant::INTEGER
        && adapter.typedXRecord.m_values[1].i_val() == 42
        && adapter.multiLeader.handle == kMultiLeaderHandle
        && adapter.multiLeader.context.hasTextContents
        && adapter.multiLeader.context.textLabel
            == "whole-operation multi-leader text"
        && adapter.multiLeader.context.contentBasePoint.x == 2.0
        && adapter.multiLeader.context.contentBasePoint.y == 3.0
        && adapter.multiLeader.context.contentBasePoint.z == 4.0
        && adapter.multiLeader.context.textLocation.x == 5.0
        && adapter.multiLeader.context.textLocation.y == 6.0
        && adapter.multiLeader.context.textLocation.z == 7.0
        && adapter.multiLeader.context.textHeight == 1.5
        && adapter.multiLeader.context.roots.size() == 1u
        && adapter.multiLeader.context.roots[0].leaderIndex == 2
        && adapter.multiLeader.context.roots[0].connectionPoint.x == 1.0
        && adapter.multiLeader.context.roots[0].direction.y == 1.0
        && adapter.multiLeader.context.roots[0].landingDistance == 4.5
        && adapter.multiLeader.context.roots[0].leaderLines.size() == 1u
        && adapter.multiLeader.context.roots[0].leaderLines[0].points.size() == 3u
        && adapter.multiLeader.context.roots[0].leaderLines[0].points[2].z == 9.0
        && adapter.multiLeader.context.roots[0].leaderLines[0].segmentIndex == 1
        && adapter.multiLeader.context.roots[0].leaderLines[0].leaderLineIndex == 3
        && adapter.multiLeader.context.roots[0].leaderLines[0].color == 4
        && adapter.multiLeader.context.roots[0].leaderLines[0].lineWeight == 25
        && adapter.multiLeader.context.roots[0].leaderLines[0].arrowSize == 2.25
        && adapter.multiLeader.styleHandle.ref == kDirectMLeaderStyleHandle
        && adapter.multiLeaderStyle.handle == kDirectMLeaderStyleHandle
        && adapter.multiLeaderStyle.parentHandle == kCustomDictionaryHandle
        && adapter.multiLeaderStyle.textStyleHandle.ref
            == kDirectTextstyleHandle
        && adapter.multiLeaderStyle.description
            == "whole-operation MLEADERSTYLE"
        && adapter.multiLeaderStyle.textDefault == "callout"
        && adapter.multiLeaderStyle.textHeight == 2.25
        && adapter.multiLeaderStyle.arrowHeadSize == 1.75
        && adapter.multiLeaderStyle.maxLeaderPoints == 5
        && adapter.blockMultiLeader.handle == kBlockMLeaderHandle
        && adapter.blockMultiLeader.styleHandle.ref
            == kBlockMLeaderStyleHandle
        && adapter.blockMultiLeader.context.hasContentsBlock
        && !adapter.blockMultiLeader.context.hasTextContents
        && adapter.blockMultiLeader.context.blockTableRecordHandle.ref
            == kInsertBlockHandle
        && adapter.blockMultiLeader.context.blockLocation.x == 21.0
        && adapter.blockMultiLeader.context.blockLocation.y == 22.0
        && adapter.blockMultiLeader.context.blockLocation.z == 23.0
        && adapter.blockMultiLeader.context.blockScale.x == 1.25
        && adapter.blockMultiLeader.context.blockScale.y == 1.5
        && adapter.blockMultiLeader.context.blockScale.z == 1.75
        && adapter.blockMultiLeader.context.blockRotation == 0.625
        && adapter.blockMultiLeader.context.blockNormal.z == 1.0
        && adapter.blockMultiLeader.context.blockTransform
            == std::array<double, 16>{
                1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0,
                0.0, 0.0, 1.0, 0.0, 21.0, 22.0, 23.0, 1.0}
        && adapter.blockMultiLeader.context.roots.size() == 2u
        && adapter.blockMultiLeader.context.roots[0].leaderIndex == 4
        && adapter.blockMultiLeader.context.roots[0].connectionPoint.x == 24.0
        && adapter.blockMultiLeader.context.roots[0].breaks.size() == 1u
        && adapter.blockMultiLeader.context.roots[0].leaderLines.size() == 1u
        && adapter.blockMultiLeader.context.roots[0].leaderLines[0].points.size()
            == 2u
        && adapter.blockMultiLeader.context.roots[0].leaderLines[0]
            .points[1].z == 29.0
        && adapter.blockMultiLeader.context.roots[0].leaderLines[0]
            .breaks.size() == 1u
        && adapter.blockMultiLeader.context.roots[1].leaderIndex == 6
        && adapter.blockMultiLeader.context.roots[1].leaderLines.size() == 1u
        && adapter.blockMultiLeader.context.roots[1].leaderLines[0]
            .points[1].z == 47.0
        && adapter.blockMultiLeaderStyle.handle == kBlockMLeaderStyleHandle
        && adapter.blockMultiLeaderStyle.parentHandle
            == kCustomDictionaryHandle
        && adapter.blockMultiLeaderStyle.contentType == 1
        && adapter.blockMultiLeaderStyle.blockHandle.ref == kInsertBlockHandle
        && adapter.blockMultiLeaderStyle.blockScale.x == 1.25
        && adapter.blockMultiLeaderStyle.blockScale.y == 1.5
        && adapter.blockMultiLeaderStyle.blockScale.z == 1.75
        && adapter.blockMultiLeaderStyle.blockScaleEnabled
        && adapter.geoData.handle == kDirectGeoDataHandle
        && adapter.geoData.parentHandle == 0x2Fu
        && adapter.geoData.m_version == 2
        && adapter.geoData.m_hostBlockHandle == 0x17u
        && adapter.geoData.m_designPoint.x == 100.0
        && adapter.geoData.m_designPoint.y == 200.0
        && adapter.geoData.m_referencePoint.x == 10.0
        && adapter.geoData.m_referencePoint.y == 20.0
        && adapter.geoData.m_coordinateSystemDefinition == "LOCAL_GRID_PROFILE"
        && adapter.geoData.m_geoRssTag == "LOCAL_GEODATA_TAG"
        && adapter.layout.handle == kDirectLayoutHandle
        && adapter.layout.parentHandle == kCustomDictionaryHandle
        && adapter.layout.name == "WHOLE_OPERATION_LAYOUT"
        && adapter.layout.tabOrder == 4
        && adapter.layout.layoutFlags == 1
        && adapter.layout.paperWidth == 210.0
        && adapter.layout.paperHeight == 297.0
        && adapter.layout.limMinX == -2.0
        && adapter.layout.limMinY == -3.0
        && adapter.layout.limMaxX == 20.0
        && adapter.layout.limMaxY == 30.0
        && adapter.layout.paperSize == "ISO_A4_(210.00_x_297.00_MM)"
        && adapter.layout.currentStyleSheet == "WHOLE_OPERATION_STYLE"
        && adapter.rawEntity.name == "WHOLE_OPERATION_RAW_ENTITY"
        && adapter.rawEntity.handle == kDirectRawEntityHandle
        && adapter.rawEntity.parentHandle
            == DRW::DxfModelSpaceBlockRecordHandle
        && adapter.rawEntity.m_version == DRW::AC1027
        && adapter.rawEntity.groups.size() == 6u
        && adapter.rawEntity.groups[0].code() == 5
        && adapter.rawEntity.groups[0].stringEquals("D980")
        && adapter.rawEntity.groups[1].code() == 330
        && adapter.rawEntity.groups[1].stringEquals("1F")
        && adapter.rawEntity.groups[5].code() == 90
        && adapter.rawEntity.groups[5].i_val() == 77;
}

bool callerExtendedObjectRecordsUnchanged(const Export& adapter) {
        return adapter.placeholder.handle == kDirectPlaceholderHandle
        && adapter.placeholder.parentHandle == kCustomDictionaryHandle
        && adapter.ole2Frame.handle == kOle2FrameHandle
        && adapter.ole2Frame.m_oleVersion == 2u
        && adapter.ole2Frame.m_oleClient == "WHOLE_OPERATION_OLE2"
        && adapter.ole2Frame.m_pt1.x == 1.0
        && adapter.ole2Frame.m_pt1.y == 2.0
        && adapter.ole2Frame.m_pt2.x == 7.0
        && adapter.ole2Frame.m_pt2.y == 9.0
        && adapter.ole2Frame.m_flags == 3u
        && adapter.ole2Frame.m_mode == 1u
        && adapter.ole2Frame.m_lockAspect == 1u
        && adapter.ole2Frame.m_payloadPresent
        && adapter.ole2Frame.m_payloadBytes
            == std::vector<std::uint8_t>{0x00u, 0x1Fu, 0x80u, 0xFFu, 0x35u}
        && adapter.ole2Frame.m_declaredPayloadLength == 5u
        && adapter.oleFrame.handle == kOleFrameHandle
        && adapter.oleFrame.m_flags == 2u
        && adapter.oleFrame.m_payloadPresent
        && adapter.oleFrame.m_payloadBytes
            == std::vector<std::uint8_t>{0x80u, 0x00u, 0xFFu, 0xA5u}
        && adapter.oleFrame.m_declaredPayloadLength == 4u
        && adapter.shape.handle == kShapeHandle
        && adapter.shape.m_styleName == "STANDARD"
        && adapter.shape.m_insertionPoint.x == 8.0
        && adapter.shape.m_insertionPoint.y == 9.0
        && adapter.shape.m_insertionPoint.z == 10.0
        && adapter.shape.m_scale == 1.75
        && adapter.shape.m_rotation == 0.5
        && adapter.shape.m_widthFactor == 0.8
        && adapter.shape.m_oblique == 0.1
        && adapter.shape.m_thickness == 0.25
        && adapter.shape.m_extrusion.z == 1.0
        && adapter.rasterVariables.handle == kRasterVariablesHandle
        && adapter.rasterVariables.parentHandle
            == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.rasterVariables.m_classVersion == 0
        && adapter.rasterVariables.m_imageFrame == 1
        && adapter.rasterVariables.m_imageQuality == 1
        && adapter.rasterVariables.m_units == 4
        && adapter.dictionaryVar.handle == kDictionaryVarHandle
        && adapter.dictionaryVar.parentHandle
            == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.dictionaryVar.m_schema == 1
        && adapter.dictionaryVar.m_value
            == "whole-operation dictionary value"
        && adapter.dbColor.handle == kDbColorHandle
        && adapter.dbColor.parentHandle
            == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.dbColor.rgb == 0x123456
        && adapter.dbColor.hasDxfColorIndex()
        && adapter.dbColor.colorIndex == 7u
        && adapter.dbColor.bookName == "WHOLE_OPERATION_BOOK"
        && adapter.dbColor.name == "ACCENT"
        && adapter.underlayDefinition.handle == kUnderlayDefinitionHandle
        && adapter.underlayDefinition.parentHandle
            == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.underlayDefinition.kind == DRW_UnderlayDefinition::PDF
        && adapter.underlayDefinition.filename
            == "whole-operation-underlay.pdf"
        && adapter.underlayDefinition.sheetName == "sheet-1"
        && adapter.underlay.handle == kUnderlayHandle
        && adapter.underlay.definitionHandle == kUnderlayDefinitionHandle
        && adapter.underlay.clipBoundary.size() == 4u
        && adapter.underlay.inverseClipBoundary.size() == 4u
        && adapter.underlay.flags == 0x12u
        && adapter.mesh.handle == kMeshHandle
        && adapter.mesh.vertices.size() == 3u
        && adapter.mesh.vertices[0].x == 0.0
        && adapter.mesh.vertices[1].x == 2.0
        && adapter.mesh.vertices[2].y == 3.0
        && adapter.mesh.faces == std::vector<std::vector<std::int32_t>>{{0, 1, 2}}
        && adapter.mesh.edges
            == std::vector<std::pair<std::int32_t, std::int32_t>>{{0, 1}, {1, 2}, {2, 0}}
        && adapter.mesh.creases == std::vector<double>{0.5}
        && adapter.mesh.propertyOverrides.size() == 1u
        && adapter.mesh.propertyOverrides.front().subEntityMarker == 7
        && adapter.mesh.propertyOverrides.front().propertyTypes
            == std::vector<std::int32_t>{0, 2}
        && adapter.spline.handle == kSplineHandle
        && adapter.spline.degree == 1
        && adapter.spline.controllist.size() == 2u
        && adapter.spline.controllist[0]
        && adapter.spline.controllist[0]->x == -1.0
        && adapter.spline.controllist[0]->z == 2.0
        && adapter.spline.controllist[1]
        && adapter.spline.controllist[1]->y == 4.0
        && adapter.spline.knotslist == std::vector<double>{0.0, 0.0, 1.0, 1.0}
        && adapter.hatch.handle == kHatchHandle
        && adapter.hatch.name == "ANSI31"
        && adapter.hatch.looplist.size() == 1u
        && adapter.hatch.looplist.front()
        && adapter.hatch.looplist.front()->objlist.size() == 1u
        && dynamic_cast<const DRW_LWPolyline*>(
            adapter.hatch.looplist.front()->objlist.front().get()) != nullptr
        && dynamic_cast<const DRW_LWPolyline*>(
            adapter.hatch.looplist.front()->objlist.front().get())->vertlist.size() == 4u
        && adapter.hatch.patternLines.size() == 1u
        && adapter.hatch.patternLines.front().dashList
            == std::vector<double>{0.5, -0.25, 1.0}
        && adapter.hatch.seedPoints.size() == 1u
        && adapter.hatch.seedPoints.front().x == 0.5
        && adapter.hatch.seedPoints.front().y == 0.5
        && adapter.leader.handle == kLeaderHandle
        && adapter.leader.style == "STANDARD"
        && adapter.leader.vertnum == 3
        && adapter.leader.vertexlist.size() == 3u
        && adapter.leader.vertexlist[0]
        && adapter.leader.vertexlist[0]->x == 1.0
        && adapter.leader.vertexlist[1]
        && adapter.leader.vertexlist[1]->y == 5.0
        && adapter.leader.vertexlist[2]
        && adapter.leader.vertexlist[2]->z == 9.0
        && adapter.leader.offsetblock.x == 0.25
        && adapter.leader.offsetblock.y == 0.5
        && adapter.leader.offsetblock.z == 0.75
        && adapter.mline.handle == kMLineHandle
        && adapter.mline.styleName == "WHOLE_OPERATION_MLINESTYLE"
        && adapter.mline.styleHandle == kMLineStyleHandle
        && adapter.mline.numLines == 1
        && adapter.mline.numVerts == 2
        && adapter.mline.vertlist.size() == 2u
        && adapter.mline.vertlist[0].position.x == 2.0
        && adapter.mline.vertlist[0].vertexDir.x == 1.0
        && adapter.mline.vertlist[0].miterDir.y == 1.0
        && adapter.mline.vertlist[0].segParms
            == std::vector<std::vector<double>>{{0.25}}
        && adapter.mline.vertlist[0].areaFillParms
            == std::vector<std::vector<double>>{{0.0}}
        && adapter.mline.vertlist[1].position.x == 7.0
        && adapter.mline.vertlist[1].segParms
            == std::vector<std::vector<double>>{{-0.5, 0.75}}
        && adapter.mline.vertlist[1].areaFillParms
            == std::vector<std::vector<double>>{{0.125}}
        && adapter.mlineStyle.handle == kMLineStyleHandle
        && adapter.mlineStyle.parentHandle
            == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.mlineStyle.name == "WHOLE_OPERATION_MLINESTYLE"
        && adapter.mlineStyle.elements.size() == 1u
        && adapter.mlineStyle.elements.front().offset == 0.5
        && adapter.mlineStyle.elements.front().linetype.empty()
        && adapter.mlineStyle.elements.front().linetypeIndex == -1
        && adapter.polyline3.handle == kPolyline3Handle
        && adapter.polyline3.flags == 0
        && adapter.polyline3.basePoint.z == 2.5
        && adapter.polyline3.vertlist.size() == 2u
        && adapter.polyline3.vertlist[0]
        && adapter.polyline3.vertlist[0]->handle == 0xD920u
        && adapter.polyline3.vertlist[0]->basePoint.x == 1.0
        && adapter.polyline3.vertlist[0]->basePoint.y == 2.0
        && adapter.polyline3.vertlist[0]->bulge == 0.25
        && adapter.polyline3.vertlist[1]
        && adapter.polyline3.vertlist[1]->handle == 0xD921u
        && adapter.polyline3.vertlist[1]->basePoint.x == 4.0
        && adapter.polyline3.vertlist[1]->basePoint.y == 6.0
        && adapter.insert.handle == kInsertHandle
        && adapter.insert.name == kInsertBlockName
        && adapter.insert.basePoint.x == 10.0
        && adapter.insert.basePoint.y == 20.0
        && adapter.insert.attlist.size() == 2u
        && adapter.insert.attlist.front()
        && adapter.insert.attlist.front()->handle == kInsertAttribHandle
        && adapter.insert.attlist.front()->tag == "WHOLE_OPERATION_TAG"
        && adapter.insert.attlist.front()->text == "whole operation attribute"
        && adapter.insert.attlist.front()->basePoint.x == 11.0
        && adapter.insert.attlist.front()->height == 2.5
        && adapter.insert.attlist.back()
        && adapter.insert.attlist.back()->handle == 0xD932u
        && adapter.insert.attlist.back()->tag == "WHOLE_OPERATION_TAG2"
        && adapter.insert.attlist.back()->text
            == "second whole operation attribute"
        && adapter.insert.attlist.back()->basePoint.x == 12.0
        && adapter.insert.attlist.back()->height == 1.25
        && adapter.face.handle == kFaceHandle
        && adapter.face.basePoint.x == 0.0
        && adapter.face.basePoint.y == 0.0
        && adapter.face.basePoint.z == 1.0
        && adapter.face.secPoint.x == 3.0
        && adapter.face.secPoint.z == 2.0
        && adapter.face.thirdPoint.y == 4.0
        && adapter.face.thirdPoint.z == 3.0
        && adapter.face.fourPoint.y == 4.0
        && adapter.face.fourPoint.z == 4.0
        && adapter.face.invisibleflag
            == (DRW_3Dface::FirstEdge | DRW_3Dface::ThirdEdge)
        && adapter.dimension.handle == 0xD960u
        && adapter.dimension.getDefPoint().x == -3.0
        && adapter.dimension.getDefPoint().y == 4.0
        && adapter.dimension.getDefPoint().z == 5.0
        && adapter.dimension.getTextPoint().x == 1.5
        && adapter.dimension.getTextPoint().y == 2.5
        && adapter.dimension.getText() == "whole-operation dimension"
        && adapter.dimension.getStyle() == "STANDARD"
        && adapter.dynamicConstraintDimension.handle
            == kDynamicConstraintDimensionHandle
        && adapter.dynamicConstraintDimension.layer == "*ADSK_CONSTRAINTS"
        && adapter.dynamicConstraintDimension.getDefPoint().x == 15.0
        && adapter.dynamicConstraintDimension.getDefPoint().y == 16.0
        && adapter.dynamicConstraintDimension.getDefPoint().z == 17.0
        && adapter.dynamicConstraintDimension.getTextPoint().x == 15.5
        && adapter.dynamicConstraintDimension.getTextPoint().y == 16.5
        && adapter.dynamicConstraintDimension.getText()
            == "whole-operation dynamic constraint"
        && DxfDimensionDstyleTestAccess::matchesOverrides(
            adapter.dynamicConstraintDimension)
        && adapter.legacyDynamicConstraintDimension.handle
            == kLegacyDynamicConstraintDimensionHandle
        && adapter.legacyDynamicConstraintDimension.layer
            == "*LayerNameForDynamicConstraint"
        && adapter.legacyDynamicConstraintDimension.getDefPoint().x == 18.0
        && adapter.legacyDynamicConstraintDimension.getDefPoint().y == 19.0
        && adapter.legacyDynamicConstraintDimension.getDefPoint().z == 20.0
        && adapter.legacyDynamicConstraintDimension.getTextPoint().x == 18.5
        && adapter.legacyDynamicConstraintDimension.getTextPoint().y == 19.5
        && adapter.legacyDynamicConstraintDimension.getText()
            == "whole-operation legacy dynamic constraint"
        && callerSubtypeDimensionUnchanged(adapter.linearDimension, 0xD961u, 10.0)
        && adapter.linearDimension.getDef1Point().z == 12.0
        && adapter.linearDimension.getDef2Point().x == 13.0
        && callerSubtypeDimensionUnchanged(adapter.radialDimension, 0xD962u, 20.0)
        && adapter.radialDimension.getDiameterPoint().x == 22.0
        && adapter.radialDimension.getLeaderLength() == 3.0
        && callerSubtypeDimensionUnchanged(adapter.diametricDimension, 0xD963u, 30.0)
        && adapter.diametricDimension.getDiameter1Point().x == 32.0
        && adapter.diametricDimension.getLeaderLength() == 4.0
        && callerSubtypeDimensionUnchanged(adapter.angularDimension, 0xD964u, 40.0, false)
        && adapter.angularDimension.getDefPoint().x == 41.0
        && adapter.angularDimension.getDefPoint().y == 41.0
        && adapter.angularDimension.getDefPoint().z == 0.0
        && adapter.angularDimension.getFirstLine1().x == 40.0
        && adapter.angularDimension.getSecondLine2().y == 41.0
        && adapter.angularDimension.getDimPoint().x == 40.5
        && callerSubtypeDimensionUnchanged(adapter.angular3pDimension, 0xD965u, 50.0, false)
        && adapter.angular3pDimension.getDefPoint().x == 50.5
        && adapter.angular3pDimension.getDefPoint().y == 50.5
        && adapter.angular3pDimension.getDefPoint().z == 0.0
        && adapter.angular3pDimension.getFirstLine().x == 50.0
        && adapter.angular3pDimension.getVertexPoint().y == 51.0
        && adapter.angular3pDimension.getDimPoint().x == 50.5
        && callerSubtypeDimensionUnchanged(adapter.ordinateDimension, 0xD966u, 60.0)
        && adapter.ordinateDimension.getFirstLine().x == 61.0
        && adapter.ordinateDimension.getSecondLine().z == 66.0
        && adapter.arcDimension.handle == 0xD967u
        && adapter.arcDimension.getArcDefPoint().x == 70.0
        && adapter.arcDimension.getArcDefPoint().y == 71.0
        && adapter.arcDimension.getArcDefPoint().z == 72.0
        && adapter.arcDimension.getTextPoint().x == 70.5
        && adapter.arcDimension.getTextPoint().y == 71.5
        && adapter.arcDimension.getText() == "whole-operation arc dimension"
        && adapter.arcDimension.getStyle() == "STANDARD"
        && adapter.arcDimension.getExtLine1().x == 71.0
        && adapter.arcDimension.getExtLine2().y == 72.0
        && adapter.arcDimension.getArcCenter().x == 70.0
        && adapter.arcDimension.getLeaderPt1().x == 72.0
        && adapter.arcDimension.leaderPt2.x == 73.0
        && adapter.arcDimension.arcStartAngle == 0.25
        && adapter.arcDimension.arcEndAngle == 1.75
        && adapter.arcDimension.isPartial
        && adapter.arcDimension.hasLeader
        && adapter.largeRadialDimension.handle == 0xD968u
        && adapter.largeRadialDimension.getCenterPoint().x == 80.0
        && adapter.largeRadialDimension.getCenterPoint().y == 81.0
        && adapter.largeRadialDimension.getCenterPoint().z == 82.0
        && adapter.largeRadialDimension.getTextPoint().x == 80.5
        && adapter.largeRadialDimension.getChordPoint().x == 83.0
        && adapter.largeRadialDimension.overrideCenterPoint.y == 81.0
        && adapter.largeRadialDimension.jogPoint.x == 84.0
        && adapter.largeRadialDimension.jogAngle == 0.375
        && adapter.tolerance.handle == 0xD969u
        && adapter.tolerance.dimStyleName == "STANDARD"
        && adapter.tolerance.insertionPoint.x == 90.0
        && adapter.tolerance.insertionPoint.y == 91.0
        && adapter.tolerance.insertionPoint.z == 92.0
        && adapter.tolerance.text == "whole-operation tolerance"
        && adapter.tolerance.extPoint.z == 1.0
        && adapter.tolerance.xAxisDirectionVector.x == 1.0
        && adapter.rtext.handle == 0xD96Au
        && adapter.rtext.basePoint.x == 95.0
        && adapter.rtext.basePoint.y == 96.0
        && adapter.rtext.text == "whole-operation RTEXT"
        && adapter.rtext.height == 2.5
        && adapter.rtext.angle == 30.0
        && adapter.rtext.style == "STANDARD"
        && adapter.rtext.m_rTextFlags == 1
        && adapter.rtext.extPoint.z == 1.0
        && adapter.arcAlignedText.handle == 0xD96Bu
        && adapter.arcAlignedText.text == "whole-operation arc-aligned text"
        && adapter.arcAlignedText.style == "STANDARD"
        && adapter.arcAlignedText.m_fontName == "SIMPLEX.SHX"
        && adapter.arcAlignedText.m_bigFontName == "BIGFONT.SHX"
        && adapter.arcAlignedText.m_center.x == 100.0
        && adapter.arcAlignedText.m_center.y == 101.0
        && adapter.arcAlignedText.m_radius == 12.0
        && adapter.arcAlignedText.m_startAngle == 0.25
        && adapter.arcAlignedText.m_endAngle == 1.25
        && adapter.arcAlignedText.m_xScale == "1.2"
        && adapter.arcAlignedText.m_textSize == "2.25"
        && adapter.arcAlignedText.m_charSpacing == "0.75"
        && adapter.arcAlignedText.m_offsetFromArc == "0.5"
        && adapter.arcAlignedText.m_rightOffset == "0.25"
        && adapter.arcAlignedText.m_leftOffset == "0.125"
        && adapter.arcAlignedText.m_rawColor == 0x010203
        && adapter.arcAlignedText.m_characterSet == 1
        && adapter.arcAlignedText.m_pitchAndFamily == 2
        && adapter.arcAlignedText.m_isShx == 1
        && adapter.arcAlignedText.m_isBold == 1
        && adapter.arcAlignedText.m_isItalic == 1
        && adapter.arcAlignedText.m_isUnderlined == 1
        && adapter.arcAlignedText.m_alignment == 2
        && adapter.arcAlignedText.m_isReverse == 1
        && adapter.arcAlignedText.m_wizardFlag == 1
        && adapter.arcAlignedText.m_textPosition == 1
        && adapter.arcAlignedText.m_textDirection == 1
        && adapter.light.handle == 0xD96Cu
        && adapter.light.m_classVersion == 1u
        && adapter.light.m_name == "WHOLE_OPERATION_LIGHT"
        && adapter.light.m_type == 2u
        && adapter.light.m_status
        && adapter.light.m_color == 3u
        && adapter.light.m_plotGlyph
        && adapter.light.m_intensity == 2.5
        && adapter.light.m_position.x == 110.0
        && adapter.light.m_position.y == 111.0
        && adapter.light.m_position.z == 112.0
        && adapter.light.m_target.x == 113.0
        && adapter.light.m_target.y == 114.0
        && adapter.light.m_target.z == 115.0
        && adapter.light.m_attenuationType == 1u
        && adapter.light.m_useAttenuationLimits
        && adapter.light.m_attenuationStartLimit == 0.5
        && adapter.light.m_attenuationEndLimit == 12.5
        && adapter.light.m_hotspotAngle == 0.25
        && adapter.light.m_falloffAngle == 0.75
        && adapter.light.m_castShadows
        && adapter.light.m_shadowType == 1u
        && adapter.light.m_shadowMapSize == 512u
        && adapter.light.m_shadowMapSoftness == 2u
        && adapter.camera.handle == 0xD96Du
        && adapter.camera.m_viewHandle == 0xD96Eu;
}

bool callerViewAndCameraRecordsUnchanged(const Export& adapter) {
    const auto directView = std::find_if(
        adapter.storage.views.begin(), adapter.storage.views.end(),
        [](const DRW_View& value) {
            return value.handle == kDirectViewHandle;
        });
        return adapter.storage.views.size() == 2u
        && adapter.storage.views.front().handle == 0xD96Eu
        && adapter.storage.views.front().name == "WHOLE_OPERATION_CAMERA_VIEW"
        && adapter.storage.views.front().size.x == 640.0
        && adapter.storage.views.front().targetPoint.z == 30.0
        && directView != adapter.storage.views.end()
        && directView->name == "WHOLE_OPERATION_DIRECT_VIEW"
        && directView->size.x == 320.0 && directView->size.y == 200.0
        && directView->center.x == 12.0 && directView->center.y == 18.0
        && directView->targetPoint.x == -4.0
        && directView->targetPoint.y == 8.0
        && directView->targetPoint.z == 12.0
        && directView->lensLen == 42.0
        && directView->twistAngle == 15.0
        && directView->viewMode == 1 && directView->renderMode == 2u
        && directView->cameraPlottable
        && adapter.geoPositionMarker.handle == 0xD96Fu
        && adapter.geoPositionMarker.m_classVersion == 1u
        && adapter.geoPositionMarker.m_position.x == 120.0
        && adapter.geoPositionMarker.m_position.y == 121.0
        && adapter.geoPositionMarker.m_position.z == 122.0
        && adapter.geoPositionMarker.m_radius == 6.5
        && adapter.geoPositionMarker.m_notes == "whole-operation geo marker"
        && adapter.geoPositionMarker.m_landingGap == 0.75
        && adapter.geoPositionMarker.m_mtextVisible
        && adapter.geoPositionMarker.m_textAlignment == 2u
        && !adapter.geoPositionMarker.m_enableFrameText
        && adapter.geoPositionMarkerEmbedded.handle == 0xD970u
        && adapter.geoPositionMarkerEmbedded.m_classVersion == 1u
        && adapter.geoPositionMarkerEmbedded.m_position.x == 123.0
        && adapter.geoPositionMarkerEmbedded.m_position.y == 124.0
        && adapter.geoPositionMarkerEmbedded.m_position.z == 125.0
        && adapter.geoPositionMarkerEmbedded.m_radius == 8.5
        && adapter.geoPositionMarkerEmbedded.m_notes == "whole-operation embedded geo marker"
        && adapter.geoPositionMarkerEmbedded.m_landingGap == 1.25
        && adapter.geoPositionMarkerEmbedded.m_mtextVisible
        && adapter.geoPositionMarkerEmbedded.m_textAlignment == 1u
        && adapter.geoPositionMarkerEmbedded.m_enableFrameText
        && adapter.geoPositionMarkerEmbedded.mtext
        && adapter.geoPositionMarkerEmbedded.mtext->text
            == "whole-operation embedded frame"
        && adapter.geoPositionMarkerEmbedded.mtext->basePoint.x == 123.0
        && adapter.geoPositionMarkerEmbedded.mtext->basePoint.y == 124.0
        && adapter.geoPositionMarkerEmbedded.mtext->basePoint.z == 125.0
        && adapter.geoPositionMarkerEmbedded.mtext->height == 1.75
        && adapter.geoPositionMarkerEmbedded.mtext->widthscale == 5.0
        && adapter.geoPositionMarkerEmbedded.mtext->style == "STANDARD"
        && adapter.sectionObject.handle == 0xD971u
        && adapter.sectionObject.m_state == 3u
        && adapter.sectionObject.m_flags == 5u
        && adapter.sectionObject.m_name == "WHOLE_OPERATION_SECTION"
        && adapter.sectionObject.m_vertDir.z == 1.0
        && adapter.sectionObject.m_topHeight == 12.0
        && adapter.sectionObject.m_bottomHeight == -4.0
        && adapter.sectionObject.m_indicatorAlpha == 128u
        && adapter.sectionObject.m_indicatorColor == 6u
        && adapter.sectionObject.m_verts.size() == 2u
        && adapter.sectionObject.m_verts[1].z == 6.0
        && adapter.sectionObject.m_blVerts.size() == 1u
        && adapter.sectionObject.m_blVerts[0].x == -1.0
        && adapter.mpolygon.handle == 0xD972u
        && adapter.mpolygon.dxfVersion == 1
        && adapter.mpolygon.name == "SOLID"
        && adapter.mpolygon.solid == 1
        && adapter.mpolygon.basePoint.z == 2.0
        && adapter.mpolygon.fillColorAci == 5
        && adapter.mpolygon.annotatedBoundary == 1
        && adapter.mpolygon.xDirX == 1.0
        && adapter.mpolygon.looplist.size() == 1u
        && adapter.mpolygon.looplist[0]
        && adapter.mpolygon.looplist[0]->objlist.size() == 1u
        && adapter.mpolygon.looplist[0]->objlist[0]
        && dynamic_cast<const DRW_LWPolyline*>(
            adapter.mpolygon.looplist[0]->objlist[0].get()) != nullptr
        && dynamic_cast<const DRW_LWPolyline*>(
            adapter.mpolygon.looplist[0]->objlist[0].get())->vertlist.size() == 4u
        && adapter.viewport.handle == 0xD973u
        && adapter.viewport.pswidth == 210.0
        && adapter.viewport.psheight == 148.0
        && adapter.viewport.vpstatus == 1
        && adapter.viewport.vpID == 2
        && adapter.viewport.centerPX == 105.0
        && adapter.viewport.centerPY == 74.0
        && adapter.viewport.viewTarget.x == 10.0
        && adapter.viewport.viewTarget.y == 20.0
        && adapter.viewport.viewTarget.z == 30.0
        && adapter.viewport.viewHeight == 100.0
        && adapter.viewport.snapSpPX == 5.0
        && adapter.viewport.snapSpPY == 6.0
        && adapter.viewport.gridSpX == 10.0
        && adapter.viewport.gridSpY == 12.0
        && adapter.viewport.styleSheet == "WHOLE_OPERATION_STYLE"
        && adapter.arc.handle == kArcHandle
        && adapter.arc.basePoint.x == -3.0
        && adapter.arc.basePoint.y == 2.0
        && adapter.arc.basePoint.z == 5.0
        && adapter.arc.radious == 6.5
        && adapter.arc.staangle == 0.25
        && adapter.arc.endangle == 2.75
        && adapter.arc.thickness == 1.25
        && adapter.ellipse.handle == kEllipseHandle
        && adapter.ellipse.basePoint.x == 7.0
        && adapter.ellipse.basePoint.y == -4.0
        && adapter.ellipse.basePoint.z == 2.0
        && adapter.ellipse.secPoint.x == 4.0
        && adapter.ellipse.secPoint.y == 1.0
        && adapter.ellipse.secPoint.z == 0.0
        && adapter.ellipse.ratio == 0.5
        && adapter.ellipse.staparam == 0.2
        && adapter.ellipse.endparam == 2.4
        && adapter.point.handle == kPointHandle
        && adapter.point.basePoint.x == -2.0
        && adapter.point.basePoint.y == 3.0
        && adapter.point.basePoint.z == 4.0
        && adapter.point.xAxisAngle == 0.75
        && adapter.line3d.handle == k3DLineHandle
        && adapter.line3d.basePoint.x == 1.0
        && adapter.line3d.basePoint.z == 3.0
        && adapter.line3d.secPoint.x == 4.0
        && adapter.line3d.secPoint.z == 6.0
        && adapter.solid.handle == kSolidHandle
        && adapter.solid.basePoint.z == 1.5
        && adapter.solid.secPoint.x == 3.0
        && adapter.solid.thirdPoint.y == 2.0
        && adapter.solid.fourPoint.y == 2.0
        && adapter.trace.handle == kTraceHandle
        && adapter.trace.basePoint.z == 2.0
        && adapter.trace.secPoint.x == 3.0
        && adapter.trace.thirdPoint.y == 2.0
        && adapter.trace.fourPoint.y == 2.0
        && adapter.text.handle == kTextHandle
        && adapter.text.basePoint.x == 12.0
        && adapter.text.basePoint.y == -3.0
        && adapter.text.basePoint.z == 1.0
        && adapter.text.text == "whole-operation TEXT"
        && adapter.text.height == 2.0
        && adapter.text.angle == 15.0
        && adapter.text.widthscale == 1.2
        && adapter.text.style == "STANDARD"
        && adapter.mtext.handle == kMTextHandle
        && adapter.mtext.basePoint.x == 4.0
        && adapter.mtext.basePoint.y == 5.0
        && adapter.mtext.basePoint.z == 6.0
        && adapter.mtext.text == "whole-operation MTEXT"
        && adapter.mtext.height == 1.5
        && adapter.mtext.widthscale == 12.0
        && adapter.mtext.style == "STANDARD"
        && adapter.mtext.m_definedHeight == 2.25
        && adapter.mtext.m_definedHeightPresent
        && adapter.mtext.m_backgroundFlags == 1
        && adapter.mtext.m_backgroundScale == 1.35
        && adapter.mtext.m_backgroundColor == 3
        && adapter.mtext.m_backgroundColorTrue == 0x123456
        && adapter.mtext.m_backgroundTrueColor == -1
        && adapter.mtext.m_backgroundColorName
            == "WHOLE_OPERATION_BACKGROUND_COLOR"
        && adapter.mtext.m_backgroundTransparency == 0x02000000
        && adapter.ray.handle == kRayHandle
        && adapter.ray.basePoint.x == -5.0
        && adapter.ray.basePoint.y == 7.0
        && adapter.ray.basePoint.z == 2.0
        && adapter.ray.secPoint.x == 1.0
        && adapter.ray.secPoint.y == 2.0
        && adapter.ray.secPoint.z == 3.0
        && adapter.xline.handle == kXlineHandle
        && adapter.xline.basePoint.x == 8.0
        && adapter.xline.basePoint.y == -6.0
        && adapter.xline.basePoint.z == 4.0
        && adapter.xline.secPoint.x == -2.0
        && adapter.xline.secPoint.y == 1.0
        && adapter.xline.secPoint.z == 0.5
        && adapter.helix.handle == kHelixHandle
        && adapter.helix.m_majorVersion == 1
        && adapter.helix.m_maintVersion == 2
        && adapter.helix.degree == 2
        && adapter.helix.flags == 8
        && adapter.helix.knotslist == std::vector<double>{0.0, 0.0, 0.0, 1.0, 1.0, 1.0}
        && adapter.helix.controllist.size() == 3u
        && adapter.helix.controllist.front()
        && adapter.helix.controllist.front()->x == 1.0
        && adapter.helix.controllist.back()
        && adapter.helix.controllist.back()->z == 4.0
        && adapter.helix.axisBasePt.x == 2.0
        && adapter.helix.axisBasePt.y == 3.0
        && adapter.helix.axisBasePt.z == 4.0
        && adapter.helix.startPt.x == 3.0
        && adapter.helix.startPt.y == 3.0
        && adapter.helix.startPt.z == 4.0
        && adapter.helix.axisVector.z == 1.0
        && adapter.helix.radius == 1.0
        && adapter.helix.turns == 2.5
        && adapter.helix.turnHeight == 3.0
        && adapter.helix.handedness
        && adapter.helix.constraintType == 1
        && adapter.material.handle == kMaterialHandle
        && adapter.material.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.material.m_name == "WHOLE_OPERATION_MATERIAL"
        && adapter.material.m_description == "material allocation retry";
}

bool callerPointCloudAndSurfaceRecordsUnchanged(const Export& adapter) {
        return adapter.pointCloudColorMap.handle == kPointCloudColorMapHandle
        && adapter.pointCloudColorMap.parentHandle
            == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.pointCloudColorMap.m_classVersion == 4
        && adapter.pointCloudColorMap.m_defaultIntensityColorScheme
            == "intensity ramp"
        && adapter.pointCloudColorMap.m_defaultElevationColorScheme
            == "elevation ramp"
        && adapter.pointCloudColorMap.m_defaultClassificationColorScheme
            == "classification ramp"
        && adapter.pointCloudColorMap.m_colorRampCount == 2u
        && adapter.pointCloudColorMap.m_colorRamps.size() == 2u
        && adapter.pointCloudColorMap.m_colorRamps[0].m_classVersion == 2
        && adapter.pointCloudColorMap.m_colorRamps[0].m_rampCount == 3u
        && adapter.pointCloudColorMap.m_colorRamps[0].m_colorSchemes
            == std::vector<UTF8STRING>{"ground", "canopy", "roof"}
        && adapter.pointCloudColorMap.m_colorRamps[1].m_classVersion == 3
        && adapter.pointCloudColorMap.m_colorRamps[1].m_rampCount == 2u
        && adapter.pointCloudColorMap.m_colorRamps[1].m_colorSchemes
            == std::vector<UTF8STRING>{"low", "high"}
        && adapter.pointCloudColorMap.m_classificationColorRampCount == 1u
        && adapter.pointCloudColorMap.m_classificationColorRamps.size() == 1u
        && adapter.pointCloudColorMap.m_classificationColorRamps[0].m_classVersion == 4
        && adapter.pointCloudColorMap.m_classificationColorRamps[0].m_colorSchemes
            == std::vector<UTF8STRING>{"road", "rail"}
        && adapter.navisworksModelDef.handle == kNavisworksModelDefHandle
        && adapter.navisworksModelDef.parentHandle
            == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.navisworksModelDef.m_flags == 3
        && adapter.navisworksModelDef.m_path
            == "models/" + std::string(160u, 'n') + ".nwd"
        && adapter.navisworksModelDef.m_status
        && adapter.navisworksModelDef.m_minExtent.x == -1.5
        && adapter.navisworksModelDef.m_minExtent.y == -2.5
        && adapter.navisworksModelDef.m_minExtent.z == -3.5
        && adapter.navisworksModelDef.m_maxExtent.x == 4.5
        && adapter.navisworksModelDef.m_maxExtent.y == 5.5
        && adapter.navisworksModelDef.m_maxExtent.z == 6.5
        && adapter.navisworksModelDef.m_hostDrawingVisibility
        && pointCloudDefinitionMatches(
            adapter.pointCloudDefinition, kPointCloudDefinitionHandle,
            DRW_PointCloudDef::Definition, 1,
            "pointcloud/" + std::string(96u, 'a') + ".rcs", true, 123456u,
            DRW_Coord(-1.0, -2.0, -3.0), DRW_Coord(4.0, 5.0, 6.0))
        && pointCloudDefinitionMatches(
            adapter.pointCloudDefinitionEx, kPointCloudDefinitionExHandle,
            DRW_PointCloudDef::DefinitionEx, 2,
            "pointcloud-ex/" + std::string(80u, 'b') + ".rcs", true, 654321u,
            DRW_Coord(-7.0, -8.0, -9.0), DRW_Coord(10.0, 11.0, 12.0))
        && pointCloudDefinitionMatches(
            adapter.pointCloudReactor, kPointCloudReactorHandle,
            DRW_PointCloudDef::Reactor, 3, "", false, 0u,
            DRW_Coord(), DRW_Coord())
        && pointCloudDefinitionMatches(
            adapter.pointCloudReactorEx, kPointCloudReactorExHandle,
            DRW_PointCloudDef::ReactorEx, 4, "", false, 0u,
            DRW_Coord(), DRW_Coord())
        && adapter.loftedSurface.handle == kLoftedSurfaceHandle
        && adapter.loftedSurface.modelerFormatVersion == 1
        && adapter.loftedSurface.uIsolines == 10
        && adapter.loftedSurface.vIsolines == 11
        && adapter.loftedSurface.planeNormalLoftingType == 1
        && adapter.loftedSurface.startDraftAngle == 0.2
        && adapter.loftedSurface.endDraftAngle == 0.3
        && adapter.loftedSurface.startDraftMagnitude == 0.4
        && adapter.loftedSurface.endDraftMagnitude == 0.5
        && adapter.loftedSurface.arcLengthParameterization
        && adapter.loftedSurface.closedSurfaces
        && adapter.loftedSurface.solid
        && adapter.loftedSurface.ruledSurface
        && adapter.loftedSurface.virtualGuide
        && adapter.loftedSurface.loftEntityTransform[3] == 0.25
        && adapter.loftedSurface.loftEntityTransform[7] == 0.5
        && adapter.loftedSurface.loftEntityTransform[11] == 0.75
        && adapter.loftedSurface.dxfReferenceData.size() == 2u
        && adapter.loftedSurface.dxfReferenceData[0].code() == 90
        && adapter.loftedSurface.dxfReferenceData[0].i_val() == 2
        && adapter.loftedSurface.dxfReferenceData[1].code() == 310
        && adapter.loftedSurface.dxfReferenceData[1].binary()
        && *adapter.loftedSurface.dxfReferenceData[1].binary()
            == std::vector<std::uint8_t>{0x12u, 0x34u}
        && adapter.sweptSurface.handle == kSweptSurfaceHandle
        && adapter.sweptSurface.modelerFormatVersion == 1
        && adapter.sweptSurface.uIsolines == 12
        && adapter.sweptSurface.vIsolines == 13
        && adapter.sweptSurface.sweepEntityId == 101u
        && adapter.sweptSurface.sweepData
            == std::vector<std::uint8_t>{0x21u, 0x22u}
        && adapter.sweptSurface.pathEntityId == 202u
        && adapter.sweptSurface.pathData
            == std::vector<std::uint8_t>{0x31u, 0x32u, 0x33u}
        && adapter.sweptSurface.referenceVector.x == 1.0
        && adapter.sweptSurface.referenceVector.y == 2.0
        && adapter.sweptSurface.referenceVector.z == 3.0
        && adapter.sweptSurface.sweepAlignmentFlags == 2
        && adapter.sweptSurface.pathFlags == 3
        && adapter.sweptSurface.draftAngle == 0.125
        && adapter.sweptSurface.draftStartDistance == 0.25
        && adapter.sweptSurface.draftEndDistance == 0.5
        && adapter.sweptSurface.twistAngle == 0.75
        && adapter.sweptSurface.scaleFactor == 1.25
        && adapter.sweptSurface.alignAngle == 0.875
        && adapter.sweptSurface.sweepEntityTransform[3] == 0.5
        && adapter.sweptSurface.pathEntityTransform[7] == 0.75
        && adapter.sweptSurface.sweepEntityTransformed[11] == 1.0
        && adapter.sweptSurface.pathEntityTransformed[15] == 1.25
        && adapter.sweptSurface.solid
        && adapter.sweptSurface.alignStart
        && adapter.sweptSurface.bank
        && adapter.sweptSurface.basePointSet
        && adapter.sweptSurface.sweepEntityTransformComputed
        && adapter.sweptSurface.pathEntityTransformComputed
        && adapter.planeSurface.handle == kPlaneSurfaceHandle
        && adapter.planeSurface.modelerFormatVersion == 1
        && adapter.planeSurface.uIsolines == 2
        && adapter.planeSurface.vIsolines == 3
        && adapter.extrudedSurface.handle == kExtrudedSurfaceHandle
        && adapter.extrudedSurface.classId == 2u
        && adapter.extrudedSurface.dxfBinaryData
            == std::vector<std::uint8_t>{0x21u, 0x43u}
        && adapter.extrudedSurface.sweepVector.z == 1.0
        && adapter.extrudedSurface.referenceVector.x == 1.0
        && adapter.extrudedSurface.sweepAlignmentFlags == 3
        && adapter.extrudedSurface.pathFlags == 7
        && adapter.extrudedSurface.draftAngle == 0.1
        && adapter.extrudedSurface.draftStartDistance == 0.25
        && adapter.extrudedSurface.draftEndDistance == 0.5
        && adapter.extrudedSurface.twistAngle == 0.75
        && adapter.extrudedSurface.scaleFactor == 1.25
        && adapter.extrudedSurface.alignAngle == 0.5
        && adapter.extrudedSurface.solid
        && adapter.extrudedSurface.alignStart
        && adapter.extrudedSurface.bank
        && adapter.extrudedSurface.basePointSet
        && adapter.extrudedSurface.sweepEntityTransformComputed
        && adapter.extrudedSurface.pathEntityTransformComputed
        && adapter.extrudedSurface.extrudedTransform[3] == 0.25
        && adapter.extrudedSurface.sweepEntityTransform[3] == 1.25
        && adapter.extrudedSurface.pathEntityTransform[7] == 1.5
        && adapter.revolvedSurface.handle == kRevolvedSurfaceHandle
        && adapter.revolvedSurface.id == 2u
        && adapter.revolvedSurface.dxfBinaryData
            == std::vector<std::uint8_t>{0x65u, 0x87u}
        && adapter.revolvedSurface.axisPoint.x == 1.0
        && adapter.revolvedSurface.axisVector.y == 1.0
        && adapter.revolvedSurface.revolveAngle == 1.5
        && adapter.revolvedSurface.startAngle == 0.25
        && adapter.revolvedSurface.draftAngle == 0.5
        && adapter.revolvedSurface.draftStartDistance == 0.75
        && adapter.revolvedSurface.draftEndDistance == 1.0
        && adapter.revolvedSurface.twistAngle == 1.25
        && adapter.revolvedSurface.solid
        && adapter.revolvedSurface.closeToAxis
        && adapter.revolvedSurface.transform[3] == 0.25
        && adapter.revolvedSurface.transform[7] == 0.5
        && adapter.revolvedSurface.transform[11] == 0.75
        && adapter.nurbsSurface.handle == kNurbsSurfaceHandle
        && adapter.nurbsSurface.short170 == 16u
        && adapter.nurbsSurface.cvHullDisplay
        && adapter.nurbsSurface.uvec1.x == 1.0
        && adapter.nurbsSurface.vvec1.y == 1.0
        && adapter.nurbsSurface.uvec2.x == 2.0
        && adapter.nurbsSurface.vvec2.y == 2.0;
}

bool callerSettingsAndRootedObjectRecordsUnchanged(const Export& adapter) {
        return adapter.scale.handle == kScaleHandle
        && adapter.scale.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.scale.name == "WHOLE_OPERATION_SCALE"
        && adapter.scale.flag == 0
        && adapter.scale.paperUnits == 2.0
        && adapter.scale.drawingUnits == 5.0
        && !adapter.scale.isUnitScale
        && adapter.background.handle == kBackgroundHandle
        && adapter.background.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.background.m_kind == DRW_Background::Solid
        && adapter.background.m_classVersion == 1
        && adapter.background.m_solidColor == 0x010203
        && adapter.plotSettings.handle == kPlotSettingsHandle
        && adapter.plotSettings.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.plotSettings.pageSetupName == "WHOLE_OPERATION_PAGE_SETUP"
        && adapter.plotSettings.printerConfig == "WHOLE_OPERATION_PRINTER"
        && adapter.plotSettings.paperSize == "ISO_A4_(210.00_x_297.00_MM)"
        && adapter.plotSettings.marginLeft == 4.0
        && adapter.plotSettings.marginBottom == 5.0
        && adapter.plotSettings.marginRight == 6.0
        && adapter.plotSettings.marginTop == 7.0
        && adapter.plotSettings.paperWidth == 210.0
        && adapter.plotSettings.paperHeight == 297.0
        && adapter.plotSettings.plotOriginX == 1.0
        && adapter.plotSettings.plotOriginY == 2.0
        && adapter.plotSettings.paperUnits == 1
        && adapter.plotSettings.plotRotation == 2
        && adapter.plotSettings.plotType == 1
        && adapter.plotSettings.windowMinX == 10.0
        && adapter.plotSettings.windowMinY == 11.0
        && adapter.plotSettings.windowMaxX == 20.0
        && adapter.plotSettings.windowMaxY == 21.0
        && adapter.plotSettings.realWorldUnits == 1.0
        && adapter.plotSettings.drawingUnits == 2.0
        && adapter.plotSettings.currentStyleSheet == "WHOLE_OPERATION_STYLE"
        && adapter.plotSettings.scaleType == 3
        && adapter.plotSettings.scaleFactor == 0.5
        && adapter.plotSettings.paperImageOriginX == 0.25
        && adapter.plotSettings.paperImageOriginY == 0.75
        && adapter.plotSettings.shadePlotMode == 1
        && adapter.plotSettings.shadePlotResLevel == 2
        && adapter.plotSettings.shadePlotCustomDPI == 150
        && adapter.wipeoutVariables.handle == kWipeoutVariablesHandle
        && adapter.wipeoutVariables.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.wipeoutVariables.m_classVersion == 0
        && adapter.wipeoutVariables.m_displayFrame == 1
        && adapter.sun.handle == kSunHandle
        && adapter.sun.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
        && adapter.sun.m_classVersion == 0
        && adapter.sun.m_isOn
        && adapter.sun.m_color == 7
        && adapter.sun.m_intensity == 0.625
        && adapter.sun.m_hasShadow
        && adapter.sun.m_julianDay == 2460000
        && adapter.sun.m_milliseconds == 43210000
        && adapter.sun.m_isDaylightSavings
        && adapter.sun.m_shadowType == 2
        && adapter.sun.m_shadowMapSize == 1024
        && adapter.sun.m_shadowSoftness == 3
        && adapter.storage.blocks.size() == 1u
        && adapter.storage.blocks.front()->handle == kInsertBlockHandle
        && adapter.storage.blocks.front()->name == kInsertBlockName
        && adapter.storage.blocks.front()->ent.size() == 2u
        && adapter.storage.blocks.front()->ent.front()->handle
            == kInsertBlockPointHandle
        && adapter.storage.blocks.front()->ent.back()->handle == kAttdefHandle
        && dynamic_cast<const DRW_Attdef*>(
            adapter.storage.blocks.front()->ent.back()) != nullptr
        && dynamic_cast<const DRW_Attdef*>(
            adapter.storage.blocks.front()->ent.back())->tag == "BLOCK_TAG"
        && dynamic_cast<const DRW_Attdef*>(
            adapter.storage.blocks.front()->ent.back())->prompt
            == "Enter block value"
        && adapter.object.name == "XRECORD"
        && adapter.object.handle == 0xD901u
        && adapter.object.parentHandle == kCustomDictionaryHandle
        && adapter.object.groups.size() == 4u
        && adapter.object.groups[0].code() == 5
        && adapter.object.groups[0].c_str() != nullptr
        && std::string(adapter.object.groups[0].c_str()) == "D901"
        && adapter.object.groups[1].code() == 330
        && adapter.object.groups[1].c_str() != nullptr
        && std::string(adapter.object.groups[1].c_str()) == "D914"
        && adapter.object.groups[3].code() == 1
        && adapter.object.groups[3].c_str() != nullptr
        && std::string(adapter.object.groups[3].c_str())
            == "whole operation payload"
        && adapter.mainDataLink.handle == kMainDataLinkHandle
        && adapter.mainDataLink.parentHandle == kCustomDictionaryHandle
        && adapter.mainDataLink.m_customDataCount == 2
        && adapter.mainDataLink.m_customData.size() == 2u
        && adapter.mainDataLink.m_customData[0].m_targetHandle
            == kTargetAlphaHandle
        && adapter.mainDataLink.m_customData[0].m_text == "sheet alpha"
        && adapter.mainDataLink.m_customData[1].m_targetHandle
            == kTargetBetaHandle
        && adapter.mainDataLink.m_customData[1].m_text == "sheet beta"
        && adapter.targetAlpha.handle == kTargetAlphaHandle
        && adapter.targetAlpha.parentHandle == kCustomDictionaryHandle
        && adapter.targetBeta.handle == kTargetBetaHandle
        && adapter.targetBeta.parentHandle == kCustomDictionaryHandle;
}

bool callerRecordsUnchanged(const Export& adapter) {
    return callerTableAndDirectRecordFieldsUnchanged(adapter)
        && callerEarlyEntityRecordsUnchanged(adapter)
        && callerExtendedObjectRecordsUnchanged(adapter)
        && callerViewAndCameraRecordsUnchanged(adapter)
        && callerPointCloudAndSurfaceRecordsUnchanged(adapter)
        && callerSettingsAndRootedObjectRecordsUnchanged(adapter);
}


bool tableStyleReadbackMatches(const DRW_TableStyle& value) {
    if (value.handle != kTableStyleHandle
        || value.parentHandle != DRW::DwgNamedObjectsDictionaryHandle
        || value.m_name != "WHOLE_OPERATION_TABLE_STYLE"
        || value.m_rowStyles.size() != 3u)
        return false;
    for (std::size_t rowIndex = 0; rowIndex < 3u; ++rowIndex) {
        const DRW_TableStyleRowStyle& row = value.m_rowStyles[rowIndex];
        if (row.m_textStyleName != "WHOLE_OPERATION_TABLE_TEXT"
            || row.m_textHeight != 1.25 + rowIndex
            || row.m_textAlignment != 5
            || row.m_textColor != static_cast<int>(rowIndex + 1u)
            || row.m_fillColor != static_cast<int>(rowIndex + 4u)
            || row.m_hasBackgroundColor != (rowIndex != 1u)
            || row.m_borders.size() != 6u)
            return false;
        for (std::size_t borderIndex = 0; borderIndex < 6u;
             ++borderIndex) {
            const DRW_TableStyleBorder& border = row.m_borders[borderIndex];
            if (border.m_edgeFlags != (1 << borderIndex)
                || border.m_lineWeight != static_cast<int>(borderIndex)
                || border.m_visible != static_cast<int>(borderIndex % 2u)
                || border.m_color != static_cast<int>(borderIndex + 1u))
                return false;
        }
    }
    return true;
}

bool cellStyleMapReadbackMatches(const DRW_CellStyleMap& value,
                                 const dx_data& storage) {
    if (value.handle != kCellStyleMapHandle
        || value.parentHandle != DRW::DwgNamedObjectsDictionaryHandle
        || value.m_cellStyles.size() != 1u)
        return false;
    const DRW_TableStyleCellStyle& style = value.m_cellStyles.front();
    const auto textStyle = std::find_if(
        storage.textStyles.begin(), storage.textStyles.end(),
        [&style](const DRW_Textstyle& candidate) {
            return candidate.handle
                    == style.m_contentFormat.m_textStyleHandle
                && candidate.name == "WHOLE_OPERATION_TABLE_TEXT";
        });
    return style.m_type == 5 && style.m_hasData && style.m_id == 101
        && style.m_styleClass == 2
        && style.m_name == "WHOLE_OPERATION_CELL_STYLE"
        && style.m_contentFormat.m_cellAlignment == 1
        && textStyle != storage.textStyles.end()
        && style.m_contentFormat.m_textHeight == 1.75
        && style.m_borders.size() == 1u
        && style.m_borders.front().m_edgeFlags == 1
        && style.m_borders.front().m_visible == 1;
}
}
