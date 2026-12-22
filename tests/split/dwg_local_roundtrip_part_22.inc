namespace {
void LocalDwgInterface::addGeoData(const DRW_GeoData& data)  {
        const bool expectedCivilTail = expectedVersion_ == DRW::AC1021
            || expectedVersion_ == DRW::AC1024;
        if (data.handle == 0xD100u)
            readGeoDataSeen_ = data.parentHandle == 0x17u
                && data.xDictHandle == 0xA601u
                && data.m_version == 1
                && data.m_hostBlockHandle == 0x17u
                && data.m_coordinatesType == 1
                && data.m_designPoint.x == 100.0
                && data.m_referencePoint.y == 20.0
                && data.m_horizontalUnitScale == 1.5
                && data.m_horizontalUnits == 2
                && data.m_coordinateSystemDefinition == "LOCAL_COORD_SYS"
                && data.m_geoRssTag == "LOCAL_GEO_TAG"
                && data.m_observationFromTag == "LOCAL_FROM"
                && data.m_observationToTag == "LOCAL_TO"
                && data.m_observationCoverageTag == "LOCAL_COVERAGE"
                && data.m_civilTail.m_present
                && data.m_civilTail.m_hasCivilData
                && (!expectedCivilTail
                    || (data.m_civilTail.m_scaleEstimationMethod == 3
                        && data.m_civilTail.m_northDirectionDegrees == 30.0
                        && std::abs(data.m_civilTail.m_northDirectionRadians
                                    - M_PI / 6.0) < 1e-14
                        && data.m_civilTail.m_userSpecifiedScaleFactor == 2.75
                        && data.m_civilTail.m_enableSeaLevelCorrection
                        && data.m_civilTail.m_seaLevelElevation == 123.5
                        && data.m_civilTail.m_coordinateProjectionRadius == 456.75))
                && data.m_points.empty() && data.m_faces.empty();
        if (data.handle == 0xD101u)
            readMalformedGeoDataSeen_ = true;
        if (data.handle == 0xD200u)
            readGeoDataV2Seen_ = data.parentHandle == 0x17u
                && data.xDictHandle == 0xA601u
                && data.m_version == 2
                && data.m_coordinatesType == 2
                && data.m_designPoint.x == 100.0
                && data.m_referencePoint.y == 20.0
                && data.m_horizontalUnitScale == 1.5
                && data.m_verticalUnitScale == 2.5
                && data.m_horizontalUnits == 2
                && data.m_verticalUnits == 3
                && data.m_scaleEstimationMethod == 1
                && data.m_userSpecifiedScaleFactor == 1.25
                && data.m_enableSeaLevelCorrection
                && data.m_seaLevelElevation == 4.5
                && data.m_coordinateProjectionRadius == 6.5
                && data.m_coordinateSystemDefinition == "LOCAL_COORD_SYS_V2"
                && data.m_geoRssTag == "LOCAL_GEO_TAG_V2"
                && data.m_observationFromTag == "LOCAL_FROM_V2"
                && data.m_observationToTag == "LOCAL_TO_V2"
                && data.m_observationCoverageTag == "LOCAL_COVERAGE_V2"
                && data.m_civilTail.m_present == expectedCivilTail
                && (!expectedCivilTail
                    || (data.m_civilTail.m_hasCivilData
                        && data.m_civilTail.m_northDirectionDegrees == 45.0
                        && data.m_civilTail.m_northDirectionRadians == M_PI / 4.0
                        && data.m_civilTail.m_scaleEstimationMethod == 2
                        && data.m_civilTail.m_userSpecifiedScaleFactor == 3.75
                        && !data.m_civilTail.m_enableSeaLevelCorrection
                        && data.m_civilTail.m_seaLevelElevation == 321.5
                        && data.m_civilTail.m_coordinateProjectionRadius == 654.25))
                && data.m_points.empty() && data.m_faces.empty();
    }

void LocalDwgInterface::linkUnderlay(const DRW_UnderlayDefinition* data)  {
        if (data == nullptr)
            return;
        if (data->handle == 0xD300u)
            readPdfUnderlaySeen_ = data->kind == DRW_UnderlayDefinition::PDF
                && data->parentHandle == 0xA601u
                && data->filename == "LOCAL_PDF.pdf"
                && data->sheetName == "LOCAL_PDF_SHEET";
        if (data->handle == 0xD400u)
            readDgnUnderlaySeen_ = data->kind == DRW_UnderlayDefinition::DGN
                && data->parentHandle == 0xA601u
                && data->filename == "LOCAL_DGN.dgn"
                && data->sheetName == "LOCAL_DGN_SHEET";
        if (data->handle == 0xD500u)
            readDwfUnderlaySeen_ = data->kind == DRW_UnderlayDefinition::DWF
                && data->parentHandle == 0xA601u
                && data->filename == "LOCAL_DWF.dwf"
                && data->sheetName == "LOCAL_DWF_SHEET";
    }

void LocalDwgInterface::addPointCloudDef(const DRW_PointCloudDef& data)  {
        if (data.handle == 0xD600u)
            readPointCloudDefinitionSeen_ =
                data.m_kind == DRW_PointCloudDef::Definition
                && data.parentHandle == 0xA601u
                && data.m_classVersion == 2
                && data.m_sourceFilename == "LOCAL_POINTCLOUD.rcs"
                && data.m_isLoaded
                && data.m_pointCount == 1234
                && data.m_extentsMin.x == -1.0
                && data.m_extentsMax.z == 30.0;
        if (data.handle == 0xD601u)
            readPointCloudDefinitionExSeen_ =
                data.m_kind == DRW_PointCloudDef::DefinitionEx
                && data.parentHandle == 0xA601u
                && data.m_classVersion == 2
                && data.m_sourceFilename == "LOCAL_POINTCLOUD_EX.rcs"
                && data.m_pointCount == 5678;
        if (data.handle == 0xD602u)
            readPointCloudReactorSeen_ =
                data.m_kind == DRW_PointCloudDef::Reactor
                && data.parentHandle == 0xD600u
                && data.m_classVersion == 2;
        if (data.handle == 0xD603u)
            readPointCloudReactorExSeen_ =
                data.m_kind == DRW_PointCloudDef::ReactorEx
                && data.parentHandle == 0xD601u
                && data.m_classVersion == 2;
        if (data.handle == 0xD604u)
            readMalformedPointCloudSeen_ = true;
    }

void LocalDwgInterface::addPointCloudColorMap(const DRW_PointCloudColorMap& data)  {
        if (data.handle == 0xD800u)
            readPointCloudColorMapSeen_ =
                data.parentHandle == 0xA601u
                && data.m_classVersion == 1
                && data.m_defaultIntensityColorScheme == "LOCAL_INTENSITY"
                && data.m_defaultElevationColorScheme == "LOCAL_ELEVATION"
                && data.m_defaultClassificationColorScheme
                    == "LOCAL_CLASSIFICATION"
                && data.m_colorRampCount == 1
                && data.m_colorRamps.size() == 1
                && data.m_colorRamps.front().m_classVersion == 2
                && data.m_colorRamps.front().m_rampCount == 2
                && data.m_colorRamps.front().m_colorSchemes.size() == 2
                && data.m_colorRamps.front().m_colorSchemes[0]
                    == "LOCAL_RAMP_LOW"
                && data.m_classificationColorRampCount == 1
                && data.m_classificationColorRamps.size() == 1
                && data.m_classificationColorRamps.front().m_rampCount == 1
                && data.m_classificationColorRamps.front().m_colorSchemes[0]
                    == "LOCAL_CLASS_A";
        if (data.handle == 0xD801u)
            readMalformedPointCloudColorMapSeen_ = true;
    }

void LocalDwgInterface::addNavisworksModelDef(const DRW_NavisworksModelDef& data)  {
        if (data.handle == 0xD900u)
            readNavisworksModelDefSeen_ =
                data.parentHandle == 0xA601u
                && data.m_flags == 3
                && data.m_path == "LOCAL_NAVISWORKS.nwd"
                && data.m_status
                && data.m_minExtent.x == -4.0
                && data.m_maxExtent.z == 60.0
                && data.m_hostDrawingVisibility;
        if (data.handle == 0xD901u)
            readMalformedNavisworksModelDefSeen_ = true;
    }

void LocalDwgInterface::addSunStudy(const DRW_SunStudy& data)  {
        if (data.handle == 0xDA00u)
            readSunStudySeen_ = data.parentHandle == 0xA601u
                && data.m_classVersion == 1
                && data.m_setupName == "LOCAL_SUNSTUDY"
                && data.m_description == "LOCAL_SUN_DESC"
                && data.m_sheetSetName == "LOCAL_SHEETSET"
                && data.m_sheetSubsetName == "LOCAL_SUBSET"
                && data.m_outputType == 0
                && data.m_useSubset
                && data.m_selectDatesFromCalendar
                && data.m_selectRangeOfDates
                && data.m_startTime == 10
                && data.m_endTime == 20
                && data.m_interval == 5
                && data.m_shadePlotType == 2
                && data.m_viewportCount == 3
                && data.m_rowCount == 4
                && data.m_columnCount == 5
                && data.m_spacing == 1.5
                && data.m_dates.size() == 1
                && data.m_dates.front().m_julianDay == 2451545
                && data.m_dates.front().m_milliseconds == 3600000
                && data.m_hours.size() == 3
                && data.m_hours[0] && !data.m_hours[1] && data.m_hours[2]
                && data.m_pageSetupWizardHandle == 0xA603u
                && data.m_viewHandle == 0xA700u
                && data.m_visualStyleHandle == 0xC000u
                && data.m_textStyleHandle == 0xA800u;
        if (data.handle == 0xDA01u)
            readMalformedSunStudySeen_ = true;
    }

void LocalDwgInterface::addMotionPath(const DRW_MotionPath& data)  {
        if (data.handle == 0xDB00u)
            readMotionPathSeen_ = data.parentHandle == 0xA601u
                && data.m_classVersion == 2
                && data.m_cameraPathHandle == 0xD925u
                && data.m_targetPathHandle == 0xD926u
                && data.m_viewTableHandle == 0xA700u
                && data.m_frames == 120
                && data.m_frameRate == 30
                && data.m_cornerDeceleration;
        if (data.handle == 0xDB01u)
            readMalformedMotionPathSeen_ = true;
    }

void LocalDwgInterface::addCurvePath(const DRW_CurvePath& data)  {
        if (data.handle == 0xDC00u)
            readCurvePathSeen_ = data.parentHandle == 0xA601u
                && data.m_classVersion == 2
                && data.m_entityHandle != 0;
        if (data.handle == 0xDC01u)
            readMalformedCurvePathSeen_ = true;
    }

void LocalDwgInterface::addPointPath(const DRW_PointPath& data)  {
        if (data.handle == 0xDD00u)
            readPointPathSeen_ = data.parentHandle == 0xA601u
                && data.m_classVersion == 3
                && data.m_point.x == 7.0
                && data.m_point.y == 8.0
                && data.m_point.z == 9.0;
        if (data.handle == 0xDD01u)
            readMalformedPointPathSeen_ = true;
    }

void LocalDwgInterface::addObjectPtr(const DRW_ObjectPtr& data)  {
        if (data.handle == 0xDE00u)
            readObjectPtrSeen_ = data.parentHandle == 0xA601u;
        if (data.handle == 0xDE01u)
            readMalformedObjectPtrSeen_ = true;
    }

void LocalDwgInterface::addPartialViewingIndex(const DRW_PartialViewingIndex& data)  {
        if (data.handle == 0xDF00u)
            readPartialViewingIndexSeen_ = data.parentHandle == 0xA601u
                && data.m_entryCount == 2
                && data.m_hasEntries
                && data.m_entries.size() == 2
                && data.m_entries[0].extentsMin.x == -1.0
                && data.m_entries[0].extentsMax.z == 30.0
                && data.m_entries[0].objectHandle != 0
                && data.m_entries[1].extentsMin.x == 40.0
                && data.m_entries[1].extentsMax.z == 90.0
                && data.m_entries[1].objectHandle == 0xD925u;
        if (data.handle == 0xDF01u)
            readMalformedPartialViewingIndexSeen_ = true;
    }

void LocalDwgInterface::addBackground(const DRW_Background& data)  {
        if (data.handle == 0xE000u)
            readSolidBackgroundSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_Background::Solid
                && data.m_classVersion == 1
                && data.m_solidColor == static_cast<int>(0xC2010203u);
        if (data.handle == 0xE100u)
            readGradientBackgroundSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_Background::Gradient
                && data.m_classVersion == 1
                && data.m_colorTop == static_cast<int>(0xC2101112u)
                && data.m_colorMiddle == static_cast<int>(0xC2202122u)
                && data.m_colorBottom == static_cast<int>(0xC2303132u)
                && data.m_horizon == 0.1
                && data.m_height == 0.2
                && data.m_rotation == 0.3;
        if (data.handle == 0xE200u)
            readGroundPlaneBackgroundSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_Background::GroundPlane
                && data.m_classVersion == 1
                && data.m_colorSkyZenith == static_cast<int>(0xC2404142u)
                && data.m_colorSkyHorizon == static_cast<int>(0xC2505152u)
                && data.m_colorUndergroundHorizon == static_cast<int>(0xC2606162u)
                && data.m_colorUndergroundAzimuth == static_cast<int>(0xC2707172u)
                && data.m_colorNear == static_cast<int>(0xC2808182u)
                && data.m_colorFar == static_cast<int>(0xC2909192u);
        if (data.handle == 0xE300u)
            readImageBackgroundSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_Background::Image
                && data.m_classVersion == 1
                && data.m_fileName == "LOCAL_BACKGROUND_IMAGE.png"
                && data.m_fitToScreen && data.m_maintainAspect
                && !data.m_useTiling
                && data.m_offset.x == 1.0 && data.m_offset.y == 2.0
                && data.m_scale.x == 3.0 && data.m_scale.y == 4.0;
        if (data.handle == 0xE400u)
            readIblBackgroundSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_Background::Ibl
                && data.m_classVersion == 1
                && data.m_iblName == "LOCAL_IBL"
                && data.m_enabled && data.m_displayImage
                && data.m_rotation == 0.4
                && data.m_secondaryBackgroundHandle == 0xE300u;
        if (data.handle == 0xE500u)
            readSkylightBackgroundSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_Background::Skylight
                && data.m_classVersion == 1
                && data.m_sunHandle == 0xDA00u;
        if (data.handle == 0xE600u)
            readMalformedBackgroundSeen_ = true;
    }

void LocalDwgInterface::addSection(const DRW_Section& data)  {
        if (data.handle == 0xE700u)
            readSectionManagerSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_Section::Manager
                && data.m_isLive
                && data.m_sectionHandles.size() == 1
                && data.m_sectionHandles.front() == 0xE800u;
        if (data.handle == 0xE800u)
            readSectionSettingsSeen_ = data.parentHandle == 0xA601u
                && data.m_kind == DRW_Section::Settings
                && data.m_currentType == 1
                && data.m_types.size() == 1
                && data.m_types.front().m_type == 2
                && data.m_types.front().m_generation == 3
                && data.m_types.front().m_sourceHandles.size() == 1
                && data.m_types.front().m_sourceHandles.front() != 0
                && data.m_types.front().m_destinationBlockHandle == 0x17u
                && data.m_types.front().m_destinationFile == "LOCAL_SECTION.dwg"
                && data.m_types.front().m_geometry.size() == 1
                && data.m_types.front().m_geometry.front().m_numGeometries == 1
                && data.m_types.front().m_geometry.front().m_color == 6
                && data.m_types.front().m_geometry.front().m_layer == "LOCAL_LAYER"
                && data.m_types.front().m_geometry.front().m_hatchScale == 1.25;
        if (data.handle == 0xE900u)
            readMalformedSectionSeen_ = true;
    }

void LocalDwgInterface::addTvDeviceProperties(const DRW_TvDeviceProperties& data)  {
        if (data.handle == 0xEA00u)
            readTvDevicePropertiesSeen_ = data.parentHandle == 0xA601u
                && data.flags == 1
                && data.maxRegenThreads == 2
                && data.useLutPalette == 3
                && data.alternateHighlight == 4
                && data.alternateHighlightColor == 5
                && data.geometryShaderUsage == 6
                && data.blendingMode == 7
                && data.antialiasingLevel == 0.25
                && data.valueBd2 == 0.75;
        if (data.handle == 0xEA01u)
            readMalformedTvDevicePropertiesSeen_ = true;
    }

void LocalDwgInterface::addVxControl(const DRW_VxControl& data)  {
        if (data.handle == 0xEB00u)
            readVxControlSeen_ = data.parentHandle == 0xA601u
                && (expectedVersion_ <= DRW::AC1018
                    ? (data.classVersion == 0 && data.flags == 0
                       && data.recordHandles.empty())
                    : (data.classVersion == 8 && data.flags == 9
                       && data.recordHandles.size() == 1
                       && data.recordHandles.front() != 0));
        if (data.handle == 0xEB01u)
            readMalformedVxControlSeen_ = true;
    }

void LocalDwgInterface::addVxTableRecord(const DRW_VxTableRecord& data)  {
        if (data.handle == 0xEC00u)
            readVxTableRecordSeen_ = data.parentHandle == 0xA601u
                && (expectedVersion_ <= DRW::AC1018
                    ? (data.classVersion == 0 && data.flags == 0
                       && data.name.empty())
                    : (data.classVersion == 10 && data.flags == 11
                       && data.name == "LOCAL_VX_RECORD"));
        if (data.handle == 0xEC01u)
            readMalformedVxTableRecordSeen_ = true;
    }

void LocalDwgInterface::addAttDef(const DRW_Attdef& data)  {
        if (data.tag == "LOCAL_ANNOTATIVE_ATTDEF") {
            readOuterAnnotativeAttdefSeen_ = data.prompt
                    == "LOCAL_ANNOTATIVE_PROMPT"
                && data.text == "LOCAL_ATTDEF_VALUE"
                && data.attVersion == 1
                && data.m_attributeType == 4
                && data.mtext != nullptr
                && data.mtext->text == "LOCAL_ATTDEF_MTEXT"
                && data.m_r2018OuterAnnotativeData
                    == std::vector<std::uint8_t>{0xA5u, 0x5Au, 0xC3u, 0x3Cu}
                && data.m_r2018OuterAnnotativeUnknown == 0u
                && data.m_r2018OuterAnnotativeAppHandle
                    == expectedOuterAnnotativeAppIdHandle_
                && data.m_r2018OuterAnnotativeAppIdName
                    == "LOCAL_ANNOTATIVE_APP"
                && data.m_fieldLength == 293
                && data.attribFlags == 2u
                && data.lockPosition
                && data.styleH.ref != 0u;
            if (!readOuterAnnotativeAttdefSeen_)
                std::cerr << "R2018 ATTDEF readback: prompt=" << data.prompt
                          << " text=" << data.text << " attVersion="
                          << static_cast<unsigned>(data.attVersion)
                          << " type="
                          << static_cast<unsigned>(data.m_attributeType)
                          << " dataSize="
                          << data.m_r2018OuterAnnotativeData.size()
                          << " appHandle=0x" << std::hex
                          << data.m_r2018OuterAnnotativeAppHandle << std::dec
                          << " appName="
                          << data.m_r2018OuterAnnotativeAppIdName
                          << " flags="
                          << static_cast<unsigned>(data.attribFlags)
                          << " lock=" << data.lockPosition
                          << " style=0x" << std::hex << data.styleH.ref
                          << std::dec << " mtext="
                          << (data.mtext ? data.mtext->text : "<null>")
                          << "\n";
        }
        dx_iface::addAttDef(data);
    }

void LocalDwgInterface::addInsert(const DRW_Insert& data)  {
        readInsertSeen_ = true;
        const bool ordinaryAttributes = data.attlist.size()
                == (expectedVersion_ >= DRW::AC1032 ? 3u : 2u)
            && data.attlist.front() != nullptr
            && data.attlist.front()->tag == "LOCAL_TAG"
            && data.attlist.front()->text == "LOCAL_VALUE"
            && data.attlist[1] != nullptr
            && data.attlist[1]->tag == "LOCAL_HIDDEN_ZERO_HEIGHT"
            && data.attlist[1]->text == "LOCAL_ZERO_VALUE"
            && data.attlist[1]->height == 0.0
            && (data.attlist[1]->attribFlags & 1u) != 0;
        bool outerAnnotativeAttribute = expectedVersion_ < DRW::AC1032;
        if (expectedVersion_ >= DRW::AC1032 && data.attlist.size() == 3u
            && data.attlist[2] != nullptr) {
            const DRW_Attrib& attribute = *data.attlist[2];
            outerAnnotativeAttribute = attribute.tag == "LOCAL_ANNOTATIVE_ATTRIB"
                && attribute.text == "LOCAL_ATTRIB_VALUE"
                && attribute.attVersion == 1
                && attribute.m_attributeType == 2
                && attribute.mtext != nullptr
                && attribute.mtext->text == "LOCAL_ATTRIB_MTEXT"
                && attribute.m_r2018OuterAnnotativeData
                    == std::vector<std::uint8_t>{0x11u, 0x22u, 0x44u}
                && attribute.m_r2018OuterAnnotativeUnknown == 0u
                && attribute.m_r2018OuterAnnotativeAppHandle
                    == expectedOuterAnnotativeAppIdHandle_
                && attribute.m_r2018OuterAnnotativeAppIdName
                    == "LOCAL_ANNOTATIVE_APP"
                && attribute.m_fieldLength == 293
                && attribute.attribFlags == 4u
                && attribute.lockPosition
                && attribute.styleH.ref != 0u;
            if (!outerAnnotativeAttribute)
                std::cerr << "R2018 ATTRIB readback: tag=" << attribute.tag
                          << " text=" << attribute.text << " attVersion="
                          << static_cast<unsigned>(attribute.attVersion)
                          << " type="
                          << static_cast<unsigned>(attribute.m_attributeType)
                          << " dataSize="
                          << attribute.m_r2018OuterAnnotativeData.size()
                          << " appHandle=0x" << std::hex
                          << attribute.m_r2018OuterAnnotativeAppHandle << std::dec
                          << " appName="
                          << attribute.m_r2018OuterAnnotativeAppIdName
                          << " flags="
                          << static_cast<unsigned>(attribute.attribFlags)
                          << " lock=" << attribute.lockPosition
                          << " style=0x" << std::hex << attribute.styleH.ref
                          << std::dec << " mtext="
                          << (attribute.mtext ? attribute.mtext->text : "<null>")
                          << "\n";
        }
        readAttribSeen_ = ordinaryAttributes && outerAnnotativeAttribute;
        dx_iface::addInsert(data);
    }

bool LocalDwgInterface::wroteLine() const { return wroteLine_; }

bool LocalDwgInterface::wroteSimpleEntities() const {
        return wrotePoint_ && wroteCircle_ && wroteArc_ && wrotePolyline_
            && wroteText_ && wroteMText_ && wroteEllipse_ && wroteTrace_
            && wroteSolid_ && wrote3dFace_ && wroteRay_ && wroteXline_
            && wrote3dLine_;
    }

bool LocalDwgInterface::wroteAdvancedEntities() const {
        return wroteOldPolyline_ && wroteWcsMeshPolyline_
            && wroteSpline_ && wroteHelix_;
    }

bool LocalDwgInterface::wroteOldPolyline() const { return wroteOldPolyline_; }

bool LocalDwgInterface::wroteStagingGrowthPolyline() const {
        return wroteStagingGrowthPolyline_;
    }

bool LocalDwgInterface::wroteSpline() const { return wroteSpline_; }

bool LocalDwgInterface::wroteHelix() const { return wroteHelix_; }

bool LocalDwgInterface::readSplineR2013Fields() const { return readSplineR2013Fields_; }

bool LocalDwgInterface::rejectedMalformedHelix() const { return rejectedMalformedHelix_; }

bool LocalDwgInterface::wroteCamera() const { return wroteCamera_; }

bool LocalDwgInterface::rejectedMalformedCamera() const { return rejectedMalformedCamera_; }

bool LocalDwgInterface::wroteGeoPositionMarker() const { return wroteGeoPositionMarker_; }

bool LocalDwgInterface::rejectedMalformedGeoPositionMarker() const {
        return rejectedMalformedGeoPositionMarker_;
    }

bool LocalDwgInterface::wrotePointCloud() const { return wrotePointCloud_; }

bool LocalDwgInterface::wrotePointCloudEx() const { return wrotePointCloudEx_; }

bool LocalDwgInterface::rejectedMalformedPointCloudEntity() const {
        return rejectedMalformedPointCloudEntity_;
    }

bool LocalDwgInterface::rejectedMalformedPointCloudEx() const {
        return rejectedMalformedPointCloudEx_;
    }

bool LocalDwgInterface::wroteHatch() const { return wroteHatch_; }

bool LocalDwgInterface::wroteLeader() const { return wroteLeader_; }

bool LocalDwgInterface::wroteVport() const { return wroteVport_; }

bool LocalDwgInterface::wroteTolerance() const { return wroteTolerance_; }

bool LocalDwgInterface::rejectedMalformedTolerance() const {
        return rejectedMalformedTolerance_;
    }

bool LocalDwgInterface::wroteRText() const { return wroteRText_; }

bool LocalDwgInterface::wroteArcAlignedText() const { return wroteArcAlignedText_; }

bool LocalDwgInterface::rejectedMalformedRText() const { return rejectedMalformedRText_; }

bool LocalDwgInterface::rejectedMalformedArcAlignedText() const {
        return rejectedMalformedArcAlignedText_;
    }

bool LocalDwgInterface::wroteDimensionAssociation() const {
        return wroteDimensionAssociation_;
    }

bool LocalDwgInterface::wroteEvaluationGraph() const { return wroteEvaluationGraph_; }

bool LocalDwgInterface::rejectedMalformedDimensionAssociation() const {
        return rejectedMalformedDimensionAssociation_;
    }

bool LocalDwgInterface::rejectedMalformedEvaluationGraph() const {
        return rejectedMalformedEvaluationGraph_;
    }

bool LocalDwgInterface::wroteBlockRepresentationData() const {
        return wroteBlockRepresentationData_;
    }

bool LocalDwgInterface::rejectedMalformedBlockRepresentationData() const {
        return rejectedMalformedBlockRepresentationData_;
    }

bool LocalDwgInterface::wroteBlock() const {
        return wroteBlock_ && wroteBlockPolyline_ && wroteBlockContent_;
    }

bool LocalDwgInterface::wroteOuterAnnotativeAttdef() const {
        return wroteOuterAnnotativeAttdef_;
    }

bool LocalDwgInterface::outerAnnotativeAttdefSourceHandlePreserved() const {
        return outerAnnotativeAttdefSourceHandlePreserved_;
    }

bool LocalDwgInterface::wroteLineAfterOuterAnnotativeAttdef() const {
        return wroteLineAfterOuterAnnotativeAttdef_;
    }

bool LocalDwgInterface::outerAnnotativeAppIdRegistered() const {
        return registeredOuterAnnotativeAppId_;
    }

std::uint32_t LocalDwgInterface::outerAnnotativeAppIdHandle() const {
        return outerAnnotativeAppIdHandle_;
    }

bool LocalDwgInterface::outerAnnotativeAttribSourceHandlePreserved() const {
        return outerAnnotativeAttribSourceHandlePreserved_;
    }

bool LocalDwgInterface::wroteInsert() const { return wroteInsert_; }

bool LocalDwgInterface::wroteAttrib() const { return wroteAttrib_; }

bool LocalDwgInterface::wroteGroup() const { return wroteGroup_; }

bool LocalDwgInterface::wroteObjectSet() const {
        return wroteDictionary_ && wroteLayoutDictionary_
            && wrotePlotSettingsDictionary_
            && wroteXRecord_ && wrotePlotSettings_
            && wroteLayout_ && wroteMLineStyle_ && wroteMLeaderStyle_
            && wroteDictionaryVar_ && wroteDictionaryWithDefault_
            && wroteSortEntsTable_ && wroteFieldList_ && wroteField_
            && wroteRasterVariables_ && wroteWipeoutVariables_
            && wroteVisualStyle_ && wroteRenderSettings_
            && wroteRenderEnvironment_ && wroteRenderGlobal_
            && wroteRenderEntry_ && wroteRenderRapid_ && wroteRenderMental_
            && (expectedVersion_ > DRW::AC1018 || wroteMaterial_)
            && (wroteDbColor_ || rejectedUnsupportedDbColor_)
            && wroteLightList_
            && wroteScale_
            && wroteIDBuffer_
            && wroteLayerIndex_
            && wroteSpatialIndex_
            && (wroteTableStyle_ || rejectedUnsupportedTableStyle_)
            && (wroteCellStyleMap_ || rejectedUnsupportedCellStyleMap_)
            && wroteSpatialFilter_
            && wroteGeoData_
            && wroteGeoDataV2_
            && wrotePdfUnderlay_
            && wroteDgnUnderlay_
            && wroteDwfUnderlay_
            && wrotePointCloudDefinition_
            && wrotePointCloudDefinitionEx_
            && wrotePointCloudReactor_
            && wrotePointCloudReactorEx_
            && wrotePointCloudColorMap_
            && wroteNavisworksModelDef_
            && wroteSunStudy_
            && wroteMotionPath_
            && wroteCurvePath_
            && wrotePointPath_
            && wroteObjectPtr_
            && wrotePartialViewingIndex_
            && wroteSolidBackground_
            && wroteGradientBackground_
            && wroteGroundPlaneBackground_
            && wroteImageBackground_
            && wroteIblBackground_
            && wroteSkylightBackground_
            && (wroteSectionManager_ || rejectedUnsupportedSection_)
            && (wroteSectionSettings_ || rejectedUnsupportedSection_)
            && (wroteDimensionAssociation_
                || expectedVersion_ < DRW::AC1021)
            && (wroteEvaluationGraph_ || expectedVersion_ < DRW::AC1021)
            && wroteBlockRepresentationData_
            && wroteTvDeviceProperties_
            && wroteVxControl_
            && wroteVxTableRecord_
            && wroteGroup_;
    }

void LocalDwgInterface::printObjectSetFailures() const {
        const std::vector<std::pair<const char*, bool>> checks {
            {"dictionary", wroteDictionary_}, {"xrecord", wroteXRecord_},
            {"layout-dictionary", wroteLayoutDictionary_},
            {"plotsettings-dictionary", wrotePlotSettingsDictionary_},
            {"plotsettings", wrotePlotSettings_}, {"layout", wroteLayout_},
            {"mlinestyle", wroteMLineStyle_}, {"mleaderstyle", wroteMLeaderStyle_},
            {"dictionaryvar", wroteDictionaryVar_},
            {"dictionary-with-default", wroteDictionaryWithDefault_},
            {"sortents", wroteSortEntsTable_}, {"fieldlist", wroteFieldList_},
            {"field", wroteField_}, {"rastervariables", wroteRasterVariables_},
            {"wipeoutvariables", wroteWipeoutVariables_},
            {"visualstyle", wroteVisualStyle_},
            {"rendersettings", wroteRenderSettings_},
            {"render-environment", wroteRenderEnvironment_},
            {"render-global", wroteRenderGlobal_}, {"render-entry", wroteRenderEntry_},
            {"render-rapid", wroteRenderRapid_}, {"render-mental", wroteRenderMental_},
            {"material", wroteMaterial_},
            {"dbcolor", wroteDbColor_ || rejectedUnsupportedDbColor_},
            {"lightlist", wroteLightList_}, {"scale", wroteScale_},
            {"idbuffer", wroteIDBuffer_}, {"layer-index", wroteLayerIndex_},
            {"spatial-index", wroteSpatialIndex_},
            {"tablestyle", wroteTableStyle_ || rejectedUnsupportedTableStyle_},
            {"cellstylemap", wroteCellStyleMap_
                || rejectedUnsupportedCellStyleMap_},
            {"spatial-filter", wroteSpatialFilter_}, {"geodata", wroteGeoData_},
            {"geodata-v2", wroteGeoDataV2_}, {"pdf-underlay", wrotePdfUnderlay_},
            {"dgn-underlay", wroteDgnUnderlay_}, {"dwf-underlay", wroteDwfUnderlay_},
            {"pointcloud-definition", wrotePointCloudDefinition_},
            {"pointcloud-definition-ex", wrotePointCloudDefinitionEx_},
            {"pointcloud-reactor", wrotePointCloudReactor_},
            {"pointcloud-reactor-ex", wrotePointCloudReactorEx_},
            {"pointcloud-colormap", wrotePointCloudColorMap_},
            {"navisworks-model", wroteNavisworksModelDef_},
            {"sunstudy", wroteSunStudy_}, {"motionpath", wroteMotionPath_},
            {"curvepath", wroteCurvePath_}, {"pointpath", wrotePointPath_},
            {"objectptr", wroteObjectPtr_},
            {"partial-viewing-index", wrotePartialViewingIndex_},
            {"solid-background", wroteSolidBackground_},
            {"gradient-background", wroteGradientBackground_},
            {"groundplane-background", wroteGroundPlaneBackground_},
            {"image-background", wroteImageBackground_},
            {"ibl-background", wroteIblBackground_},
            {"skylight-background", wroteSkylightBackground_},
            {"section-manager", wroteSectionManager_
                || (expectedVersion_ < DRW::AC1021 && rejectedUnsupportedSection_)},
            {"section-settings", wroteSectionSettings_
                || (expectedVersion_ < DRW::AC1021 && rejectedUnsupportedSection_)},
            {"dimension-association", wroteDimensionAssociation_
                || expectedVersion_ < DRW::AC1021},
            {"evaluation-graph", wroteEvaluationGraph_
                || expectedVersion_ < DRW::AC1021},
            {"block-representation", wroteBlockRepresentationData_},
            {"tvdeviceproperties", wroteTvDeviceProperties_},
            {"vxcontrol", wroteVxControl_}, {"vxtablerecord", wroteVxTableRecord_},
            {"group", wroteGroup_},
        };
        for (const auto& check : checks) {
            if (!check.second)
                std::cerr << "unwritten object-set item: " << check.first << '\n';
        }
    }

bool LocalDwgInterface::rejectedMalformedObject() const { return rejectedMalformedObject_; }

bool LocalDwgInterface::rejectedMalformedStyle() const { return rejectedMalformedStyle_; }

bool LocalDwgInterface::rejectedUnmappedMLineStyleCmc() const {
        return rejectedUnmappedMLineStyleCmc_;
    }

bool LocalDwgInterface::rejectedMalformedMLeaderStyle() const {
        return rejectedMalformedMLeaderStyle_;
    }

bool LocalDwgInterface::rejectedMalformedDictionaryVar() const {
        return rejectedMalformedDictionaryVar_;
    }

bool LocalDwgInterface::rejectedMalformedDictionaryWithDefault() const {
        return rejectedMalformedDictionaryWithDefault_;
    }

bool LocalDwgInterface::rejectedMalformedSortEntsTable() const {
        return rejectedMalformedSortEntsTable_;
    }

bool LocalDwgInterface::rejectedMalformedFieldList() const { return rejectedMalformedFieldList_; }

bool LocalDwgInterface::rejectedMalformedField() const { return rejectedMalformedField_; }

bool LocalDwgInterface::rejectedMalformedRasterVariables() const {
        return rejectedMalformedRasterVariables_;
    }

bool LocalDwgInterface::rasterDomainRetriesSucceeded() const {
        return rasterDomainRetriesSucceeded_;
    }

bool LocalDwgInterface::rejectedMalformedWipeoutVariables() const {
        return rejectedMalformedWipeoutVariables_;
    }

bool LocalDwgInterface::rejectedMalformedVisualStyle() const {
        return rejectedMalformedVisualStyle_;
    }

bool LocalDwgInterface::rejectedMalformedRenderSettings() const {
        return rejectedMalformedRenderSettings_;
    }

bool LocalDwgInterface::rejectedMalformedRenderEnvironment() const {
        return rejectedMalformedRenderEnvironment_;
    }

bool LocalDwgInterface::rejectedMalformedRenderGlobal() const {
        return rejectedMalformedRenderGlobal_;
    }

bool LocalDwgInterface::rejectedMalformedRenderEntry() const {
        return rejectedMalformedRenderEntry_;
    }

bool LocalDwgInterface::rejectedMalformedRenderRapid() const {
        return rejectedMalformedRenderRapid_;
    }

bool LocalDwgInterface::rejectedMalformedRenderMental() const {
        return rejectedMalformedRenderMental_;
    }

bool LocalDwgInterface::rejectedMalformedMaterial() const { return rejectedMalformedMaterial_; }

bool LocalDwgInterface::rejectedUnsupportedDbColor() const { return rejectedUnsupportedDbColor_; }

bool LocalDwgInterface::rejectedMalformedDbColor() const { return rejectedMalformedDbColor_; }

bool LocalDwgInterface::wroteDbColor() const { return wroteDbColor_; }

bool LocalDwgInterface::rejectedMalformedLightList() const { return rejectedMalformedLightList_; }

bool LocalDwgInterface::rejectedMalformedScale() const { return rejectedMalformedScale_; }

bool LocalDwgInterface::rejectedMalformedIDBuffer() const { return rejectedMalformedIDBuffer_; }

bool LocalDwgInterface::rejectedMalformedLayerIndex() const { return rejectedMalformedLayerIndex_; }

bool LocalDwgInterface::rejectedMalformedSpatialIndex() const { return rejectedMalformedSpatialIndex_; }

bool LocalDwgInterface::wroteTableStyle() const { return wroteTableStyle_; }

bool LocalDwgInterface::wroteCellStyleMap() const { return wroteCellStyleMap_; }

bool LocalDwgInterface::rejectedUnsupportedCellStyleMap() const {
        return rejectedUnsupportedCellStyleMap_;
    }

bool LocalDwgInterface::rejectedMalformedCellStyleMap() const {
        return rejectedMalformedCellStyleMap_;
    }

bool LocalDwgInterface::rejectedMalformedCellStyleMapGraph() const {
        return rejectedMalformedCellStyleMapGraph_;
    }

bool LocalDwgInterface::rejectedMalformedTableStyle() const { return rejectedMalformedTableStyle_; }

bool LocalDwgInterface::rejectedUnsupportedTableStyleColor() const {
        return rejectedUnsupportedTableStyleColor_;
    }

bool LocalDwgInterface::rejectedUnsupportedTableStyle() const { return rejectedUnsupportedTableStyle_; }

bool LocalDwgInterface::rejectedMalformedSpatialFilter() const { return rejectedMalformedSpatialFilter_; }

bool LocalDwgInterface::wroteGeoData() const { return wroteGeoData_; }

bool LocalDwgInterface::rejectedMalformedGeoData() const { return rejectedMalformedGeoData_; }

bool LocalDwgInterface::wroteGeoDataV2() const { return wroteGeoDataV2_; }

bool LocalDwgInterface::geoDataV2DomainRetrySucceeded() const {
        return geoDataV2DomainRetrySucceeded_;
    }

bool LocalDwgInterface::rejectedMalformedUnderlay() const { return rejectedMalformedUnderlay_; }

bool LocalDwgInterface::wrotePdfUnderlay() const { return wrotePdfUnderlay_; }

bool LocalDwgInterface::wroteDgnUnderlay() const { return wroteDgnUnderlay_; }

bool LocalDwgInterface::wroteDwfUnderlay() const { return wroteDwfUnderlay_; }

bool LocalDwgInterface::wrotePointCloudDefinition() const { return wrotePointCloudDefinition_; }

bool LocalDwgInterface::wrotePointCloudDefinitionEx() const {
        return wrotePointCloudDefinitionEx_;
    }

bool LocalDwgInterface::wrotePointCloudReactor() const { return wrotePointCloudReactor_; }

bool LocalDwgInterface::wrotePointCloudReactorEx() const { return wrotePointCloudReactorEx_; }

bool LocalDwgInterface::rejectedMalformedPointCloud() const {
        return rejectedMalformedPointCloud_;
    }

bool LocalDwgInterface::wrotePointCloudColorMap() const { return wrotePointCloudColorMap_; }

bool LocalDwgInterface::rejectedMalformedPointCloudColorMap() const {
        return rejectedMalformedPointCloudColorMap_;
    }

bool LocalDwgInterface::wroteNavisworksModelDef() const { return wroteNavisworksModelDef_; }

bool LocalDwgInterface::rejectedMalformedNavisworksModelDef() const {
        return rejectedMalformedNavisworksModelDef_;
    }

bool LocalDwgInterface::wroteSunStudy() const { return wroteSunStudy_; }

bool LocalDwgInterface::rejectedMalformedSunStudy() const { return rejectedMalformedSunStudy_; }

bool LocalDwgInterface::wroteMotionPath() const { return wroteMotionPath_; }

bool LocalDwgInterface::rejectedMalformedMotionPath() const {
        return rejectedMalformedMotionPath_;
    }

bool LocalDwgInterface::wroteCurvePath() const { return wroteCurvePath_; }

bool LocalDwgInterface::rejectedMalformedCurvePath() const {
        return rejectedMalformedCurvePath_;
    }

bool LocalDwgInterface::wrotePointPath() const { return wrotePointPath_; }

bool LocalDwgInterface::rejectedMalformedPointPath() const {
        return rejectedMalformedPointPath_;
    }

bool LocalDwgInterface::wroteObjectPtr() const { return wroteObjectPtr_; }

bool LocalDwgInterface::rejectedMalformedObjectPtr() const {
        return rejectedMalformedObjectPtr_;
    }

bool LocalDwgInterface::wrotePartialViewingIndex() const { return wrotePartialViewingIndex_; }

bool LocalDwgInterface::rejectedMalformedPartialViewingIndex() const {
        return rejectedMalformedPartialViewingIndex_;
    }

bool LocalDwgInterface::rejectedMalformedBackground() const {
        return rejectedMalformedBackground_;
    }

bool LocalDwgInterface::wroteBackgrounds() const {
        return wroteSolidBackground_ && wroteGradientBackground_
            && wroteGroundPlaneBackground_ && wroteImageBackground_
            && wroteIblBackground_ && wroteSkylightBackground_;
    }

bool LocalDwgInterface::wroteSectionManager() const { return wroteSectionManager_; }

bool LocalDwgInterface::wroteSectionSettings() const { return wroteSectionSettings_; }

bool LocalDwgInterface::rejectedUnsupportedSection() const { return rejectedUnsupportedSection_; }

bool LocalDwgInterface::rejectedMalformedSection() const { return rejectedMalformedSection_; }

bool LocalDwgInterface::wroteTvDeviceProperties() const { return wroteTvDeviceProperties_; }

bool LocalDwgInterface::wroteVxControl() const { return wroteVxControl_; }

bool LocalDwgInterface::wroteVxTableRecord() const { return wroteVxTableRecord_; }

bool LocalDwgInterface::rejectedMalformedTvDeviceProperties() const {
        return rejectedMalformedTvDeviceProperties_;
    }

bool LocalDwgInterface::rejectedMalformedVxControl() const {
        return rejectedMalformedVxControl_;
    }

bool LocalDwgInterface::rejectedMalformedVxTableRecord() const {
        return rejectedMalformedVxTableRecord_;
    }

bool LocalDwgInterface::wroteImage() const { return wroteImage_; }

bool LocalDwgInterface::rejectedMalformedImage() const { return rejectedMalformedImage_; }

bool LocalDwgInterface::readLineSeen() const { return readLineSeen_; }

bool LocalDwgInterface::readSimpleEntitiesSeen() const {
        return readPointSeen_ && readCircleSeen_ && readArcSeen_
            && readPolylineSeen_ && readTextSeen_ && readMTextSeen_
            && readEllipseSeen_ && readTraceSeen_ && readSolidSeen_
            && read3dFaceSeen_ && readRaySeen_ && readXlineSeen_
            && read3dLineSeen_;
    }

bool LocalDwgInterface::readAdvancedEntitiesSeen() const {
        return readOldPolylineSeen_ && readWcsMeshPolylineSeen_
            && readSplineSeen_ && readHelixSeen_;
    }

bool LocalDwgInterface::readOldPolylineSeen() const { return readOldPolylineSeen_; }

bool LocalDwgInterface::readStagingGrowthPolylineSeen() const {
        return readStagingGrowthPolylineSeen_;
    }

const std::vector<std::vector<std::uint32_t>>&
    LocalDwgInterface::writtenPolylineHandleChains() const {
        return writtenPolylineHandleChains_;
    }

void LocalDwgInterface::setExpectedPolylineHandleChains(const std::vector<std::vector<std::uint32_t>>& chains) {
        expectedPolylineHandleChains_ = chains;
    }

bool LocalDwgInterface::readPolylineHandleChainsMatchExpected() const {
        if (expectedPolylineHandleChains_.empty()
            || readPolylineHandleChains_.size()
                   != expectedPolylineHandleChains_.size()) {
            return false;
        }
        auto expected = expectedPolylineHandleChains_;
        auto observed = readPolylineHandleChains_;
        std::sort(expected.begin(), expected.end());
        std::sort(observed.begin(), observed.end());
        return observed == expected;
    }

bool LocalDwgInterface::readPolylineFrameCoverageMatchesExpected() const {
        if (expectedPolylineHandleChains_.empty()
            || !readDwgFrameCoverageReportSeen_) {
            return false;
        }
        for (const auto& chain : expectedPolylineHandleChains_) {
            if (chain.size() < 3u)
                return false;
            for (const std::uint32_t handle : chain) {
                const DRW_DwgFramePublication* publication = nullptr;
                std::size_t publicationCount = 0u;
                for (const auto& candidate : readDwgFramePublications_) {
                    if (candidate.m_handle == handle) {
                        publication = &candidate;
                        ++publicationCount;
                    }
                }
                if (publicationCount != 1u || publication == nullptr
                    || !publication->m_hasSourceLocation
                    || !publication->m_isEntity
                    || publication->m_sourceOffsetSpace
                           == DRW_DwgFrameOffsetSpace::Unknown) {
                    return false;
                }

                const DRW_DwgFrameCoverageEntry* coverage = nullptr;
                std::size_t coverageCount = 0u;
                for (const auto& candidate :
                     readDwgFrameCoverageReport_.m_entries) {
                    if (candidate.m_handle == handle) {
                        coverage = &candidate;
                        ++coverageCount;
                    }
                }
                if (coverageCount != 1u || coverage == nullptr
                    || coverage->m_sourceOffset
                           != publication->m_sourceOffset
                    || coverage->m_sourceMapOrdinal
                           != publication->m_sourceMapOrdinal
                    || coverage->m_sourceOffsetSpace
                           != publication->m_sourceOffsetSpace
                    || coverage->m_disposition
                           != DRW_DwgFrameDisposition::Published
                    || coverage->m_publicationCount != 1u) {
                    return false;
                }
            }
        }
        return true;
    }

bool LocalDwgInterface::readSplineSeen() const { return readSplineSeen_; }

bool LocalDwgInterface::readHelixSeen() const { return readHelixSeen_; }

bool LocalDwgInterface::readCameraSeen() const { return readCameraSeen_; }

bool LocalDwgInterface::readGeoPositionMarkerSeen() const { return readGeoPositionMarkerSeen_; }

bool LocalDwgInterface::wroteShape() const { return wroteShape_; }

bool LocalDwgInterface::rejectedMalformedShape() const { return rejectedMalformedShape_; }

bool LocalDwgInterface::readShapeSeen() const { return readShapeSeen_; }

bool LocalDwgInterface::wroteMLine() const { return wroteMLine_; }

bool LocalDwgInterface::rejectedMalformedMLine() const { return rejectedMalformedMLine_; }

bool LocalDwgInterface::readMLineSeen() const { return readMLineSeen_; }

bool LocalDwgInterface::wroteLight() const { return wroteLight_; }

bool LocalDwgInterface::rejectedMalformedLight() const { return rejectedMalformedLight_; }

bool LocalDwgInterface::readLightSeen() const { return readLightSeen_; }

bool LocalDwgInterface::wroteMesh() const { return wroteMesh_; }

bool LocalDwgInterface::rejectedMalformedMesh() const { return rejectedMalformedMesh_; }

bool LocalDwgInterface::readMeshSeen() const { return readMeshSeen_; }

bool LocalDwgInterface::wroteWipeout() const { return wroteWipeout_; }

bool LocalDwgInterface::rejectedMalformedWipeout() const { return rejectedMalformedWipeout_; }

bool LocalDwgInterface::readWipeoutSeen() const { return readWipeoutSeen_; }

bool LocalDwgInterface::wroteNavisworksModel() const { return wroteNavisworksModel_; }

bool LocalDwgInterface::rejectedMalformedNavisworksModel() const {
        return rejectedMalformedNavisworksModel_;
    }

bool LocalDwgInterface::readNavisworksModelSeen() const { return readNavisworksModelSeen_; }

bool LocalDwgInterface::wroteUnderlay() const { return wroteUnderlay_; }

bool LocalDwgInterface::readUnderlaySeen() const { return readUnderlaySeen_; }

bool LocalDwgInterface::wroteDgnUnderlayEntity() const { return wroteDgnUnderlayEntity_; }

bool LocalDwgInterface::wroteDwfUnderlayEntity() const { return wroteDwfUnderlayEntity_; }

bool LocalDwgInterface::readDgnUnderlayEntitySeen() const {
        return readDgnUnderlayEntitySeen_;
    }

bool LocalDwgInterface::readDwfUnderlayEntitySeen() const {
        return readDwfUnderlayEntitySeen_;
    }

bool LocalDwgInterface::wroteSurfaceSet() const {
        return wroteSurfaceSet_;
    }

bool LocalDwgInterface::rejectedMalformedSurface() const {
        return rejectedMalformedSurface_;
    }

bool LocalDwgInterface::readSurfaceSetSeen() const {
        return readPlaneSurfaceSeen_ && readExtrudedSurfaceSeen_
            && readRevolvedSurfaceSeen_ && readSweptSurfaceSeen_
            && readLoftedSurfaceSeen_ && readNurbsSurfaceSeen_;
    }

bool LocalDwgInterface::readPointCloudSeen() const { return readPointCloudSeen_; }

bool LocalDwgInterface::readPointCloudExSeen() const { return readPointCloudExSeen_; }

bool LocalDwgInterface::readHatchSeen() const { return readHatchSeen_; }

bool LocalDwgInterface::readLeaderSeen() const { return readLeaderSeen_; }

bool LocalDwgInterface::readLeaderMetricsSeen() const { return readLeaderMetricsSeen_; }

bool LocalDwgInterface::readActiveVportDefaultSeen() const {
        return readActiveVportDefaultSeen_;
    }

bool LocalDwgInterface::readCallerVportColorSeen() const {
        return readCallerVportColorSeen_;
    }

bool LocalDwgInterface::readToleranceSeen() const { return readToleranceSeen_; }

bool LocalDwgInterface::readRTextSeen() const { return readRTextSeen_; }

bool LocalDwgInterface::readArcAlignedTextSeen() const { return readArcAlignedTextSeen_; }

bool LocalDwgInterface::readDimensionAssociationSeen() const {
        return readDimensionAssociationSeen_;
    }

bool LocalDwgInterface::readEvaluationGraphSeen() const { return readEvaluationGraphSeen_; }

bool LocalDwgInterface::readBlockRepresentationDataSeen() const {
        return readBlockRepresentationDataSeen_;
    }

bool LocalDwgInterface::readInsertSeen() const { return readInsertSeen_; }

bool LocalDwgInterface::readAttribSeen() const { return readAttribSeen_; }

bool LocalDwgInterface::readOuterAnnotativeAttdefSeen() const {
        return readOuterAnnotativeAttdefSeen_;
    }

bool LocalDwgInterface::readLineAfterOuterAnnotativeAttdefSeen() const {
        return readLineAfterOuterAnnotativeAttdefSeen_;
    }

bool LocalDwgInterface::readGroupSeen() const { return readGroupSeen_; }

bool LocalDwgInterface::readGroupDictionarySeen() const { return readGroupDictionarySeen_; }

bool LocalDwgInterface::readTableStyleCellStyleMapGraphSeen() const {
        return expectedVersion_ == DRW::AC1021 && readTableStyleSeen_
            && readTableStyleCellStyleMapDictionarySeen_
            && readCellStyleMapSeen_;
    }

const dx_data& LocalDwgInterface::capturedData() const { return data_; }

bool LocalDwgInterface::readNamedObjectDictionarySeen() const {
        return readNamedObjectDictionaryCallbacks_ == 1u
            && readNamedObjectDictionarySeen_
            && readLayoutRootEntrySeen_
            && readPlotSettingsRootEntrySeen_;
    }

bool LocalDwgInterface::readObjectRawCarrierSetSeen() const {
      const std::size_t expected =
          expectedVersion_ == DRW::AC1015   ? 54u
          : expectedVersion_ == DRW::AC1018 ? 55u
          : expectedVersion_ == DRW::AC1021 ? 58u
          : (expectedVersion_ == DRW::AC1024 || expectedVersion_ == DRW::AC1027
              || expectedVersion_ == DRW::AC1032)
              ? 58u
              : 56u;
      return readRawObjectInvariant_ &&
             readLocalRawObjectHandles_.size() == expected;
    }

bool LocalDwgInterface::readObjectSetSeen() const {
      const bool result =
          readDictionarySeen_ && readLayoutDictionarySeen_ &&
          readLayoutRootEntrySeen_ && readPlotSettingsRootEntrySeen_ &&
          readPlotSettingsDictionarySeen_ && readXRecordSeen_ &&
          readPlotSettingsSeen_ && readLayoutSeen_ && readMLineStyleSeen_ &&
          readMLeaderStyleSeen_ && readDictionaryVarSeen_ &&
          readDictionaryWithDefaultSeen_ && readSortEntsTableSeen_ &&
          readFieldListSeen_ && readFieldSeen_ && readRasterVariablesSeen_ &&
          readWipeoutVariablesSeen_ && readVisualStyleSeen_ &&
          readRenderSettingsSeen_ && readRenderEnvironmentSeen_ &&
          readRenderGlobalSeen_ && readRenderEntrySeen_ &&
          readRenderRapidSeen_ && readRenderMentalSeen_ &&
          (expectedVersion_ > DRW::AC1018 ? !readMaterialSeen_ : readMaterialSeen_) &&
          readLightListSeen_ && readScaleSeen_ && readIDBufferSeen_ &&
          readLayerIndexSeen_ && readSpatialIndexSeen_ &&
          (readTableStyleSeen_ || !tableStyleExpected_) &&
          (readCellStyleMapSeen_ || !cellStyleMapExpected_) &&
          (readTableStyleCellStyleMapDictionarySeen_ ||
           !cellStyleMapExpected_) &&
          readSpatialFilterSeen_ && readGeoDataSeen_ && readGeoDataV2Seen_ &&
          readPdfUnderlaySeen_ && readDgnUnderlaySeen_ &&
          readDwfUnderlaySeen_ && readPointCloudDefinitionSeen_ &&
          readPointCloudDefinitionExSeen_ && readPointCloudReactorSeen_ &&
          readPointCloudReactorExSeen_ && readPointCloudColorMapSeen_ &&
          readNavisworksModelDefSeen_ && readSunStudySeen_ &&
          readMotionPathSeen_ && readCurvePathSeen_ && readPointPathSeen_ &&
          readObjectPtrSeen_ && readPartialViewingIndexSeen_ &&
          readSolidBackgroundSeen_ && readGradientBackgroundSeen_ &&
          readGroundPlaneBackgroundSeen_ && readImageBackgroundSeen_ &&
          readIblBackgroundSeen_ && readSkylightBackgroundSeen_ &&
          (expectedVersion_ < DRW::AC1021 || readSectionSetSeen()) &&
          (expectedVersion_ < DRW::AC1021 || readDimensionAssociationSeen_) &&
          (expectedVersion_ < DRW::AC1021 || readEvaluationGraphSeen_) &&
          readBlockRepresentationDataSeen_ && readTvDevicePropertiesSeen_ &&
          readVxControlSeen_ && readVxTableRecordSeen_ && readGroupSeen_;
        return result;
    }

bool LocalDwgInterface::readMalformedObjectSeen() const { return readMalformedObjectSeen_; }

bool LocalDwgInterface::readMalformedStyleSeen() const { return readMalformedStyleSeen_; }

bool LocalDwgInterface::readMalformedMLeaderStyleSeen() const {
        return readMalformedMLeaderStyleSeen_;
    }

bool LocalDwgInterface::readMalformedDictionaryVarSeen() const {
        return readMalformedDictionaryVarSeen_;
    }

bool LocalDwgInterface::readMalformedDictionaryWithDefaultSeen() const {
        return readMalformedDictionaryWithDefaultSeen_;
    }

bool LocalDwgInterface::readMalformedSortEntsTableSeen() const {
        return readMalformedSortEntsTableSeen_;
    }

bool LocalDwgInterface::readMalformedFieldListSeen() const { return readMalformedFieldListSeen_; }

bool LocalDwgInterface::readMalformedFieldSeen() const { return readMalformedFieldSeen_; }

bool LocalDwgInterface::readMalformedRasterVariablesSeen() const {
        return readMalformedRasterVariablesSeen_;
    }

bool LocalDwgInterface::readMalformedWipeoutVariablesSeen() const {
        return readMalformedWipeoutVariablesSeen_;
    }

bool LocalDwgInterface::readVisualStyleSeen() const { return readVisualStyleSeen_; }

bool LocalDwgInterface::readMalformedVisualStyleSeen() const {
        return readMalformedVisualStyleSeen_;
    }

bool LocalDwgInterface::readRenderSettingsSeen() const { return readRenderSettingsSeen_; }

bool LocalDwgInterface::readMalformedRenderSettingsSeen() const {
        return readMalformedRenderSettingsSeen_;
    }

bool LocalDwgInterface::readRenderEnvironmentSeen() const { return readRenderEnvironmentSeen_; }

bool LocalDwgInterface::readMalformedRenderEnvironmentSeen() const {
        return readMalformedRenderEnvironmentSeen_;
    }

bool LocalDwgInterface::readRenderGlobalSeen() const { return readRenderGlobalSeen_; }

bool LocalDwgInterface::readMalformedRenderGlobalSeen() const {
        return readMalformedRenderGlobalSeen_;
    }

bool LocalDwgInterface::readRenderEntrySeen() const { return readRenderEntrySeen_; }

bool LocalDwgInterface::readMalformedRenderEntrySeen() const {
        return readMalformedRenderEntrySeen_;
    }

bool LocalDwgInterface::readRenderRapidSeen() const { return readRenderRapidSeen_; }

bool LocalDwgInterface::readMalformedRenderRapidSeen() const {
        return readMalformedRenderRapidSeen_;
    }

bool LocalDwgInterface::readRenderMentalSeen() const { return readRenderMentalSeen_; }

bool LocalDwgInterface::readMalformedRenderMentalSeen() const {
        return readMalformedRenderMentalSeen_;
    }

bool LocalDwgInterface::readMaterialSeen() const { return readMaterialSeen_; }

bool LocalDwgInterface::readMalformedMaterialSeen() const { return readMalformedMaterialSeen_; }

bool LocalDwgInterface::readDbColorSeen() const { return readDbColorSeen_; }

bool LocalDwgInterface::readMalformedDbColorSeen() const { return readMalformedDbColorSeen_; }

bool LocalDwgInterface::readLightListSeen() const { return readLightListSeen_; }

bool LocalDwgInterface::readMalformedLightListSeen() const { return readMalformedLightListSeen_; }

bool LocalDwgInterface::readScaleSeen() const { return readScaleSeen_; }

bool LocalDwgInterface::readMalformedScaleSeen() const { return readMalformedScaleSeen_; }

bool LocalDwgInterface::readIDBufferSeen() const { return readIDBufferSeen_; }

bool LocalDwgInterface::readMalformedIDBufferSeen() const { return readMalformedIDBufferSeen_; }

bool LocalDwgInterface::readLayerIndexSeen() const { return readLayerIndexSeen_; }

bool LocalDwgInterface::readMalformedLayerIndexSeen() const { return readMalformedLayerIndexSeen_; }

bool LocalDwgInterface::readSpatialIndexSeen() const { return readSpatialIndexSeen_; }

bool LocalDwgInterface::readMalformedSpatialIndexSeen() const { return readMalformedSpatialIndexSeen_; }

bool LocalDwgInterface::readTableStyleSeen() const { return readTableStyleSeen_; }

bool LocalDwgInterface::retriedTableStyleAfterCountRefusal() const {
        return retriedTableStyleAfterCountRefusal_;
    }

bool LocalDwgInterface::retriedTableStyleAfterCmcRefusal() const {
        return retriedTableStyleAfterCmcRefusal_;
    }

bool LocalDwgInterface::readCorrectedTableStyleAfterCountSeen() const {
        return readCorrectedTableStyleAfterCountSeen_;
    }

bool LocalDwgInterface::readRetriedTableStyleSeen() const {
        return readRetriedTableStyleSeen_;
    }

bool LocalDwgInterface::readMalformedTableStyleSeen() const { return readMalformedTableStyleSeen_; }

bool LocalDwgInterface::readSpatialFilterSeen() const { return readSpatialFilterSeen_; }

bool LocalDwgInterface::readMalformedSpatialFilterSeen() const { return readMalformedSpatialFilterSeen_; }

bool LocalDwgInterface::readGeoDataSeen() const { return readGeoDataSeen_; }

bool LocalDwgInterface::readMalformedGeoDataSeen() const { return readMalformedGeoDataSeen_; }

bool LocalDwgInterface::readGeoDataV2Seen() const { return readGeoDataV2Seen_; }

bool LocalDwgInterface::readPdfUnderlaySeen() const { return readPdfUnderlaySeen_; }

bool LocalDwgInterface::readDgnUnderlaySeen() const { return readDgnUnderlaySeen_; }

bool LocalDwgInterface::readDwfUnderlaySeen() const { return readDwfUnderlaySeen_; }

bool LocalDwgInterface::readPointCloudDefinitionSeen() const {
        return readPointCloudDefinitionSeen_;
    }

bool LocalDwgInterface::readPointCloudDefinitionExSeen() const {
        return readPointCloudDefinitionExSeen_;
    }

bool LocalDwgInterface::readPointCloudReactorSeen() const { return readPointCloudReactorSeen_; }

bool LocalDwgInterface::readPointCloudReactorExSeen() const {
        return readPointCloudReactorExSeen_;
    }

bool LocalDwgInterface::readMalformedPointCloudSeen() const {
        return readMalformedPointCloudSeen_;
    }

bool LocalDwgInterface::readPointCloudColorMapSeen() const {
        return readPointCloudColorMapSeen_;
    }

bool LocalDwgInterface::readMalformedPointCloudColorMapSeen() const {
        return readMalformedPointCloudColorMapSeen_;
    }

bool LocalDwgInterface::readNavisworksModelDefSeen() const {
        return readNavisworksModelDefSeen_;
    }

bool LocalDwgInterface::readSunStudySeen() const { return readSunStudySeen_; }

bool LocalDwgInterface::readMotionPathSeen() const { return readMotionPathSeen_; }

bool LocalDwgInterface::readMalformedSunStudySeen() const { return readMalformedSunStudySeen_; }

bool LocalDwgInterface::readMalformedMotionPathSeen() const {
        return readMalformedMotionPathSeen_;
    }

bool LocalDwgInterface::readCurvePathSeen() const { return readCurvePathSeen_; }

bool LocalDwgInterface::readPointPathSeen() const { return readPointPathSeen_; }

bool LocalDwgInterface::readObjectPtrSeen() const { return readObjectPtrSeen_; }

bool LocalDwgInterface::readMalformedCurvePathSeen() const {
        return readMalformedCurvePathSeen_;
    }

bool LocalDwgInterface::readMalformedPointPathSeen() const {
        return readMalformedPointPathSeen_;
    }

bool LocalDwgInterface::readMalformedObjectPtrSeen() const {
        return readMalformedObjectPtrSeen_;
    }

bool LocalDwgInterface::readPartialViewingIndexSeen() const {
        return readPartialViewingIndexSeen_;
    }

bool LocalDwgInterface::readMalformedPartialViewingIndexSeen() const {
        return readMalformedPartialViewingIndexSeen_;
    }

bool LocalDwgInterface::readBackgroundsSeen() const {
        return readSolidBackgroundSeen_ && readGradientBackgroundSeen_
            && readGroundPlaneBackgroundSeen_ && readImageBackgroundSeen_
            && readIblBackgroundSeen_ && readSkylightBackgroundSeen_;
    }

bool LocalDwgInterface::readSectionManagerSeen() const { return readSectionManagerSeen_; }

bool LocalDwgInterface::readSectionSettingsSeen() const { return readSectionSettingsSeen_; }

bool LocalDwgInterface::readSectionSetSeen() const {
        return readSectionManagerSeen_ && readSectionSettingsSeen_;
    }

bool LocalDwgInterface::readMalformedBackgroundSeen() const {
        return readMalformedBackgroundSeen_;
    }

bool LocalDwgInterface::readMalformedSectionSeen() const { return readMalformedSectionSeen_; }

bool LocalDwgInterface::readTvDevicePropertiesSeen() const {
        return readTvDevicePropertiesSeen_;
    }

bool LocalDwgInterface::readVxControlSeen() const { return readVxControlSeen_; }

bool LocalDwgInterface::readVxTableRecordSeen() const { return readVxTableRecordSeen_; }

bool LocalDwgInterface::readMalformedTvDevicePropertiesSeen() const {
        return readMalformedTvDevicePropertiesSeen_;
    }

bool LocalDwgInterface::readMalformedVxControlSeen() const {
        return readMalformedVxControlSeen_;
    }

bool LocalDwgInterface::readMalformedVxTableRecordSeen() const {
        return readMalformedVxTableRecordSeen_;
    }

bool LocalDwgInterface::readMalformedNavisworksModelDefSeen() const {
        return readMalformedNavisworksModelDefSeen_;
    }

bool LocalDwgInterface::readImageSeen() const { return readImageSeen_; }

bool LocalDwgInterface::readImageDefSeen() const { return readImageDefSeen_; }

bool LocalDwgInterface::readImageReactorSeen() const { return readImageReactorSeen_; }

void LocalDwgInterface::setTableStyleExpected(bool expected) { tableStyleExpected_ = expected; }

void LocalDwgInterface::setCellStyleMapExpected(bool expected) {
        cellStyleMapExpected_ = expected;
    }

const DRW_Line& LocalDwgInterface::readLine() const { return readLine_; }

std::vector<std::uint32_t> LocalDwgInterface::polylineHandleChain(const DRW_Polyline& polyline) {
        std::vector<std::uint32_t> handles;
        handles.reserve(polyline.vertlist.size() + 2u);
        handles.push_back(polyline.handle);
        for (const auto& vertex : polyline.vertlist) {
            if (vertex == nullptr)
                return {};
            handles.push_back(vertex->handle);
        }
        handles.push_back(polyline.dwgSeqEndHandle());
        return handles;
    }

void LocalDwgInterface::recordWrittenPolyline(const DRW_Polyline& polyline) {
        writtenPolylineHandleChains_.push_back(polylineHandleChain(polyline));
    }

bool LocalDwgInterface::isLocalObjectHandle(std::uint32_t handle) {
        switch (handle) {
        case 0xA600u:
        case 0xA601u:
        case 0xA602u:
        case 0xA603u:
        case kPlotSettingsDictionaryHandle:
        case 0xA700u:
        case 0xA800u:
        case 0xA900u:
        case 0xB000u:
        case 0xB100u:
        case 0xB200u:
        case 0xB300u:
        case 0xB400u:
        case 0xB500u:
        case 0xB600u:
        case 0xC000u:
        case 0xC100u:
        case 0xC200u:
        case 0xC300u:
        case 0xC400u:
        case 0xC600u:
        case 0xC700u:
        case 0xC800u:
        case 0xC900u:
        case 0xCA00u:
        case 0xCB00u:
        case 0xCC00u:
        case 0xCD00u:
        case 0xCE00u:
        case 0xCF00u:
        case 0xCF01u:
        case 0xCF02u:
        case 0xCF10u:
        case 0xCF20u:
        case 0xD000u:
        case 0xD100u:
        case 0xD200u:
        case 0xD300u:
        case 0xD400u:
        case 0xD500u:
        case 0xD600u:
        case 0xD601u:
        case 0xD800u:
        case 0xD900u:
        case 0xDA00u:
        case 0xDB00u:
        case 0xDC00u:
        case 0xDD00u:
        case 0xDE00u:
        case 0xDF00u:
        case 0xE000u:
        case 0xE100u:
        case 0xE200u:
        case 0xE300u:
        case 0xE400u:
        case 0xE500u:
        case 0xE700u:
        case 0xE800u:
        case 0xEA00u:
        case 0xEB00u:
        case 0xEC00u:
            return true;
        default:
            return false;
        }
    }

} // namespace

