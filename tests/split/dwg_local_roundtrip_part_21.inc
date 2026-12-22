namespace {
void LocalDwgInterface::writeBasicAndImageEntityProfiles() {
        DRW_Line line;
        line.basePoint = DRW_Coord(1.0, 2.0, 3.0);
        line.secPoint = DRW_Coord(4.0, 5.0, 6.0);
        wroteLine_ = writer_->writeLine(&line) && line.handle != 0;
        modelSpaceLineHandle_ = line.handle;

        DRW_Image image;
        image.basePoint = DRW_Coord(50.0, 60.0, 0.0);
        image.secPoint = DRW_Coord(114.0, 60.0, 0.0);
        image.vVector = DRW_Coord(0.0, 1.0, 0.0);
        image.sizeu = 64.0;
        image.sizev = 48.0;
        image.clip = 1;
        image.brightness = 60;
        image.contrast = 70;
        image.fade = 10;
        image.m_classVersion = 2;
        const std::string imageFileName = "LOCAL_IMAGE.png";
        DRW_ImageDef imageDefinition;
        imageDefinition.handle = 0xD700u;
        imageDefinition.imgVersion = 2;
        imageDefinition.u = 64.0;
        imageDefinition.v = 48.0;
        imageDefinition.up = 1.0;
        imageDefinition.vp = 1.0;
        imageDefinition.loaded = 1;
        imageDefinition.resolution = 0;
        DRW_ImageDefinitionReactor imageReactor;
        imageReactor.handle = 0xD701u;
        imageReactor.m_classVersion = 2;
        if (writer_->getVersion() < DRW::AC1018) {
            wroteImage_ = false;
            rejectedMalformedImage_ = true;
        } else {
            wroteImage_ = writer_->writeImage(
                    &image, &imageFileName, &imageDefinition, &imageReactor)
                && image.handle != 0
                && image.ref != 0
                && image.m_imageDefReactorHandle != 0;
            DRW_Image invalidImage = image;
            invalidImage.handle = 0xD710u;
            invalidImage.sizeu = std::numeric_limits<double>::quiet_NaN();
            rejectedMalformedImage_ =
                !writer_->writeImage(&invalidImage, &imageFileName);
        }

        DRW_Point point;
        point.basePoint = DRW_Coord(7.0, 8.0, 9.0);
        wrotePoint_ = writer_->writePoint(&point) && point.handle != 0;

        DRW_Circle circle;
        circle.basePoint = DRW_Coord(10.0, 11.0, 12.0);
        circle.radious = 2.5;
        wroteCircle_ = writer_->writeCircle(&circle) && circle.handle != 0;

        DRW_Arc arc;
        arc.basePoint = DRW_Coord(13.0, 14.0, 15.0);
        arc.radious = 3.5;
        arc.staangle = 0.25;
        arc.endangle = 1.25;
        wroteArc_ = writer_->writeArc(&arc) && arc.handle != 0;

        DRW_LWPolyline polyline;
        polyline.vertexnum = 2;
        polyline.addVertex(DRW_Vertex2D(16.0, 17.0, 0.0));
        polyline.addVertex(DRW_Vertex2D(18.0, 19.0, 0.0));
        wrotePolyline_ = writer_->writeLWPolyline(&polyline)
            && polyline.handle != 0;

        DRW_Text text;
        text.basePoint = DRW_Coord(20.0, 21.0, 22.0);
        text.height = 1.5;
        text.text = "TEXT";
        wroteText_ = writer_->writeText(&text) && text.handle != 0;

        DRW_MText mtext;
        mtext.basePoint = DRW_Coord(23.0, 24.0, 25.0);
        mtext.height = 1.5;
        mtext.text = "MTEXT";
        mtext.m_definedHeight = 12.5;
        wroteMText_ = writer_->writeMText(&mtext) && mtext.handle != 0;

        DRW_Ellipse ellipse;
        ellipse.basePoint = DRW_Coord(26.0, 27.0, 28.0);
        ellipse.secPoint = DRW_Coord(2.0, 0.0, 0.0);
        ellipse.ratio = 0.5;
        wroteEllipse_ = writer_->writeEllipse(&ellipse) && ellipse.handle != 0;

        DRW_Trace trace;
        trace.basePoint = DRW_Coord(29.0, 30.0, 0.0);
        trace.secPoint = DRW_Coord(31.0, 30.0, 0.0);
        trace.thirdPoint = DRW_Coord(31.0, 32.0, 0.0);
        trace.fourPoint = DRW_Coord(29.0, 32.0, 0.0);
        wroteTrace_ = writer_->writeTrace(&trace) && trace.handle != 0;

        DRW_Solid solid;
        solid.basePoint = DRW_Coord(33.0, 34.0, 0.0);
        solid.secPoint = DRW_Coord(35.0, 34.0, 0.0);
        solid.thirdPoint = DRW_Coord(35.0, 36.0, 0.0);
        solid.fourPoint = DRW_Coord(33.0, 36.0, 0.0);
        wroteSolid_ = writer_->writeSolid(&solid) && solid.handle != 0;

        DRW_3Dface face;
        face.basePoint = DRW_Coord(37.0, 38.0, 0.0);
        face.secPoint = DRW_Coord(39.0, 38.0, 0.0);
        face.thirdPoint = DRW_Coord(39.0, 40.0, 0.0);
        face.fourPoint = DRW_Coord(37.0, 40.0, 0.0);
        wrote3dFace_ = writer_->write3dface(&face) && face.handle != 0;

        DRW_Ray ray;
        ray.basePoint = DRW_Coord(41.0, 42.0, 0.0);
        ray.secPoint = DRW_Coord(43.0, 44.0, 0.0);
        wroteRay_ = writer_->writeRay(&ray) && ray.handle != 0;

        DRW_Xline xline;
        xline.basePoint = DRW_Coord(45.0, 46.0, 0.0);
        xline.secPoint = DRW_Coord(47.0, 48.0, 0.0);
        wroteXline_ = writer_->writeXline(&xline) && xline.handle != 0;

        DRW_3DLine line3d;
        line3d.basePoint = DRW_Coord(49.0, 50.0, 51.0);
        line3d.secPoint = DRW_Coord(52.0, 53.0, 54.0);
        wrote3dLine_ = writer_->write3DLine(&line3d) && line3d.handle != 0;

        DRW_Polyline oldPolyline;
        oldPolyline.vertexcount = 2;
        oldPolyline.addVertex(DRW_Vertex(55.0, 56.0, 0.0, 0.0));
        oldPolyline.addVertex(DRW_Vertex(57.0, 58.0, 0.0, 0.0));
        wroteOldPolyline_ = writer_->writePolyline(&oldPolyline)
            && oldPolyline.handle != 0;
        if (wroteOldPolyline_)
            recordWrittenPolyline(oldPolyline);

        // WCS mesh POLYLINE bodies have no extrusion field. The DWG reader
        // must publish DXF's default direction rather than a zero vector.
        DRW_Polyline wcsMeshPolyline;
        wcsMeshPolyline.flags = 16;
        wcsMeshPolyline.vertexcount = 2;
        wcsMeshPolyline.facecount = 2;
        const std::array<DRW_Coord, 4> meshPoints {{
            {65.0, 66.0, 67.0}, {68.0, 69.0, 70.0},
            {71.0, 72.0, 73.0}, {74.0, 75.0, 76.0}}};
        for (const DRW_Coord& point : meshPoints) {
            DRW_Vertex vertex;
            vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Mesh);
            vertex.basePoint = point;
            wcsMeshPolyline.addVertex(vertex);
        }
        wroteWcsMeshPolyline_ = writer_->writePolyline(&wcsMeshPolyline)
            && wcsMeshPolyline.handle != 0;
        if (wroteWcsMeshPolyline_)
            recordWrittenPolyline(wcsMeshPolyline);

        DRW_Spline spline;
        spline.m_scenario = 1;
        spline.degree = 2;
        spline.ncontrol = 3;
        spline.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
        spline.normalVec = DRW_Coord(0.0, 0.0, 1.0);
        spline.controllist.push_back(
            std::make_shared<DRW_Coord>(59.0, 60.0, 0.0));
        spline.controllist.push_back(
            std::make_shared<DRW_Coord>(61.0, 62.0, 0.0));
        spline.controllist.push_back(
            std::make_shared<DRW_Coord>(63.0, 64.0, 0.0));
        wroteSpline_ = writer_->writeSpline(&spline) && spline.handle != 0;

        DRW_Helix helix;
        helix.handle = 0xEE00u;
        helix.m_scenario = 1;
        helix.degree = 2;
        helix.ncontrol = 3;
        helix.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
        helix.normalVec = DRW_Coord(0.0, 0.0, 1.0);
        helix.controllist.push_back(
            std::make_shared<DRW_Coord>(73.0, 74.0, 0.0));
        helix.controllist.push_back(
            std::make_shared<DRW_Coord>(75.0, 76.0, 0.0));
        helix.controllist.push_back(
            std::make_shared<DRW_Coord>(77.0, 78.0, 0.0));
        helix.m_majorVersion = 1;
        helix.m_maintVersion = 2;
        helix.axisBasePt = DRW_Coord(70.0, 71.0, 0.0);
        helix.startPt = DRW_Coord(72.0, 73.0, 0.0);
        helix.axisVector = DRW_Coord(0.0, 0.0, 1.0);
        helix.radius = 4.5;
        helix.turns = 3.25;
        helix.turnHeight = 2.75;
        helix.handedness = true;
        helix.constraintType = 2;
        wroteHelix_ = registeredHelix_ && writer_->writeHelix(&helix)
            && helix.handle == 0xEE00u;
        DRW_Helix invalidHelix = helix;
        invalidHelix.handle = 0xEE01u;
        invalidHelix.radius = std::numeric_limits<double>::quiet_NaN();
        rejectedMalformedHelix_ = !writer_->writeHelix(&invalidHelix)
            && invalidHelix.handle == 0xEE01u;

    }

