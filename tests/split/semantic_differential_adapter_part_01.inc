#line 2458 "tests/semantic_differential_adapter.cpp"
namespace {
void SemanticSink::writeEntities() {
    addCallback("writeEntities");
    if (partialDwgReadbackControl_) {
        if (dwgWriter_ == nullptr) {
            writeRecipeSucceeded_ = false;
            return;
        }

        // The test encoder injects a non-finite start-X into an otherwise
        // valid LINE body. The reader must reject that record and continue.
        NonFiniteDwgLineWire malformed;
        malformed.basePoint = DRW_Coord{
            std::numeric_limits<double>::quiet_NaN(), 12.0, 13.0};
        malformed.secPoint = DRW_Coord{21.0, 22.0, 23.0};
        bool wrote = dwgWriter_->writeLine(&malformed);
        DRW_Line followingLine;
        followingLine.basePoint = DRW_Coord{11.0, 12.0, 13.0};
        followingLine.secPoint = DRW_Coord{21.0, 22.0, 23.0};
        wrote = dwgWriter_->writeLine(&followingLine) && wrote;
        writeRecipeSucceeded_ = wrote && writeRecipeSucceeded_;
        return;
    }
    if (opaqueDwgReadbackControl_) {
        if (dwgWriter_ == nullptr) {
            writeRecipeSucceeded_ = false;
            return;
        }
        DRW_Line line;
        line.basePoint = DRW_Coord{11.0, 12.0, 13.0};
        line.secPoint = DRW_Coord{21.0, 22.0, 23.0};
        writeRecipeSucceeded_ = dwgWriter_->writeLine(&line)
            && writeRecipeSucceeded_;
        return;
    }
#ifdef LIBDXFRW_SEMANTIC_3D_CONSUMER_PROBE
    if (planeSurfaceInlinePayloadProbe_) {
        if (dxfWriter_ == nullptr) {
            writeRecipeSucceeded_ = false;
            return;
        }
        DRW_PlaneSurface plane;
        plane.layer = "probe_plane_surface_inline_payload";
        plane.modelerFormatVersion = 1;
        const std::string acis = "ACIS 7.0\nopaque-plane";
        plane.rawAcisData.assign(acis.begin(), acis.end());
        plane.dxfPayloadChunks.emplace_back(1, 0, 8);
        plane.dxfPayloadChunks.emplace_back(1, 9, acis.size() - 9);
        writeRecipeSucceeded_ = dxfWriter_->writeSurface(&plane)
            && writeRecipeSucceeded_;
        return;
    }
    if (nestedMTextAttributeProbe_) {
        if (dxfWriter_ == nullptr) {
            writeRecipeSucceeded_ = false;
            return;
        }
        DRW_Insert insert;
        insert.layer = "probe_nested_mtext_attribute";
        insert.name = "PROBE_MTEXT_ATTRIBUTE_PARENT";
        insert.basePoint = DRW_Coord{7.0, -3.0, 11.0};
        insert.extPoint = DRW_Coord{0.0, 1.0, 0.0};
        insert.xscale = 1.5;
        insert.yscale = -0.75;
        insert.zscale = 2.0;
        insert.angle = 0.375;
        auto attribute = std::make_shared<DRW_Attrib>();
        attribute->tag = "MTEXT_TAG";
        attribute->text = "single-line fallback";
        attribute->basePoint = DRW_Coord{13.0, 17.0, 19.0};
        attribute->secPoint = DRW_Coord{23.0, 29.0, 31.0};
        attribute->extPoint = DRW_Coord{0.0, 0.0, 1.0};
        attribute->height = 2.25;
        attribute->attVersion = 1;
        attribute->m_attributeType = 2;
        attribute->mtext = std::make_unique<DRW_MText>();
        attribute->mtext->text = "first line\\Psecond line";
        attribute->mtext->basePoint = DRW_Coord{37.0, 41.0, 43.0};
        attribute->mtext->height = 1.75;
        attribute->mtext->angle = 0.625;
        insert.attlist.push_back(std::move(attribute));
        insert.seqEndEntity = std::make_shared<DRW_SeqEnd>();
        writeRecipeSucceeded_ = dxfWriter_->writeInsert(&insert)
            && writeRecipeSucceeded_;
        return;
    }
    if (modelerCarrierProbe_) {
        if (dxfWriter_ == nullptr) {
            writeRecipeSucceeded_ = false;
            return;
        }
        const auto writeModelerCarrier = [&](DRW::ETYPE type,
                                              const std::string& layer,
                                              const std::string& body) {
            DRW_ModelerGeometry modeler(type);
            modeler.layer = layer;
            const std::string firstLine = "ACIS 7.0";
            modeler.m_rawBytes.assign(firstLine.begin(), firstLine.end());
            modeler.m_rawBytes.push_back('\n');
            modeler.m_rawBytes.insert(modeler.m_rawBytes.end(),
                                      body.begin(), body.end());
            modeler.m_dxfPayloadChunks.emplace_back(1, 0,
                                                     firstLine.size());
            modeler.m_dxfPayloadChunks.emplace_back(
                1, firstLine.size() + 1, body.size());
            return dxfWriter_->writeModelerGeometry(&modeler);
        };
        bool wrote = writeModelerCarrier(
            DRW::E3DSOLID, "probe_carrier_3dsolid", "solid-body");
        wrote = writeModelerCarrier(
            DRW::REGION, "probe_carrier_region", "region-body") && wrote;
        wrote = writeModelerCarrier(
            DRW::BODY, "probe_carrier_body", "body-body") && wrote;
        writeRecipeSucceeded_ = wrote && writeRecipeSucceeded_;
        return;
    }
    if (threeDConsumerProbe_) {
        if (dxfWriter_ == nullptr) {
            writeRecipeSucceeded_ = false;
            return;
        }
        bool wrote = true;
        DRW_Circle defaultCircle;
        defaultCircle.layer = "probe_circle_default";
        defaultCircle.basePoint = DRW_Coord{6.0, -3.0, 1.5};
        defaultCircle.radious = 2.5;
        defaultCircle.thickness = 0.75;
        wrote = dxfWriter_->writeCircle(&defaultCircle) && wrote;

        DRW_Circle obliqueCircle;
        obliqueCircle.layer = "probe_circle_oblique";
        obliqueCircle.basePoint = DRW_Coord{2.0, 3.0, 5.0};
        obliqueCircle.radious = 4.0;
        obliqueCircle.thickness = 0.5;
        obliqueCircle.extPoint = DRW_Coord{0.0, 1.0, 0.0};
        wrote = dxfWriter_->writeCircle(&obliqueCircle) && wrote;

        DRW_Arc negativeNormalArc;
        negativeNormalArc.layer = "probe_arc_negative_normal";
        negativeNormalArc.basePoint = DRW_Coord{2.0, 3.0, 4.0};
        negativeNormalArc.radious = 7.0;
        negativeNormalArc.thickness = 0.125;
        negativeNormalArc.extPoint = DRW_Coord{0.0, 0.0, -1.0};
        negativeNormalArc.staangle = 10.0 / ARAD;
        negativeNormalArc.endangle = 70.0 / ARAD;
        wrote = dxfWriter_->writeArc(&negativeNormalArc) && wrote;

        DRW_Ellipse defaultEllipse;
        defaultEllipse.layer = "probe_ellipse_default";
        defaultEllipse.basePoint = DRW_Coord{1.0, 2.0, 3.0};
        defaultEllipse.secPoint = DRW_Coord{5.0, 0.0, 0.0};
        defaultEllipse.ratio = 0.5;
        defaultEllipse.staparam = 0.0;
        defaultEllipse.endparam = 2.0 * M_PI;
        wrote = dxfWriter_->writeEllipse(&defaultEllipse) && wrote;

        DRW_Ellipse tiltedEllipse;
        tiltedEllipse.layer = "probe_ellipse_tilted_partial";
        tiltedEllipse.basePoint = DRW_Coord{-2.0, 4.0, 6.0};
        tiltedEllipse.secPoint = DRW_Coord{2.0, -1.0, 0.0};
        tiltedEllipse.extPoint = DRW_Coord{1.0 / 3.0, 2.0 / 3.0,
                                            2.0 / 3.0};
        tiltedEllipse.ratio = 0.4;
        tiltedEllipse.staparam = 0.25;
        tiltedEllipse.endparam = 1.75;
        wrote = dxfWriter_->writeEllipse(&tiltedEllipse) && wrote;

        DRW_3Dface face;
        face.layer = "probe_3dface_wcs";
        face.lineType = "DASHED";
        face.color = 5;
        face.color24 = 0x2468AC;
        face.visible = false;
        face.space = DRW::PaperSpace;
        face.basePoint = DRW_Coord{1.0, 2.0, 3.0};
        face.secPoint = DRW_Coord{4.0, 5.0, 6.0};
        face.thirdPoint = DRW_Coord{7.0, 8.0, 9.0};
        face.fourPoint = DRW_Coord{10.0, 11.0, 12.0};
        face.invisibleflag = DRW_3Dface::FirstEdge | DRW_3Dface::ThirdEdge;
        wrote = dxfWriter_->write3dface(&face) && wrote;

        // SOLID corner coordinates are OCS values. Keep the four corners at
        // one nonzero OCS elevation and use an oblique normal so the legacy
        // extrusion projection has a nontrivial, independently calculable
        // WCS result.
        DRW_Solid solid;
        solid.layer = "probe_solid_oblique_ocs";
        solid.basePoint = DRW_Coord{1.0, 1.0, 2.0};
        solid.secPoint = DRW_Coord{5.0, 1.0, 2.0};
        solid.thirdPoint = DRW_Coord{5.0, 4.0, 2.0};
        solid.fourPoint = DRW_Coord{1.0, 4.0, 2.0};
        solid.extPoint = DRW_Coord{0.0, 1.0, 0.0};
        solid.thickness = 0.25;
        wrote = dxfWriter_->writeSolid(&solid) && wrote;

        DRW_Trace trace;
        trace.layer = "probe_trace_oblique_ocs";
        trace.basePoint = DRW_Coord{2.0, 1.0, 3.0};
        trace.secPoint = DRW_Coord{6.0, 1.0, 3.0};
        trace.thirdPoint = DRW_Coord{6.0, 4.0, 3.0};
        trace.fourPoint = DRW_Coord{2.0, 4.0, 3.0};
        trace.extPoint = DRW_Coord{0.0, 1.0, 0.0};
        trace.thickness = 0.5;
        wrote = dxfWriter_->writeTrace(&trace) && wrote;

        DRW_Ray ray;
        ray.layer = "probe_ray_wcs";
        ray.basePoint = DRW_Coord{3.5, -2.0, 9.0};
        ray.secPoint = DRW_Coord{0.0, 0.0, 1.0};
        wrote = dxfWriter_->writeRay(&ray) && wrote;

        DRW_Xline xline;
        xline.layer = "probe_xline_wcs";
        xline.basePoint = DRW_Coord{-4.0, 6.5, -8.0};
        xline.secPoint = DRW_Coord{0.0, 1.0, 0.0};
        wrote = dxfWriter_->writeXline(&xline) && wrote;

        DRW_Point point;
        point.layer = "probe_point_wcs";
        point.basePoint = DRW_Coord{8.0, -6.0, 14.0};
        point.extPoint = DRW_Coord{0.0, 1.0, 0.0};
        point.thickness = 0.75;
        point.xAxisAngle = 0.25;
        wrote = dxfWriter_->writePoint(&point) && wrote;

        // 3DLINE is a distinct LibreCAD/libdxfrw entity profile. Its endpoints
        // and extrusion vector are stored as direct 3D coordinates, independent
        // of the legacy OCS-to-WCS option used for planar entities.
        DRW_3DLine line3d;
        line3d.layer = "probe_3dline_wcs";
        line3d.basePoint = DRW_Coord{-3.0, 5.0, 11.0};
        line3d.secPoint = DRW_Coord{7.0, -13.0, 17.0};
        line3d.extPoint = DRW_Coord{1.0, 0.0, 0.0};
        line3d.thickness = 0.625;
        wrote = dxfWriter_->write3DLine(&line3d) && wrote;

        DRW_Polyline polyline;
        polyline.flags = 8;
        polyline.vertexcount = 2;
        polyline.addVertex(DRW_Vertex{13.0, 14.0, 15.0, 0.0});
        polyline.addVertex(DRW_Vertex{16.0, 17.0, 18.0, 0.0});
        for (const auto& vertex : polyline.vertlist)
            vertex->flags = 32;
        wrote = dxfWriter_->writePolyline(&polyline) && wrote;

        DRW_Polyline polyface;
        polyface.layer = "probe_pface";
        polyface.flags = 64;
        polyface.vertexcount = 4;
        polyface.facecount = 1;
        polyface.addVertex(DRW_Vertex{1.0, 2.0, 3.0, 0.0});
        polyface.addVertex(DRW_Vertex{4.0, 5.0, 6.0, 0.0});
        polyface.addVertex(DRW_Vertex{7.0, 8.0, 9.0, 0.0});
        polyface.addVertex(DRW_Vertex{10.0, 11.0, 12.0, 0.0});
        for (std::size_t i = 0; i < 4; ++i)
            polyface.vertlist[i]->flags = 192;
        DRW_Vertex faceRecord;
        faceRecord.setDwgSubtype(DRW_Vertex::DwgSubtype::PolyfaceFace);
        faceRecord.vindex1 = 1;
        faceRecord.vindex2 = -2;
        faceRecord.vindex3 = 3;
        faceRecord.vindex4 = -4;
        polyface.addVertex(faceRecord);
        wrote = dxfWriter_->writePolyline(&polyface) && wrote;

        DRW_Mesh mesh;
        mesh.layer = "probe_mesh_geometry";
        mesh.version = 7;
        mesh.blendCrease = true;
        mesh.subdivisionLevel = 5;
        mesh.vertices = {DRW_Coord{20.0, 21.0, 22.0},
                         DRW_Coord{23.0, 24.0, 25.0},
                         DRW_Coord{26.0, 27.0, 28.0}};
        mesh.faces = {{0, 1, 2}};
        mesh.edges = {{0, 1}, {1, 2}};
        mesh.creases = {0.25, 0.75};
        mesh.propertyOverrides = {{17, {0, 2}}, {29, {1, 3}}};
        wrote = dxfWriter_->writeMesh(&mesh) && wrote;

        DRW_Insert insert;
        insert.layer = "probe_insert_grid";
        insert.name = "PROBE_BLOCK";
        insert.basePoint = DRW_Coord{30.0, 31.0, 32.0};
        insert.extPoint = DRW_Coord{0.0, 1.0, 0.0};
        insert.xscale = -2.0;
        insert.yscale = 3.0;
        insert.zscale = 4.0;
        insert.angle = 0.5;
        insert.colcount = 2;
        insert.rowcount = 3;
        insert.colspace = 7.0;
        insert.rowspace = 8.0;
        wrote = dxfWriter_->writeInsert(&insert) && wrote;

        DRW_Insert outerInsert;
        outerInsert.layer = "probe_nested_outer_insert";
        outerInsert.name = "PROBE_NESTED_PARENT";
        outerInsert.basePoint = DRW_Coord{20.0, -5.0, 3.0};
        outerInsert.extPoint = DRW_Coord{0.0, 1.0, 0.0};
        outerInsert.xscale = 2.0;
        outerInsert.yscale = -1.0;
        outerInsert.zscale = 0.75;
        outerInsert.angle = -0.4;
        auto nestedAttribute = std::make_shared<DRW_Attrib>();
        nestedAttribute->tag = "NESTED_ID";
        nestedAttribute->text = "ATTRIBUTE 3D";
        nestedAttribute->basePoint = DRW_Coord{12.0, -4.0, 9.0};
        nestedAttribute->extPoint = DRW_Coord{0.0, 0.0, 1.0};
        nestedAttribute->height = 2.5;
        nestedAttribute->angle = 0.6;
        nestedAttribute->widthscale = 0.8;
        nestedAttribute->oblique = 0.1;
        nestedAttribute->attribFlags = 0;
        nestedAttribute->m_fieldLength = 12;
        nestedAttribute->lockPosition = true;
        nestedAttribute->style = "Standard";
        outerInsert.attlist.push_back(nestedAttribute);
        auto secondNestedAttribute = std::make_shared<DRW_Attrib>();
        secondNestedAttribute->tag = "NESTED_NOTE";
        secondNestedAttribute->text = "ARRAY PARENT";
        secondNestedAttribute->basePoint = DRW_Coord{-3.0, 15.0, 22.0};
        secondNestedAttribute->extPoint = DRW_Coord{0.0, 0.0, 1.0};
        secondNestedAttribute->height = 1.25;
        secondNestedAttribute->angle = -0.2;
        secondNestedAttribute->widthscale = 1.1;
        secondNestedAttribute->attribFlags = 1;
        secondNestedAttribute->m_fieldLength = 5;
        secondNestedAttribute->style = "Standard";
        outerInsert.attlist.push_back(secondNestedAttribute);
        outerInsert.seqEndEntity = std::make_shared<DRW_SeqEnd>();
        wrote = dxfWriter_->writeInsert(&outerInsert) && wrote;

        DRW_Spline spline;
        spline.degree = 2;
        spline.ncontrol = 3;
        spline.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
        spline.normalVec = DRW_Coord{0.0, 0.0, 1.0};
        spline.controllist = {
            std::make_shared<DRW_Coord>(40.0, 41.0, 42.0),
            std::make_shared<DRW_Coord>(43.0, 44.0, 45.0),
            std::make_shared<DRW_Coord>(46.0, 47.0, 48.0)};
        wrote = dxfWriter_->writeSpline(&spline) && wrote;

        DRW_Helix helix;
        helix.layer = "probe_helix";
        helix.degree = 2;
        helix.flags = 4;
        helix.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
        helix.weightlist = {1.0, 0.75, 1.5};
        helix.controllist = {
            std::make_shared<DRW_Coord>(50.0, 51.0, 52.0),
            std::make_shared<DRW_Coord>(53.0, 54.0, 55.0),
            std::make_shared<DRW_Coord>(56.0, 57.0, 58.0)};
        helix.m_majorVersion = 1;
        helix.m_maintVersion = 2;
        helix.axisBasePt = DRW_Coord{60.0, 61.0, 62.0};
        helix.startPt = DRW_Coord{63.0, 64.0, 65.0};
        helix.axisVector = DRW_Coord{0.0, 0.0, 1.0};
        helix.radius = 2.5;
        helix.turns = 3.25;
        helix.turnHeight = 4.5;
        helix.handedness = true;
        helix.constraintType = 2;
        wrote = dxfWriter_->writeHelix(&helix) && wrote;

        DRW_NurbsSurface nurbs;
        nurbs.layer = "probe_nurbs_surface";
        nurbs.modelerFormatVersion = 2;
        nurbs.short170 = 7;
        nurbs.cvHullDisplay = true;
        nurbs.uvec1 = DRW_Coord{70.0, 71.0, 72.0};
        nurbs.vvec1 = DRW_Coord{73.0, 74.0, 75.0};
        nurbs.uvec2 = DRW_Coord{76.0, 77.0, 78.0};
        nurbs.vvec2 = DRW_Coord{79.0, 80.0, 81.0};
        wrote = dxfWriter_->writeSurface(&nurbs) && wrote;

        DRW_PlaneSurface plane;
        plane.layer = "probe_plane_surface";
        plane.modelerFormatVersion = 3;
        plane.uIsolines = 5;
        plane.vIsolines = 7;
        wrote = dxfWriter_->writeSurface(&plane) && wrote;

        DRW_ExtrudedSurface extruded;
        extruded.layer = "probe_extruded_surface";
        extruded.modelerFormatVersion = 2;
        extruded.uIsolines = 13;
        extruded.vIsolines = 17;
        extruded.classId = 23;
        extruded.sweepVector = DRW_Coord{0.5, 1.5, 2.5};
        extruded.extrudedTransform[3] = 10.0;
        extruded.sweepEntityTransform[7] = 20.0;
        extruded.pathEntityTransform[11] = 30.0;
        extruded.draftAngle = 0.125;
        extruded.draftStartDistance = 1.25;
        extruded.draftEndDistance = 2.5;
        extruded.twistAngle = 0.75;
        extruded.scaleFactor = 1.5;
        extruded.alignAngle = 0.25;
        extruded.solid = true;
        extruded.sweepAlignmentFlags = 2;
        extruded.pathFlags = 8;
        extruded.alignStart = true;
        extruded.bank = true;
        extruded.basePointSet = true;
        extruded.sweepEntityTransformComputed = true;
        extruded.pathEntityTransformComputed = false;
        extruded.referenceVector = DRW_Coord{3.5, 4.5, 5.5};
        wrote = dxfWriter_->writeSurface(&extruded) && wrote;

        DRW_RevolvedSurface revolved;
        revolved.layer = "probe_revolved_surface";
        revolved.modelerFormatVersion = 2;
        revolved.uIsolines = 19;
        revolved.vIsolines = 23;
        revolved.id = 29;
        revolved.axisPoint = DRW_Coord{31.0, 32.0, 33.0};
        revolved.axisVector = DRW_Coord{0.0, 1.0, 0.0};
        revolved.revolveAngle = 1.25;
        revolved.startAngle = 0.375;
        revolved.transform[5] = 12.0;
        revolved.draftAngle = 0.125;
        revolved.draftStartDistance = 1.5;
        revolved.draftEndDistance = 2.75;
        revolved.twistAngle = 0.625;
        revolved.solid = true;
        revolved.closeToAxis = true;
        wrote = dxfWriter_->writeSurface(&revolved) && wrote;

        DRW_SweptSurface swept;
        swept.layer = "probe_swept_surface";
        swept.modelerFormatVersion = 2;
        swept.uIsolines = 29;
        swept.vIsolines = 31;
        swept.sweepEntityId = 37;
        swept.sweepData = {0x41u, 0x42u};
        swept.pathEntityId = 43;
        swept.pathData = {0x51u, 0x52u, 0x53u};
        swept.sweepEntityTransformed[2] = 14.0;
        swept.pathEntityTransformed[4] = 15.0;
        swept.sweepEntityTransform[6] = 16.0;
        swept.pathEntityTransform[8] = 17.0;
        swept.draftAngle = 0.25;
        swept.draftStartDistance = 1.75;
        swept.draftEndDistance = 2.25;
        swept.twistAngle = 0.5;
        swept.scaleFactor = 1.25;
        swept.alignAngle = 0.875;
        swept.solid = true;
        swept.sweepAlignmentFlags = 1;
        swept.alignStart = true;
        swept.bank = true;
        swept.basePointSet = true;
        swept.sweepEntityTransformComputed = true;
        swept.pathEntityTransformComputed = true;
        swept.referenceVector = DRW_Coord{2.5, 3.5, 4.5};
        wrote = dxfWriter_->writeSurface(&swept) && wrote;

        DRW_LWPolyline ocsPolyline;
        ocsPolyline.elevation = 5.0;
        ocsPolyline.extPoint = DRW_Coord{0.0, 1.0, 0.0};
        ocsPolyline.addVertex(DRW_Vertex2D{2.0, 3.0, 0.25});
        ocsPolyline.addVertex(DRW_Vertex2D{4.0, 5.0, 0.0});
        wrote = dxfWriter_->writeLWPolyline(&ocsPolyline) && wrote;

        DRW_LoftedSurface lofted;
        lofted.modelerFormatVersion = 1;
        lofted.uIsolines = 10;
        lofted.vIsolines = 11;
        lofted.dxfReferenceData.emplace_back(90, std::int32_t{2});
        lofted.dxfReferenceData.emplace_back(310,
            std::vector<std::uint8_t>{0x12u, 0x34u, 0x56u});
        wrote = dxfWriter_->writeSurface(&lofted) && wrote;

        // HATCH boundary vertices are stored in OCS; the callback also
        // exposes the hatch elevation and extrusion needed by a consumer to
        // derive WCS coordinates. Keep a non-default normal and elevation so
        // the probe detects accidental loss or projection of either value.
        DRW_Hatch hatch;
        hatch.layer = "probe_hatch_ocs_boundary";
        hatch.name = "SOLID";
        hatch.solid = 1;
        hatch.associative = 0;
        hatch.loopsnum = 1;
        hatch.basePoint = DRW_Coord{0.0, 0.0, 4.0};
        hatch.extPoint = DRW_Coord{1.0, 0.0, 0.0};
        auto hatchLoop = std::make_shared<DRW_HatchLoop>(2);
        auto hatchBoundary = std::make_shared<DRW_LWPolyline>();
        hatchBoundary->flags = 1;
        hatchBoundary->addVertex(DRW_Vertex2D{2.0, 3.0, 0.0});
        hatchBoundary->addVertex(DRW_Vertex2D{5.0, 3.0, 0.0});
        hatchBoundary->addVertex(DRW_Vertex2D{5.0, 7.0, 0.0});
        hatchLoop->objlist.push_back(hatchBoundary);
        hatchLoop->update();
        hatch.appendLoop(hatchLoop);
        wrote = dxfWriter_->writeHatch(&hatch) && wrote;

        DRW_MPolygon mpolygon;
        mpolygon.layer = "probe_mpolygon_ocs_boundary";
        mpolygon.name = "SOLID";
        mpolygon.solid = 1;
        mpolygon.associative = 0;
        mpolygon.dxfVersion = 1;
        mpolygon.loopsnum = 1;
        mpolygon.basePoint = DRW_Coord{0.0, 0.0, 6.0};
        mpolygon.extPoint = DRW_Coord{0.0, 1.0, 0.0};
        mpolygon.fillColorAci = 5;
        mpolygon.fillColorRgb = 0x345678;
        auto mpolygonLoop = std::make_shared<DRW_HatchLoop>(2);
        auto mpolygonBoundary = std::make_shared<DRW_LWPolyline>();
        mpolygonBoundary->flags = 1;
        mpolygonBoundary->addVertex(DRW_Vertex2D{2.0, 3.0, 0.0});
        mpolygonBoundary->addVertex(DRW_Vertex2D{5.0, 3.0, 0.0});
        mpolygonBoundary->addVertex(DRW_Vertex2D{5.0, 7.0, 0.0});
        mpolygonLoop->objlist.push_back(mpolygonBoundary);
        mpolygonLoop->update();
        mpolygon.appendLoop(mpolygonLoop);
        wrote = dxfWriter_->writeMPolygon(&mpolygon) && wrote;
        writeRecipeSucceeded_ = wrote && writeRecipeSucceeded_;
        return;
    }
#endif
    DRW_Line line;
    line.layer = "0";
    line.basePoint = DRW_Coord{1.0, 2.0, 3.0};
    line.secPoint = DRW_Coord{4.0, 5.0, 6.0};
    line.extPoint = DRW_Coord{0.0, 0.0, 1.0};
    line.thickness = 0.25;
    if (dxfWriter_ != nullptr)
        writeRecipeSucceeded_ = dxfWriter_->writeLine(&line) && writeRecipeSucceeded_;
    else if (dwgWriter_ != nullptr)
        writeRecipeSucceeded_ = dwgWriter_->writeLine(&line) && writeRecipeSucceeded_;
    else
        writeRecipeSucceeded_ = false;
}

struct Options {
    std::string input;
    std::string inputPathHint;
    std::string output;
    std::string recipe;
    std::string facade;
    std::string direction = "read";
    std::string inputId;
    std::string originKind = "localFile";
    std::string repository;
    std::string inputCommit;
    std::string sourcePath;
    std::string sourceBlob;
    std::string registryDigest;
    std::string generatorDigest;
    std::string adapterName = LIBDXFRW_SEMANTIC_ADAPTER_NAME;
#ifdef LIBDXFRW_SEMANTIC_SIDE_TARGET
    std::string adapterSide = "target";
#else
    std::string adapterSide = "standalone";
#endif
    std::string package = LIBDXFRW_SEMANTIC_ADAPTER_PACKAGE;
    std::string adapterCommit = LIBDXFRW_SEMANTIC_ADAPTER_COMMIT;
    std::string sourceDigest = LIBDXFRW_SEMANTIC_ADAPTER_SOURCE_DIGEST;
    std::string configDigest = LIBDXFRW_SEMANTIC_ADAPTER_CONFIG_DIGEST;
    std::string staticLibraryDigest = LIBDXFRW_SEMANTIC_ADAPTER_STATIC_LIBRARY_DIGEST;
    std::string binaryDigest = LIBDXFRW_SEMANTIC_ADAPTER_BINARY_DIGEST;
    std::string linkedClosureDigest = LIBDXFRW_SEMANTIC_ADAPTER_LINKED_CLOSURE_DIGEST;
    bool applyExtrusion = false;
    std::string compatibilityProfile = "default";
    bool selfTest = false;
    bool printCapabilityProfile = false;
};

std::string nextArgument(int& index, int argc, char** argv, const std::string& name) {
    if (index + 1 >= argc)
        throw std::runtime_error("missing value for " + name);
    return argv[++index];
}

Options parseOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg(argv[i]);
        if (arg == "--input") options.input = nextArgument(i, argc, argv, arg);
        else if (arg == "--input-path-hint") options.inputPathHint = nextArgument(i, argc, argv, arg);
        else if (arg == "--output") options.output = nextArgument(i, argc, argv, arg);
        else if (arg == "--recipe") options.recipe = nextArgument(i, argc, argv, arg);
        else if (arg == "--facade") options.facade = nextArgument(i, argc, argv, arg);
        else if (arg == "--direction") options.direction = nextArgument(i, argc, argv, arg);
        else if (arg == "--input-id") options.inputId = nextArgument(i, argc, argv, arg);
        else if (arg == "--origin-kind") options.originKind = nextArgument(i, argc, argv, arg);
        else if (arg == "--repository") options.repository = nextArgument(i, argc, argv, arg);
        else if (arg == "--input-commit") options.inputCommit = nextArgument(i, argc, argv, arg);
        else if (arg == "--source-path") options.sourcePath = nextArgument(i, argc, argv, arg);
        else if (arg == "--source-blob") options.sourceBlob = nextArgument(i, argc, argv, arg);
        else if (arg == "--registry-digest") options.registryDigest = nextArgument(i, argc, argv, arg);
        else if (arg == "--generator-digest" || arg == "--generator-sha256") options.generatorDigest = nextArgument(i, argc, argv, arg);
        else if (arg == "--adapter-name") options.adapterName = nextArgument(i, argc, argv, arg);
        else if (arg == "--adapter-side") options.adapterSide = nextArgument(i, argc, argv, arg);
        else if (arg == "--package") options.package = nextArgument(i, argc, argv, arg);
        else if (arg == "--adapter-commit") options.adapterCommit = nextArgument(i, argc, argv, arg);
        else if (arg == "--source-digest" || arg == "--source-sha256") options.sourceDigest = nextArgument(i, argc, argv, arg);
        else if (arg == "--config-digest" || arg == "--config-sha256") options.configDigest = nextArgument(i, argc, argv, arg);
        else if (arg == "--static-library-digest" || arg == "--static-library-sha256") options.staticLibraryDigest = nextArgument(i, argc, argv, arg);
        else if (arg == "--binary-digest" || arg == "--binary-sha256") options.binaryDigest = nextArgument(i, argc, argv, arg);
        else if (arg == "--linked-closure-digest" || arg == "--linked-library-closure-sha256") options.linkedClosureDigest = nextArgument(i, argc, argv, arg);
        else if (arg == "--apply-extrusion") options.applyExtrusion = true;
        else if (arg == "--compatibility-profile") options.compatibilityProfile = nextArgument(i, argc, argv, arg);
        else if (arg == "--json") {}
        else if (arg == "--self-test") options.selfTest = true;
        else if (arg == "--capability-profile") options.printCapabilityProfile = true;
        else throw std::runtime_error("unknown argument: " + arg);
    }
    return options;
}