int main(int argc, char** argv) {
    int result = dispatchLocalRoundTripCommandGroup1(argc, argv);
    if (result != kNoLocalRoundTripCommand)
        return result;
    result = dispatchLocalRoundTripCommandGroup2(argc, argv);
    if (result != kNoLocalRoundTripCommand)
        return result;
    result = dispatchLocalRoundTripCommandGroup3(argc, argv);
    if (result != kNoLocalRoundTripCommand)
        return result;
    int failures = 0;
    const std::vector<DRW::Version> versions {
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032};
    const bool keepDirectory = argc == 3 && std::string(argv[1]) == "--keep-dir";
    const RoundTripScratch scratch(keepDirectory ? nullptr : "libdxfrw-local");
    if (!keepDirectory && scratch.path.empty())
        return 1;
    std::filesystem::path directory = scratch.path;
    bool keepOutputs = false;
    bool localDwgRoundTripOnly = false;
    result = dispatchLocalRoundTripCommandGroupB1(argc, argv, directory);
    if (result != kNoLocalRoundTripCommand)
        return result;
    result = dispatchLocalRoundTripCommandGroupB2(argc, argv, directory);
    if (result != kNoLocalRoundTripCommand)
        return result;
    result = dispatchLocalRoundTripCommandGroupB3(
        argc, argv, directory, keepOutputs, localDwgRoundTripOnly);
    if (result != kNoLocalRoundTripCommand)
        return result;
    expect(runHeaderDateTimePublicationTest(directory),
           "invalid DWG HEADER date preserves destination and corrected same-writer retry succeeds",
           failures);
    expect(runDwgEedBoundaryFollowingObject(),
           "generated 65,536-byte DWG EED split preserves following object and item order",
           failures);
    expect(runR2013SplineBitLongBoundaryTest(),
           "synthetic AC1027 SPLINE BL fields preserve body-boundary alignment",
           failures);
    expect(runObliqueUnitVectors(),
           "literal DWG oblique radians and encoded fields preserve public degrees",
           failures);
    expect(runAc1024SplineVersionBoundaryTest(),
           "synthetic AC1024 SPLINE excludes R2013+ fields and preserves alignment",
           failures);
    std::error_code ec;
    runLocalDwgVersionRoundTrips(versions, directory, keepOutputs, ec, failures);
    if (localDwgRoundTripOnly)
        return failures == 0 ? 0 : 1;
    runLocalDwgMissingOuterAnnotativeAppId(directory, failures);
    runLocalDwgDxfGeometryRoundTrips(directory, keepOutputs, failures);
    runLocalDwgModelerAndHatchRoundTrips(directory, keepOutputs, failures);
    if (failures != 0) {
        std::cerr << failures << " local DWG round-trip assertion(s) failed\n";
        return 1;
    }
    std::cout << "Local DWG round-trip: PASS\n";
    return 0;
}