void LocalDwgInterface::writeSpecialEntityProfiles() {
        if (expectedVersion_ < DRW::AC1018) {
            wroteCamera_ = false;
            rejectedMalformedCamera_ = true;
        } else {
            DRW_Camera camera;
            camera.handle = 0xEF00u;
            camera.m_viewHandle = 0;
            wroteCamera_ = registeredCamera_ && writer_->writeCamera(&camera)
                && camera.handle == 0xEF00u;
            DRW_Camera invalidCamera = camera;
            invalidCamera.handle = 0xEF01u;
            invalidCamera.reactorHandles.resize(1000001u);
            rejectedMalformedCamera_ = !writer_->writeCamera(&invalidCamera)
                && invalidCamera.handle == 0xEF01u;
        }

        if (expectedVersion_ < DRW::AC1027) {
            wroteGeoPositionMarker_ = false;
            rejectedMalformedGeoPositionMarker_ = true;
        } else {
            DRW_GeoPositionMarker marker;
            marker.handle = 0xF300u;
            marker.m_classVersion = 1;
            marker.m_position = DRW_Coord(81.0, 82.0, 83.0);
            marker.m_radius = 3.5;
            marker.m_notes = "LOCAL_GEO_MARKER";
            marker.m_landingGap = 0.75;
            marker.m_mtextVisible = true;
            marker.m_textAlignment = 2;
            marker.m_enableFrameText = false;
            wroteGeoPositionMarker_ = writer_->writeGeoPositionMarker(&marker)
                && marker.handle == 0xF300u;
            DRW_GeoPositionMarker invalidMarker = marker;
            invalidMarker.handle = 0xF301u;
            invalidMarker.m_radius = std::numeric_limits<double>::quiet_NaN();
            rejectedMalformedGeoPositionMarker_ =
                !writer_->writeGeoPositionMarker(&invalidMarker)
                && invalidMarker.handle == 0xF301u;
        }

        if (expectedVersion_ < DRW::AC1018) {
            wroteShape_ = false;
            rejectedMalformedShape_ = true;
        } else {
            DRW_Shape shape;
            shape.handle = 0xF400u;
            shape.m_insertionPoint = DRW_Coord(91.0, 92.0, 93.0);
            shape.m_scale = 2.5;
            shape.m_rotation = 0.25;
            shape.m_widthFactor = 0.8;
            shape.m_oblique = 0.1;
            shape.m_thickness = 0.2;
            shape.m_shapeIndex = 7;
            shape.m_extrusion = DRW_Coord(0.0, 0.0, 1.0);
            shape.m_shapeFileHandle = shapeStyle_.handle;
            shape.m_styleName = "LOCAL_SHAPE_FILE";
            wroteShape_ = writer_->writeShape(&shape)
                && shape.handle == 0xF400u;
            DRW_Shape invalidShape = shape;
            invalidShape.handle = 0xF401u;
            invalidShape.m_shapeFileHandle = 0;
            rejectedMalformedShape_ = !writer_->writeShape(&invalidShape)
                && invalidShape.handle == 0xF401u;
        }

        if (expectedVersion_ < DRW::AC1018) {
            wroteMLine_ = false;
            rejectedMalformedMLine_ = true;
        } else {
            DRW_MLine mline;
            mline.handle = 0xF500u;
            mline.scale = 1.5;
            mline.justification = 1;
            mline.basePoint = DRW_Coord(101.0, 102.0, 103.0);
            mline.extPoint = DRW_Coord(0.0, 0.0, 1.0);
            mline.openClosed = 1;
            mline.numLines = 1;
            mline.numVerts = 2;
            mline.styleHandle = 0xA800u;
            mline.styleName = "LOCAL_MLINESTYLE";
            DRW_MLineVertex first;
            first.position = DRW_Coord(104.0, 105.0, 106.0);
            first.vertexDir = DRW_Coord(1.0, 0.0, 0.0);
            first.miterDir = DRW_Coord(0.0, 1.0, 0.0);
            first.segParms = {{0.5}};
            first.areaFillParms = {{0.25}};
            mline.vertlist.push_back(first);
            DRW_MLineVertex second = first;
            second.position = DRW_Coord(107.0, 108.0, 109.0);
            mline.vertlist.push_back(second);
            wroteMLine_ = writer_->writeMLine(&mline)
                && mline.handle == 0xF500u;
            DRW_MLine invalidMLine = mline;
            invalidMLine.handle = 0xF501u;
            invalidMLine.scale = std::numeric_limits<double>::quiet_NaN();
            const bool rejectedNonFinite = !writer_->writeMLine(&invalidMLine)
                && invalidMLine.handle == 0xF501u;
            DRW_MLine countMismatchMLine = mline;
            countMismatchMLine.handle = 0xF502u;
            countMismatchMLine.numVerts = 1;
            const bool rejectedCountMismatch =
                !writer_->writeMLine(&countMismatchMLine)
                && countMismatchMLine.handle == 0xF502u;
            rejectedMalformedMLine_ = rejectedNonFinite && rejectedCountMismatch;
        }

        if (expectedVersion_ < DRW::AC1021) {
            wroteLight_ = false;
            rejectedMalformedLight_ = true;
        } else {
            DRW_Light light;
            light.handle = 0xF600u;
            light.m_classVersion = 1;
            light.m_name = "LOCAL_LIGHT";
            light.m_type = 1;
            light.m_status = true;
            light.m_color = 3;
            light.m_plotGlyph = false;
            light.m_intensity = 2.5;
            light.m_position = DRW_Coord(111.0, 112.0, 113.0);
            light.m_target = DRW_Coord(114.0, 115.0, 116.0);
            light.m_attenuationType = 1;
            light.m_useAttenuationLimits = true;
            light.m_attenuationStartLimit = 0.5;
            light.m_attenuationEndLimit = 12.5;
            light.m_hotspotAngle = 0.25;
            light.m_falloffAngle = 0.75;
            light.m_castShadows = true;
            light.m_shadowType = 1;
            light.m_shadowMapSize = 1024;
            light.m_shadowMapSoftness = 3;
            light.m_hasPhotometricData = true;
            light.m_hasWebFile = true;
            light.m_webFile = "LOCAL_LIGHT.IES";
            light.m_physicalIntensityMethod = 2;
            light.m_physicalIntensity = 4.5;
            light.m_illuminanceDistance = 6.5;
            light.m_lampColorType = 1;
            light.m_lampColorTemperature = 3500.0;
            light.m_lampColorPreset = 2;
            light.m_webRotation = DRW_Coord(0.0, 1.0, 0.0);
            light.m_extendedLightShape = 3;
            light.m_extendedLightLength = 1.25;
            light.m_extendedLightWidth = 2.25;
            light.m_extendedLightRadius = 3.25;
            wroteLight_ = registeredLight_ && writer_->writeLight(&light)
                && light.handle == 0xF600u;
            DRW_Light invalidLight = light;
            invalidLight.handle = 0xF601u;
            invalidLight.m_intensity =
                std::numeric_limits<double>::quiet_NaN();
            rejectedMalformedLight_ = !writer_->writeLight(&invalidLight)
                && invalidLight.handle == 0xF601u;
        }

        if (expectedVersion_ < DRW::AC1018) {
            wroteMesh_ = false;
            rejectedMalformedMesh_ = true;
        } else {
            DRW_Mesh mesh;
            mesh.handle = 0xF700u;
            mesh.version = 2;
            mesh.blendCrease = true;
            mesh.subdivisionLevel = 1;
            mesh.vertices = {
                DRW_Coord(121.0, 122.0, 123.0),
                DRW_Coord(124.0, 122.0, 123.0),
                DRW_Coord(124.0, 125.0, 123.0),
                DRW_Coord(121.0, 125.0, 123.0),
            };
            mesh.faces = {{0, 1, 2, 3}};
            mesh.edges = {{0, 1}};
            mesh.creases = {0.5};
            mesh.unknown = 0;
            wroteMesh_ = registeredMesh_ && writer_->writeMesh(&mesh)
                && mesh.handle == 0xF700u;
            DRW_Mesh invalidMesh = mesh;
            invalidMesh.handle = 0xF701u;
            invalidMesh.vertices[0].x =
                std::numeric_limits<double>::quiet_NaN();
            rejectedMalformedMesh_ = !writer_->writeMesh(&invalidMesh)
                && invalidMesh.handle == 0xF701u;
        }

        if (expectedVersion_ < DRW::AC1018) {
            wroteWipeout_ = false;
            rejectedMalformedWipeout_ = true;
        } else {
        DRW_Wipeout wipeout;
        wipeout.handle = 0xF800u;
        wipeout.m_classVersion = 0;
        wipeout.basePoint = DRW_Coord(131.0, 132.0, 133.0);
        wipeout.secPoint = DRW_Coord(0.0, 0.0, 1.0);
        wipeout.vVector = DRW_Coord(0.0, 1.0, 0.0);
        wipeout.sizeu = 64.0;
        wipeout.sizev = 48.0;
        wipeout.clip = 1;
        wipeout.brightness = 60;
        wipeout.contrast = 70;
        wipeout.fade = 10;
        wipeout.m_clipBoundaryType = 2;
        wipeout.clipPath = {
            DRW_Coord(0.0, 0.0, 0.0), DRW_Coord(64.0, 0.0, 0.0),
            DRW_Coord(64.0, 48.0, 0.0), DRW_Coord(0.0, 48.0, 0.0),
        };
        wipeout.clipMode = expectedVersion_ > DRW::AC1021;
        wroteWipeout_ = writer_->writeWipeout(&wipeout)
            && wipeout.handle == 0xF800u;
        DRW_Wipeout invalidWipeout = wipeout;
        invalidWipeout.handle = 0xF801u;
        invalidWipeout.m_clipBoundaryType = 1;
        rejectedMalformedWipeout_ = !writer_->writeWipeout(&invalidWipeout)
            && invalidWipeout.handle == 0xF801u;
        }

        if (expectedVersion_ < DRW::AC1018) {
            wroteNavisworksModel_ = false;
            rejectedMalformedNavisworksModel_ = true;
        } else {
        DRW_NavisworksModel navisworks;
        navisworks.handle = 0xF900u;
        navisworks.flags = 7;
        navisworks.definitionHandle = 0xD900u;
        navisworks.transform = {
            1.0, 0.0, 0.0, 10.0,
            0.0, 1.0, 0.0, 20.0,
            0.0, 0.0, 1.0, 30.0,
            0.0, 0.0, 0.0, 1.0,
        };
        navisworks.unitFactor = 2.5;
        wroteNavisworksModel_ = writer_->writeNavisworksModel(&navisworks)
            && navisworks.handle == 0xF900u;
        DRW_NavisworksModel invalidNavisworks = navisworks;
        invalidNavisworks.handle = 0xF901u;
        invalidNavisworks.unitFactor =
            std::numeric_limits<double>::quiet_NaN();
        rejectedMalformedNavisworksModel_ =
            !writer_->writeNavisworksModel(&invalidNavisworks)
            && invalidNavisworks.handle == 0xF901u;
        }

    }

void LocalDwgInterface::writeUnderlayAndSurfaceEntityProfiles() {
        if (expectedVersion_ < DRW::AC1018) {
            wroteUnderlay_ = false;
            rejectedMalformedUnderlay_ = true;
        } else {
            DRW_Underlay underlay;
            underlay.handle = 0xFA00u;
            underlay.kind = DRW_Underlay::PDF;
            underlay.position = DRW_Coord(141.0, 142.0, 143.0);
            underlay.scale = DRW_Coord(2.0, 3.0, 1.0);
            underlay.rotation = 0.25;
            underlay.extPoint = DRW_Coord(0.0, 0.0, 1.0);
            underlay.flags = 2;
            underlay.contrast = 80;
            underlay.fade = 5;
            underlay.definitionHandle = 0xD300u;
            underlay.clipBoundary = {
                DRW_Coord(0.0, 0.0, 0.0), DRW_Coord(64.0, 0.0, 0.0),
                DRW_Coord(64.0, 48.0, 0.0), DRW_Coord(0.0, 48.0, 0.0),
            };
            wroteUnderlay_ = writer_->writeUnderlay(&underlay)
                && underlay.handle == 0xFA00u;
            DRW_Underlay invalidUnderlay = underlay;
            invalidUnderlay.handle = 0xFA01u;
            invalidUnderlay.scale.x =
                std::numeric_limits<double>::quiet_NaN();
            rejectedMalformedUnderlay_ = !writer_->writeUnderlay(&invalidUnderlay)
                && invalidUnderlay.handle == 0xFA01u;

            DRW_Underlay dgnUnderlay = underlay;
            dgnUnderlay.handle = 0xFA02u;
            dgnUnderlay.kind = DRW_Underlay::DGN;
            dgnUnderlay.definitionHandle = 0xD400u;
            wroteDgnUnderlayEntity_ = writer_->writeUnderlay(&dgnUnderlay)
                && dgnUnderlay.handle == 0xFA02u;

            DRW_Underlay dwfUnderlay = underlay;
            dwfUnderlay.handle = 0xFA04u;
            dwfUnderlay.kind = DRW_Underlay::DWF;
            dwfUnderlay.definitionHandle = 0xD500u;
            wroteDwfUnderlayEntity_ = writer_->writeUnderlay(&dwfUnderlay)
                && dwfUnderlay.handle == 0xFA04u;

            DRW_Underlay invalidDgnUnderlay = dgnUnderlay;
            invalidDgnUnderlay.handle = 0xFA03u;
            invalidDgnUnderlay.scale.x =
                std::numeric_limits<double>::quiet_NaN();
            const bool rejectedInvalidClip =
                !writer_->writeUnderlay(&invalidDgnUnderlay)
                && invalidDgnUnderlay.handle == 0xFA03u;
            rejectedMalformedUnderlay_ =
                rejectedMalformedUnderlay_ && rejectedInvalidClip;
        }

        // SURFACE DWG bodies are available from AC1021 onward.  Keep this
        // probe metadata-only (the writer emits an empty modeler body) so the
        // test does not depend on external ACIS/SAB fixtures while still
        // exercising every target variant's class registration, framing, and
        // callback route.
        if (expectedVersion_ < DRW::AC1021) {
            wroteSurfaceSet_ = false;
            rejectedMalformedSurface_ = true;
        } else {
            const auto registerSurfaceForWrite =
                [this](DRW_Surface& surface) {
                    return writer_->registerSurfaceEntityClass(&surface);
                };
            DRW_PlaneSurface plane;
            plane.handle = 0xFB00u;
            plane.uIsolines = 2;
            plane.vIsolines = 3;
            plane.modelerFormatVersion = 1;
            wrotePlaneSurface_ = registerSurfaceForWrite(plane)
                && writer_->writeSurface(&plane)
                && plane.handle == 0xFB00u;

            DRW_ExtrudedSurface extruded;
            extruded.handle = 0xFB01u;
            extruded.uIsolines = 4;
            extruded.vIsolines = 5;
            extruded.sweepVector = DRW_Coord(0.0, 0.0, 1.0);
            extruded.draftAngle = 0.1;
            extruded.scaleFactor = 1.25;
            wroteExtrudedSurface_ = registerSurfaceForWrite(extruded)
                && writer_->writeSurface(&extruded)
                && extruded.handle == 0xFB01u;

            DRW_RevolvedSurface revolved;
            revolved.handle = 0xFB02u;
            revolved.uIsolines = 6;
            revolved.vIsolines = 7;
            revolved.classId = 2;
            revolved.id = 3;
            revolved.axisPoint = DRW_Coord(1.0, 2.0, 3.0);
            revolved.axisVector = DRW_Coord(0.0, 0.0, 1.0);
            revolved.revolveAngle = 1.5;
            revolved.startAngle = 0.25;
            wroteRevolvedSurface_ = registerSurfaceForWrite(revolved)
                && writer_->writeSurface(&revolved)
                && revolved.handle == 0xFB02u;

            DRW_SweptSurface swept;
            swept.handle = 0xFB03u;
            swept.uIsolines = 8;
            swept.vIsolines = 9;
            swept.classVersion = 2;
            swept.sweepEntityId = 4;
            swept.pathEntityId = 5;
            swept.referenceVector = DRW_Coord(1.0, 0.0, 0.0);
            swept.scaleFactor = 1.1;
            wroteSweptSurface_ = registerSurfaceForWrite(swept)
                && writer_->writeSurface(&swept)
                && swept.handle == 0xFB03u;

            DRW_LoftedSurface lofted;
            lofted.handle = 0xFB04u;
            lofted.uIsolines = 10;
            lofted.vIsolines = 11;
            lofted.modelerFormatVersion = 1;
            lofted.planeNormalLoftingType = 1;
            lofted.startDraftAngle = 0.2;
            lofted.endDraftAngle = 0.3;
            wroteLoftedSurface_ = registerSurfaceForWrite(lofted)
                && writer_->writeSurface(&lofted)
                && lofted.handle == 0xFB04u;

            DRW_NurbsSurface nurbs;
            nurbs.handle = 0xFB05u;
            nurbs.uIsolines = 12;
            nurbs.vIsolines = 13;
            if (expectedVersion_ >= DRW::AC1027) {
                nurbs.short170 = 14;
                nurbs.cvHullDisplay = true;
                nurbs.uvec1 = DRW_Coord(1.0, 0.0, 0.0);
                nurbs.vvec1 = DRW_Coord(0.0, 1.0, 0.0);
                nurbs.uvec2 = DRW_Coord(2.0, 0.0, 0.0);
                nurbs.vvec2 = DRW_Coord(0.0, 2.0, 0.0);
            }
            wroteNurbsSurface_ = registerSurfaceForWrite(nurbs)
                && writer_->writeSurface(&nurbs)
                && nurbs.handle == 0xFB05u;

            DRW_PlaneSurface invalidSurface;
            invalidSurface.handle = 0xFB06u;
            invalidSurface.uIsolines = -1;
            const bool rejectedInvalidSurface =
                registerSurfaceForWrite(invalidSurface)
                && !writer_->writeSurface(&invalidSurface)
                && invalidSurface.handle == 0xFB06u;
            DRW_RevolvedSurface mismatchedSurface;
            mismatchedSurface.handle = 0xFB07u;
            mismatchedSurface.eType = DRW::PLANESURFACE;
            const bool rejectedMismatchedSurface =
                registerSurfaceForWrite(mismatchedSurface)
                && !writer_->writeSurface(&mismatchedSurface)
                && mismatchedSurface.handle == 0xFB07u;
            mismatchedSurface.eType = DRW::REVOLVEDSURFACE;
            const bool retriedMismatchedSurface =
                registerSurfaceForWrite(mismatchedSurface)
                && writer_->writeSurface(&mismatchedSurface)
                && mismatchedSurface.handle == 0xFB07u;
            DRW_Surface baseSurface;
            baseSurface.handle = 0xFB08u;
            baseSurface.eType = DRW::REVOLVEDSURFACE;
            const bool rejectedBaseSurface =
                writer_->registerSurfaceEntityClass(&baseSurface)
                && !writer_->writeSurface(&baseSurface)
                && baseSurface.handle == 0xFB08u;
            baseSurface.eType = DRW::PLANESURFACE;
            const bool retriedBaseSurfaceAsPlane =
                writer_->registerSurfaceEntityClass(&baseSurface)
                && writer_->writeSurface(&baseSurface)
                && baseSurface.handle == 0xFB08u;
            wroteSurfaceSet_ = wrotePlaneSurface_ && wroteExtrudedSurface_
                && wroteRevolvedSurface_ && wroteSweptSurface_
                && wroteLoftedSurface_ && wroteNurbsSurface_
                && retriedMismatchedSurface && retriedBaseSurfaceAsPlane;
            rejectedMalformedSurface_ = rejectedInvalidSurface
                && rejectedMismatchedSurface && rejectedBaseSurface;
        }

    }