struct InputInfo {
    std::string digest;
    std::uint64_t size = 0;
    std::string format = "unknown";
    std::string version = "unknown";
};

struct DrawingIdentity {
    std::string format = "unknown";
    std::string version = "unknown";
};

bool validAcVersion(const std::string& value) {
    return value.size() == 6 && value.compare(0, 2, "AC") == 0 &&
        std::all_of(value.begin() + 2, value.end(), [](char ch) {
            return std::isdigit(static_cast<unsigned char>(ch)) != 0;
        });
}

std::string trimAscii(const std::string& value) {
    std::size_t begin = 0;
    while (begin < value.size() &&
           std::isspace(static_cast<unsigned char>(value[begin])) != 0)
        ++begin;
    std::size_t end = value.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(value[end - 1])) != 0)
        --end;
    return value.substr(begin, end - begin);
}

bool parseDxfGroupCode(const std::string& text, int& code) {
    const std::string normalized = trimAscii(text);
    if (normalized.empty())
        return false;
    char* end = nullptr;
    errno = 0;
    const long value = std::strtol(normalized.c_str(), &end, 10);
    if (errno != 0 || end == normalized.c_str() || *end != '\0' ||
        value < 0 || value > 1071)
        return false;
    code = static_cast<int>(value);
    return true;
}