bool DwgBlockRecordXrefWireTestAccess::captureObjectFrame(dwgWriter15& writer, std::uint32_t handle, CapturedObjectFrame& captured) {
        const auto found = std::find_if(
            writer.m_objectMap.cbegin(), writer.m_objectMap.cend(),
            [handle](const std::pair<std::uint32_t, std::uint32_t>& item) {
                return item.first == handle;
            });
        if (found == writer.m_objectMap.cend())
            return false;
        if (std::find_if(std::next(found), writer.m_objectMap.cend(),
                [handle](const std::pair<std::uint32_t, std::uint32_t>& item) {
                    return item.first == handle;
                }) != writer.m_objectMap.cend())
            return false;

        const std::vector<std::uint8_t>& bytes = writer.m_buf.data();
        const std::size_t frameOffset = found->second;
        if (frameOffset >= bytes.size())
            return false;
        const std::size_t remaining = bytes.size() - frameOffset;
        dwgBuffer prefix(
            const_cast<std::uint8_t*>(bytes.data() + frameOffset), remaining);
        const std::int32_t bodyLengthSigned = prefix.getModularShort();
        std::uint64_t handleBits = 0u;
        if (writer.m_version >= DRW::AC1024)
            handleBits = prefix.getUModularChar();
        const std::size_t prefixBytes = prefix.getPosition();
        if (!prefix.isGood() || bodyLengthSigned <= 0
            || prefixBytes == 0u)
            return false;
        const std::size_t bodyBytes =
            static_cast<std::size_t>(bodyLengthSigned);
        if (prefixBytes > remaining || bodyBytes > remaining - prefixBytes
            || remaining - prefixBytes - bodyBytes < 2u
            || (writer.m_version >= DRW::AC1024
                && handleBits > static_cast<std::uint64_t>(bodyBytes) * 8u))
            return false;
        // R2013+ UMC is a bit count, not a byte count. A source-backed empty
        // AC1027 BLOCK_CONTROL starts its handle tokens at bit 35 and counts
        // the five terminal pad bits, so its valid value is 53.
        const std::size_t frameSize = prefixBytes + bodyBytes + 2u;
        const std::size_t crcOffset = frameSize - 2u;
        dwgBuffer crcReader(
            const_cast<std::uint8_t*>(bytes.data() + frameOffset + crcOffset),
            2u);
        dwgBuffer payload(
            const_cast<std::uint8_t*>(bytes.data() + frameOffset), crcOffset);
        const std::uint16_t storedCrc = crcReader.getRawShort16();
        const std::uint16_t computedCrc = payload.crc8(
            0xC0C1u, 0, static_cast<std::int32_t>(crcOffset));
        if (!crcReader.isGood() || !payload.isGood()
            || storedCrc != computedCrc
            || frameSize > std::numeric_limits<std::uint32_t>::max()
            || frameOffset > std::numeric_limits<std::uint32_t>::max()
            || frameSize > std::numeric_limits<std::uint32_t>::max()
                              - frameOffset)
            return false;

        captured.offset = static_cast<std::uint32_t>(frameOffset);
        captured.endOffset = static_cast<std::uint32_t>(frameOffset + frameSize);
        captured.bytes.assign(
            bytes.cbegin() + static_cast<std::ptrdiff_t>(frameOffset),
            bytes.cbegin() + static_cast<std::ptrdiff_t>(frameOffset + frameSize));
        return true;
    }