void LocalDwgInterface::writeHatchAndRemainingEntityProfiles() {
        DRW_Hatch hatch;
        hatch.name = "SOLID";
        hatch.solid = 1;
        hatch.associative = 0;
        auto hatchLoop = std::make_shared<DRW_HatchLoop>(2);
        auto hatchBoundary = std::make_shared<DRW_LWPolyline>();
        hatchBoundary->flags = 1;
        hatchBoundary->addVertex(DRW_Vertex2D(65.0, 66.0, 0.0));
        hatchBoundary->addVertex(DRW_Vertex2D(67.0, 66.0, 0.0));
        hatchBoundary->addVertex(DRW_Vertex2D(67.0, 68.0, 0.0));
        hatchBoundary->addVertex(DRW_Vertex2D(65.0, 68.0, 0.0));
        hatchLoop->objlist.push_back(hatchBoundary);
        hatchLoop->update();
        hatch.appendLoop(hatchLoop);
        wroteHatch_ = writer_->writeHatch(&hatch) && hatch.handle != 0;

        DRW_Leader leader;
        leader.style = "STANDARD";
        leader.leadertype = 0;
        leader.flag = 3;
        leader.hookline = 1;
        leader.arrow = 1;
        leader.textheight = 2.75;
        leader.textwidth = 4.25;
        leader.vertnum = 2;
        leader.vertexlist.push_back(
            std::make_shared<DRW_Coord>(69.0, 70.0, 0.0));
        leader.vertexlist.push_back(
            std::make_shared<DRW_Coord>(71.0, 72.0, 0.0));
        wroteLeader_ = writer_->writeLeader(&leader) && leader.handle != 0;

        DRW_Tolerance tolerance;
        tolerance.text = "LOCAL_TOLERANCE";
        tolerance.dimStyleName = "STANDARD";
        tolerance.insertionPoint = DRW_Coord(73.0, 74.0, 0.0);
        tolerance.xAxisDirectionVector = DRW_Coord(1.0, 0.0, 0.0);
        tolerance.extPoint = DRW_Coord(0.0, 0.0, 1.0);
        wroteTolerance_ = writer_->writeTolerance(&tolerance)
            && tolerance.handle != 0;
        DRW_Tolerance invalidTolerance = tolerance;
        invalidTolerance.handle = 0xD920u;
        invalidTolerance.reactorHandles.resize(1000001u);
        rejectedMalformedTolerance_ =
            !writer_->writeTolerance(&invalidTolerance)
            && invalidTolerance.handle == 0xD920u;

        DRW_RText rtext;
        rtext.handle = 0xED00u;
        rtext.text = "LOCAL_RTEXT";
        rtext.basePoint = DRW_Coord(90.0, 91.0, 0.0);
        rtext.extPoint = DRW_Coord(0.0, 0.0, 1.0);
        rtext.angle = 15.0;
        rtext.height = 2.0;
        rtext.m_rTextFlags = 1;
        wroteRText_ = registeredRText_ && writer_->writeRText(&rtext)
            && rtext.handle == 0xED00u;
        DRW_RText invalidRText = rtext;
        invalidRText.handle = 0xED02u;
        invalidRText.reactorHandles.resize(1000001u);
        rejectedMalformedRText_ =
            !writer_->writeRText(&invalidRText)
            && invalidRText.handle == 0xED02u;

        DRW_ArcAlignedText arcAlignedText;
        arcAlignedText.handle = 0xED01u;
        arcAlignedText.text = "LOCAL_ARC_TEXT";
        arcAlignedText.style = "STANDARD";
        arcAlignedText.m_center = DRW_Coord(100.0, 100.0, 0.0);
        arcAlignedText.m_radius = 10.0;
        arcAlignedText.m_startAngle = 0.25;
        arcAlignedText.m_endAngle = 1.25;
        arcAlignedText.m_textSize = "2";
        arcAlignedText.m_xScale = "1";
        arcAlignedText.m_charSpacing = "1";
        arcAlignedText.m_offsetFromArc = "0";
        arcAlignedText.m_rightOffset = "0";
        arcAlignedText.m_leftOffset = "0";
        arcAlignedText.m_fontName = "TXT";
        arcAlignedText.m_bigFontName = "";
        arcAlignedText.m_rawColor = 256;
        arcAlignedText.m_characterSet = 0;
        arcAlignedText.m_pitchAndFamily = 0;
        arcAlignedText.m_isShx = 0;
        arcAlignedText.m_isBold = 0;
        arcAlignedText.m_isItalic = 0;
        arcAlignedText.m_isUnderlined = 0;
        arcAlignedText.m_alignment = 0;
        arcAlignedText.m_isReverse = 0;
        arcAlignedText.m_wizardFlag = 0;
        arcAlignedText.m_textPosition = 0;
        arcAlignedText.m_textDirection = 0;
        wroteArcAlignedText_ = registeredArcAlignedText_
            && writer_->writeArcAlignedText(&arcAlignedText)
            && arcAlignedText.handle == 0xED01u;
        DRW_ArcAlignedText invalidArcAlignedText = arcAlignedText;
        invalidArcAlignedText.handle = 0xED03u;
        invalidArcAlignedText.reactorHandles.resize(1000001u);
        rejectedMalformedArcAlignedText_ =
            !writer_->writeArcAlignedText(&invalidArcAlignedText)
            && invalidArcAlignedText.handle == 0xED03u;

        DRW_Insert insert;
        insert.name = "LOCAL_BLOCK";
        insert.basePoint = DRW_Coord(84.0, 85.0, 0.0);
        auto attribute = std::make_shared<DRW_Attrib>();
        attribute->tag = "LOCAL_TAG";
        attribute->text = "LOCAL_VALUE";
        attribute->basePoint = DRW_Coord(84.0, 85.0, 0.0);
        attribute->height = 1.0;
        insert.attlist.push_back(attribute);
        auto hiddenZeroHeight = std::make_shared<DRW_Attrib>();
        hiddenZeroHeight->tag = "LOCAL_HIDDEN_ZERO_HEIGHT";
        hiddenZeroHeight->text = "LOCAL_ZERO_VALUE";
        hiddenZeroHeight->basePoint = DRW_Coord(86.0, 87.0, 0.0);
        hiddenZeroHeight->height = 0.0;
        hiddenZeroHeight->attribFlags = 1;
        insert.attlist.push_back(hiddenZeroHeight);
        std::shared_ptr<DRW_Attrib> outerAnnotativeAttribute;
        if (expectedVersion_ >= DRW::AC1032) {
            outerAnnotativeAttribute = std::make_shared<DRW_Attrib>();
            outerAnnotativeAttribute->tag = "LOCAL_ANNOTATIVE_ATTRIB";
            outerAnnotativeAttribute->text = "LOCAL_ATTRIB_VALUE";
            outerAnnotativeAttribute->basePoint = DRW_Coord(88.0, 89.0, 1.0);
            outerAnnotativeAttribute->height = 1.75;
            outerAnnotativeAttribute->attVersion = 1;
            outerAnnotativeAttribute->m_attributeType = 2;
            outerAnnotativeAttribute->attribFlags = 4;
            outerAnnotativeAttribute->m_fieldLength = 293;
            outerAnnotativeAttribute->lockPosition = true;
            outerAnnotativeAttribute->mtext = std::make_unique<DRW_MText>();
            outerAnnotativeAttribute->mtext->text = "LOCAL_ATTRIB_MTEXT";
            outerAnnotativeAttribute->mtext->basePoint =
                DRW_Coord(88.0, 89.0, 1.0);
            outerAnnotativeAttribute->m_r2018OuterAnnotativeData =
                {0x11u, 0x22u, 0x44u};
            outerAnnotativeAttribute->m_r2018OuterAnnotativeAppHandle =
                0xF00DCAFEu;
            outerAnnotativeAttribute->m_r2018OuterAnnotativeAppIdName =
                "LOCAL_ANNOTATIVE_APP";
            insert.attlist.push_back(outerAnnotativeAttribute);
        }
        wroteInsert_ = writer_->writeInsert(&insert) && insert.handle != 0;
        const std::size_t expectedAttributeCount =
            expectedVersion_ >= DRW::AC1032 ? 3u : 2u;
        wroteAttrib_ = wroteInsert_
            && insert.attlist.size() == expectedAttributeCount
            && insert.attlist.front()->handle != 0
            && insert.attlist.back()->handle != 0
            && insert.seqendH.ref != DRW::NoHandle;
        if (outerAnnotativeAttribute != nullptr) {
            outerAnnotativeAttribSourceHandlePreserved_ =
                outerAnnotativeAttribute->m_r2018OuterAnnotativeAppHandle
                    == 0xF00DCAFEu;
        }

        DRW_PointCloud pointCloud;
        pointCloud.handle = 0xD925u;
        pointCloud.classVersion = 2;
        pointCloud.origin = DRW_Coord{1.0, 2.0, 3.0};
        pointCloud.savedFilename = "LOCAL_POINTCLOUD.rcs";
        pointCloud.sourceFileCount = 0;
        pointCloud.extentsMin = DRW_Coord{-1.0, -2.0, -3.0};
        pointCloud.extentsMax = DRW_Coord{10.0, 20.0, 30.0};
        pointCloud.pointCount = 1234;
        pointCloud.ucsName = "LOCAL_POINTCLOUD_UCS";
        pointCloud.ucsOrigin = DRW_Coord{4.0, 5.0, 6.0};
        // The AC1021/AC1024 body does not carry these references; the
        // encoder correctly rejects nonzero values instead of dropping them.
        if (expectedVersion_ > DRW::AC1024) {
            pointCloud.definitionHandle = 0xD600u;
            pointCloud.reactorHandle = 0xD602u;
        }
        pointCloud.showIntensity = false;
        pointCloud.showClipping = false;
        if (writer_->getVersion() <= DRW::AC1018) {
            wrotePointCloud_ = false;
            rejectedMalformedPointCloudEntity_ = true;
        } else {
            wrotePointCloud_ = writer_->writePointCloud(&pointCloud)
                && pointCloud.handle != 0;
            DRW_PointCloud invalidPointCloudEntity = pointCloud;
            invalidPointCloudEntity.origin.x =
                std::numeric_limits<double>::quiet_NaN();
            rejectedMalformedPointCloudEntity_ =
                !writer_->writePointCloud(&invalidPointCloudEntity);
        }

        DRW_PointCloudEx pointCloudEx;
        pointCloudEx.handle = 0xD926u;
        pointCloudEx.classVersion = 3;
        pointCloudEx.extentsMin = DRW_Coord{-10.0, -20.0, -30.0};
        pointCloudEx.extentsMax = DRW_Coord{100.0, 200.0, 300.0};
        pointCloudEx.ucsOrigin = DRW_Coord{0.0, 0.0, 0.0};
        pointCloudEx.name = "LOCAL_POINTCLOUD_EX";
        pointCloudEx.definitionHandle = 0xD601u;
        pointCloudEx.reactorHandle = 0xD603u;
        pointCloudEx.stylizationType = 1;
        pointCloudEx.intensityColorScheme = "LOCAL_INTENSITY";
        pointCloudEx.currentColorScheme = "LOCAL_CURRENT";
        pointCloudEx.classificationColorScheme = "LOCAL_CLASSIFICATION";
        pointCloudEx.elevationMin = -5.0;
        pointCloudEx.elevationMax = 50.0;
        pointCloudEx.intensityMin = 1.0;
        pointCloudEx.intensityMax = 255.0;
        pointCloudEx.intensityOutOfRangeBehavior = 2;
        pointCloudEx.elevationOutOfRangeBehavior = 3;
        if (writer_->getVersion() <= DRW::AC1024) {
            wrotePointCloudEx_ = false;
            rejectedMalformedPointCloudEx_ = true;
        } else {
            wrotePointCloudEx_ = writer_->writePointCloudEx(&pointCloudEx)
                && pointCloudEx.handle != 0;
            DRW_PointCloudEx invalidPointCloudEx = pointCloudEx;
            invalidPointCloudEx.extentsMax.z =
                std::numeric_limits<double>::quiet_NaN();
            rejectedMalformedPointCloudEx_ =
                !writer_->writePointCloudEx(&invalidPointCloudEx);
        }

        // Emit the high-cardinality case last so its automatic vertex handles
        // cannot consume the test's fixed identities for later entity cases.
        DRW_Polyline stagingGrowthPolyline;
        stagingGrowthPolyline.vertexcount =
            static_cast<std::int32_t>(kStagingGrowthProbeVertexCount);
        stagingGrowthPolyline.vertlist.reserve(kStagingGrowthProbeVertexCount);
        for (std::size_t index = 0u;
             index < kStagingGrowthProbeVertexCount; ++index) {
            stagingGrowthPolyline.addVertex(DRW_Vertex(
                1000.0 + static_cast<double>(index),
                2000.0 + static_cast<double>(index * 2u), 0.0, 0.0));
        }
        wroteStagingGrowthPolyline_ =
            writer_->writePolyline(&stagingGrowthPolyline)
            && stagingGrowthPolyline.handle != 0u;
        if (wroteStagingGrowthPolyline_)
            recordWrittenPolyline(stagingGrowthPolyline);
    }