std::string asciiDxfVersion(const std::string& prefix) {
    if (prefix.find('\0') != std::string::npos)
        return std::string();
    std::vector<std::string> lines;
    std::size_t begin = 0;
    while (begin < prefix.size()) {
        const std::size_t newline = prefix.find('\n', begin);
        std::string line = prefix.substr(begin, newline == std::string::npos
            ? std::string::npos : newline - begin);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        lines.push_back(line);
        if (newline == std::string::npos)
            break;
        begin = newline + 1;
    }
    bool expectSectionName = false;
    bool inHeader = false;
    bool expectVersion = false;
    for (std::size_t index = 0; index + 1 < lines.size(); index += 2) {
        int code = 0;
        if (!parseDxfGroupCode(lines[index], code))
            return std::string();
        const std::string value = trimAscii(lines[index + 1]);
        if (expectSectionName) {
            inHeader = code == 2 && value == "HEADER";
            expectSectionName = false;
        }
        if (expectVersion) {
            return code == 1 && validAcVersion(value) ? value : std::string();
        }
        if (inHeader && code == 9 && value == "$ACADVER") {
            expectVersion = true;
        } else if (code == 0 && value == "SECTION") {
            expectSectionName = true;
            inHeader = false;
        } else if (code == 0 && value == "ENDSEC") {
            inHeader = false;
        }
    }
    return std::string();
}