bool DwgBlockRecordXrefWireTestAccess::checkBuiltInBlockModes(dwgWriter15& writer) {
        const DRW::Version version = writer.m_version;
        if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
            || !writer.writeDwgHeader() || !writer.writeDwgClasses()
            || !writer.writeDwgObjects())
            return false;
        const std::array<std::uint32_t, 4> handles{{0x1bu, 0x1cu, 0x1du, 0x1eu}};
        for (std::size_t i = 0; i < handles.size(); ++i) {
            CapturedObjectFrame captured;
            if (!captureObjectFrame(writer, handles[i], captured))
                return false;
            dwgBuffer frame(captured.bytes.data(), captured.bytes.size());
            const std::int32_t bodyLength = frame.getModularShort();
            if (version >= DRW::AC1024) (void)frame.getUModularChar();
            const auto bodyOffset = frame.getPosition();
            if (!frame.isGood() || bodyLength <= 0
                || bodyOffset + static_cast<std::size_t>(bodyLength) + 2u != captured.bytes.size())
                return false;
            dwgBuffer body(captured.bytes.data() + bodyOffset, static_cast<std::size_t>(bodyLength));
            const auto type = body.getObjType(version);
            if (type != (i % 2u == 0u ? DRW::DwgBlockEntityType : DRW::DwgEndBlockEntityType))
                return false;
            if (version < DRW::AC1024) (void)body.getRawLong32();
            const auto own = body.getHandle();
            if (own.ref != handles[i] || body.getBitShort() != 0u || body.getBit() != 0u)
                return false;
            const auto mode = body.get2Bits();
            if (!body.isGood() || mode != (i < 2u ? 2u : 1u))
                return false;
        }
        return true;
    }