void LocalDwgInterface::writeEntities()  {
        if (writer_ == nullptr)
            return;
        writeBasicAndImageEntityProfiles();
        writeSpecialEntityProfiles();
        writeUnderlayAndSurfaceEntityProfiles();
        writeHatchAndRemainingEntityProfiles();
    }

void LocalDwgInterface::addLine(const DRW_Line& data)  {
        readLineSeen_ = true;
        if (data.basePoint.x == 92.0 && data.basePoint.y == 93.0
            && data.basePoint.z == 4.0
            && data.secPoint.x == 94.0 && data.secPoint.y == 95.0
            && data.secPoint.z == 6.0)
            readLineAfterOuterAnnotativeAttdefSeen_ = true;
        // The user block is read before model space, so retain the canonical
        // model-space line used by the existing geometry assertion.
        if (data.basePoint.x == 1.0 && data.basePoint.y == 2.0
            && data.basePoint.z == 3.0) {
            readLine_ = data;
            modelSpaceLineHandle_ = data.handle;
        }
    }

void LocalDwgInterface::addPoint(const DRW_Point&)  { readPointSeen_ = true; }

void LocalDwgInterface::addCircle(const DRW_Circle&)  { readCircleSeen_ = true; }

void LocalDwgInterface::addArc(const DRW_Arc&)  { readArcSeen_ = true; }

void LocalDwgInterface::addLWPolyline(const DRW_LWPolyline&)  {
        readPolylineSeen_ = true;
    }

void LocalDwgInterface::addText(const DRW_Text& data)  {
        readTextSeen_ = true;
        if (data.text == "LOCAL_RTEXT") {
            const auto* rtext = dynamic_cast<const DRW_RText*>(&data);
            readRTextSeen_ = rtext != nullptr
                && rtext->m_rTextFlags == 1
                && data.basePoint.x == 90.0
                && data.basePoint.y == 91.0
                && data.basePoint.z == 0.0
                && std::abs(data.angle - 15.0) <= 1e-12
                && data.height == 2.0;
        }
        if (data.text == "LOCAL_ARC_TEXT") {
            const auto* arcAligned =
                dynamic_cast<const DRW_ArcAlignedText*>(&data);
            readArcAlignedTextSeen_ = arcAligned != nullptr
                && arcAligned->m_center.x == 100.0
                && arcAligned->m_center.y == 100.0
                && arcAligned->m_radius == 10.0
                && arcAligned->m_textSize == "2"
                && data.height == 2.0;
        }
    }

void LocalDwgInterface::addMText(const DRW_MText& data)  {
        readMTextSeen_ = data.height == 1.5
            && data.basePoint.z == 25.0
            && data.m_definedHeight
                   == (expectedVersion_ >= DRW::AC1021 ? 12.5 : 0.0);
    }

void LocalDwgInterface::addEllipse(const DRW_Ellipse&)  { readEllipseSeen_ = true; }

void LocalDwgInterface::addTrace(const DRW_Trace&)  { readTraceSeen_ = true; }

void LocalDwgInterface::addSolid(const DRW_Solid&)  { readSolidSeen_ = true; }

void LocalDwgInterface::add3dFace(const DRW_3Dface&)  { read3dFaceSeen_ = true; }

void LocalDwgInterface::addRay(const DRW_Ray&)  { readRaySeen_ = true; }

void LocalDwgInterface::addXline(const DRW_Xline&)  { readXlineSeen_ = true; }

void LocalDwgInterface::add3DLine(const DRW_3DLine&)  { read3dLineSeen_ = true; }

void LocalDwgInterface::addPointCloud(const DRW_PointCloud* data)  {
        if (data != nullptr)
            readPointCloudSeen_ = data->classVersion == 2
                && data->handle == 0xD925u
                && data->origin.x == 1.0
                && data->origin.z == 3.0
                && data->savedFilename == "LOCAL_POINTCLOUD.rcs"
                && data->sourceFileCount == 0
                && data->pointCount == 1234
                && data->extentsMin.x == -1.0
                && data->extentsMax.z == 30.0
                && data->ucsName == "LOCAL_POINTCLOUD_UCS"
                && data->ucsOrigin.x == 4.0
                && (expectedVersion_ <= DRW::AC1024
                    ? (data->definitionHandle == 0
                       && data->reactorHandle == 0)
                    : (data->definitionHandle == 0xD600u
                       && data->reactorHandle == 0xD602u))
                && !data->showIntensity && !data->showClipping;
    }

void LocalDwgInterface::addPointCloudEx(const DRW_PointCloudEx* data)  {
        if (data != nullptr)
            readPointCloudExSeen_ = data->classVersion == 3
                && data->handle == 0xD926u
                && data->name == "LOCAL_POINTCLOUD_EX"
                && data->extentsMin.x == -10.0
                && data->extentsMax.z == 300.0
                && data->ucsOrigin.x == 0.0
                && data->definitionHandle == 0xD601u
                && data->reactorHandle == 0xD603u
                && data->stylizationType == 1
                && data->intensityColorScheme == "LOCAL_INTENSITY"
                && data->currentColorScheme == "LOCAL_CURRENT"
                && data->classificationColorScheme == "LOCAL_CLASSIFICATION"
                && data->elevationMin == -5.0
                && data->elevationMax == 50.0
                && data->intensityMin == 1.0
                && data->intensityMax == 255.0
                && data->intensityOutOfRangeBehavior == 2
                && data->elevationOutOfRangeBehavior == 3;
    }

void LocalDwgInterface::addImage(const DRW_Image* data)  {
        if (data != nullptr && data->sizeu == 64.0 && data->sizev == 48.0)
            readImageSeen_ = data->ref != 0
                && data->m_imageDefReactorHandle != 0
                && data->sizeu == 64.0 && data->sizev == 48.0
                && data->brightness == 60 && data->contrast == 70
                && data->fade == 10;
        if (readImageSeen_ && data != nullptr) {
            readImageHandle_ = data->handle;
            readImageDefinitionHandle_ = data->ref;
            readImageReactorHandle_ = data->m_imageDefReactorHandle;
        }
    }

void LocalDwgInterface::linkImage(const DRW_ImageDef* data)  {
        if (data != nullptr && data->name == "LOCAL_IMAGE.png")
            readImageDefSeen_ = data->u == 64.0 && data->v == 48.0
                && data->up == 1.0 && data->vp == 1.0
                && data->loaded == 1 && data->resolution == 0
                && data->handle == readImageDefinitionHandle_
                && data->reactorHandles == std::vector<std::uint32_t>{readImageReactorHandle_};
    }

void LocalDwgInterface::addImageDefinitionReactor(const DRW_ImageDefinitionReactor& data)  {
        if (data.parentHandle == readImageHandle_ && readImageHandle_ != 0)
            readImageReactorSeen_ = data.m_classVersion == 2
                && data.handle == readImageReactorHandle_;
    }

void LocalDwgInterface::addPolyline(const DRW_Polyline& data)  {
        readOldPolylineSeen_ = true;
        readPolylineHandleChains_.push_back(polylineHandleChain(data));
        if (data.flags == 16 && data.vertlist.size() == 4u) {
            readWcsMeshPolylineSeen_ = !data.haveExtrusion
                && data.extPoint.x == 0.0 && data.extPoint.y == 0.0
                && data.extPoint.z == 1.0
                && data.vertlist[0]->dwgSubtype()
                    == DRW_Vertex::DwgSubtype::Mesh
                && data.vertlist[0]->basePoint.x == 65.0
                && data.vertlist[3]->basePoint.z == 76.0;
        }
        if (data.vertlist.size() == kStagingGrowthProbeVertexCount &&
            data.vertlist.front() != nullptr && data.vertlist.back() != nullptr) {
            const DRW_Vertex& first = *data.vertlist.front();
            const DRW_Vertex& last = *data.vertlist.back();
            readStagingGrowthPolylineSeen_ = data.handle != 0u
                && data.dwgSeqEndHandle() != 0u
                && first.basePoint.x == 1000.0
                && first.basePoint.y == 2000.0
                && last.basePoint.x
                    == 1000.0 + static_cast<double>(
                        kStagingGrowthProbeVertexCount - 1u)
                && last.basePoint.y
                    == 2000.0 + static_cast<double>(
                        (kStagingGrowthProbeVertexCount - 1u) * 2u);
        }
    }

void LocalDwgInterface::addDwgFramePublication(const DRW_DwgFramePublication& data)  {
        dx_iface::addDwgFramePublication(data);
        readDwgFramePublications_.push_back(data);
    }

void LocalDwgInterface::addDwgFrameCoverageReport(const DRW_DwgFrameCoverageReport& data)  {
        dx_iface::addDwgFrameCoverageReport(data);
        readDwgFrameCoverageReport_ = data;
        readDwgFrameCoverageReportSeen_ = true;
    }

void LocalDwgInterface::addSpline(const DRW_Spline* data)  {
        readSplineSeen_ = data != nullptr;
        if (readSplineSeen_ && expectedVersion_ > DRW::AC1024)
            readSplineR2013Fields_ = data->m_splineFlags1 == 0
                && data->m_knotParam == 15;
    }

void LocalDwgInterface::addHelix(const DRW_Helix* data)  {
        if (data == nullptr || data->handle != 0xEE00u)
            return;
        readHelixSeen_ = data->m_majorVersion == 1
            && data->m_maintVersion == 2
            && data->axisBasePt.x == 70.0
            && data->startPt.y == 73.0
            && data->axisVector.z == 1.0
            && data->radius == 4.5
            && data->turns == 3.25
            && data->turnHeight == 2.75
            && data->handedness
            && data->constraintType == 2
            && data->controllist.size() == 3;
    }

void LocalDwgInterface::addCamera(const DRW_Camera& data)  {
        if (data.handle == 0xEF00u && data.m_viewHandle == 0)
            readCameraSeen_ = true;
    }