std::string binaryDxfVersion(const std::string& prefix) {
    std::string sentinel("AutoCAD Binary DXF\r\n");
    sentinel.push_back(static_cast<char>(0x1a));
    sentinel.push_back('\0');
    if (prefix.size() < sentinel.size() || prefix.compare(0, sentinel.size(), sentinel) != 0)
        return std::string();

    std::vector<std::string> markers;
    std::string modern;
    modern.push_back(static_cast<char>(9));
    modern.push_back('\0');
    modern.append("$ACADVER");
    modern.push_back('\0');
    modern.push_back(static_cast<char>(1));
    modern.push_back('\0');
    markers.push_back(modern);
    std::string legacy;
    legacy.push_back(static_cast<char>(9));
    legacy.append("$ACADVER");
    legacy.push_back('\0');
    legacy.push_back(static_cast<char>(1));
    markers.push_back(legacy);
    for (const std::string& marker : markers) {
        const std::size_t found = prefix.find(marker, sentinel.size());
        if (found == std::string::npos)
            continue;
        const std::size_t versionOffset = found + marker.size();
        if (versionOffset + 6 < prefix.size()) {
            const std::string version = prefix.substr(versionOffset, 6);
            if (validAcVersion(version) && prefix[versionOffset + 6] == '\0')
                return version;
        }
    }
    return std::string();
}