bool DwgBlockRecordXrefWireTestAccess::checkR2007PrimitiveFooters() {
        DRW_Header header; dwgWriter21 writer(nullptr, &header);
        if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
            || !writer.writeDwgHeader() || !writer.writeDwgClasses()
            || !writer.writeDwgObjects()) return false;
        struct CommonPoint : DRW_Point {
            bool common(dwgBuffer& b) { return DRW_Entity::parseDwgCommon(DRW::AC1021, &b, 0u); }
            using DRW_Point::parseDwg;
        };
        struct CommonCircle : DRW_Circle {
            bool common(dwgBuffer& b) { return DRW_Entity::parseDwgCommon(DRW::AC1021, &b, 0u); }
            using DRW_Circle::parseDwg;
        };
        std::vector<std::uint32_t> handles;
        bool sawAlignedBody = false;
        for (unsigned index = 0u; index < 4u; ++index) {
            DRW_Point point; point.basePoint = {3., 4., 5.};
            DRW_Circle circle; circle.basePoint = {7., 8., 2.}; circle.radious = 2.5;
            if (index == 2u) { circle.extPoint = {0., 1., 0.}; circle.thickness = 1.25; }
            if (index == 3u) { circle.extPoint = {0., 0., -1.}; circle.thickness = 1.25; }
            DRW_Entity* entity = index == 0u ? static_cast<DRW_Entity*>(&point)
                                             : static_cast<DRW_Entity*>(&circle);
            if (!writer.encodeEntity(entity)) return false;
            handles.push_back(entity->handle);
            DRW::DwgObjectFrameReceipt receipt;
            if (!writer.getLastDwgObjectFrame(receipt) || !receipt.valid
                || receipt.objectHandle != entity->handle) return false;
            CapturedObjectFrame captured;
            if (!captureObjectFrame(writer, entity->handle, captured)) return false;
            dwgBuffer frame(captured.bytes.data(), captured.bytes.size());
            const auto length = frame.getModularShort(); const auto offset = frame.getPosition();
            if (!frame.isGood() || length <= 0 || offset + length + 2u != captured.bytes.size()) return false;
            std::vector<std::uint8_t> body(captured.bytes.begin() + static_cast<std::ptrdiff_t>(offset),
                captured.bytes.begin() + static_cast<std::ptrdiff_t>(offset + length));
            dwgBuffer raw(body.data(), body.size());
            if (raw.getObjType(DRW::AC1021) != (index == 0u ? dwgType::POINT : dwgType::CIRCLE)) return false;
            const std::uint32_t boundary = raw.getRawLong32();
            CommonPoint pointProbe; CommonCircle circleProbe;
            dwgBuffer scalar(body.data(), body.size());
            if (!(index == 0u ? pointProbe.common(scalar) : circleProbe.common(scalar))) return false;
            const DRW_Coord center{scalar.getBitDouble(), scalar.getBitDouble(), scalar.getBitDouble()};
            if (index != 0u && scalar.getBitDouble() != 2.5) return false;
            const double thickness = scalar.getThickness(true);
            const DRW_Coord normal = scalar.getExtrusion(true);
            if (index == 0u && scalar.getBitDouble() != 0.) return false;
            const auto end = scalar.getPosition() * 8u + scalar.getBitPos();
            if (!scalar.isGood() || center.x != (index == 0u ? 3. : 7.)
                || center.y != (index == 0u ? 4. : 8.) || center.z != (index == 0u ? 5. : 2.)
                || thickness != (index >= 2u ? 1.25 : 0.)
                || normal.x != 0. || normal.y != (index == 2u ? 1. : 0.)
                || normal.z != (index == 2u ? 0. : index == 3u ? -1. : 1.)
                || boundary != ((end + 8u) & ~std::uint64_t{7u})) return false;
            if ((end & 7u) == 0u) sawAlignedBody = true;
            for (auto bit = end; bit < boundary; ++bit)
                if ((body[bit / 8u] >> (7u - bit % 8u)) & 1u) return false;
            const auto parse = [&body, &pointProbe, &circleProbe, index](std::vector<std::uint8_t>& bytes) {
                (void)body; dwgBuffer input(bytes.data(), bytes.size());
                return (index == 0u ? pointProbe.parseDwg(DRW::AC1021, &input, 0u)
                                    : circleProbe.parseDwg(DRW::AC1021, &input, 0u)) && input.isGood();
            };
            if (!parse(body)) return false;
            auto truncated = body; truncated.pop_back();
            if (parse(truncated) || !parse(body)) return false;
            if ((end & 7u) == 0u) {
                // Actual historical local framing omitted the absent bit on
                // aligned bodies; reconstruct it by removing the zero byte.
                auto legacy = body;
                legacy.erase(legacy.begin() + static_cast<std::ptrdiff_t>(end / 8u));
                const auto oldSize = static_cast<std::uint32_t>(end);
                for (std::size_t i = 0; i < 32u; ++i) {
                    const std::size_t pos = 10u + i;
                    const auto mask = static_cast<std::uint8_t>(1u << (7u - pos % 8u));
                    const auto source = static_cast<unsigned>((i / 8u) * 8u + 7u - i % 8u);
                    if ((oldSize >> source) & 1u) legacy[pos / 8u] |= mask;
                    else legacy[pos / 8u] &= static_cast<std::uint8_t>(~mask);
                }
                if (!parse(legacy) || !parse(body)) return false;
            }
        }
        DRW_Line line; line.basePoint = {1., 2., 3.}; line.secPoint = {4., 5., 6.};
        if (!writer.encodeEntity(&line)) return false;
        CapturedObjectFrame following;
        if (!captureObjectFrame(writer, line.handle, following) || !sawAlignedBody) return false;
        // A failed entity admission does not publish a partial frame; the
        // same writer remains usable for a corrected retry.
        DRW_Point invalid; invalid.extData.push_back(std::make_shared<DRW_Variant>(1000, "missing appid"));
        const auto before = writer.buffer();
        if (writer.encodeEntity(&invalid) || writer.buffer() != before) return false;
        invalid.extData.clear();
        return writer.encodeEntity(&invalid);
    }