void LocalDwgInterface::addGeoPositionMarker(const DRW_GeoPositionMarker& data)  {
        if (data.handle == 0xF300u)
            readGeoPositionMarkerSeen_ =
                expectedVersion_ >= DRW::AC1027
                && data.m_classVersion == 1
                && data.m_position.x == 81.0
                && data.m_position.y == 82.0
                && data.m_position.z == 83.0
                && data.m_radius == 3.5
                && data.m_notes == "LOCAL_GEO_MARKER"
                && data.m_landingGap == 0.75
                && data.m_mtextVisible
                && data.m_textAlignment == 2
                && !data.m_enableFrameText
                && data.mtext == nullptr;
    }

void LocalDwgInterface::addTextStyle(const DRW_Textstyle& data)  {
        dx_iface::addTextStyle(data);
        if (data.name == "LOCAL_SHAPE_FILE" && (data.flags & 1) != 0)
            readShapeStyleHandle_ = data.handle;
    }

void LocalDwgInterface::addShape(const DRW_Shape& data)  {
        if (data.handle == 0xF400u)
            readShapeSeen_ = data.m_insertionPoint.x == 91.0
                && data.m_insertionPoint.y == 92.0
                && data.m_insertionPoint.z == 93.0
                && data.m_scale == 2.5
                && data.m_rotation == 0.25
                && data.m_widthFactor == 0.8
                && data.m_oblique == 0.1
                && data.m_thickness == 0.2
                && data.m_shapeIndex == 7
                && data.m_extrusion.z == 1.0
                && readShapeStyleHandle_ != 0
                && data.m_shapeFileHandle == readShapeStyleHandle_
                && data.m_styleName == "LOCAL_SHAPE_FILE";
    }

void LocalDwgInterface::addMLine(const DRW_MLine* data)  {
        if (data == nullptr || data->handle != 0xF500u)
            return;
        readMLineSeen_ = expectedVersion_ >= DRW::AC1018
            && data->scale == 1.5
            && data->justification == 1
            && data->basePoint.x == 101.0
            && data->basePoint.y == 102.0
            && data->basePoint.z == 103.0
            && data->numLines == 1
            && data->numVerts == 2
            && data->styleHandle == 0xA800u
            // Entities are published before OBJECTS, so the optional style
            // name lookup is unavailable during the normal DWG read pass.
            // Accept the unresolved name while requiring the stable handle.
            && (data->styleName.empty()
                || data->styleName == "LOCAL_MLINESTYLE")
            && data->vertlist.size() == 2
            && data->vertlist[0].position.x == 104.0
            && data->vertlist[1].position.z == 109.0
            && data->vertlist[0].segParms.size() == 1
            && data->vertlist[0].segParms[0].size() == 1
            && data->vertlist[0].segParms[0][0] == 0.5
            && data->vertlist[0].areaFillParms[0][0] == 0.25;
    }

void LocalDwgInterface::addLight(const DRW_Light& data)  {
        if (data.handle != 0xF600u)
            return;
        readLightSeen_ = expectedVersion_ >= DRW::AC1021
            && data.m_classVersion == 1
            && data.m_name == "LOCAL_LIGHT"
            && data.m_type == 1
            && data.m_status
            && data.m_color == 3
            && !data.m_plotGlyph
            && data.m_intensity == 2.5
            && data.m_position.x == 111.0
            && data.m_position.y == 112.0
            && data.m_position.z == 113.0
            && data.m_target.x == 114.0
            && data.m_target.y == 115.0
            && data.m_target.z == 116.0
            && data.m_attenuationType == 1
            && data.m_useAttenuationLimits
            && data.m_attenuationStartLimit == 0.5
            && data.m_attenuationEndLimit == 12.5
            && data.m_hotspotAngle == 0.25
            && data.m_falloffAngle == 0.75
            && data.m_castShadows
            && data.m_shadowType == 1
            && data.m_shadowMapSize == 1024
            && data.m_shadowMapSoftness == 3
            && data.m_hasPhotometricData
            && data.m_hasWebFile
            && data.m_webFile == "LOCAL_LIGHT.IES"
            && data.m_physicalIntensityMethod == 2
            && data.m_physicalIntensity == 4.5
            && data.m_illuminanceDistance == 6.5
            && data.m_lampColorType == 1
            && data.m_lampColorTemperature == 3500.0
            && data.m_lampColorPreset == 2
            && data.m_webRotation.y == 1.0
            && data.m_extendedLightShape == 3
            && data.m_extendedLightLength == 1.25
            && data.m_extendedLightWidth == 2.25
            && data.m_extendedLightRadius == 3.25;
    }

void LocalDwgInterface::addMesh(const DRW_Mesh& data)  {
        if (data.handle != 0xF700u)
            return;
        readMeshSeen_ = expectedVersion_ >= DRW::AC1018
            && data.version == 2
            && data.blendCrease
            && data.subdivisionLevel == 1
            && data.vertices.size() == 4
            && data.vertices[0].x == 121.0
            && data.vertices[3].y == 125.0
            && data.faces.size() == 1
            && data.faces.front() == std::vector<std::int32_t>({0, 1, 2, 3})
            && data.edges.size() == 1
            && data.edges.front() == std::make_pair<std::int32_t, std::int32_t>(0, 1)
            && data.creases.size() == 1
            && data.creases.front() == 0.5
            && data.unknown == 1;
    }

void LocalDwgInterface::addWipeout(const DRW_Wipeout* data)  {
        if (data == nullptr || data->handle != 0xF800u)
            return;
        readWipeoutSeen_ = expectedVersion_ >= DRW::AC1018
            && data->m_classVersion == 0
            && data->basePoint.x == 131.0
            && data->basePoint.y == 132.0
            && data->basePoint.z == 133.0
            && data->secPoint.z == 1.0
            && data->vVector.y == 1.0
            && data->sizeu == 64.0
            && data->sizev == 48.0
            && data->clip == 1
            && data->brightness == 60
            && data->contrast == 70
            && data->fade == 10
            && data->m_clipBoundaryType == 2
            && data->clipPath.size() == 4
            && data->clipPath[2].x == 64.0
            && data->clipPath[2].y == 48.0
            && data->clipMode == (expectedVersion_ > DRW::AC1021);
    }

void LocalDwgInterface::addNavisworksModel(const DRW_NavisworksModel* data)  {
        if (data == nullptr || data->handle != 0xF900u)
            return;
        readNavisworksModelSeen_ = expectedVersion_ >= DRW::AC1018
            && data->flags == 7
            && data->definitionHandle == 0xD900u
            && data->transform[0] == 1.0
            && data->transform[3] == 10.0
            && data->transform[7] == 20.0
            && data->transform[11] == 30.0
            && data->transform[15] == 1.0
            && data->unitFactor == 2.5;
    }

void LocalDwgInterface::addUnderlay(const DRW_Underlay* data)  {
        if (data == nullptr)
            return;
        if (data->handle == 0xFA00u)
            readUnderlaySeen_ = expectedVersion_ >= DRW::AC1018
            && data->kind == DRW_Underlay::PDF
            && data->position.x == 141.0
            && data->position.y == 142.0
            && data->position.z == 143.0
            && data->scale.x == 2.0
            && data->scale.y == 3.0
            && data->scale.z == 1.0
            && data->rotation == 0.25
            && data->extPoint.z == 1.0
            && data->flags == 2
            && data->contrast == 80
            && data->fade == 5
            && data->definitionHandle == 0xD300u
            && data->clipBoundary.size() == 4
            && data->clipBoundary[2].x == 64.0
            && data->clipBoundary[2].y == 48.0;
        if (data->handle == 0xFA02u)
            readDgnUnderlayEntitySeen_ = data->kind == DRW_Underlay::DGN
                && data->definitionHandle == 0xD400u
                && data->clipBoundary.size() == 4;
        if (data->handle == 0xFA04u)
            readDwfUnderlayEntitySeen_ = data->kind == DRW_Underlay::DWF
                && data->definitionHandle == 0xD500u
                && data->clipBoundary.size() == 4;
    }

void LocalDwgInterface::addSurface(const DRW_Surface* data)  {
        if (data == nullptr)
            return;
        if (data->handle == 0xFB00u) {
            const auto* plane = dynamic_cast<const DRW_PlaneSurface*>(data);
            readPlaneSurfaceSeen_ = expectedVersion_ >= DRW::AC1021
                && plane != nullptr && data->eType == DRW::PLANESURFACE
                && data->dwgClassNum != 0
                && data->uIsolines == 2 && data->vIsolines == 3;
        }
        if (data->handle == 0xFB01u) {
            const auto* extruded =
                dynamic_cast<const DRW_ExtrudedSurface*>(data);
            readExtrudedSurfaceSeen_ = expectedVersion_ >= DRW::AC1021
                && extruded != nullptr
                && data->eType == DRW::EXTRUDEDSURFACE
                && data->dwgClassNum != 0
                && data->uIsolines == 4 && data->vIsolines == 5
                && extruded->modelerFormatVersion == 0 && extruded->classId == 0
                && extruded->sweepVector.z == 1.0
                && extruded->draftAngle == 0.1;
        }
        if (data->handle == 0xFB02u) {
            const auto* revolved =
                dynamic_cast<const DRW_RevolvedSurface*>(data);
            readRevolvedSurfaceSeen_ = expectedVersion_ >= DRW::AC1021
                && revolved != nullptr
                && data->eType == DRW::REVOLVEDSURFACE
                && data->dwgClassNum != 0
                && revolved->classId == 2 && revolved->id == 3
                && revolved->axisPoint.x == 1.0
                && revolved->axisVector.z == 1.0
                && revolved->revolveAngle == 1.5;
        }
        if (data->handle == 0xFB03u) {
            const auto* swept = dynamic_cast<const DRW_SweptSurface*>(data);
            readSweptSurfaceSeen_ = expectedVersion_ >= DRW::AC1021
                && swept != nullptr && data->eType == DRW::SWEPTSURFACE
                && data->dwgClassNum != 0
                && data->uIsolines == 8 && data->vIsolines == 9
                && swept->classVersion == 2
                && swept->sweepEntityId == 4
                && swept->pathEntityId == 5
                && swept->scaleFactor == 1.1;
        }
        if (data->handle == 0xFB04u) {
            const auto* lofted = dynamic_cast<const DRW_LoftedSurface*>(data);
            readLoftedSurfaceSeen_ = expectedVersion_ >= DRW::AC1021
                && lofted != nullptr && data->eType == DRW::LOFTEDSURFACE
                && data->dwgClassNum != 0
                && data->uIsolines == 10 && data->vIsolines == 11
                && lofted->modelerFormatVersion == 1
                && lofted->planeNormalLoftingType == 1
                && lofted->startDraftAngle == 0.2;
        }
        if (data->handle == 0xFB05u) {
            const auto* nurbs = dynamic_cast<const DRW_NurbsSurface*>(data);
            readNurbsSurfaceSeen_ = expectedVersion_ >= DRW::AC1021
                && nurbs != nullptr && data->eType == DRW::NURBSURFACE
                && data->dwgClassNum != 0
                && data->uIsolines == 12 && data->vIsolines == 13
                && nurbs->modelerFormatVersion == 0
                && (expectedVersion_ < DRW::AC1027
                    ? (nurbs->short170 == 0 && !nurbs->cvHullDisplay
                       && nurbs->uvec1.x == 0.0 && nurbs->vvec1.y == 0.0
                       && nurbs->uvec2.x == 0.0 && nurbs->vvec2.y == 0.0)
                    : (nurbs->short170 == 14 && nurbs->cvHullDisplay
                       && nurbs->uvec1.x == 1.0 && nurbs->vvec1.y == 1.0
                       && nurbs->uvec2.x == 2.0 && nurbs->vvec2.y == 2.0));
        }
    }

void LocalDwgInterface::addHatch(const DRW_Hatch*)  { readHatchSeen_ = true; }

void LocalDwgInterface::addLeader(const DRW_Leader* data)  {
        readLeaderSeen_ = true;
        readLeaderMetricsSeen_ = data != nullptr
            && data->textheight == 2.75 && data->textwidth == 4.25;
    }

void LocalDwgInterface::addVport(const DRW_Vport& data)  {
        dx_iface::addVport(data);
        if (data.name == "*ACTIVE")
            readActiveVportDefaultSeen_ = data.ambientColor == 250;
        if (data.name == "LOCAL_NONACTIVE")
            readCallerVportColorSeen_ = data.ambientColor == 42;
    }

void LocalDwgInterface::addTolerance(const DRW_Tolerance& data)  {
        if (data.text == "LOCAL_TOLERANCE")
            readToleranceSeen_ = data.dimStyleH.ref != 0
                && data.insertionPoint.x == 73.0
                && data.insertionPoint.y == 74.0
                && data.extPoint.z == 1.0
                && data.xAxisDirectionVector.x == 1.0;
    }

void LocalDwgInterface::addDimensionAssociation(const DRW_DimensionAssociation& data)  {
        if (data.handle == 0xF000u)
            readDimensionAssociationSeen_ =
                expectedVersion_ >= DRW::AC1021
                && data.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
                && data.m_dimensionHandle == modelSpaceLineHandle_
                && data.m_associativityFlags == 1
                && data.m_osnapRefs.size() == 1
                && data.m_osnapRefs.front().m_className
                    == "AcDbOsnapPointRef"
                && data.m_osnapRefs.front().m_objectHandle
                    == modelSpaceLineHandle_
                && !data.m_hasUnrepresentableDetail;
    }