DrawingIdentity classifyDrawingPrefix(const std::string& prefix) {
    if (prefix.size() >= 6) {
        const std::string version = prefix.substr(0, 6);
        if (validAcVersion(version))
            return DrawingIdentity{"dwg", version};
    }
    const std::string binaryVersion = binaryDxfVersion(prefix);
    if (!binaryVersion.empty())
        return DrawingIdentity{"dxf-binary", binaryVersion};
    const std::string asciiVersion = asciiDxfVersion(prefix);
    if (!asciiVersion.empty())
        return DrawingIdentity{"dxf-ascii", asciiVersion};
    return DrawingIdentity{};
}

InputInfo inspectInput(const std::string& path) {
    std::ifstream input(path.c_str(), std::ios::binary);
    if (!input)
        throw std::runtime_error("unable to open input");
    Sha256 hash;
    std::array<char, 65536> buffer{};
    std::string prefix;
    InputInfo info;
    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize count = input.gcount();
        if (count <= 0)
            continue;
        if (prefix.size() < 65536) {
            const std::size_t remaining = 65536 - prefix.size();
            prefix.append(buffer.data(), std::min<std::size_t>(remaining,
                static_cast<std::size_t>(count)));
        }
        hash.update(buffer.data(), static_cast<std::size_t>(count));
        info.size += static_cast<std::uint64_t>(count);
    }
    if (input.bad())
        throw std::runtime_error("error reading input");
    info.digest = hash.finish();
    const DrawingIdentity identity = classifyDrawingPrefix(prefix);
    info.format = identity.format;
    info.version = identity.version;
    return info;
}