bool DwgBlockRecordXrefWireTestAccess::checkR2007Polyline3dFooter() {
        DRW_Header header; dwgWriter21 writer(nullptr, &header);
        if (!writer.prepareDwgClassManifest() || !writer.writeFileHeaderStub()
            || !writer.writeDwgHeader() || !writer.writeDwgClasses()
            || !writer.writeDwgObjects()) return false;
        const auto refusesVertexWithoutMutation = [&writer](DRW_Vertex& vertex) {
            const auto seeded = writer.buffer();
            return !writer.encodeEntity(&vertex) && writer.buffer() == seeded;
        };
        const auto expectVertexRefusal = [&refusesVertexWithoutMutation](
                DRW_Vertex& vertex, const char* profile) {
            if (refusesVertexWithoutMutation(vertex)) return true;
            std::cerr << profile << " was not refused atomically\n";
            return false;
        };
        const auto expectVertexRetry = [&writer](DRW_Vertex& vertex,
                                                 const char* profile) {
            if (writer.encodeEntity(&vertex)) return true;
            std::cerr << profile << " corrected retry failed\n";
            return false;
        };
        DRW_Vertex old2dVertex;
        old2dVertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
        old2dVertex.identifier = 7;
        if (!expectVertexRefusal(old2dVertex, "2D pre-R2010 ID")) return false;
        old2dVertex.identifier = 0;
        if (!expectVertexRetry(old2dVertex, "2D")) return false;

        DRW_Vertex spatialVertex;
        spatialVertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex3D);
        spatialVertex.stawidth = 0.5;
        if (!expectVertexRefusal(spatialVertex, "3D omitted width")) return false;
        spatialVertex.stawidth = 0.0;
        if (!expectVertexRetry(spatialVertex, "3D")) return false;

        DRW_Vertex meshVertex;
        meshVertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Mesh);
        meshVertex.bulge = 0.25;
        if (!expectVertexRefusal(meshVertex, "MESH omitted bulge")) return false;
        meshVertex.bulge = 0.0;
        if (!expectVertexRetry(meshVertex, "MESH")) return false;

        DRW_Vertex polyfaceVertex;
        polyfaceVertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Polyface);
        polyfaceVertex.identifier = 9;
        if (!expectVertexRefusal(polyfaceVertex, "PFACE omitted identifier")) return false;
        polyfaceVertex.identifier = 0;
        if (!expectVertexRetry(polyfaceVertex, "PFACE")) return false;

        DRW_Vertex faceVertex;
        faceVertex.setDwgSubtype(DRW_Vertex::DwgSubtype::PolyfaceFace);
        faceVertex.flags = 128; // DXF's face-role marker is implied by DWG type 0x0E.
        faceVertex.basePoint.x = 1.0;
        if (!expectVertexRefusal(faceVertex, "PFACE face omitted point")) return false;
        faceVertex.basePoint.x = 0.0;
        if (!expectVertexRetry(faceVertex, "PFACE face")) return false;

        DRW_Header header24;
        dwgWriter24 writer24(nullptr, &header24);
        if (!writer24.prepareDwgClassManifest()
            || !writer24.writeFileHeaderStub()
            || !writer24.writeDwgHeader() || !writer24.writeDwgClasses()
            || !writer24.writeDwgObjects())
            { std::cerr << "AC1024 vertex writer setup failed\n"; return false; }
        DRW_Vertex modern2dVertex;
        modern2dVertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
        modern2dVertex.identifier = 123;
        modern2dVertex.basePoint = {1.0, 2.0, 0.0};
        if (!writer24.encodeEntity(&modern2dVertex))
            { std::cerr << "AC1024 2D vertex encode failed\n"; return false; }
        CapturedObjectFrame modernVertexFrame;
        if (!captureObjectFrame(writer24, modern2dVertex.handle,
                                modernVertexFrame))
            { std::cerr << "AC1024 vertex frame capture failed\n"; return false; }
        dwgBuffer modernEnvelope(modernVertexFrame.bytes.data(),
                                 modernVertexFrame.bytes.size());
        const auto modernLength = modernEnvelope.getModularShort();
        const auto modernHandleBits = modernEnvelope.getUModularChar();
        const auto modernOffset = modernEnvelope.getPosition();
        if (!modernEnvelope.isGood() || (modernHandleBits & 7u) != 0u
            || modernLength <= 0
            || modernOffset + static_cast<std::size_t>(modernLength) + 2u
                != modernVertexFrame.bytes.size())
            { std::cerr << "AC1024 vertex frame boundary failed\n"; return false; }
        struct VertexProbe : DRW_Vertex { using DRW_Vertex::parseDwg; } modernProbe;
        dwgBuffer typeProbe(modernVertexFrame.bytes.data() + modernOffset,
                            static_cast<std::size_t>(modernLength));
        const auto modernType = typeProbe.getObjType(DRW::AC1024);
        dwgBuffer modernBody(modernVertexFrame.bytes.data() + modernOffset,
                             static_cast<std::size_t>(modernLength));
        if (!modernProbe.parseDwg(
                DRW::AC1024, &modernBody,
                static_cast<std::uint32_t>(modernHandleBits), 0.0)
            || !modernBody.isGood() || modernProbe.identifier != 123
            || modernProbe.basePoint.x != 1.0 || modernProbe.basePoint.y != 2.0)
            { std::cerr << "AC1024 vertex ID readback failed: type=" << modernType
                         << " identifier=" << modernProbe.identifier
                         << " point=" << modernProbe.basePoint.x << ','
                         << modernProbe.basePoint.y << " body-bytes="
                         << modernLength << " handle-bits=" << modernHandleBits
                         << " version=" << static_cast<int>(writer24.m_version)
                         << "\n"; return false; }
        struct PolylineProbe : DRW_Polyline {
            bool common(dwgBuffer& b) { return DRW_Entity::parseDwgCommon(DRW::AC1021, &b, 0u); }
            using DRW_Polyline::parseDwg;
        } probe;
        DRW_Polyline polyline; polyline.flags = 9;
        for (std::uint32_t handle : {0x90u, 0xA0u, 0xB0u}) {
            DRW_Vertex vertex; vertex.handle = handle;
            polyline.addVertex(vertex);
        }
        polyline.setDwgSeqEndHandle(0xC0u);
        if (!writer.encodeEntity(&polyline)) return false;
        DRW::DwgObjectFrameReceipt receipt;
        if (!writer.getLastDwgObjectFrame(receipt) || !receipt.valid
            || receipt.objectHandle != polyline.handle) return false;
        CapturedObjectFrame captured;
        if (!captureObjectFrame(writer, polyline.handle, captured)) return false;
        dwgBuffer frame(captured.bytes.data(), captured.bytes.size());
        const auto length = frame.getModularShort(); const auto offset = frame.getPosition();
        if (!frame.isGood() || length <= 0 || offset + length + 2u != captured.bytes.size()) return false;
        std::vector<std::uint8_t> body(captured.bytes.begin() + static_cast<std::ptrdiff_t>(offset),
            captured.bytes.begin() + static_cast<std::ptrdiff_t>(offset + length));
        dwgBuffer raw(body.data(), body.size());
        if (raw.getObjType(DRW::AC1021) != dwgType::POLYLINE_3D) return false;
        const std::uint32_t boundary = raw.getRawLong32();
        dwgBuffer scalar(body.data(), body.size());
        if (!probe.common(scalar) || scalar.getRawChar8() != 0u
            || scalar.getRawChar8() != 1u || scalar.getBitLong() != 3) return false;
        const auto end = scalar.getPosition() * 8u + scalar.getBitPos();
        if (!scalar.isGood() || (end & 7u) != 0u || boundary != end + 8u) return false;
        for (auto bit = end; bit < boundary; ++bit)
            if ((body[bit / 8u] >> (7u - bit % 8u)) & 1u) return false;
        const auto parse = [&probe](std::vector<std::uint8_t>& bytes) {
            dwgBuffer input(bytes.data(), bytes.size());
            return probe.parseDwg(DRW::AC1021, &input, 0u) && input.isGood();
        };
        if (!parse(body) || probe.flags != 9) return false;
        auto truncated = body; truncated.pop_back();
        if (parse(truncated) || !parse(body) || probe.flags != 9) return false;
        // The old aligned frame omitted the explicit absent-string byte.
        auto legacy = body;
        legacy.erase(legacy.begin() + static_cast<std::ptrdiff_t>(end / 8u));
        const auto oldSize = static_cast<std::uint32_t>(end);
        for (std::size_t i = 0; i < 32u; ++i) {
            const std::size_t pos = 10u + i;
            const auto mask = static_cast<std::uint8_t>(1u << (7u - pos % 8u));
            const auto source = static_cast<unsigned>((i / 8u) * 8u + 7u - i % 8u);
            if ((oldSize >> source) & 1u) legacy[pos / 8u] |= mask;
            else legacy[pos / 8u] &= static_cast<std::uint8_t>(~mask);
        }
        if (!parse(legacy) || !parse(body)) return false;
        DRW_Line line; line.basePoint = {1., 2., 3.}; line.secPoint = {4., 5., 6.};
        if (!writer.encodeEntity(&line)) return false;
        CapturedObjectFrame following;
        if (!captureObjectFrame(writer, line.handle, following)) return false;
        dwgBuffer nextFrame(following.bytes.data(), following.bytes.size());
        const auto nextLength = nextFrame.getModularShort();
        const auto nextOffset = nextFrame.getPosition();
        if (!nextFrame.isGood() || nextLength <= 0
            || nextOffset + static_cast<std::size_t>(nextLength) + 2u != following.bytes.size())
            return false;
        struct LineProbe : DRW_Line { using DRW_Line::parseDwg; } next;
        dwgBuffer nextBody(following.bytes.data() + nextOffset, static_cast<std::size_t>(nextLength));
        if (!next.parseDwg(DRW::AC1021, &nextBody, 0u) || !nextBody.isGood()
            || next.basePoint.x != 1. || next.basePoint.y != 2. || next.basePoint.z != 3.
            || next.secPoint.x != 4. || next.secPoint.y != 5. || next.secPoint.z != 6.) return false;
        DRW_Polyline invalid = polyline;
        invalid.handle = 0u;
        invalid.extData.push_back(std::make_shared<DRW_Variant>(1000, "missing appid"));
        const auto before = writer.buffer();
        if (writer.encodeEntity(&invalid) || writer.buffer() != before) return false;
        invalid.extData.clear();
        if (!writer.encodeEntity(&invalid)) return false;

        DRW_Polyline unrepresentable = polyline;
        unrepresentable.handle = 0u;
        const auto refusedWithoutMutation = [&](int flags, int curveType) {
            unrepresentable.flags = flags;
            unrepresentable.curvetype = curveType;
            const auto seeded = writer.buffer();
            if (writer.encodeEntity(&unrepresentable)
                || writer.buffer() != seeded)
                return false;
            return true;
        };
        if (!refusedWithoutMutation(8 | 2, 0)       // curve-fit flag has no 3D DWG field
            || !refusedWithoutMutation(8 | 128, 0)  // continuous linetype flag has no field
            || !refusedWithoutMutation(8 | 16, 0)   // conflicting mesh topology
            || !refusedWithoutMutation(8 | 64, 0)   // conflicting polyface topology
            || !refusedWithoutMutation(32, 0)       // closed-N flag requires mesh topology
            || !refusedWithoutMutation(8 | 4, 0)    // spline flag without spline subtype
            || !refusedWithoutMutation(8 | 4, 8)    // DXF-only curve type 8
            || !refusedWithoutMutation(8, 5))       // spline subtype without group-70 bit 4
            return false;
        unrepresentable.flags = 9;
        unrepresentable.curvetype = 0;
        if (!writer.encodeEntity(&unrepresentable)) return false;

        DRW_Polyline splineFit = polyline;
        splineFit.handle = 0u;
        splineFit.flags = 8 | 4;
        splineFit.curvetype = 5;
        if (!writer.encodeEntity(&splineFit)) return false;
        CapturedObjectFrame splineFrame;
        if (!captureObjectFrame(writer, splineFit.handle, splineFrame)) return false;
        dwgBuffer splineEnvelope(splineFrame.bytes.data(), splineFrame.bytes.size());
        const auto splineLength = splineEnvelope.getModularShort();
        const auto splineOffset = splineEnvelope.getPosition();
        if (!splineEnvelope.isGood() || splineLength <= 0
            || splineOffset + static_cast<std::size_t>(splineLength) + 2u
                != splineFrame.bytes.size())
            return false;
        std::vector<std::uint8_t> splineBody(
            splineFrame.bytes.begin() + static_cast<std::ptrdiff_t>(splineOffset),
            splineFrame.bytes.begin() + static_cast<std::ptrdiff_t>(
                splineOffset + static_cast<std::size_t>(splineLength)));
        if (!parse(splineBody) || probe.flags != (8 | 4)
            || probe.curvetype != 5)
            return false;

        DRW_Polyline polyface;
        polyface.flags = 64 | 1; // PFACE body has no closed-M flag field.
        const auto rejectPolyface = [&]() {
            const auto seeded = writer.buffer();
            return !writer.encodeEntity(&polyface) && writer.buffer() == seeded;
        };
        if (!rejectPolyface()) return false;
        polyface.flags = 64;
        polyface.curvetype = 5; // PFACE body carries no group-75 field.
        if (!rejectPolyface()) return false;
        polyface.curvetype = 0;
        polyface.smoothM = 1;
        if (!rejectPolyface()) return false;
        polyface.smoothM = 0;
        polyface.basePoint.x = 0.25;
        if (!rejectPolyface()) return false;
        polyface.basePoint.x = 0.0;
        polyface.extPoint.x = 0.25;
        if (!rejectPolyface()) return false;
        polyface.extPoint.x = 0.0;
        polyface.defstawidth = 0.25; // no PFACE width field
        if (!rejectPolyface()) return false;
        polyface.defstawidth = 0.0;
        polyface.thickness = 0.5;
        if (!rejectPolyface()) return false;
        polyface.thickness = 0.0;
        polyface.vertexcount = 1; // PFACE counts coordinate VERTEX records.
        if (!rejectPolyface()) return false;
        polyface.vertexcount = 0;
        polyface.facecount = 1; // PFACE face count must match face records.
        if (!rejectPolyface()) return false;
        polyface.facecount = 0;
        if (!writer.encodeEntity(&polyface)) return false;

        const auto roundTripTopology = [&writer, &probe](
            const DRW_Polyline& source, int expectedFlags) {
            CapturedObjectFrame encoded;
            if (!captureObjectFrame(writer, source.handle, encoded))
                return false;
            dwgBuffer envelope(encoded.bytes.data(), encoded.bytes.size());
            const auto length = envelope.getModularShort();
            const auto offset = envelope.getPosition();
            if (!envelope.isGood() || length <= 0
                || offset + static_cast<std::size_t>(length) + 2u
                    != encoded.bytes.size())
                return false;
            dwgBuffer body(encoded.bytes.data() + offset,
                           static_cast<std::size_t>(length));
            return probe.parseDwg(DRW::AC1021, &body, 0u)
                && body.isGood() && probe.flags == expectedFlags
                && probe.vertexcount == source.vertexcount
                && probe.facecount == source.facecount;
        };
        if (!roundTripTopology(polyface, 64)) return false;

        const auto rejectPolylineWithoutMutation =
            [&writer](DRW_Polyline& value) {
                const auto seeded = writer.buffer();
                return !writer.encodeEntity(&value)
                    && writer.buffer() == seeded;
            };
        DRW_Polyline populatedPolyface;
        populatedPolyface.flags = 64;
        populatedPolyface.vertexcount = 4;
        populatedPolyface.facecount = 1;
        for (const DRW_Coord& point : std::array<DRW_Coord, 4>{{
                 {0.0, 0.0, 0.0}, {1.0, 0.0, 0.0},
                 {1.0, 1.0, 0.0}, {0.0, 1.0, 0.0}}}) {
            DRW_Vertex coordinate(point.x, point.y, point.z, 0.0);
            coordinate.setDwgSubtype(DRW_Vertex::DwgSubtype::Polyface);
            populatedPolyface.addVertex(coordinate);
        }
        DRW_Vertex face;
        face.setDwgSubtype(DRW_Vertex::DwgSubtype::PolyfaceFace);
        face.vindex1 = 1;
        face.vindex2 = 2;
        face.vindex3 = 3;
        face.vindex4 = 4;
        populatedPolyface.addVertex(face);
        populatedPolyface.vertexcount = 3;
        if (!rejectPolylineWithoutMutation(populatedPolyface)) return false;
        populatedPolyface.vertexcount = 4;
        populatedPolyface.facecount = 0;
        if (!rejectPolylineWithoutMutation(populatedPolyface)) return false;
        populatedPolyface.facecount = 1;
        if (!writer.encodeEntity(&populatedPolyface)
            || !roundTripTopology(populatedPolyface, 64))
            return false;

        DRW_Polyline mesh;
        mesh.flags = 16;
        mesh.thickness = 0.5; // mesh body has no thickness field
        const auto rejectMesh = [&]() {
            const auto seeded = writer.buffer();
            return !writer.encodeEntity(&mesh) && writer.buffer() == seeded;
        };
        if (!rejectMesh()) return false;
        mesh.thickness = 0.0;
        mesh.basePoint.z = 1.0;
        if (!rejectMesh()) return false;
        mesh.basePoint.z = 0.0;
        mesh.extPoint.y = 0.25;
        if (!rejectMesh()) return false;
        mesh.extPoint.y = 0.0;
        mesh.defendwidth = 0.5;
        if (!rejectMesh()) return false;
        mesh.defendwidth = 0.0;
        mesh.vertexcount = 1;
        mesh.facecount = 1; // MESH body counts define its vertex grid.
        if (!rejectMesh()) return false;
        mesh.vertexcount = 0;
        mesh.facecount = 0;
        if (!writer.encodeEntity(&mesh)
            || !roundTripTopology(mesh, 16))
            return false;

        DRW_Polyline meshGrid;
        meshGrid.flags = 16;
        meshGrid.vertexcount = 2;
        meshGrid.facecount = 2;
        for (const DRW_Coord& point : std::array<DRW_Coord, 4>{{
                 {0.0, 0.0, 0.0}, {1.0, 0.0, 0.0},
                 {1.0, 1.0, 0.0}, {0.0, 1.0, 0.0}}}) {
            DRW_Vertex vertex(point.x, point.y, point.z, 0.0);
            vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Mesh);
            meshGrid.addVertex(vertex);
        }
        meshGrid.vertexcount = 1;
        meshGrid.facecount = 3;
        if (!rejectPolylineWithoutMutation(meshGrid)) return false;
        meshGrid.vertexcount = 2;
        meshGrid.facecount = 2;
        return writer.encodeEntity(&meshGrid)
            && roundTripTopology(meshGrid, 16);
    }