void LocalDwgInterface::addEvaluationGraph(const DRW_EvaluationGraph& data)  {
        if (data.handle == 0xF100u)
            readEvaluationGraphSeen_ =
                expectedVersion_ >= DRW::AC1021
                && data.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
                && data.m_value96 == 96 && data.m_value97 == 97
                && data.m_nodes.size() == 1
                && data.m_nodes.front().m_index == 1
                && data.m_nodes.front().m_expressionHandle
                    == modelSpaceLineHandle_
                && data.m_edges.size() == 1
                && data.m_edges.front().m_value92 == 92
                && data.m_edges.front().m_value92e == 925;
    }

void LocalDwgInterface::addBlockRepresentationData(const DRW_BlockRepresentationData& data)  {
        if (data.handle == 0xF200u)
            readBlockRepresentationDataSeen_ =
                data.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
                && data.m_flag == 7
                && data.m_blockHandle == modelSpaceLineHandle_;
    }

void LocalDwgInterface::addGroup(const DRW_Group& data)  {
        dx_iface::addGroup(data);
        readGroupSeen_ = data.handle == 0xA600u
            && data.parentHandle == DRW::DwgAcadGroupDictionaryHandle
            && data.name.empty()
            && data.m_description == "GROUP_DESCRIPTION_IS_DISTINCT"
            && !data.m_isUnnamed && data.m_selectable
            && data.m_entityHandles.size() == 1
            && data.m_entityHandles.front() == modelSpaceLineHandle_;
    }

void LocalDwgInterface::addUnsupportedObject(const DRW_UnsupportedObject& data)  {
        if (data.m_isEntity)
            return;
        readRawObjectInvariant_ = readRawObjectInvariant_
            && data.m_version == expectedVersion_
            && data.m_objectSize == data.m_rawBytes.size()
            && static_cast<std::uint64_t>(data.m_bodyBitSize)
                <= static_cast<std::uint64_t>(data.m_rawBytes.size()) * 8u;
        if (!isLocalObjectHandle(data.m_handle))
            return;
        if (std::find(readLocalRawObjectHandles_.begin(),
                      readLocalRawObjectHandles_.end(), data.m_handle)
            != readLocalRawObjectHandles_.end()) {
            readRawObjectInvariant_ = false;
            return;
        }
        readLocalRawObjectHandles_.push_back(data.m_handle);
    }

void LocalDwgInterface::addDictionary(const DRW_Dictionary& data)  {
        if (data.handle == DRW::DwgAcadGroupDictionaryHandle) {
            readGroupDictionarySeen_ =
                data.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
                && data.hasCompleteDwgEntries()
                && data.m_entries.size() == 1u
                && data.m_entries.front().m_name == "LOCAL_GROUP"
                && data.m_entries.front().m_handle == 0xA600u;
        }
        if (data.handle == 0xA601u) {
            readDictionarySeen_ = data.parentHandle
                    == DRW::DwgNamedObjectsDictionaryHandle
                && data.m_entries.size()
                    == (expectedVersion_ >= DRW::AC1021 ? 55u : 53u)
                && data.m_entries[0].m_name == "LOCAL_XRECORD"
                && data.m_entries[0].m_handle == 0xA602u
                && data.m_entries[1].m_name == "LOCAL_PLOTSETTINGS"
                && data.m_entries[1].m_handle == 0u
                && data.m_entries[2].m_name == "LOCAL_LAYOUT_PLACEHOLDER"
                && data.m_entries[2].m_handle == 0u
                && data.m_entries[3].m_name == "LOCAL_MLINESTYLE"
                && data.m_entries[3].m_handle == 0xA800u
                && data.m_entries[4].m_name == "LOCAL_MLEADERSTYLE"
                && data.m_entries[4].m_handle == 0xA900u
                && data.m_entries[5].m_name == "LOCAL_DICTIONARYVAR"
                && data.m_entries[5].m_handle == 0xB000u
                && data.m_entries[6].m_name == "LOCAL_DICTIONARYWDFLT"
                && data.m_entries[6].m_handle == 0xB100u
                && data.m_entries[7].m_name == "LOCAL_SORTENTSTABLE"
                && data.m_entries[7].m_handle == 0xB200u
                && data.m_entries[8].m_name == "LOCAL_FIELDLIST"
                && data.m_entries[8].m_handle == 0xB300u
                && data.m_entries[9].m_name == "LOCAL_FIELD"
                && data.m_entries[9].m_handle == 0xB400u
                && data.m_entries[10].m_name == "LOCAL_RASTERVARIABLES"
                && data.m_entries[10].m_handle == 0xB500u
                && data.m_entries[11].m_name == "LOCAL_WIPEOUTVARIABLES"
                && data.m_entries[11].m_handle == 0xB600u
                && data.m_entries[12].m_name == "LOCAL_VISUALSTYLE"
                && data.m_entries[12].m_handle == 0xC000u
                && data.m_entries[13].m_name == "LOCAL_RENDERSETTINGS"
                && data.m_entries[13].m_handle == 0xC100u
                && data.m_entries[14].m_name == "LOCAL_RENDER_ENVIRONMENT"
                && data.m_entries[14].m_handle == 0xC200u
                && data.m_entries[15].m_name == "LOCAL_RENDER_GLOBAL"
                && data.m_entries[15].m_handle == 0xC300u
                && data.m_entries[16].m_name == "LOCAL_RENDER_ENTRY"
                && data.m_entries[16].m_handle == 0xC400u
                && data.m_entries[17].m_name == "LOCAL_RENDER_RAPIDRT"
                && data.m_entries[17].m_handle == 0xC600u
                && data.m_entries[18].m_name == "LOCAL_RENDER_MENTALRAY"
                && data.m_entries[18].m_handle == 0xC700u
                && data.m_entries[19].m_name == "LOCAL_MATERIAL"
                && data.m_entries[19].m_handle
                    == (expectedVersion_ <= DRW::AC1018 ? 0xC800u : 0u)
                && data.m_entries[20].m_name == "LOCAL_DBCOLOR"
                && data.m_entries[20].m_handle == 0xC900u
                && data.m_entries[21].m_name == "LOCAL_LIGHTLIST"
                && data.m_entries[21].m_handle == 0xCA00u
                && data.m_entries[22].m_name == "LOCAL_SCALE"
                && data.m_entries[22].m_handle == 0xCB00u
                && data.m_entries[23].m_name == "LOCAL_IDBUFFER"
                && data.m_entries[23].m_handle == 0xCC00u
                && data.m_entries[24].m_name == "LOCAL_LAYER_INDEX"
                && data.m_entries[24].m_handle == 0xCD00u
                && data.m_entries[25].m_name == "LOCAL_SPATIAL_INDEX"
                && data.m_entries[25].m_handle == 0xCE00u
                && data.m_entries[26].m_name == "LOCAL_TABLESTYLE"
                && data.m_entries[26].m_handle == 0xCF00u
                && data.m_entries[27].m_name == "LOCAL_SPATIAL_FILTER"
                && data.m_entries[27].m_handle == 0xD000u
                && data.m_entries[28].m_name == "LOCAL_GEODATA"
                && data.m_entries[28].m_handle == 0xD100u
                && data.m_entries[29].m_name == "LOCAL_GEODATA_V2"
                && data.m_entries[29].m_handle == 0xD200u
                && data.m_entries[30].m_name == "LOCAL_PDFDEFINITION"
                && data.m_entries[30].m_handle == 0xD300u
                && data.m_entries[31].m_name == "LOCAL_DGNDEFINITION"
                && data.m_entries[31].m_handle == 0xD400u
                && data.m_entries[32].m_name == "LOCAL_DWFDEFINITION"
                && data.m_entries[32].m_handle == 0xD500u
                && data.m_entries[33].m_name == "LOCAL_POINTCLOUDDEFINITION"
                && data.m_entries[33].m_handle == 0xD600u
                && data.m_entries[34].m_name == "LOCAL_POINTCLOUDDEFINITIONEX"
                && data.m_entries[34].m_handle == 0xD601u
                && data.m_entries[35].m_name == "LOCAL_POINTCLOUDCOLORMAP"
                && data.m_entries[35].m_handle == 0xD800u
                && data.m_entries[36].m_name == "LOCAL_NAVISWORKSMODELDEF"
                && data.m_entries[36].m_handle == 0xD900u
                && data.m_entries[37].m_name == "LOCAL_SUNSTUDY"
                && data.m_entries[37].m_handle == 0xDA00u
                && data.m_entries[38].m_name == "LOCAL_MOTIONPATH"
                && data.m_entries[38].m_handle == 0xDB00u
                && data.m_entries[39].m_name == "LOCAL_CURVEPATH"
                && data.m_entries[39].m_handle == 0xDC00u
                && data.m_entries[40].m_name == "LOCAL_POINTPATH"
                && data.m_entries[40].m_handle == 0xDD00u
                && data.m_entries[41].m_name == "LOCAL_OBJECT_PTR"
                && data.m_entries[41].m_handle == 0xDE00u
                && data.m_entries[42].m_name == "LOCAL_PARTIAL_VIEWING_INDEX"
                && data.m_entries[42].m_handle == 0xDF00u
                && data.m_entries[43].m_name == "LOCAL_SOLID_BACKGROUND"
                && data.m_entries[43].m_handle == 0xE000u
                && data.m_entries[44].m_name == "LOCAL_GRADIENT_BACKGROUND"
                && data.m_entries[44].m_handle == 0xE100u
                && data.m_entries[45].m_name == "LOCAL_GROUNDPLANE_BACKGROUND"
                && data.m_entries[45].m_handle == 0xE200u
                && data.m_entries[46].m_name == "LOCAL_IMAGE_BACKGROUND"
                && data.m_entries[46].m_handle == 0xE300u
                && data.m_entries[47].m_name == "LOCAL_IBL_BACKGROUND"
                && data.m_entries[47].m_handle == 0xE400u
                && data.m_entries[48].m_name == "LOCAL_SKYLIGHT_BACKGROUND"
                && data.m_entries[48].m_handle == 0xE500u
                && data.m_entries[49].m_name == "LOCAL_TVDEVICEPROPERTIES"
                && data.m_entries[49].m_handle == 0xEA00u
                && data.m_entries[50].m_name == "LOCAL_VXCONTROL"
                && data.m_entries[50].m_handle == 0xEB00u
                && data.m_entries[51].m_name == "LOCAL_VXTABLERECORD"
                && data.m_entries[51].m_handle == 0xEC00u
                && (expectedVersion_ < DRW::AC1021
                    || (data.m_entries[52].m_name == "LOCAL_SECTION_MANAGER"
                        && data.m_entries[52].m_handle == 0xE700u
                        && data.m_entries[53].m_name == "LOCAL_SECTION_SETTINGS"
                        && data.m_entries[53].m_handle == 0xE800u))
                && data.m_entries.back().m_name == "LOCAL_NULL_ENTRY"
                && data.m_entries.back().m_handle == 0u;
        }
        if (data.handle == kPlotSettingsDictionaryHandle) {
            readPlotSettingsDictionarySeen_ =
                data.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
                && data.hasCompleteDwgEntries()
                && data.m_entries.size() == 1u
                && data.m_entries.front().m_name == "LOCAL_PAGE"
                && data.m_entries.front().m_handle == 0xA603u;
        }
        if (data.handle == kLayoutDictionaryHandle) {
            readLayoutDictionarySeen_ = data.parentHandle
                    == DRW::DwgNamedObjectsDictionaryHandle
                && data.hasCompleteDwgEntries()
                && data.m_entries.size() == 1u
                && data.m_entries.front().m_name == "LOCAL_LAYOUT"
                && data.m_entries.front().m_handle == 0xA700u;
        }
        if (data.handle == 0xCF20u) {
            readTableStyleCellStyleMapDictionarySeen_ =
                data.parentHandle == 0xCF00u
                && data.hasCompleteDwgEntries()
                && data.m_entries.size() == 1u
                && data.m_entries.front().m_name
                    == "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP"
                && data.m_entries.front().m_handle == 0xCF10u;
        }
    }

void LocalDwgInterface::addNamedObjectDictionary(const DRW_Dictionary& data)  {
        ++readNamedObjectDictionaryCallbacks_;
        readNamedObjectDictionarySeen_ = data.handle
                == DRW::DwgNamedObjectsDictionaryHandle
            && data.parentHandle == DRW::NoHandle
            && data.hasCompleteDwgEntries()
            && !data.m_entries.empty()
            && data.m_entries.front().m_name == "ACAD_GROUP"
            && data.m_entries.front().m_handle
                == DRW::DwgAcadGroupDictionaryHandle;
        readLayoutRootEntrySeen_ = std::any_of(
            data.m_entries.cbegin(), data.m_entries.cend(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_LAYOUT"
                    && entry.m_handle == kLayoutDictionaryHandle;
            });
        readPlotSettingsRootEntrySeen_ = std::any_of(
            data.m_entries.cbegin(), data.m_entries.cend(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_PLOTSETTINGS"
                    && entry.m_handle == kPlotSettingsDictionaryHandle;
            });
        dx_iface::addNamedObjectDictionary(data);
    }