std::string logicalBasename(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\");
    const std::string value = slash == std::string::npos ? path : path.substr(slash + 1);
    return value.empty() ? "input" : value;
}

bool validPathHint(const std::string& path) {
    if (path.empty() || path.front() == '/' || path.find('\\') != std::string::npos)
        return false;
    std::size_t begin = 0;
    while (begin <= path.size()) {
        const std::size_t end = path.find('/', begin);
        const std::string part = path.substr(begin, end == std::string::npos
            ? std::string::npos : end - begin);
        if (part.empty() || part == "." || part == "..")
            return false;
        if (end == std::string::npos)
            break;
        begin = end + 1;
    }
    return true;
}

std::string minimalLineRecipe() {
    return "{\"end\":[4,5,6],\"entity\":\"LINE\",\"extrusion\":[0,0,1],"
           "\"id\":\"minimal-line-v1\",\"start\":[1,2,3],\"thickness\":0.25,"
           "\"version\":\"AC1024\"}\n";
}

void verifyMinimalLineRecipe(const std::string& path) {
    std::ifstream input(path.c_str(), std::ios::binary);
    if (!input)
        throw std::runtime_error("unable to open local recipe: " + path);
    std::ostringstream bytes;
    bytes << input.rdbuf();
    if (input.bad())
        throw std::runtime_error("error reading local recipe: " + path);
    if (bytes.str() != minimalLineRecipe())
        throw std::runtime_error("local recipe does not match minimal-line-v1");
}