void LocalDwgInterface::addXRecord(const DRW_XRecord& data)  {
        if (data.handle == 0xA602u)
            readXRecordSeen_ = !data.m_values.empty()
                && data.parentHandle == 0xA601u;
        if (data.handle == 0xA701u)
            readMalformedObjectSeen_ = true;
    }

void LocalDwgInterface::addPlotSettings(const DRW_PlotSettings* data)  {
        if (data != nullptr && data->handle == 0xA603u)
            readPlotSettingsSeen_ =
                data->parentHandle == kPlotSettingsDictionaryHandle
                && data->pageSetupName == "LOCAL_PAGE"
                && data->printerConfig == "LOCAL_PRINTER"
                && data->plotLayoutFlags == 1
                && data->marginLeft == 1.0
                && data->marginBottom == 2.0
                && data->marginRight == 3.0
                && data->marginTop == 4.0
                && data->paperWidth == 210.0
                && data->paperHeight == 297.0
                && data->paperSize == "A4"
                && data->plotOriginX == 0.0
                && data->plotOriginY == 0.0
                && data->paperUnits == 1
                && data->plotRotation == 0
                && data->plotType == 0
                && data->windowMinX == -10.0
                && data->windowMinY == -20.0
                && data->windowMaxX == 10.0
                && data->windowMaxY == 20.0
                && (expectedVersion_ >= DRW::AC1012
                        && expectedVersion_ <= DRW::AC1015
                    ? data->plotViewName == "LOCAL_VIEW"
                    : data->plotViewName.empty())
                && data->realWorldUnits == 1.0
                && data->drawingUnits == 1.0
                && data->currentStyleSheet == "LOCAL_STYLE"
                && data->scaleType == 1
                && data->scaleFactor == 1.0
                && data->paperImageOriginX == 0.0
                && data->paperImageOriginY == 0.0
                && data->shadePlotMode == (expectedVersion_ >= DRW::AC1018
                    ? 1 : 0)
                && data->shadePlotResLevel == (expectedVersion_ >= DRW::AC1018
                    ? 2 : 0)
                && data->shadePlotCustomDPI == (expectedVersion_ >= DRW::AC1018
                    ? 300 : 0);
    }

void LocalDwgInterface::addLayout(const DRW_Layout& data)  {
        if (data.handle == 0xA700u)
            readLayoutSeen_ = data.name == "LOCAL_LAYOUT"
                && data.parentHandle == kLayoutDictionaryHandle
                && data.pageSetupName == "LOCAL_LAYOUT_PAGE"
                && data.printerConfig == "LOCAL_LAYOUT_PRINTER"
                && data.plotLayoutFlags == 0
                && data.marginLeft == 1.0
                && data.marginBottom == 2.0
                && data.marginRight == 3.0
                && data.marginTop == 4.0
                && data.paperWidth == 210.0
                && data.paperHeight == 297.0
                && data.paperSize == "A4"
                && data.plotOriginX == 0.0
                && data.plotOriginY == 0.0
                && data.paperUnits == 0
                && data.plotRotation == 0
                && data.plotType == 0
                && data.windowMinX == 0.0
                && data.windowMinY == 0.0
                && data.windowMaxX == 0.0
                && data.windowMaxY == 0.0
                // The local LAYOUT writer leaves the legacy plot-view name
                // unset; newer versions omit it from the body altogether.
                && data.plotViewName.empty()
                && data.realWorldUnits == 1.0
                && data.drawingUnits == 1.0
                && data.currentStyleSheet.empty()
                && data.scaleType == 0
                && data.scaleFactor == 1.0
                && data.paperImageOriginX == 0.0
                && data.paperImageOriginY == 0.0
                && data.shadePlotMode == 0
                && data.shadePlotResLevel == 0
                && data.shadePlotCustomDPI == 0
                && data.tabOrder == 1
                && data.layoutFlags == 1
                && data.ucsOrigin.x == 0.0 && data.ucsOrigin.y == 0.0
                && data.ucsOrigin.z == 0.0
                && data.limMinX == 0.0 && data.limMinY == 0.0
                && data.limMaxX == 0.0 && data.limMaxY == 0.0
                && data.insPoint.x == 0.0 && data.insPoint.y == 0.0
                && data.insPoint.z == 0.0
                && data.ucsXAxis.x == 1.0 && data.ucsXAxis.y == 0.0
                && data.ucsXAxis.z == 0.0
                && data.ucsYAxis.x == 0.0 && data.ucsYAxis.y == 1.0
                && data.ucsYAxis.z == 0.0
                && data.elevation == 0.0
                && data.orthoViewType == 0
                && data.extMin.x == 0.0 && data.extMin.y == 0.0
                && data.extMin.z == 0.0
                && data.extMax.x == 100.0 && data.extMax.y == 100.0
                && data.extMax.z == 0.0
                && data.viewportCount == 0
                && data.plotViewHandle.ref == 0u
                && data.shadePlotHandle.ref == 0u
                && data.paperSpaceBlockRecordHandle.ref
                    == DRW::DwgPaperSpaceBlockRecordHandle
                && data.lastActiveViewportHandle.ref == 0u
                && data.baseUcsHandle.ref == 0u
                && data.namedUcsHandle.ref == 0u
                && data.viewportHandles.empty();
    }

void LocalDwgInterface::addMLineStyle(const DRW_MLineStyle& data)  {
        if (data.handle == 0xA800u)
            readMLineStyleSeen_ = data.name == "LOCAL_MLINESTYLE"
                && data.description == "LOCAL_MLINESTYLE_DESC"
                && data.parentHandle == 0xA601u
                && data.flags == 0
                && data.fillColor == 256
                && data.startAngle == 0.0
                && data.endAngle == 90.0
                && data.elements.size() == 1
                && data.elements.front().offset == 0.5
                && data.elements.front().color == 256
                && data.elements.front().linetypeIndex
                    == (expectedVersion_ >= DRW::AC1032 ? -1 : 0);
        if (data.handle == 0xA801u)
            readMalformedStyleSeen_ = true;
    }

void LocalDwgInterface::addMLeaderStyle(const DRW_MLeaderStyle* data)  {
        if (data != nullptr && data->handle == 0xA900u) {
            const bool hasRgb = expectedVersion_ >= DRW::AC1018;
            readMLeaderStyleSeen_ = data->parentHandle == 0xA601u
                && data->description == "LOCAL_MLEADERSTYLE_DESC"
                && data->contentType == 2
                && data->landingGap == 0.25
                && data->textDefault == "LOCAL_MLEADER_TEXT"
                && data->textHeight == 2.5
                && data->leaderColor == (hasRgb ? 256 : 41)
                && data->leaderColorRgb
                    == (hasRgb ? 0x001A2B3C : -1)
                && data->textColor == (hasRgb ? 256 : 42)
                && data->textColorRgb == (hasRgb ? 0 : -1)
                && data->blockColor == (hasRgb ? 256 : 43)
                && data->blockColorRgb
                    == (hasRgb ? 0x00D4E5F6 : -1);
        }
        if (data != nullptr && data->handle == 0xA901u)
            readMalformedMLeaderStyleSeen_ = true;
    }

void LocalDwgInterface::addDictionaryVar(const DRW_DictionaryVar& data)  {
        if (data.handle == 0xB000u)
            readDictionaryVarSeen_ = data.parentHandle == 0xA601u
                && data.m_schema == 7
                && data.m_value == "LOCAL_DICTIONARYVAR_VALUE";
        if (data.handle == 0xB001u)
            readMalformedDictionaryVarSeen_ = true;
    }

void LocalDwgInterface::addDictionaryWithDefault(const DRW_DictionaryWithDefault& data)  {
        if (data.handle == 0xB100u)
            readDictionaryWithDefaultSeen_ = data.parentHandle == 0xA601u
                && data.m_entries.size() == 2
                && data.m_entries.front().m_name == "LOCAL_DEFAULT"
                && data.m_entries.front().m_handle == 0xB000u
                && data.m_entries.back().m_name == "LOCAL_NULL_DEFAULT_MEMBER"
                && data.m_entries.back().m_handle == 0u
                && data.m_defaultEntryHandle == 0xB000u;
        if (data.handle == 0xB101u)
            readMalformedDictionaryWithDefaultSeen_ = true;
    }

void LocalDwgInterface::addSortEntsTable(const DRW_SortEntsTable& data)  {
        if (data.handle == 0xB200u)
            readSortEntsTableSeen_ = data.parentHandle
                    == DRW::DwgModelSpaceBlockRecordHandle
                && data.m_blockOwnerHandle
                    == DRW::DwgModelSpaceBlockRecordHandle
                && data.m_entityHandles.size() == 1
                && data.m_sortHandles.size() == 1
                && data.m_entityHandles.front() != DRW::NoHandle
                && data.m_entityHandles.front() == data.m_sortHandles.front();
        if (data.handle == 0xB201u)
            readMalformedSortEntsTableSeen_ = true;
    }

void LocalDwgInterface::addFieldList(const DRW_FieldList& data)  {
        if (data.handle == 0xB300u)
            readFieldListSeen_ = data.parentHandle == 0xA601u
                && data.m_unknown == 0 && data.m_fieldHandles.size() == 1
                && data.m_fieldHandles.front() == 0xB400u;
        if (data.handle == 0xB301u)
            readMalformedFieldListSeen_ = true;
    }

void LocalDwgInterface::addField(const DRW_Field& data)  {
        if (data.handle == 0xB400u)
            readFieldSeen_ = data.parentHandle == 0xA601u
                && data.m_evaluatorId == "ACAD"
                && data.m_fieldCode == "LOCAL_FIELD_CODE"
                && data.m_value.m_dataType == 1
                && data.m_value.m_value.type() == DRW_Variant::INTEGER
                && data.m_value.m_value.i_val() == 42;
        if (data.handle == 0xB401u)
            readMalformedFieldSeen_ = true;
    }

void LocalDwgInterface::addRasterVariables(const DRW_RasterVariables& data)  {
        if (data.handle == 0xB500u)
            readRasterVariablesSeen_ = data.parentHandle == 0xA601u
                && data.m_classVersion == 1
                && data.m_imageFrame == 1
                && data.m_imageQuality == 1
                && data.m_units == 8;
        if (data.handle == 0xB501u)
            readMalformedRasterVariablesSeen_ = true;
    }

void LocalDwgInterface::addWipeoutVariables(const DRW_WipeoutVariables& data)  {
        if (data.handle == 0xB600u)
            readWipeoutVariablesSeen_ = data.parentHandle == 0xA601u
                && data.m_displayFrame == 1;
        if (data.handle == 0xB601u)
            readMalformedWipeoutVariablesSeen_ = true;
    }

void LocalDwgInterface::addVisualStyle(const DRW_VisualStyle& data)  {
        if (data.handle == 0xC000u)
            readVisualStyleSeen_ = data.parentHandle == 0xA601u
                && data.desc == "LOCAL_VISUALSTYLE_DESC"
                && data.type == 1
                && data.m_body.faceLightingModel == 2
                && data.m_body.faceOpacity == 0.75
                && data.m_body.edgeModel == 1
                && data.m_body.edgeIsolines == 3
                && data.m_body.displaySettings == 4
                && data.m_bodyDecoded;
        if (data.handle == 0xC001u)
            readMalformedVisualStyleSeen_ = true;
    }

void LocalDwgInterface::addRenderSettings(const DRW_RenderSettings& data)  {
        if (data.handle == 0xC100u)
            readRenderSettingsSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_RenderSettings::Settings
                && data.m_classVersion == 1
                && !data.m_hasPredefinedPresent && !data.m_hasPredefined
                && data.m_name == "LOCAL_RENDERSETTINGS"
                && data.m_description == "LOCAL_RENDER_DESC";
        if (data.handle == 0xC101u)
            readMalformedRenderSettingsSeen_ = true;
        if (data.handle == 0xC200u)
            readRenderEnvironmentSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_RenderSettings::Environment
                && data.m_classVersion == 1
                && data.m_name == "LOCAL_RENDER_ENVIRONMENT"
                && data.m_fogEnabled
                && !data.m_fogBackgroundEnabled
                && data.m_environmentImageEnabled
                && data.m_fogColorR == 10
                && data.m_fogColorG == 20
                && data.m_fogColorB == 30
                && data.m_fogDensityNear == 0.1
                && data.m_fogDensityFar == 0.9
                && data.m_fogDistanceNear == 2.0
                && data.m_fogDistanceFar == 3.0;
        if (data.handle == 0xC201u)
            readMalformedRenderEnvironmentSeen_ = true;
        if (data.handle == 0xC300u)
            readRenderGlobalSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_RenderSettings::Global
                && data.m_classVersion == 1
                && data.m_name == "LOCAL_RENDER_GLOBAL"
                && data.m_procedure == 7
                && data.m_destination == 8;
        if (data.handle == 0xC301u)
            readMalformedRenderGlobalSeen_ = true;
        if (data.handle == 0xC400u)
            readRenderEntrySeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_RenderSettings::Entry
                && data.m_classVersion == 1
                && data.m_name == "LOCAL_RENDER_ENTRY"
                && data.m_longs == std::vector<std::int32_t>{1, 11, 12, 13, 14, 15, 16, 17}
                && data.m_shorts == std::vector<std::int32_t>{
                    1, 2, 3, 4, 5, 6, 0, 0, 0, 0, 0, 0, 0, 0}
                && data.m_doubles.size() == 1
                && data.m_doubles.front() == 1.5;
        if (data.handle == 0xC401u)
            readMalformedRenderEntrySeen_ = true;
        if (data.handle == 0xC600u)
            readRenderRapidSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_RenderSettings::RapidRT
                && data.m_classVersion == 1
                && data.m_name == "LOCAL_RENDER_RAPIDRT"
                && data.m_longs.size() >= 8
                && data.m_longs[1] == 9 && data.m_longs[2] == 3
                && data.m_longs[7] == 7
                && data.m_hasPredefinedPresent && data.m_hasPredefined
                && data.m_bools.size() == 5 && data.m_bools.back()
                && data.m_doubles.size() == 2
                && data.m_doubles[0] == 0.25
                && data.m_doubles[1] == 0.75;
        if (data.handle == 0xC601u)
            readMalformedRenderRapidSeen_ = true;
        if (data.handle == 0xC700u)
            readRenderMentalSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_RenderSettings::MentalRay
                && data.m_classVersion == (expectedVersion_ >= DRW::AC1032 ? 2 : 1)
                && data.m_longs.size() == 16 && data.m_longs[2] == 3
                && data.m_longs[3] == 4 && data.m_longs[4] == 5
                && data.m_name == "LOCAL_RENDER_MENTALRAY"
                && data.m_hasPredefinedPresent
                    == (expectedVersion_ >= DRW::AC1032)
                && data.m_hasPredefined
                    == (expectedVersion_ >= DRW::AC1032)
                && data.m_shorts.size() >= 7
                && data.m_shorts[0] == 1
                && data.m_shorts[6] == 7
                && data.m_doubles.size() == 12
                && data.m_doubles[0] == 0.1
                && data.m_doubles[11] == 1.2;
        if (data.handle == 0xC701u)
            readMalformedRenderMentalSeen_ = true;
    }