InputInfo recipeInputInfo(const std::string& facade) {
    const std::string recipe = minimalLineRecipe();
    InputInfo info;
    info.digest = sha256(recipe);
    info.size = recipe.size();
    info.format = facade == "dwgRW" ? "generated-dwg-recipe" : "generated-dxf-recipe";
    info.version = "AC1024";
    return info;
}

std::string failureStage(int error) {
    switch (error) {
    case static_cast<int>(DRW::BAD_NONE): return "none";
    case static_cast<int>(DRW::BAD_UNKNOWN): return "unknown";
    case static_cast<int>(DRW::BAD_OPEN): return "open";
    case static_cast<int>(DRW::BAD_VERSION): return "version";
    case static_cast<int>(DRW::BAD_READ_METADATA): return "metadata";
    case static_cast<int>(DRW::BAD_READ_FILE_HEADER): return "fileHeader";
    case static_cast<int>(DRW::BAD_READ_HEADER): return "header";
    case static_cast<int>(DRW::BAD_READ_HANDLES): return "handles";
    case static_cast<int>(DRW::BAD_READ_CLASSES): return "classes";
    case static_cast<int>(DRW::BAD_READ_TABLES): return "tables";
    case static_cast<int>(DRW::BAD_READ_BLOCKS): return "blocks";
    case static_cast<int>(DRW::BAD_READ_ENTITIES): return "entities";
    case static_cast<int>(DRW::BAD_READ_OBJECTS): return "objects";
    case static_cast<int>(DRW::BAD_READ_SECTION): return "section";
    case static_cast<int>(DRW::BAD_CODE_PARSED): return "parseCode";
    default: return "unknown";
    }
}

template <typename T, typename Writer>
void writeArray(std::ostream& out, const std::vector<T>& values, Writer writer) {
    out << '[';
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i != 0) out << ',';
        writer(out, values[i]);
    }
    out << ']';
}

void writeFields(std::ostream& out, const std::vector<Field>& fields) {
    writeArray(out, fields, [](std::ostream& stream, const Field& field) {
        stream << "{\"name\":" << jsonString(field.name)
               << ",\"type\":" << jsonString(field.type)
               << ",\"value\":" << field.value << '}';
    });
}

template <typename Prefix>
void writeBytePrefixFields(std::ostream& out, const Prefix& prefix) {
    if (prefix.length > prefix.bytes.size())
        throw std::runtime_error("DWG observation prefix exceeds its storage");
    out << "\"bytesHex\":\"" << std::hex << std::nouppercase
        << std::setfill('0');
    for (std::size_t i = 0; i < prefix.length; ++i)
        out << std::setw(2) << static_cast<unsigned>(prefix.bytes[i]);
    out << std::dec << "\",\"prefixLength\":" << prefix.length
        << ",\"sourceLength\":" << prefix.sourceBytes
        << ",\"truncated\":"
        << (prefix.truncated() ? "true" : "false");
}

template <typename Prefix>
void writeBytePrefix(std::ostream& out, const Prefix& prefix) {
    out << '{';
    writeBytePrefixFields(out, prefix);
    out << '}';
}

template <typename Summary>
void writeNamedSummary(std::ostream& out, const Summary& summary) {
    if (summary.retained > summary.rows.size())
        throw std::runtime_error("DWG named observation count exceeds its bound");
    out << "{\"rows\":[";
    for (std::size_t i = 0; i < summary.retained; ++i) {
        if (i != 0) out << ',';
        out << '{';
        writeBytePrefixFields(out, summary.rows[i].name);
        out << ",\"instances\":" << summary.rows[i].instances << '}';
    }
    out << "],\"retainedRowCount\":" << summary.retained
        << ",\"sourceNameCount\":" << summary.sourceNames
        << ",\"totalInstanceCount\":" << summary.instances
        << ",\"omittedNameCount\":" << summary.omittedNames
        << ",\"omittedInstanceCount\":" << summary.omittedInstances
        << ",\"truncatedRetainedNameCount\":"
        << summary.truncatedRetainedNames
        << ",\"omittedNameBytes\":" << summary.omittedNameBytes
        << ",\"aggregateSaturated\":"
        << (summary.aggregateSaturated ? "true" : "false") << '}';
}

template <typename Integrity>
void writeIntegrity(std::ostream& out, const Integrity& integrity) {
    if (integrity.retained > integrity.rows.size())
        throw std::runtime_error("DWG integrity observation count exceeds its bound");
    out << "{\"rows\":[";
    for (std::size_t i = 0; i < integrity.retained; ++i) {
        if (i != 0) out << ',';
        const auto& row = integrity.rows[i];
        out << "{\"versionCode\":" << static_cast<unsigned>(row.version)
            << ",\"severityCode\":" << static_cast<unsigned>(row.severity)
            << ",\"offsetSpaceCode\":" << static_cast<unsigned>(row.offsetSpace)
            << ",\"phaseCode\":" << static_cast<unsigned>(row.phase)
            << ",\"kindCode\":" << static_cast<unsigned>(row.kind)
            << ",\"logicalSectionId\":" << row.logicalSectionId
            << ",\"sectionDescriptorId\":" << row.sectionDescriptorId
            << ",\"sectionName\":";
        writeBytePrefix(out, row.sectionName);
        out << ",\"pageId\":" << row.pageId
            << ",\"fileOffset\":" << row.fileOffset
            << ",\"logicalHandle\":" << row.logicalHandle
            << ",\"expected\":" << row.expected
            << ",\"observed\":" << row.observed
            << ",\"hasPageId\":" << (row.hasPageId ? "true" : "false")
            << ",\"hasFileOffset\":" << (row.hasFileOffset ? "true" : "false")
            << ",\"hasLogicalHandle\":"
            << (row.hasLogicalHandle ? "true" : "false")
            << ",\"hasExpected\":" << (row.hasExpected ? "true" : "false")
            << ",\"hasObserved\":" << (row.hasObserved ? "true" : "false")
            << '}';
    }
    out << "],\"retainedRowCount\":" << integrity.retained
        << ",\"sourceRecordedCount\":" << integrity.sourceRecorded
        << ",\"extractionOmittedCount\":" << integrity.extractionOmitted
        << ",\"reportedUpstreamDroppedLowerBound\":"
        << integrity.reportedUpstreamDropped
        << ",\"truncatedRetainedNameCount\":"
        << integrity.truncatedRetainedNames
        << ",\"omittedNameBytes\":" << integrity.omittedNameBytes
        << ",\"aggregateSaturated\":"
        << (integrity.aggregateSaturated ? "true" : "false") << '}';
}

template <typename Frames>
void writeFrameObservations(std::ostream& out, const Frames& frames) {
    const int status = static_cast<int>(frames.status);
    const char* statusName = nullptr;
    switch (status) {
    case 1: statusName = "inProgress"; break;
    case 2: statusName = "finalizedComplete"; break;
    case 3: statusName = "finalizedPartial"; break;
    default: statusName = "notAvailable"; break;
    }
    out << "{\"status\":" << jsonString(statusName);
    if (status <= 0 || status > 3) {
        out << ",\"reason\":\"coverageNotPublished\",\"sourceFrameCount\":null"
            << ",\"dispositions\":{\"pending\":null,\"deferred\":null"
            << ",\"staged\":null,\"published\":null,\"quarantined\":null"
            << ",\"failed\":null,\"unresolved\":null}"
            << ",\"unrecognizedDispositionCount\":null}";
        return;
    }
    out << ",\"reason\":null,\"sourceFrameCount\":" << frames.sourceFrames
        << ",\"dispositions\":{\"pending\":" << frames.dispositions[0]
        << ",\"deferred\":" << frames.dispositions[1]
        << ",\"staged\":" << frames.dispositions[2]
        << ",\"published\":" << frames.dispositions[3]
        << ",\"quarantined\":" << frames.dispositions[4]
        << ",\"failed\":" << frames.dispositions[5]
        << ",\"unresolved\":" << frames.dispositions[6] << '}'
        << ",\"unrecognizedDispositionCount\":"
        << frames.unrecognizedDispositions << '}';
}

template <typename Observations>
std::string serializeAvailableObservations(const Observations& observations,
                                           const std::string& phase,
                                           const std::string& sourceVersion) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "{\"phase\":" << jsonString(phase)
        << ",\"availability\":\"available\",\"reason\":null"
        << ",\"sourceVersion\":"
        << jsonString(sourceVersion.empty() ? "unknown" : sourceVersion)
        << ",\"scalarCounters\":{\"entityParseFailures\":"
        << observations.entityParseFailures
        << ",\"objectParseFailures\":" << observations.objectParseFailures
        << ",\"classesCrcMismatch\":" << observations.classesCrcMismatch
        << ",\"reader21CrcMismatch\":" << observations.reader21CrcMismatch
        << ",\"reader18HeaderCrcMismatch\":"
        << observations.reader18HeaderCrcMismatch
        << ",\"dataStorageLinkFailures\":"
        << observations.dataStorageLinkFailures
        << ",\"dataStorageOrphanRecords\":"
        << observations.dataStorageOrphanRecords
        << ",\"decodedProxyPrimitives\":"
        << observations.decodedProxyPrimitives << '}'
        << ",\"namedSummaries\":{\"skippedCustomClasses\":";
    writeNamedSummary(out, observations.skippedCustomClasses);
    out << ",\"skippedUnsupportedObjects\":";
    writeNamedSummary(out, observations.skippedUnsupportedObjects);
    out << "},\"integrity\":";
    writeIntegrity(out, observations.integrity);
    out << ",\"frames\":";
    writeFrameObservations(out, observations.frames);
    out << '}';
    return out.str();
}

std::string unavailableObservationEnvelope(const std::string& phase,
                                          const std::string& availability,
                                          const std::string& reason,
                                          const std::string& sourceVersion = "") {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "{\"phase\":" << jsonString(phase)
        << ",\"availability\":" << jsonString(availability)
        << ",\"reason\":" << jsonString(reason)
        << ",\"sourceVersion\":" << jsonNullable(sourceVersion)
        << ",\"scalarCounters\":null,\"namedSummaries\":null"
        << ",\"integrity\":null,\"frames\":null}";
    return out.str();
}

template <typename Reader>
std::string serializeDwgObservationEnvelope(const Reader& reader,
                                           const std::string& phase,
                                           const std::string& sourceVersion) {
    if constexpr (HasDwgReadObservations<Reader>::value) {
        const auto observations = reader.getReadObservations();
        return serializeAvailableObservations(observations, phase, sourceVersion);
    }
    return unavailableObservationEnvelope(
        phase, "unavailable", "readerApiNotPresent", sourceVersion);
}

std::string graphEdgeDisposition(const SemanticSink& sink,
                                const EdgeRow& edge) {
    if (edge.kind != "historyReference" && edge.kind != "owner")
        return edge.disposition;
    for (const NodeRow& node : sink.nodes) {
        const bool validTargetKind = edge.kind == "owner"
            ? (node.kind == "handle" || node.kind == "block")
            : node.kind == "handle";
        if (node.id != edge.to || !validTargetKind || node.handle.empty())
            continue;
        for (const RecordRow& record : sink.records) {
            if (record.sourceHandle == node.handle)
                return "resolved";
        }
        return "unresolved";
    }
    return "unresolved";
}
}