void LocalDwgInterface::addMaterial(const DRW_Material& data)  {
        if (data.handle == 0xC800u)
            readMaterialSeen_ = data.parentHandle == 0xA601u
                && data.m_name == "LOCAL_MATERIAL"
                && data.m_description == "LOCAL_MATERIAL_DESC";
        if (data.handle == 0xC801u)
            readMalformedMaterialSeen_ = true;
    }

void LocalDwgInterface::addDbColor(const DRW_DbColor& data)  {
        if (data.handle == 0xC900u)
            readDbColorSeen_ = data.parentHandle == 0xA601u
                && data.rgb == 0x123456
                && data.colorMethod == dwgColor::RGB
                && data.name == "LOCAL_COLOR"
                && data.bookName == "LOCAL_BOOK";
        if (data.handle == 0xC901u)
            readMalformedDbColorSeen_ = true;
    }

void LocalDwgInterface::addLightList(const DRW_LightList& data)  {
        if (data.handle == 0xCA00u)
            readLightListSeen_ = data.parentHandle == 0xA601u
                && data.m_classVersion == 1
                && data.m_lightCount == 1
                && data.m_lights.size() == 1
                && data.m_lights.front().m_handle != DRW::NoHandle
                && data.m_lights.front().m_name == "LOCAL_LIGHT";
        if (data.handle == 0xCA01u)
            readMalformedLightListSeen_ = true;
    }

void LocalDwgInterface::addScale(const DRW_Scale& data)  {
        if (data.handle == 0xCB00u)
            readScaleSeen_ = data.parentHandle == 0xA601u
                && data.flag == 0
                && data.name == "LOCAL_SCALE"
                && data.paperUnits == 1.0
                && data.drawingUnits == 48.0
                && !data.isUnitScale;
        if (data.handle == 0xCB01u)
            readMalformedScaleSeen_ = true;
    }

void LocalDwgInterface::addIDBuffer(const DRW_IDBuffer& data)  {
        if (data.handle == 0xCC00u)
            readIDBufferSeen_ = data.parentHandle == 0xA601u
                && data.classVersion == 0
                && data.objIds.size() == 1
                && data.objIds.front() != DRW::NoHandle;
        if (data.handle == 0xCC01u)
            readMalformedIDBufferSeen_ = true;
    }

void LocalDwgInterface::addLayerIndex(const DRW_LayerIndex& data)  {
        if (data.handle == 0xCD00u)
            readLayerIndexSeen_ = data.parentHandle == 0xA601u
                && data.timestamp1 == 100
                && data.timestamp2 == 200
                && data.entries.size() == 1
                && data.entries.front().indexLong == 1
                && data.entries.front().name == "LOCAL_LAYER"
                && data.entries.front().entryHandle != DRW::NoHandle;
        if (data.handle == 0xCD01u)
            readMalformedLayerIndexSeen_ = true;
    }

void LocalDwgInterface::addSpatialIndex(const DRW_SpatialIndex& data)  {
        if (data.handle == 0xCE00u)
            readSpatialIndexSeen_ = data.parentHandle == 0xA601u
                && data.timestamp1 == 300
                && data.timestamp2 == 400;
        if (data.handle == 0xCE01u)
            readMalformedSpatialIndexSeen_ = true;
    }

void LocalDwgInterface::addTableStyle(const DRW_TableStyle& data)  {
        if (data.handle == 0xCF00u) {
            if (expectedVersion_ == DRW::AC1024 ||
                expectedVersion_ == DRW::AC1027 ||
                expectedVersion_ == DRW::AC1032) {
                readTableStyleSeen_ = data.parentHandle == 0xA601u
                    && data.m_name == "LOCAL_TABLESTYLE"
                    && data.m_r24PrefixPresent && data.m_r24ClassVersion == 0u
                    && data.m_r24UnknownValue1 == 8
                    && data.m_r24UnknownValue2 == 101
                    && data.m_unknownHandle == 0u
                    && data.m_rowStyles.empty()
                    && data.m_tableCellStyle.m_id == 4
                    && data.m_tableCellStyle.m_styleClass == 2
                    && data.m_tableCellStyle.m_name == "Table"
                    && data.m_cellStyles.size() == 3u
                    && data.m_cellStyles[0].m_id == 1
                    && data.m_cellStyles[0].m_name == "_TITLE"
                    && data.m_cellStyles[0].m_contentFormat.m_textStyleHandle
                        == DRW::DwgStandardTextStyleHandle
                    && data.m_cellStyles[0].m_borders.size() == 6u
                    && data.m_cellStyles[0].m_borders[0].m_lineTypeHandle
                        == DRW::DwgLtypeByBlockHandle
                    && data.m_cellStyles[1].m_id == 2
                    && data.m_cellStyles[1].m_name == "_HEADER"
                    && data.m_cellStyles[1].m_borders.size() == 6u
                    && data.m_cellStyles[2].m_id == 3
                    && data.m_cellStyles[2].m_name == "_DATA"
                    && data.m_cellStyles[2].m_borders.size() == 6u;
                if (!readTableStyleSeen_)
                    std::cerr << "R24 TABLESTYLE readback mismatch version="
                              << static_cast<int>(expectedVersion_) << '\n';
            } else {
                readTableStyleSeen_ = data.parentHandle == 0xA601u
                && (expectedVersion_ != DRW::AC1021
                    || (data.xDictHandle == 0xCF20u
                        && data.extensionDictionaryFlag() == 0u))
                && data.m_name == "LOCAL_TABLESTYLE"
                && data.m_rowStyles.size() == 3
                && data.m_rowStyles.front().m_borders.size() == 6
                && data.m_rowStyles.back().m_borders.size() == 6
                && data.m_rowStyles[0].m_textHeight == 1.0
                && data.m_rowStyles[0].m_textAlignment == 1
                && data.m_rowStyles[0].m_textStyleHandle
                    == DRW::DwgStandardTextStyleHandle
                && data.m_rowStyles.front().m_textColor == 256
                && data.m_rowStyles.front().m_textColorCmc.m_rgb == 0x00123456
                && data.m_rowStyles.front().m_textColorCmc.m_method == 0xC2u
                && data.m_rowStyles.front().m_textColorCmc.m_name == "named text"
                && data.m_rowStyles.front().m_textColorCmc.m_bookName
                    == "style palette"
                && data.m_rowStyles.front().m_fillColor == 256
                && data.m_rowStyles.front().m_fillColorCmc.m_rgb == 0x00654321
                && data.m_rowStyles.front().m_fillColorCmc.m_method == 0xC2u
                && data.m_rowStyles.front().m_fillColorCmc.m_flags == 0u
                && data.m_rowStyles.front().m_fillColorCmc.m_name.empty()
                && data.m_rowStyles.front().m_fillColorCmc.m_bookName.empty()
                && data.m_rowStyles[1].m_textHeight == 2.0
                && data.m_rowStyles[1].m_textAlignment == 2
                && data.m_rowStyles[1].m_textStyleHandle
                    == DRW::DwgStandardTextStyleHandle
                && data.m_rowStyles[1].m_textColor == 20
                && data.m_rowStyles[1].m_fillColor == 30
                && data.m_rowStyles[2].m_textHeight == 3.0
                && data.m_rowStyles[2].m_textAlignment == 3
                && data.m_rowStyles[2].m_textStyleHandle
                    == DRW::DwgStandardTextStyleHandle
                && data.m_rowStyles[2].m_textColor == 40
                && data.m_rowStyles[2].m_fillColor == 60
                && data.m_rowStyles.front().m_borders.front().m_color == 256
                && data.m_rowStyles.front().m_borders.front().m_colorCmc.m_rgb == 0
                && data.m_rowStyles.front().m_borders.front().m_colorCmc.m_method
                    == 0xC2u
                && data.m_rowStyles.front().m_borders.front().m_colorCmc.m_name
                    == "black edge";
            }
        }
        if (data.handle == 0xCF01u) {
            readCorrectedTableStyleAfterCountSeen_ =
                data.parentHandle == 0xA601u
                && data.m_name == "LOCAL_TABLESTYLE"
                && data.m_r24PrefixPresent
                && data.m_r24UnknownValue1 == 8
                && data.m_r24UnknownValue2 == 101
                && data.m_cellStyles.size() == 3u
                && data.m_cellStyles[0].m_id == 1
                && data.m_cellStyles[0].m_name == "_TITLE"
                && data.m_cellStyles[1].m_id == 2
                && data.m_cellStyles[1].m_name == "_HEADER"
                && data.m_cellStyles[2].m_id == 3
                && data.m_cellStyles[2].m_name == "_DATA";
        }
        if (data.handle == 0xCF02u) {
            readRetriedTableStyleSeen_ = data.parentHandle == 0xA601u
                && data.m_name == "LOCAL_TABLESTYLE"
                && data.m_r24PrefixPresent && data.m_r24ClassVersion == 0u
                && data.m_r24UnknownValue1 == 8
                && data.m_r24UnknownValue2 == 101
                && data.m_tableCellStyle.m_id == 4
                && data.m_tableCellStyle.m_styleClass == 2
                && data.m_tableCellStyle.m_name == "Table"
                && data.m_cellStyles.size() == 3u
                && data.m_cellStyles[0].m_id == 1
                && data.m_cellStyles[0].m_name == "_TITLE"
                && data.m_cellStyles[0].m_contentFormat.m_textStyleHandle
                    == DRW::DwgStandardTextStyleHandle
                && data.m_cellStyles[0].m_borders.size() == 6u
                && data.m_cellStyles[0].m_borders[0].m_lineTypeHandle
                    == DRW::DwgLtypeByBlockHandle
                && data.m_cellStyles[1].m_id == 2
                && data.m_cellStyles[1].m_name == "_HEADER"
                && data.m_cellStyles[2].m_id == 3
                && data.m_cellStyles[2].m_name == "_DATA";
        }
    }

void LocalDwgInterface::addCellStyleMap(const DRW_CellStyleMap& data)  {
        if (data.handle == 0xCF10u)
            readCellStyleMapSeen_ = data.parentHandle == 0xCF20u
                && data.m_cellStyles.size() == 1u
                && data.m_cellStyles.front().m_type == 2
                && data.m_cellStyles.front().m_hasData
                && data.m_cellStyles.front().m_id == 101
                && data.m_cellStyles.front().m_styleClass == 1
                && data.m_cellStyles.front().m_name
                    == "LOCAL_CUSTOM_CELL_STYLE"
                && data.m_cellStyles.front().m_backgroundColorCmc.m_rgb
                    == 0x00123456u
                && data.m_cellStyles.front().m_contentFormat.m_valueDataType
                    == 1
                && data.m_cellStyles.front().m_contentFormat.m_valueUnitType
                    == 1
                && data.m_cellStyles.front().m_contentFormat.m_cellAlignment
                    == 5;
    }

void LocalDwgInterface::addSpatialFilter(const DRW_SpatialFilter& data)  {
        if (data.handle == 0xD000u)
            readSpatialFilterSeen_ = data.parentHandle == 0xA601u
                && data.m_boundaryPoints.size() == 2
                && data.m_boundaryPoints[0].x == 1.0
                && data.m_boundaryPoints[1].y == 4.0
                && data.m_normal.z == 1.0
                && data.m_origin.x == 10.0
                && data.m_displayBoundary
                && data.m_clipFrontPlane
                && data.m_frontDistance == 5.0;
        if (data.handle == 0xD001u)
            readMalformedSpatialFilterSeen_ = true;
    }
}
