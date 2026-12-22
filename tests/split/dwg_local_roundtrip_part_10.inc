namespace {
// Test-only wire encoder: retain the normal entity frame while supplying a
// radius rejected by the production writer and reader.
template <typename T>
class InvalidRadiusWire final : public T {
public:
    [[nodiscard]] bool encodeDwg(DRW::Version version, dwgBufferW* buffer,
                                 std::uint32_t, dwgBufferW* strings,
                                 dwgBufferW* handles) override {
        drw_detail::DwgBodyWriter body(buffer, strings, handles, this->oType);
        if (!body.good()) return false;
        body.setObjectType(std::is_same_v<T, DRW_Arc> ? 17 : 18);
        auto* out = body.body();
        if (!this->encodeDwgCommon(version, out)) return false;
        out->put3BitDouble(this->basePoint);
        out->putBitDouble(this->radious);
        out->putThickness(this->thickness, true);
        out->putExtrusion(this->extPoint, true);
        if constexpr (std::is_same_v<T, DRW_Arc>) {
            out->putBitDouble(this->staangle);
            out->putBitDouble(this->endangle);
        }
        return this->encodeDwgEntHandle(version, body.handles()) && body.commit();
    }
};

class ReadOutcomeControl final : public dx_iface {
public:
    ReadOutcomeControl(dwgRW* writer, int kind, dwgRW* reader = nullptr,
                       DRW::Version sourceVersion = DRW::AC1027)
        : writer_(writer), reader_(reader), kind_(kind),
          opaque_(kind == 5
              ? libdxfrw_test::makeRawCustomObject(
                    sourceVersion, 700u, 0x700u, "TABLECONTENT",
                    "AcDbTableContent", "ACAD_TABLE")
              : kind == 7
                  ? libdxfrw_test::makeRawCustomObject(
                        sourceVersion, 700u, 0x700u, "MLINESTYLE",
                        "AcDbMlineStyle", "ACAD_MLINESTYLE")
                  : kind == 69
                      ? libdxfrw_test::makeRawCustomObject(
                            sourceVersion, 1293u, 0x700u,
                            "CSACDOCUMENTOPTIONS",
                            "AcDbCsacDocumentOptions",
                            "ObjectDBX Classes")
                  : kind == 70
                      ? libdxfrw_test::makeRawCustomObject(
                            sourceVersion,
                            DRW_DictionaryWithDefault::kDwgClassNum,
                            0x700u, "ACDBDICTIONARYWDFLT",
                            "AcDbDictionaryWithDefault", "ACAD")
                  : kind == 71
                      ? libdxfrw_test::makeRawCustomObject(
                            sourceVersion, 513u, 0x700u,
                            "LAYERFILTER", "AcDbLayerFilter", "ACAD",
                            0, "RECOVERY_LAYER")
                  : kind == 72
                      ? libdxfrw_test::makeRawCustomObject(
                            sourceVersion, 513u, 0x700u,
                            "GEOMAPIMAGE", "AcDbGeomapImage", "ACAD",
                            0, {}, [](dwgBufferW& body, dwgBufferW&,
                                      DRW::Version) {
                                body.putBitLong(8); // class version
                                body.put3BitDouble(DRW_Coord{1.0, 2.0, 3.0});
                                body.put2RawDouble(DRW_Coord{4.0, 5.0, 0.0});
                                body.putBitShort(3); // display properties
                                body.putBit(1); // clipping enabled
                                body.putRawChar8(50); // brightness
                                body.putRawChar8(60); // contrast
                                body.putRawChar8(10); // fade
                            })
                  : kind == 73
                      ? libdxfrw_test::makeRawProxyObject(sourceVersion, 0x700u)
                  : makeCliSkippedObject(kind, 0, sourceVersion)),
          opaqueSecond_(kind == 5
              ? libdxfrw_test::makeRawCustomObject(
                    sourceVersion, 700u, 0x702u, "TABLECONTENT",
                    "AcDbTableContent", "ACAD_TABLE")
              : makeCliSkippedObject(kind, 1, sourceVersion)),
          opaqueThird_(makeCliSkippedObject(kind, 2, sourceVersion)) {
        cData = &owned_;
        currentBlock = owned_.mBlock;
        if (kind_ == 8) {
            mlineStyle_.handle = 0x700u;
            mlineStyle_.name = "RECOVERY_BODY_PROFILE";
            mlineStyle_.description = "generated malformed-body control";
            DRW_MLineElement element;
            element.offset = 0.5;
            element.color = 256;
            element.linetypeIndex = 0;
            mlineStyle_.elements.push_back(element);
        }
        if (kind_ == 9) {
            dbColor_.handle = 0x700u;
            dbColor_.name = "RECOVERY_BODY_PROFILE";
            dbColor_.rgb = 0x123456;
            dbColor_.colorMethod = dwgColor::RGB;
        }
        if (kind_ == 11) {
            xrecord_.handle = 0x700u;
            xrecord_.m_cloning = 1;
            DRW_Variant value(1, UTF8STRING("generated recovery payload"));
            xrecord_.m_values.push_back(value);
            xrecord_.m_dataEntries.push_back(std::move(value));
        }
        if (kind_ == 12) {
            dictionaryVar_.handle = 0x700u;
            dictionaryVar_.m_schema = 0;
            dictionaryVar_.m_value = "generated recovery value";
        }
        if (kind_ == 13) {
            vbaProject_.handle = 0x700u;
            vbaProject_.m_data = {0x01u, 0x23u, 0x45u, 0x67u,
                                  0x89u, 0xABu, 0xCDu, 0xEFu};
            vbaProject_.m_dataSize = static_cast<std::uint32_t>(
                vbaProject_.m_data.size());
        }
        if (kind_ == 14) {
            blockRepresentation_.handle = 0x700u;
            blockRepresentation_.parentHandle =
                DRW::DwgNamedObjectsDictionaryHandle;
            blockRepresentation_.m_flag = 7u;
            blockRepresentation_.m_blockHandle =
                DRW::DwgModelSpaceBlockRecordHandle;
        }
        if (kind_ == 15) {
            group_.handle = 0x700u;
            group_.parentHandle = DRW::DwgAcadGroupDictionaryHandle;
            group_.name = "RECOVERY_GROUP";
            group_.m_description = "generated malformed GROUP body";
            group_.m_entityHandles = {0x701u};
        }
        if (kind_ == 16) {
            dictionary_.handle = 0x700u;
            dictionary_.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            dictionary_.name = "RECOVERY_DICTIONARY";
            dictionary_.cloning = 1;
            dictionary_.hardOwner = 0;
        }
        if (kind_ == 17) {
            vxControl_.handle = 0x700u;
            vxControl_.classVersion = 1u;
            vxControl_.flags = 0u;
        }
        if (kind_ == 18) {
            vxTableRecord_.handle = 0x700u;
            vxTableRecord_.classVersion = 1u;
            vxTableRecord_.flags = 0u;
            vxTableRecord_.name = "RECOVERY_VX_TABLE_RECORD";
        }
        if (kind_ == 19) {
            tvDeviceProperties_.handle = 0x700u;
            tvDeviceProperties_.flags = 0;
            tvDeviceProperties_.maxRegenThreads = 8;
            tvDeviceProperties_.antialiasingLevel =
                std::numeric_limits<double>::max();
        }
        if (kind_ == 20) {
            pointPath_.handle = 0x700u;
            pointPath_.m_classVersion = 1;
            pointPath_.m_point = DRW_Coord(
                std::numeric_limits<double>::max(), 2.0, 3.0);
        }
        if (kind_ == 21) {
            partialViewingIndex_.handle = 0x700u;
            DRW_PartialViewingIndexEntry entry;
            entry.extentsMin = DRW_Coord(
                std::numeric_limits<double>::max(), 2.0, 3.0);
            entry.extentsMax = DRW_Coord(
                std::numeric_limits<double>::max(), 20.0, 30.0);
            entry.objectHandle = 0x701u;
            partialViewingIndex_.m_entries.push_back(entry);
            partialViewingIndex_.m_entryCount = 1u;
            partialViewingIndex_.m_hasEntries = true;
        }
        if (kind_ == 22) {
            curvePath_.handle = 0x700u;
            curvePath_.m_classVersion = 1;
            curvePath_.m_entityHandle = 0x701u;
        }
        if (kind_ == 23) {
            plotSettings_.handle = 0x700u;
            plotSettings_.pageSetupName = "RECOVERY_PLOTSETTINGS";
            plotSettings_.printerConfig = "RECOVERY_PLOTTER.pc3";
            plotSettings_.paperSize = "A4";
            plotSettings_.marginLeft = 1.0;
            plotSettings_.paperWidth = 210.0;
            plotSettings_.paperHeight = 297.0;
        }
        if (kind_ == 24) {
            underlayDefinition_.handle = 0x700u;
            underlayDefinition_.kind = DRW_UnderlayDefinition::PDF;
            underlayDefinition_.filename = "RECOVERY_UNDERLAY.pdf";
            underlayDefinition_.sheetName = "RECOVERY_UNDERLAY_PAGE";
        }
        if (kind_ == 25) {
            material_.handle = 0x700u;
            material_.m_name = "RECOVERY_MATERIAL";
            material_.m_description = "generated malformed-body control";
        }
        if (kind_ == 26) {
            visualStyle_.handle = 0x700u;
            visualStyle_.desc = "generated malformed-body control";
            visualStyle_.type = 1;
        }
        if (kind_ >= 27 && kind_ <= 32) {
            renderSettings_.handle = 0x700u;
            renderSettings_.m_kind = static_cast<DRW_RenderSettings::Kind>(
                kind_ - 27);
            renderSettings_.m_classVersion = 1;
            switch (renderSettings_.m_kind) {
            case DRW_RenderSettings::Settings:
                renderSettings_.m_name = "RECOVERY_RENDERSETTINGS";
                renderSettings_.m_strings = {
                    "RECOVERY_RENDERSETTINGS", "",
                    "generated recovery control"};
                renderSettings_.m_longs = {1, 2};
                renderSettings_.m_bools = {true, false, true, false};
                break;
            case DRW_RenderSettings::Global:
                renderSettings_.m_name = "RECOVERY_RENDERGLOBAL";
                renderSettings_.m_strings = {"RECOVERY_RENDERGLOBAL"};
                renderSettings_.m_longs = {1, 7, 8};
                break;
            case DRW_RenderSettings::Environment:
                renderSettings_.m_name = "RECOVERY_RENDERENVIRONMENT";
                renderSettings_.m_strings = {"RECOVERY_RENDERENVIRONMENT"};
                renderSettings_.m_bools = {true, false, true};
                renderSettings_.m_bytes = {10, 20, 30};
                renderSettings_.m_doubles = {0.1, 0.9, 2.0, 3.0};
                break;
            case DRW_RenderSettings::Entry:
                renderSettings_.m_name = "RECOVERY_RENDERENTRY";
                renderSettings_.m_strings = {"RECOVERY_RENDERENTRY", "", ""};
                renderSettings_.m_longs = {1, 11, 12, 13, 14, 15, 16, 17};
                renderSettings_.m_shorts = {1, 2, 3, 4, 5, 6};
                renderSettings_.m_doubles = {1.5};
                break;
            case DRW_RenderSettings::RapidRT:
                renderSettings_.m_name = "RECOVERY_RENDERRAPIDRT";
                renderSettings_.m_strings = {
                    "RECOVERY_RENDERRAPIDRT", "", "generated recovery"};
                renderSettings_.m_longs = {1, 9, 2, 3, 4, 5, 6, 7};
                renderSettings_.m_bools = {true, false, true, false};
                renderSettings_.m_doubles = {0.25, 0.75};
                break;
            case DRW_RenderSettings::MentalRay:
                renderSettings_.m_name = "RECOVERY_RENDERMENTALRAY";
                renderSettings_.m_strings = {
                    "RECOVERY_RENDERMENTALRAY", "", "generated recovery"};
                renderSettings_.m_longs = {
                    1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
                renderSettings_.m_shorts = {1, 2, 3, 4, 5, 6, 7};
                renderSettings_.m_bools = {
                    true, false, true, false, true, false, true, false};
                renderSettings_.m_doubles = {
                    0.1, 0.2, 0.3, 0.4, 0.5, 0.6,
                    0.7, 0.8, 0.9, 1.0, 1.1, 1.2};
                if (sourceVersion >= DRW::AC1032)
                    renderSettings_.m_classVersion = renderSettings_.m_longs[0] = 2;
                renderSettings_.m_hasPredefined =
                    sourceVersion >= DRW::AC1032;
                renderSettings_.m_hasPredefinedPresent =
                    sourceVersion >= DRW::AC1032;
                break;
            }
        }
        if (kind_ == 33) {
            wipeoutVariables_.handle = 0x700u;
            wipeoutVariables_.m_classVersion = 0;
            wipeoutVariables_.m_displayFrame = 1;
            wipeoutVariables_.parentHandle =
                DRW::DwgNamedObjectsDictionaryHandle;
            wipeoutVariables_.reactorHandles = {
                DRW::DwgNamedObjectsDictionaryHandle};
            wipeoutVariables_.setDwgCommonObjectState(1, 1, false);
        }
        if (kind_ == 34) {
            rasterVariables_.handle = 0x700u;
            rasterVariables_.m_classVersion = 0;
            rasterVariables_.m_imageFrame = 1;
            rasterVariables_.m_imageQuality = 1;
            rasterVariables_.m_units = 1;
            rasterVariables_.parentHandle =
                DRW::DwgNamedObjectsDictionaryHandle;
            rasterVariables_.reactorHandles = {
                DRW::DwgNamedObjectsDictionaryHandle};
            rasterVariables_.setDwgCommonObjectState(1, 1, false);
        }
        if (kind_ >= 35 && kind_ <= 40) {
            background_.handle = 0x700u;
            background_.m_classVersion = 0;
            if (kind_ == 35) {
                background_.m_kind = DRW_Background::Solid;
                background_.m_solidColor = static_cast<int>(0xC2123456u);
            } else if (kind_ == 36) {
                background_.m_kind = DRW_Background::GroundPlane;
                background_.m_colorSkyZenith = static_cast<int>(0xC2112233u);
                background_.m_colorSkyHorizon = static_cast<int>(0xC2223344u);
                background_.m_colorUndergroundHorizon = static_cast<int>(0xC2334455u);
                background_.m_colorUndergroundAzimuth = static_cast<int>(0xC2445566u);
                background_.m_colorNear = static_cast<int>(0xC2556677u);
                background_.m_colorFar = static_cast<int>(0xC2667788u);
            } else if (kind_ == 37) {
                background_.m_kind = DRW_Background::Gradient;
                background_.m_colorTop = static_cast<int>(0xC2112233u);
                background_.m_colorMiddle = static_cast<int>(0xC2223344u);
                background_.m_colorBottom = static_cast<int>(0xC2334455u);
                background_.m_horizon = 0.2;
                background_.m_height = 0.8;
                background_.m_rotation = 1.5;
            } else if (kind_ == 38) {
                background_.m_kind = DRW_Background::Image;
                background_.m_fileName = "RECOVERY_BACKGROUND_IMAGE.png";
                background_.m_fitToScreen = true;
                background_.m_maintainAspect = true;
                background_.m_useTiling = false;
                background_.m_offset = {12.5, 34.5, 0.0};
                background_.m_scale = {1.25, 0.75, 0.0};
            } else if (kind_ == 39) {
                background_.m_kind = DRW_Background::Ibl;
                background_.m_iblName = "RECOVERY_BACKGROUND_IBL";
                background_.m_enabled = true;
                background_.m_displayImage = true;
                background_.m_rotation = 0.625;
                background_.m_secondaryBackgroundHandle = 0;
            } else {
                background_.m_kind = DRW_Background::Skylight;
                background_.m_sunHandle = 0xE900u;
            }
        }
        if (kind_ == 41) {
            motionPath_.handle = 0x700u;
            motionPath_.m_classVersion = 2;
            motionPath_.m_cameraPathHandle = 0xD925u;
            motionPath_.m_targetPathHandle = 0xD926u;
            motionPath_.m_viewTableHandle = 0xA700u;
            motionPath_.m_frames = 120;
            motionPath_.m_frameRate = 30;
            motionPath_.m_cornerDeceleration = true;
        }
        if (kind_ == 42) {
            sunStudy_.handle = 0x700u;
            sunStudy_.m_classVersion = 1;
            sunStudy_.m_setupName = "RECOVERY_SUNSTUDY";
            sunStudy_.m_description = "generated partial-read profile";
            sunStudy_.m_sheetSetName = "RECOVERY_SHEETSET";
            sunStudy_.m_sheetSubsetName = "RECOVERY_SUBSET";
            sunStudy_.m_outputType = 0;
            sunStudy_.m_useSubset = true;
            sunStudy_.m_selectDatesFromCalendar = true;
            sunStudy_.m_selectRangeOfDates = true;
            sunStudy_.m_startTime = 10;
            sunStudy_.m_endTime = 20;
            sunStudy_.m_interval = 5;
            sunStudy_.m_dates = {{2451545, 3600000}};
            sunStudy_.m_hours = {true, false, true};
            sunStudy_.m_shadePlotType = 2;
            sunStudy_.m_viewportCount = 3;
            sunStudy_.m_rowCount = 4;
            sunStudy_.m_columnCount = 5;
            sunStudy_.m_spacing = 1.5;
            sunStudy_.m_lockViewports = true;
            sunStudy_.m_labelViewports = false;
            sunStudy_.m_pageSetupWizardHandle = 0xA603u;
            sunStudy_.m_viewHandle = 0xA700u;
            sunStudy_.m_visualStyleHandle = 0xC000u;
            sunStudy_.m_textStyleHandle = 0xA800u;
        }
        if (kind_ == 43) {
            navisworksModelDef_.handle = 0x700u;
            navisworksModelDef_.m_flags = 3;
            navisworksModelDef_.m_path = "RECOVERY_MODEL.nwd";
            navisworksModelDef_.m_status = true;
            navisworksModelDef_.m_minExtent = DRW_Coord{-4.0, -5.0, -6.0};
            navisworksModelDef_.m_maxExtent = DRW_Coord{40.0, 50.0, 60.0};
            navisworksModelDef_.m_hostDrawingVisibility = true;
        }
        if (kind_ == 44) {
            sectionManager_.handle = 0x700u;
            sectionManager_.m_kind = DRW_Section::Manager;
            sectionManager_.m_isLive = true;
            sectionManager_.m_sectionHandles = {0xE800u};
        }
        if (kind_ == 45) {
            sectionSettings_.handle = 0x700u;
            sectionSettings_.m_kind = DRW_Section::Settings;
            sectionSettings_.m_currentType = 1;
            DRW_SectionTypeSettings type;
            type.m_type = 2;
            type.m_generation = 3;
            type.m_sourceHandles = {0x701u};
            type.m_destinationBlockHandle = 0x17u;
            type.m_destinationFile = "RECOVERY_SECTION.dwg";
            DRW_SectionGeometrySettings geometry;
            geometry.m_numGeometries = 1;
            geometry.m_hexIndex = 4;
            geometry.m_flags = 5;
            geometry.m_color = 6;
            geometry.m_layer = "RECOVERY_LAYER";
            geometry.m_lineType = "CONTINUOUS";
            geometry.m_lineTypeScale = 0.5;
            geometry.m_plotStyle = "RECOVERY_STYLE";
            geometry.m_lineWeight = 7;
            geometry.m_faceTransparency = 8;
            geometry.m_edgeTransparency = 9;
            geometry.m_hatchType = 1;
            geometry.m_hatchPattern = "SOLID";
            geometry.m_hatchAngle = 0.25;
            geometry.m_hatchSpacing = 0.75;
            geometry.m_hatchScale = 1.25;
            type.m_geometry.push_back(geometry);
            sectionSettings_.m_types.push_back(type);
        }
        if (kind_ == 46) {
            pointCloudColorMap_.handle = 0x700u;
            pointCloudColorMap_.m_classVersion = 1;
            pointCloudColorMap_.m_defaultIntensityColorScheme =
                "RECOVERY_INTENSITY";
            pointCloudColorMap_.m_defaultElevationColorScheme =
                "RECOVERY_ELEVATION";
            pointCloudColorMap_.m_defaultClassificationColorScheme =
                "RECOVERY_CLASSIFICATION";
            pointCloudColorMap_.m_colorRampCount = 1;
            DRW_PointCloudColorMapRamp colorRamp;
            colorRamp.m_classVersion = 2;
            colorRamp.m_rampCount = 2;
            colorRamp.m_colorSchemes = {
                "RECOVERY_RAMP_LOW", "RECOVERY_RAMP_HIGH"};
            pointCloudColorMap_.m_colorRamps.push_back(colorRamp);
            pointCloudColorMap_.m_classificationColorRampCount = 1;
            DRW_PointCloudColorMapRamp classificationRamp;
            classificationRamp.m_classVersion = 3;
            classificationRamp.m_rampCount = 1;
            classificationRamp.m_colorSchemes = {"RECOVERY_CLASS_A"};
            pointCloudColorMap_.m_classificationColorRamps.push_back(
                classificationRamp);
        }
        if (kind_ == 47) {
            pointCloudDefinition_.handle = 0x700u;
            pointCloudDefinition_.m_kind = DRW_PointCloudDef::Definition;
            pointCloudDefinition_.m_classVersion = 2;
            pointCloudDefinition_.m_sourceFilename = "RECOVERY_POINTCLOUD.rcs";
            pointCloudDefinition_.m_isLoaded = true;
            pointCloudDefinition_.m_pointCount = 456;
            pointCloudDefinition_.m_extentsMin = DRW_Coord{-1.0, -2.0, -3.0};
            pointCloudDefinition_.m_extentsMax = DRW_Coord{10.0, 20.0, 30.0};
        }
        if (kind_ == 48) {
            pointCloudDefinition_.handle = 0x700u;
            pointCloudDefinition_.m_kind = DRW_PointCloudDef::DefinitionEx;
            pointCloudDefinition_.m_classVersion = 2;
            pointCloudDefinition_.m_sourceFilename = "RECOVERY_POINTCLOUD_EX.rcs";
            pointCloudDefinition_.m_isLoaded = true;
            pointCloudDefinition_.m_pointCount = 789;
            pointCloudDefinition_.m_extentsMin = DRW_Coord{-4.0, -5.0, -6.0};
            pointCloudDefinition_.m_extentsMax = DRW_Coord{40.0, 50.0, 60.0};
        }
        if (kind_ == 59 || kind_ == 60) {
            pointCloudDefinition_.handle = 0x700u;
            pointCloudDefinition_.m_kind = kind_ == 60
                ? DRW_PointCloudDef::ReactorEx
                : DRW_PointCloudDef::Reactor;
            pointCloudDefinition_.m_classVersion = 2;
        }
        if (kind_ == 61) {
            sun_.handle = 0x700u;
            sun_.m_classVersion = 2;
            sun_.m_isOn = true;
            sun_.m_color = 7;
            sun_.m_intensity = 1.25;
            sun_.m_hasShadow = true;
            sun_.m_julianDay = 2450000;
            sun_.m_milliseconds = 3600000;
            sun_.m_isDaylightSavings = true;
            sun_.m_shadowType = 1;
            sun_.m_shadowMapSize = 256;
            sun_.m_shadowSoftness = 10;
        }
        if (kind_ == 62) {
            field_.handle = 0x700u;
            field_.m_evaluatorId = "ACAD";
            field_.m_fieldCode = "LOCAL_FIELD_CODE";
            field_.m_value.m_dataType = 1;
            field_.m_value.m_value = DRW_Variant(0, 42);
            field_.m_value.m_unitType = 12;
            field_.m_valueString = "42";
            field_.m_valueStringLength = 2;
        }
        if (kind_ == 63) {
            fieldList_.handle = 0x700u;
            fieldList_.m_unknown = 0;
            fieldList_.m_fieldHandles = {DRW::NoHandle};
        }
        if (kind_ == 64) {
            evaluationGraph_.handle = 0x700u;
            evaluationGraph_.m_value96 = 0;
            evaluationGraph_.m_value97 = 0;
        }
        if (kind_ == 65) {
            dimensionAssociation_.handle = 0x700u;
            dimensionAssociation_.m_dimensionHandle = DRW::NoHandle;
            dimensionAssociation_.m_associativityFlags = 0;
            dimensionAssociation_.m_isTransSpace = true;
        }
        if (kind_ == 66) {
            layout_.handle = 0x700u;
            layout_.parentHandle = 0xA604u;
            layout_.name = "LOCAL_RECOVERY_LAYOUT";
            layout_.layoutFlags = 1;
            layout_.paperSpaceBlockRecordHandle.ref =
                DRW::DwgPaperSpaceBlockRecordHandle;
            layoutSupplement_.handle = 0xA701u;
            layoutSupplement_.parentHandle = 0xA604u;
            layoutSupplement_.name = "LOCAL_RECOVERY_LAYOUT_SENTINEL";
            layoutSupplement_.layoutFlags = 1;
            layoutSupplement_.paperSpaceBlockRecordHandle.ref =
                DRW::DwgPaperSpaceBlockRecordHandle;
        }
        if (kind_ == 50) {
            mleaderStyle_.handle = 0x700u;
            mleaderStyle_.name = "RECOVERY_MLEADERSTYLE";
            mleaderStyle_.description = "generated malformed-body profile";
            mleaderStyle_.contentType = 2;
            mleaderStyle_.leaderType = 1;
            mleaderStyle_.maxLeaderPoints = 3;
            mleaderStyle_.landingGap = 0.25;
            mleaderStyle_.textDefault = "RECOVERY_MLEADER_TEXT";
            mleaderStyle_.textHeight = 2.5;
            mleaderStyle_.scaleFactor = 1.0;
            mleaderStyle_.leaderColor = 256;
            mleaderStyle_.textColor = 256;
            mleaderStyle_.blockColor = 256;
        }
        if (kind_ == 51) {
            spatialFilter_.handle = 0x700u;
            spatialFilter_.parentHandle =
                DRW::DwgModelSpaceBlockRecordHandle;
            spatialFilter_.m_boundaryPoints = {
                DRW_Coord{1.0, 2.0, 0.0},
                DRW_Coord{3.0, 4.0, 0.0}};
            spatialFilter_.m_normal = DRW_Coord{0.0, 0.0, 1.0};
            spatialFilter_.m_origin = DRW_Coord{5.0, 6.0, 7.0};
            spatialFilter_.m_displayBoundary = true;
            spatialFilter_.m_clipFrontPlane = true;
            spatialFilter_.m_frontDistance = 8.0;
            spatialFilter_.m_clipBackPlane = true;
            spatialFilter_.m_backDistance = 9.0;
            spatialFilter_.m_inverseInsertTransform.assign(12u, 0.0);
            spatialFilter_.m_insertTransform.assign(12u, 0.0);
        }
        if (kind_ == 52) {
            idBuffer_.handle = 0x700u;
            idBuffer_.parentHandle =
                DRW::DwgModelSpaceBlockRecordHandle;
            idBuffer_.classVersion = 0;
            idBuffer_.objIds = {0x701u};
        }
        if (kind_ == 53) {
            layerIndex_.handle = 0x700u;
            layerIndex_.parentHandle =
                DRW::DwgModelSpaceBlockRecordHandle;
            layerIndex_.timestamp1 = 100u;
            layerIndex_.timestamp2 = 200u;
            layerIndex_.entries.push_back(
                {1, "RECOVERY_LAYER", 0x702u});
            idBuffer_.handle = 0x702u;
            idBuffer_.parentHandle =
                DRW::DwgModelSpaceBlockRecordHandle;
            idBuffer_.classVersion = 0;
            idBuffer_.objIds = {0x703u};
        }
        if (kind_ == 54) {
            spatialIndex_.handle = 0x700u;
            spatialIndex_.parentHandle =
                DRW::DwgModelSpaceBlockRecordHandle;
            // Zero BL timestamps make the valid body short enough for a
            // selector-bit mutation to request an out-of-bounds payload on
            // R2010+ as well as older revisions. The production parser still
            // decides whether the candidate is malformed.
            spatialIndex_.timestamp1 = 0u;
            spatialIndex_.timestamp2 = 0u;
        }
        if (kind_ == 55) {
            lightList_.handle = 0x700u;
            lightList_.parentHandle =
                DRW::DwgModelSpaceBlockRecordHandle;
            lightList_.m_classVersion = 0;
            lightList_.m_lightCount = 0;
        }
        if (kind_ == 56) {
            geoData_.handle = 0x700u;
            geoData_.parentHandle =
                DRW::DwgModelSpaceBlockRecordHandle;
            geoData_.m_version = 2;
            geoData_.m_hostBlockHandle =
                DRW::DwgModelSpaceBlockRecordHandle;
            geoData_.m_coordinatesType = 2;
            geoData_.m_designPoint = DRW_Coord{100.0, 200.0, 300.0};
            geoData_.m_referencePoint = DRW_Coord{10.0, 20.0, 30.0};
            geoData_.m_upDirection = DRW_Coord{0.0, 0.0, 1.0};
            geoData_.m_northDirection = DRW_Coord{0.0, 1.0, 0.0};
            geoData_.m_horizontalUnitScale = 1.5;
            geoData_.m_horizontalUnits = 2;
            geoData_.m_verticalUnitScale = 2.5;
            geoData_.m_verticalUnits = 3;
            geoData_.m_scaleEstimationMethod = 1;
            geoData_.m_userSpecifiedScaleFactor = 1.25;
            geoData_.m_enableSeaLevelCorrection = true;
            geoData_.m_seaLevelElevation = 4.5;
            geoData_.m_coordinateProjectionRadius = 6.5;
            geoData_.m_coordinateSystemDefinition = "LOCAL_RECOVERY";
        }
        if (kind_ == 70) {
            dictionaryWithDefault_.handle = 0x700u;
            dictionaryWithDefault_.parentHandle =
                DRW::DwgModelSpaceBlockRecordHandle;
            dictionaryWithDefault_.cloning = 1;
            dictionaryWithDefault_.hardOwner = 0;
            dictionaryWithDefault_.m_defaultEntryHandle = 0xB200u;

            plotStyleDictionary_.handle = 0xB100u;
            plotStyleDictionary_.parentHandle =
                DRW::DwgNamedObjectsDictionaryHandle;
            plotStyleDictionary_.cloning = 1;
            plotStyleDictionary_.hardOwner = 0;
            plotStyleDictionary_.m_entries = {{"Normal", 0xB200u}};
            plotStyleDictionary_.m_defaultEntryHandle = 0xB200u;
            const bool hasPersistentReactorProfile = sourceVersion <= DRW::AC1024;
            if (hasPersistentReactorProfile) {
                plotStyleDictionary_.reactorHandles = {
                    DRW::DwgNamedObjectsDictionaryHandle};
            }
            plotStyleDictionary_.setDwgCommonObjectState(
                hasPersistentReactorProfile ? 1 : 0,
                sourceVersion >= DRW::AC1018 ? 1 : 0, false);

            plotStylePlaceholder_.handle = 0xB200u;
            plotStylePlaceholder_.parentHandle = plotStyleDictionary_.handle;
            if (hasPersistentReactorProfile)
                plotStylePlaceholder_.reactorHandles = {
                    plotStyleDictionary_.handle};
            plotStylePlaceholder_.setDwgCommonObjectState(
                hasPersistentReactorProfile ? 1 : 0,
                sourceVersion >= DRW::AC1018 ? 1 : 0, false);
        }
        if (kind_ == 58) {
            tableStyle_.handle = 0x700u;
            tableStyle_.parentHandle =
                DRW::DwgModelSpaceBlockRecordHandle;
            tableStyle_.m_name = "RECOVERY_TABLESTYLE";
            if (sourceVersion >= DRW::AC1024) {
                tableStyle_.m_r24PrefixPresent = true;
                tableStyle_.m_r24ClassVersion = 0u;
                tableStyle_.m_r24UnknownValue1 = 8;
                tableStyle_.m_r24UnknownValue2 = 101;
                tableStyle_.m_unknownHandle = 0x702u;
                tableStyle_.m_tableCellStyle.m_type = 5;
                tableStyle_.m_tableCellStyle.m_id = 4;
                tableStyle_.m_tableCellStyle.m_styleClass = 2;
                tableStyle_.m_tableCellStyle.m_name = "Table";
                constexpr int styleClasses[] = {1, 1, 2};
                constexpr const char *styleNames[] = {
                    "_TITLE", "_HEADER", "_DATA"};
                for (int index = 0; index < 3; ++index) {
                    DRW_TableStyleCellStyle style;
                    style.m_type = 5;
                    style.m_hasData = true;
                    style.m_contentFormat.m_cellAlignment = 5;
                    style.m_contentFormat.m_textStyleHandle =
                        DRW::DwgStandardTextStyleHandle;
                    style.m_id = index + 1;
                    style.m_styleClass = styleClasses[index];
                    style.m_name = styleNames[index];
                    for (int edge = 0; edge < 6; ++edge) {
                        DRW_TableStyleBorder border;
                        border.m_edgeFlags = 1 << edge;
                        border.m_lineTypeHandle =
                            DRW::DwgLtypeByBlockHandle;
                        style.m_borders.push_back(border);
                    }
                    tableStyle_.m_cellStyles.push_back(std::move(style));
                }
            } else {
                tableStyle_.m_flowDirection = 0;
                tableStyle_.m_flags = 0;
                tableStyle_.m_horizontalCellMargin = 0.1;
                tableStyle_.m_verticalCellMargin = 0.2;
                for (int rowIndex = 0; rowIndex < 3; ++rowIndex) {
                    DRW_TableStyleRowStyle row;
                    row.m_textHeight = 1.0 + rowIndex;
                    row.m_textAlignment = rowIndex + 1;
                    row.m_textStyleHandle =
                        DRW::DwgStandardTextStyleHandle;
                    row.m_textColor = 256;
                    row.m_fillColor = 256;
                    for (int borderIndex = 0; borderIndex < 6;
                         ++borderIndex) {
                        DRW_TableStyleBorder border;
                        border.m_edgeFlags = 1 << borderIndex;
                        border.m_visible = 1;
                        row.m_borders.push_back(border);
                    }
                    tableStyle_.m_rowStyles.push_back(std::move(row));
                }
            }
        }
        if (kind_ == 6) {
            // Retain the encoded object type and handle, but truncate before
            // EED/reactor state so the reader's independent common-prologue
            // validation fails without corrupting the outer DWG framing.
            dwgBuffer probe(opaque_.m_rawBytes.data(),
                            opaque_.m_rawBytes.size());
            (void)probe.getObjType(sourceVersion);
            if (sourceVersion > DRW::AC1014
                && sourceVersion < DRW::AC1024)
                (void)probe.getRawLong32();
            (void)probe.getHandle();
            const std::uint64_t usedBits = probe.getPosition() * 8u
                + probe.getBitPos();
            const std::uint64_t prefixBytes = (usedBits + 7u) / 8u;
            if (probe.isGood()
                && prefixBytes <= opaque_.m_rawBytes.size())
                opaque_.m_rawBytes.resize(
                    static_cast<std::size_t>(prefixBytes));
            opaque_.m_objectSize = static_cast<std::uint32_t>(
                opaque_.m_rawBytes.size());
            opaque_.m_bodyBitSize = 0u;
        }
    }
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeAppId() override {}
    void writeDwgClasses() override {
        if (kind_ == 9) {
            wrote = writer_->registerDbColorObjectClass(&dbColor_) && wrote;
        } else if (kind_ == 12) {
            wrote = writer_->registerDictionaryVarObjectClass(
                &dictionaryVar_) && wrote;
        } else if (kind_ == 15) {
            wrote = writer_->registerDwgGroupDictionaryEntry(
                group_.name, group_.handle) && wrote;
        } else if (kind_ == 16) {
            wrote = writer_->registerDwgNamedObjectDictionaryEntry(
                dictionary_.name, dictionary_.handle) && wrote;
        } else if (kind_ == 17) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerVxControlObjectClass(&vxControl_) && wrote;
        } else if (kind_ == 18) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerVxTableRecordObjectClass(&vxTableRecord_)
                    && wrote;
        } else if (kind_ == 19) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerTvDevicePropertiesObjectClass(
                      &tvDeviceProperties_) && wrote;
        } else if (kind_ == 20) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerPointPathObjectClass(&pointPath_) && wrote;
        } else if (kind_ == 21) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerPartialViewingIndexObjectClass(
                      &partialViewingIndex_) && wrote;
        } else if (kind_ == 22) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerCurvePathObjectClass(&curvePath_) && wrote;
        } else if (kind_ == 23) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerPlotSettingsObjectClass(
                      plotSettings_.handle)
                    && wrote;
        } else if (kind_ == 24) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerUnderlayDefinitionObjectClass(
                      &underlayDefinition_) && wrote;
        } else if (kind_ == 25) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerMaterialObjectClass(&material_) && wrote;
        } else if (kind_ == 26) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerVisualStyleObjectClass(&visualStyle_)
                    && wrote;
        } else if (kind_ >= 27 && kind_ <= 32) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerRenderSettingsObjectClass(
                      &renderSettings_) && wrote;
        } else if (kind_ == 33) {
            wrote = writer_->registerDwgNamedObjectDictionaryEntry(
                "ACAD_WIPEOUT_VARS",
                hasMalformedObject_ ? opaque_.m_handle
                                    : wipeoutVariables_.handle) && wrote;
            if (hasMalformedObject_) {
                wrote = writer_->registerRawDwgObjectClass(&opaque_) && wrote;
            } else {
                wrote = writer_->registerWipeoutVariablesObjectClass(
                    &wipeoutVariables_) && wrote;
            }
        } else if (kind_ == 34) {
            wrote = writer_->registerDwgNamedObjectDictionaryEntry(
                "ACAD_IMAGE_VARS",
                hasMalformedObject_ ? opaque_.m_handle
                                    : rasterVariables_.handle) && wrote;
            if (hasMalformedObject_) {
                wrote = writer_->registerRawDwgObjectClass(&opaque_) && wrote;
            } else {
                wrote = writer_->registerRasterVariablesObjectClass(
                    &rasterVariables_) && wrote;
            }
        } else if (kind_ >= 35 && kind_ <= 40) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerBackgroundObjectClass(&background_)
                    && wrote;
        } else if (kind_ == 41) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerMotionPathObjectClass(&motionPath_) && wrote;
        } else if (kind_ == 42) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerSunStudyObjectClass(&sunStudy_) && wrote;
        } else if (kind_ == 43) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerNavisworksModelDefObjectClass(
                      &navisworksModelDef_) && wrote;
        } else if (kind_ == 44) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerSectionObjectClass(&sectionManager_)
                    && wrote;
        } else if (kind_ == 45) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerSectionObjectClass(&sectionSettings_)
                    && wrote;
        } else if (kind_ == 46) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerPointCloudColorMapObjectClass(
                      &pointCloudColorMap_) && wrote;
        } else if (kind_ == 47 || kind_ == 48
                   || kind_ == 59 || kind_ == 60) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerPointCloudDefObjectClass(
                      &pointCloudDefinition_) && wrote;
        } else if (kind_ == 61) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerSunObjectClass(&sun_) && wrote;
        } else if (kind_ == 50) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerMLeaderStyleObjectClass(
                      &mleaderStyle_) && wrote;
        } else if (kind_ == 51) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerSpatialFilterObjectClass(
                      &spatialFilter_) && wrote;
        } else if (kind_ == 52) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerIDBufferObjectClass(&idBuffer_) && wrote;
        } else if (kind_ == 53) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerLayerIndexObjectClass(&layerIndex_) && wrote;
            wrote = writer_->registerIDBufferObjectClass(&idBuffer_) && wrote;
        } else if (kind_ == 54) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerSpatialIndexObjectClass(&spatialIndex_)
                    && wrote;
        } else if (kind_ == 55) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerLightListObjectClass(&lightList_) && wrote;
        } else if (kind_ == 56) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerGeoDataObjectClass(&geoData_) && wrote;
        } else if (kind_ == 58) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerTableStyleObjectClass(&tableStyle_) && wrote;
        } else if (kind_ == 62) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerFieldObjectClass(&field_) && wrote;
        } else if (kind_ == 63) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerFieldListObjectClass(&fieldList_) && wrote;
        } else if (kind_ == 64) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerEvaluationGraphObjectClass(
                      &evaluationGraph_) && wrote;
        } else if (kind_ == 65) {
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerDimensionAssociationObjectClass(
                      &dimensionAssociation_) && wrote;
        } else if (kind_ == 66) {
            wrote = writer_->registerDwgNamedObjectDictionaryEntry(
                "ACAD_LAYOUT", 0xA604u) && wrote;
            if (hasMalformedObject_)
                wrote = writer_->registerRawDwgObjectClass(&opaque_) && wrote;
        } else if (kind_ == 70) {
            wrote = writer_->registerDwgNamedObjectDictionaryEntry(
                "ACAD_PLOTSTYLENAME", plotStyleDictionary_.handle)
                && wrote;
            wrote = hasMalformedObject_
                ? writer_->registerRawDwgObjectClass(&opaque_) && wrote
                : writer_->registerDictionaryWithDefaultObjectClass(
                      &dictionaryWithDefault_) && wrote;
            wrote = writer_->registerDictionaryWithDefaultObjectClass(
                &plotStyleDictionary_) && wrote;
        } else if (kind_ == 71) {
            wrote = writer_->registerRawDwgObjectClass(&opaque_) && wrote;
        } else if (kind_ == 72) {
            wrote = writer_->registerRawDwgObjectClass(&opaque_) && wrote;
        } else if (kind_ == 73) {
            wrote = writer_->registerRawDwgObjectClass(&opaque_) && wrote;
        } else if (kind_ == 7 && !opaque_.m_className.empty()) {
            wrote = writer_->registerRawDwgObjectClass(&opaque_) && wrote;
        } else if (kind_ >= 2 && kind_ != 7 && kind_ != 8
                   && kind_ != 11 && kind_ != 13 && kind_ != 14
                   && kind_ != 15 && kind_ != 16 && kind_ != 17
                   && kind_ != 18 && kind_ != 19 && kind_ != 20
                   && kind_ != 21 && kind_ != 22 && kind_ != 23
                   && kind_ != 24 && kind_ != 25 && kind_ != 26
                   && !(kind_ >= 27 && kind_ <= 32) && kind_ != 33
                   && kind_ != 34 && !(kind_ >= 35 && kind_ <= 40)
                   && kind_ != 41 && kind_ != 42 && kind_ != 43
                   && kind_ != 44 && kind_ != 45 && kind_ != 46
                   && kind_ != 47 && kind_ != 48 && kind_ != 50
                   && kind_ != 62 && kind_ != 63 && kind_ != 64
                   && kind_ != 65 && kind_ != 66
                   && kind_ != 59 && kind_ != 60 && kind_ != 61) {
            wrote = writer_->registerRawDwgObjectClass(&opaque_) && wrote;
            if (kind_ == 3 || kind_ == 4 || kind_ == 5) {
                wrote = writer_->registerRawDwgObjectClass(&opaqueSecond_) && wrote;
            }
            if (kind_ == 3 || kind_ == 4) {
                wrote = writer_->registerRawDwgObjectClass(&opaqueThird_) && wrote;
            }
        }
    }
    void writeObjects() override {
        if (kind_ == 8) {
            wrote = writer_->writeMLineStyle(&mlineStyle_) && wrote;
        } else if (kind_ == 9) {
            wrote = writer_->writeDbColor(&dbColor_) && wrote;
        } else if (kind_ == 11) {
            wrote = writer_->writeXRecord(&xrecord_) && wrote;
        } else if (kind_ == 12) {
            wrote = writer_->writeDictionaryVar(&dictionaryVar_) && wrote;
        } else if (kind_ == 13) {
            wrote = writer_->writeVbaProject(&vbaProject_) && wrote;
        } else if (kind_ == 14) {
            wrote = writer_->writeBlockRepresentationData(
                &blockRepresentation_) && wrote;
        } else if (kind_ == 15) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeGroup(&group_)) && wrote;
        } else if (kind_ == 16) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeDictionary(&dictionary_)) && wrote;
        } else if (kind_ == 17) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeVxControl(&vxControl_)) && wrote;
        } else if (kind_ == 18) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeVxTableRecord(&vxTableRecord_))
                    && wrote;
        } else if (kind_ == 19) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeTvDeviceProperties(
                               &tvDeviceProperties_)) && wrote;
        } else if (kind_ == 20) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writePointPath(&pointPath_)) && wrote;
        } else if (kind_ == 21) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writePartialViewingIndex(
                               &partialViewingIndex_)) && wrote;
        } else if (kind_ == 22) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeCurvePath(&curvePath_)) && wrote;
        } else if (kind_ == 23) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writePlotSettings(&plotSettings_)) && wrote;
        } else if (kind_ == 24) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeUnderlayDefinition(
                               &underlayDefinition_)) && wrote;
        } else if (kind_ == 25) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeMaterial(&material_)) && wrote;
        } else if (kind_ == 26) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeVisualStyle(&visualStyle_)) && wrote;
        } else if (kind_ >= 27 && kind_ <= 32) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeRenderSettings(&renderSettings_))
                && wrote;
        } else if (kind_ == 33) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeWipeoutVariables(
                               &wipeoutVariables_)) && wrote;
        } else if (kind_ == 34) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeRasterVariables(
                               &rasterVariables_)) && wrote;
        } else if (kind_ >= 35 && kind_ <= 40) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeBackground(&background_)) && wrote;
        } else if (kind_ == 41) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeMotionPath(&motionPath_)) && wrote;
        } else if (kind_ == 42) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeSunStudy(&sunStudy_)) && wrote;
        } else if (kind_ == 43) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeNavisworksModelDef(
                               &navisworksModelDef_)) && wrote;
        } else if (kind_ == 44) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeSection(&sectionManager_)) && wrote;
        } else if (kind_ == 45) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeSection(&sectionSettings_)) && wrote;
        } else if (kind_ == 46) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writePointCloudColorMap(
                               &pointCloudColorMap_)) && wrote;
        } else if (kind_ == 47 || kind_ == 48
                   || kind_ == 59 || kind_ == 60) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writePointCloudDef(
                               &pointCloudDefinition_)) && wrote;
        } else if (kind_ == 61) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeSun(&sun_)) && wrote;
        } else if (kind_ == 50) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeMLeaderStyle(&mleaderStyle_)) && wrote;
        } else if (kind_ == 51) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeSpatialFilter(&spatialFilter_))
                    && wrote;
        } else if (kind_ == 52) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeIDBuffer(&idBuffer_)) && wrote;
        } else if (kind_ == 53) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeLayerIndex(&layerIndex_)) && wrote;
            wrote = writer_->writeIDBuffer(&idBuffer_) && wrote;
        } else if (kind_ == 54) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeSpatialIndex(&spatialIndex_)) && wrote;
        } else if (kind_ == 55) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeLightList(&lightList_)) && wrote;
        } else if (kind_ == 56) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeGeoData(&geoData_)) && wrote;
        } else if (kind_ == 58) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeTableStyle(&tableStyle_)) && wrote;
        } else if (kind_ == 62) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeField(&field_)) && wrote;
        } else if (kind_ == 63) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeFieldList(&fieldList_)) && wrote;
        } else if (kind_ == 64) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeEvaluationGraph(&evaluationGraph_))
                    && wrote;
        } else if (kind_ == 65) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeDimensionAssociation(
                               &dimensionAssociation_)) && wrote;
        } else if (kind_ == 66) {
            DRW_Dictionary layoutDictionary;
            layoutDictionary.handle = 0xA604u;
            layoutDictionary.parentHandle =
                DRW::DwgNamedObjectsDictionaryHandle;
            layoutDictionary.cloning = 1;
            layoutDictionary.hardOwner = 1;
            layoutDictionary.m_entries = hasMalformedObject_
                ? std::vector<DRW_Dictionary::Entry>{
                    {"LOCAL_RECOVERY_LAYOUT_SENTINEL", 0xA701u}}
                : std::vector<DRW_Dictionary::Entry>{
                    {"LOCAL_RECOVERY_LAYOUT", 0x700u}};
            wrote = writer_->writeDictionary(&layoutDictionary) && wrote;
            if (hasMalformedObject_) {
                wrote = writer_->writeLayout(&layoutSupplement_) && wrote;
                wrote = writer_->writeRawDwgObject(&opaque_) && wrote;
            } else {
                wrote = writer_->writeLayout(&layout_) && wrote;
            }
        } else if (kind_ == 70) {
            wrote = (hasMalformedObject_
                         ? writer_->writeRawDwgObject(&opaque_)
                         : writer_->writeDictionaryWithDefault(
                               &dictionaryWithDefault_)) && wrote;
            wrote = writer_->writeDictionaryWithDefault(
                &plotStyleDictionary_) && wrote;
            wrote = writer_->writeAcDbPlaceholder(&plotStylePlaceholder_)
                && wrote;
        } else if (kind_ == 71) {
            wrote = writer_->writeRawDwgObject(&opaque_) && wrote;
        } else if (kind_ == 72) {
            wrote = writer_->writeRawDwgObject(&opaque_) && wrote;
        } else if (kind_ == 73) {
            wrote = writer_->writeRawDwgObject(&opaque_) && wrote;
        } else if (kind_ >= 2) {
            wrote = writer_->writeRawDwgObject(&opaque_) && wrote;
            if (kind_ == 3 || kind_ == 4 || kind_ == 5) {
                wrote = writer_->writeRawDwgObject(&opaqueSecond_) && wrote;
            }
            if (kind_ == 3 || kind_ == 4) {
                wrote = writer_->writeRawDwgObject(&opaqueThird_) && wrote;
            }
        }
    }
    void writeEntities() override {
        if (kind_ >= 74 && kind_ <= 77) {
            const double radius = kind_ % 2 == 0 ? 0.0 : -2.5;
            if (kind_ < 76) {
                InvalidRadiusWire<DRW_Circle> circle;
                circle.radious = radius;
                wrote = writer_->writeCircle(&circle) && wrote;
            } else {
                InvalidRadiusWire<DRW_Arc> arc;
                arc.radious = radius;
                arc.staangle = 0.25;
                arc.endangle = 1.0;
                wrote = writer_->writeArc(&arc) && wrote;
            }
        }
        if (kind_ == 1) {
            // Generated malformed-record sentinel: the writer preserves the
            // non-finite coordinate, while the bounded LINE reader rejects
            // that record and must continue to the following valid LINE.
            NonFiniteDwgLineWire malformed;
            malformed.basePoint = {
                std::numeric_limits<double>::quiet_NaN(), 12, 13};
            malformed.secPoint = {21, 22, 23};
            wrote = writer_->writeLine(&malformed) && wrote;
        }
        DRW_Line line;
        if (kind_ == 15 || kind_ == 21 || kind_ == 22 || kind_ == 52
            || kind_ == 54 || kind_ == 55 || kind_ == 56 || kind_ == 58
            || kind_ == 66 || kind_ == 69 || kind_ == 70 || kind_ == 71
            || kind_ == 72 || kind_ == 73)
            line.handle = 0x701u;
        else if (kind_ == 53)
            line.handle = 0x703u;
        line.basePoint = {11, 12, 13}; line.secPoint = {21, 22, 23};
        wrote = writer_->writeLine(&line) && wrote;
    }
    void addLine(const DRW_Line& line) override { ++lines; dx_iface::addLine(line); }
    void addHatch(const DRW_Hatch* hatch) override { ++hatches; dx_iface::addHatch(hatch); }
    void addVport(const DRW_Vport& vport) override {
        ++vports;
        dx_iface::addVport(vport);
    }
    void addUnsupportedObject(const DRW_UnsupportedObject& object) override {
        if (reader_ != nullptr && object.m_handle == 0x700u) {
            capturedObject_ = object;
            hasCapturedObject_ = true;
        }
        dx_iface::addUnsupportedObject(object);
    }
    void setMalformedObject(const DRW_UnsupportedObject& object) {
        opaque_ = object;
        hasMalformedObject_ = true;
    }
    bool hasCapturedObject() const noexcept {
        return hasCapturedObject_;
    }
    const DRW_UnsupportedObject& capturedObject() const noexcept {
        return capturedObject_;
    }
    const DRW_UnsupportedObject& rawObject() const noexcept { return opaque_; }
    void addDwgFramePublication(const DRW_DwgFramePublication& frame) override {
        dx_iface::addDwgFramePublication(frame);
        if (reader_ != nullptr) {
            const auto observations = reader_->getReadObservations();
            liveObserved = liveObserved
                || (observations.frames.status == DRW_DwgFrameCoverageStatus::InProgress
                    && observations.frames.sourceFrames != 0);
        }
    }
    bool wrote{true};
    bool liveObserved{false};
    std::size_t lines{0}, hatches{0}, vports{0};
private:
    dwgRW* writer_;
    dwgRW* reader_;
    int kind_;
    DRW_UnsupportedObject opaque_;
    DRW_UnsupportedObject opaqueSecond_;
    DRW_UnsupportedObject opaqueThird_;
    DRW_MLineStyle mlineStyle_;
    DRW_DbColor dbColor_;
    DRW_XRecord xrecord_;
    DRW_DictionaryVar dictionaryVar_;
    DRW_VbaProject vbaProject_;
    DRW_BlockRepresentationData blockRepresentation_;
    DRW_Group group_;
    DRW_Dictionary dictionary_;
    DRW_VxControl vxControl_;
    DRW_VxTableRecord vxTableRecord_;
    DRW_TvDeviceProperties tvDeviceProperties_;
    DRW_PointPath pointPath_;
    DRW_PartialViewingIndex partialViewingIndex_;
    DRW_CurvePath curvePath_;
    DRW_PlotSettings plotSettings_;
    DRW_UnderlayDefinition underlayDefinition_;
    DRW_Material material_;
    DRW_VisualStyle visualStyle_;
    DRW_RenderSettings renderSettings_;
    DRW_WipeoutVariables wipeoutVariables_;
    DRW_RasterVariables rasterVariables_;
    DRW_Background background_;
    DRW_MotionPath motionPath_;
    DRW_SunStudy sunStudy_;
    DRW_NavisworksModelDef navisworksModelDef_;
    DRW_Section sectionManager_;
    DRW_Section sectionSettings_;
    DRW_PointCloudColorMap pointCloudColorMap_;
    DRW_PointCloudDef pointCloudDefinition_;
    DRW_Sun sun_;
    DRW_MLeaderStyle mleaderStyle_;
    DRW_SpatialFilter spatialFilter_;
    DRW_IDBuffer idBuffer_;
    DRW_LayerIndex layerIndex_;
    DRW_SpatialIndex spatialIndex_;
    DRW_LightList lightList_;
    DRW_GeoData geoData_;
    DRW_TableStyle tableStyle_;
    DRW_Field field_;
    DRW_FieldList fieldList_;
    DRW_EvaluationGraph evaluationGraph_;
    DRW_DimensionAssociation dimensionAssociation_;
    DRW_Layout layout_;
    DRW_Layout layoutSupplement_;
    DRW_DictionaryWithDefault dictionaryWithDefault_;
    DRW_DictionaryWithDefault plotStyleDictionary_;
    DRW_AcDbPlaceholder plotStylePlaceholder_;
    DRW_UnsupportedObject capturedObject_;
    bool hasCapturedObject_{false};
    bool hasMalformedObject_{false};
    dx_data owned_;
};

bool runDwgFixedMetadataPointerControls(const std::filesystem::path& directory) {
    // ODA 4.1/5.2: the metadata's 32-bit field at 0x28 points to 0x80.
    // Check literal output bytes for the R2004 family and the R2007 writer.
    // This is the complete 163-byte compressed file-header payload from the
    // ODA-produced single-LINE witness (DWG SHA256 d1c06f7818e18d22...c6b95534).
    // Its stored normal CRC is e5fc703350823e5b, not the seed1 result.
    const std::array<std::uint8_t, 163> producerPayload = {{
        0x20,0x00,0x00,0x02,0x00,0x70,0x60,0x02,0x6f,0x40,0x67,0x00,
        0x01,0x03,0x53,0x24,0x57,0x9e,0xa3,0x26,0x09,0x5d,0x77,0x08,
        0x02,0x04,0xc4,0x05,0x49,0xf2,0x2c,0x0b,0x43,0x00,0x48,0x60,
        0x09,0x16,0x77,0x08,0x86,0x01,0x15,0x78,0x02,0x66,0xc0,0x68,
        0x01,0x67,0x7f,0x02,0x01,0x20,0x68,0x01,0x12,0x7f,0x00,0x87,
        0x19,0x20,0x7f,0x01,0x40,0x77,0x00,0x02,0xf8,0x40,0x0c,0xde,
        0x3b,0xa7,0x20,0x5f,0x00,0xa3,0x60,0x08,0x76,0x31,0x00,0x7e,
        0x1a,0x0d,0x00,0x77,0x10,0x02,0x03,0xc6,0x03,0x93,0x8b,0x17,
        0x20,0xea,0x18,0x15,0x60,0x08,0x87,0x29,0x11,0x7f,0x0a,0x07,
        0xb4,0x68,0x00,0x01,0x44,0xfa,0x43,0x5a,0xba,0xc0,0x0d,0x05,
        0xd1,0x77,0x0e,0x68,0x90,0x4c,0xdb,0x14,0x9e,0x3d,0x5a,0x06,
        0x01,0x71,0x08,0x66,0x00,0x0f,0x01,0x32,0x54,0x53,0x67,0x7b,
        0xa8,0xa8,0x1d,0xee,0xc9,0xf1,0x7f,0x82,0xcd,0x77,0xbe,0x0a,
        0x22,0x21,0x5a,0xe4,0x51,0x41,0xe7}};
    const auto producerCrc = dwgUtil::crc64Normal(
        dwgUtil::updateSeed2(0u, producerPayload.size()),
        producerPayload.data(), producerPayload.size());
    if (producerCrc != UINT64_C(0xe5fc703350823e5b)
        || dwgUtil::crc64Normal(dwgUtil::updateSeed1(0u, producerPayload.size()),
             producerPayload.data(), producerPayload.size()) == producerCrc)
        return false;
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = directory / ("libdxfrw-fixed-metadata-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(root, error) || error) return false;
    struct Cleanup { std::filesystem::path path; ~Cleanup() {
        std::error_code ignored; std::filesystem::remove_all(path, ignored);
    }} cleanup{root};
    for (const auto& profile : {
             std::pair<const char*, DRW::Version>{"AC1018", DRW::AC1018},
             {"AC1021", DRW::AC1021}, {"AC1024", DRW::AC1024}}) {
        const auto path = root / (std::string(profile.first) + ".dwg");
        dwgRW writer(path.string().c_str());
        ReadOutcomeControl source(&writer, 0);
        if (!writer.write(&source, profile.second, true) || !source.wrote)
            return false;
        std::array<std::uint8_t, 44> bytes{};
        std::ifstream input(path, std::ios::binary);
        if (!input.read(reinterpret_cast<char*>(bytes.data()), bytes.size())
            || !std::equal(profile.first, profile.first + 6, bytes.begin())
            || bytes[0x28] != 0x80u || bytes[0x29] != 0u
            || bytes[0x2a] != 0u || bytes[0x2b] != 0u)
            return false;
        if (profile.second == DRW::AC1021) {
            // Decode the actual RS(255,239) file-header page and verify all
            // required repetitions, independently of the writer's buffers.
            std::array<std::uint8_t, 765> encoded{};
            std::array<std::uint8_t, 717> decoded{};
            input.seekg(0x80);
            if (!input.read(reinterpret_cast<char*>(encoded.data()), encoded.size())
                || !dwgRSCodec::decode239I(encoded.data(), decoded.data(), 3))
                return false;
            std::uint32_t rawSize = 0u;
            for (unsigned i = 0; i < 4; ++i)
                rawSize |= static_cast<std::uint32_t>(decoded[24u + i]) << (8u * i);
            std::int32_t signedSize = 0;
            std::memcpy(&signedSize, &rawSize, sizeof(signedSize));
            if (signedSize == 0 || signedSize == std::numeric_limits<std::int32_t>::min())
                return false;
            const std::size_t dataSize = static_cast<std::size_t>(
                signedSize < 0 ? -signedSize : signedSize);
            const std::size_t blockSize = (32u + dataSize + 7u) & ~std::size_t{7u};
            if (blockSize > decoded.size() / 2u)
                return false;
            for (std::size_t offset = blockSize;
                 offset <= decoded.size() - blockSize; offset += blockSize) {
                if (!std::equal(decoded.begin(), decoded.begin() + blockSize,
                                decoded.begin() + offset))
                    return false;
            }
            // The uncompressed header's Header2offset is relative to 0x480
            // and must point at the complete trailing 0x400-byte copy.
            if (signedSize != -272)
                return false;
            for (std::size_t i = 28u; i < 32u; ++i)
                if (decoded[i] != 0xffu) return false;
            std::uint64_t payloadCrc = 0u;
            for (unsigned i = 0; i < 8u; ++i)
                payloadCrc |= static_cast<std::uint64_t>(decoded[16u + i]) << (8u * i);
            if (payloadCrc != dwgUtil::crc64Normal(dwgUtil::updateSeed2(0u, dataSize),
                                                    decoded.data() + 32u, dataSize))
                return false;
            const auto validEnvelope = decoded;
            if (!dwgWriterLayoutValidation::validateR2007HeaderEnvelope(decoded.data(), decoded.size())
                || dwgWriterLayoutValidation::validateR2007HeaderEnvelope(decoded.data(), 31u))
                return false;
            decoded[28] = 0u; // Historical zero-extended negative length.
            if (dwgWriterLayoutValidation::validateR2007HeaderEnvelope(decoded.data(), decoded.size()))
                return false;
            decoded = validEnvelope;
            decoded[16] ^= 1u; // Stored checksum corruption.
            if (dwgWriterLayoutValidation::validateR2007HeaderEnvelope(decoded.data(), decoded.size()))
                return false;
            decoded = validEnvelope;
            decoded[32] ^= 1u; // Payload corruption with unchanged checksum.
            if (dwgWriterLayoutValidation::validateR2007HeaderEnvelope(decoded.data(), decoded.size()))
                return false;
            decoded = validEnvelope;
            if (!dwgWriterLayoutValidation::validateR2007HeaderEnvelope(decoded.data(), decoded.size()))
                return false;
            std::uint64_t header2Offset = 0u;
            for (unsigned i = 0; i < 8; ++i)
                header2Offset |= static_cast<std::uint64_t>(decoded[32u + 72u + i])
                    << (8u * i);
            input.seekg(0, std::ios::end);
            const auto end = input.tellg();
            if (end < std::streamoff{0x880}
                || header2Offset != static_cast<std::uint64_t>(end) - 0x880u)
                return false;
            std::array<std::uint8_t, 1024> firstHeader{};
            std::array<std::uint8_t, 1024> secondHeader{};
            input.seekg(0x80);
            if (!input.read(reinterpret_cast<char*>(firstHeader.data()),
                            firstHeader.size()))
                return false;
            input.seekg(static_cast<std::streamoff>(0x480u + header2Offset));
            if (!input.read(reinterpret_cast<char*>(secondHeader.data()),
                            secondHeader.size()) || firstHeader != secondHeader)
                return false;
        }
    }
    return true;
}

bool runRadiusDispatchControls(const std::filesystem::path& directory) {
    for (int kind = 74; kind <= 77; ++kind) {
        const auto path = directory / ("radius-dispatch-" + std::to_string(kind) + ".dwg");
        dwgRW writer(path.string().c_str());
        ReadOutcomeControl producer(&writer, kind);
        if (!writer.write(&producer, DRW::AC1027, true) || !producer.wrote)
            return false;
        dx_data data;
        ReadOutcomeControl reader(nullptr, 0);
        if (!reader.fileImport(path.string(), &data, false)) return false;
        const auto& outcome = data.dwgReadOutcome;
        const auto& observation = outcome.observations;
        if (!outcome.operationSucceeded || outcome.error != DRW::BAD_NONE
            || reader.lines != 1 || observation.entityParseFailures != 1
            || observation.frames.status != DRW_DwgFrameCoverageStatus::FinalizedPartial
            || observation.frames.dispositions[static_cast<std::size_t>(
                   DRW_DwgFrameDisposition::Failed)] != 1)
            return false;
    }
    return true;
}

bool runDwgReadOutcomeControls(const std::filesystem::path& directory) {
    if (!runRadiusDispatchControls(directory)) return false;
    std::array<std::filesystem::path, 3> paths;
    for (int kind = 0; kind != 3; ++kind) {
        paths[kind] = directory / ("read-outcome-" + std::to_string(kind) + ".dwg");
        dwgRW writer(paths[kind].string().c_str());
        ReadOutcomeControl producer(&writer, kind);
        if (!writer.write(&producer, DRW::AC1027, true) || !producer.wrote) {
            std::cerr << "Read-outcome control generation failed: kind=" << kind << '\n';
            return false;
        }
    }
    struct Capture {
        std::ostringstream errors, messages;
        std::streambuf* previousErrors{std::cerr.rdbuf(errors.rdbuf())};
        std::streambuf* previousMessages{std::cout.rdbuf(messages.rdbuf())};
        ~Capture() { std::cerr.rdbuf(previousErrors); std::cout.rdbuf(previousMessages); }
        void clear() { errors.str({}); errors.clear(); messages.str({}); messages.clear(); }
    } capture;
    int stage = -1;
    bool completed = false;
    struct FailureTrace {
        Capture& capture;
        int& stage;
        bool& completed;
        ~FailureTrace() {
            if (!completed) {
                std::ostream output(capture.previousErrors);
                output << "Read-outcome control failed at stage " << stage << '\n'
                    << capture.errors.str() << capture.messages.str();
            }
        }
    } trace{capture, stage, completed};
    dx_data data;
    ReadOutcomeControl importer(nullptr, 0);
    for (int kind : {1, 2, 0}) {
        stage = kind;
        capture.clear();
        if (!importer.fileImport(paths[kind].string(), &data, false)) return false;
        const auto& outcome = data.dwgReadOutcome;
        const auto& value = outcome.observations;
        if (!outcome.attempted || !outcome.operationSucceeded
                || outcome.error != DRW::BAD_NONE || outcome.sourceVersion != DRW::AC1027
                || value.frames.sourceFrames == 0 || value.objectParseFailures != 0)
            return false;
        const auto report = capture.errors.str();
        if (report.size() > dx_iface::DwgReadReportMaxBytes) return false;
        if (kind == 1) {
            if (value.entityParseFailures != 1 || importer.lines != 1 || importer.hatches != 0
                    || value.frames.status != DRW_DwgFrameCoverageStatus::FinalizedPartial
                    || value.frames.dispositions[static_cast<std::size_t>(DRW_DwgFrameDisposition::Failed)] != 1
                    || report.find("operationSucceeded=true") == std::string::npos
                    || report.find("entityParseFailures=1") == std::string::npos) {
                std::ostream diagnostics(capture.previousErrors);
                diagnostics << "Read-outcome partial sentinel: lines=" << importer.lines
                    << " hatches=" << importer.hatches << " parseFailures=" << value.entityParseFailures
                    << " status=" << static_cast<int>(value.frames.status) << '\n' << report;
                return false;
            }
        } else if (kind == 2) {
            if (value.entityParseFailures != 0 || value.skippedCustomClasses.instances != 1
                    || value.skippedUnsupportedObjects.instances != 1
                    || outcome.observedReceiptCarriers[1] != 1
                    || outcome.opaqueViewCallbacks < 1 || outcome.opaqueFramesRetainedByAdapter != 0
                    || value.frames.status != DRW_DwgFrameCoverageStatus::FinalizedComplete
                    || report.find("Observations overlap") == std::string::npos
                    || report.find("Opaque callbacks are not CLI retention/export") == std::string::npos)
                return false;
        } else {
            // The locally authored AC1027 writer currently uses the accepted
            // R2013+ HEADER compatibility envelope: the length includes the
            // optional high-size word. Preserve and assert that exact warning
            // instead of treating it as a clean, warning-free read.
            const auto& integrity = value.integrity;
            const bool expectedHeaderCompatibility = integrity.sourceRecorded == 1u
                && integrity.retained == 1u
                && integrity.rows[0].version == DRW::AC1027
                && integrity.rows[0].severity == DwgIntegritySeverity::Warning
                && integrity.rows[0].phase == DwgIntegrityPhase::SectionParser
                && integrity.rows[0].kind
                    == DwgIntegrityCheckKind::HeaderSectionCompatibility
                && integrity.rows[0].hasExpected
                && integrity.rows[0].expected == 496u
                && integrity.rows[0].hasObserved
                && integrity.rows[0].observed == 500u
                && report.find("kind=24") != std::string::npos
                && report.find("expected=496") != std::string::npos
                && report.find("observed=500") != std::string::npos;
            if (value.entityParseFailures != 0
                || value.skippedCustomClasses.sourceNames != 0
                || value.skippedUnsupportedObjects.sourceNames != 0
                || !expectedHeaderCompatibility
                || outcome.observedReceiptCarriers[1] != 0)
                return false;
        }
    }
    dwgRW liveReader(paths[0].string().c_str());
    stage = 3;
    ReadOutcomeControl liveConsumer(nullptr, 0, &liveReader);
    if (!liveReader.read(&liveConsumer, false) || !liveConsumer.liveObserved) return false;
    const auto final = liveReader.getReadObservations();
    if (final.frames.status != DRW_DwgFrameCoverageStatus::FinalizedComplete
            || final.frames.dispositions[static_cast<std::size_t>(DRW_DwgFrameDisposition::Published)]
                != final.frames.sourceFrames) return false;
    capture.clear();
    stage = 4;
    if (importer.fileImport((directory / "absent-read-outcome.dwg").string(), &data, false)
            || !data.dwgReadOutcome.attempted || data.dwgReadOutcome.operationSucceeded
            || data.dwgReadOutcome.error != DRW::BAD_OPEN
            || data.dwgReadOutcome.observations.frames.sourceFrames != 0
            || data.dwgReadOutcome.opaqueViewCallbacks != 0) return false;
    capture.clear();
    stage = 5;
    if (importer.fileImport((directory / "absent-read-outcome.other").string(), &data, false)
            || data.dwgReadOutcome.attempted || !capture.errors.str().empty()) return false;
    // Requested export revision and the captured DWG source outcome are
    // separate. A successful export must not erase observed partial coverage.
    stage = 6;
    dx_data exportData;
    dx_iface exportImporter;
    dx_iface exporter;
    if (!exportImporter.fileImport(paths[1].string(), &exportData, false)) return false;
    const auto sourceOutcome = exportData.dwgReadOutcome;
    if (!exporter.fileExport((directory / "read-outcome-export.dxf").string(),
                             DRW::AC1032, false, &exportData, false)
            || exportData.dwgReadOutcome.sourceVersion != sourceOutcome.sourceVersion
            || exportData.dwgReadOutcome.sourceVersion != DRW::AC1027
            || exportData.dwgReadOutcome.operationSucceeded != sourceOutcome.operationSucceeded
            || exportData.dwgReadOutcome.error != sourceOutcome.error
            || exportData.dwgReadOutcome.observations.entityParseFailures != 1
            || exportData.dwgReadOutcome.observations.frames.status != sourceOutcome.observations.frames.status
            || exportData.dwgReadOutcome.observedReceiptCarriers != sourceOutcome.observedReceiptCarriers)
        return false;
    {
        std::ifstream exported(directory / "read-outcome-export.dxf", std::ios::binary);
        dxfReaderAscii tags(&exported);
        bool requestedVersion = false;
        int code = 0;
        while (tags.readRec(&code)) {
            if (code == 9 && tags.getString() == "$ACADVER") {
                requestedVersion = tags.readRec(&code) && code == 1
                    && tags.getString() == "AC1032";
                break;
            }
        }
        if (!requestedVersion) return false;
    }
    // The default BYBLOCK CMC color is equivalent to index zero and may be
    // omitted by a legacy target. Nondefault color must still fail atomically.
    const auto legacyOutput = directory / "read-outcome-legacy-export.dxf";
    const std::string legacySentinel = "preserve unrepresentable DIMSTYLE\n";
    const auto required = exportData.headerC.vars.find("$REQUIREDVERSIONS");
    if (required == exportData.headerC.vars.end() || required->second == nullptr
        || required->second->type() != DRW_Variant::INTEGER64
        || required->second->i64_val() != 0)
        return false;
    exportData.headerC.addInt64("$REQUIREDVERSIONS", 7, 160);
    { std::ofstream file(legacyOutput, std::ios::binary); file << legacySentinel; }
    const bool rejectedRequirements = !exporter.fileExport(
        legacyOutput.string(), DRW::AC1018, false, &exportData, false);
    exportData.headerC.addInt64("$REQUIREDVERSIONS", 0, 160);
    {
        std::ifstream file(legacyOutput, std::ios::binary);
        if (!rejectedRequirements
            || std::string(std::istreambuf_iterator<char>(file), {}) != legacySentinel)
            return false;
    }
    if (!exporter.fileExport(legacyOutput.string(), DRW::AC1018, false,
                             &exportData, false))
        return false;
    dx_data legacyReadback;
    dx_iface legacyImporter;
    if (!legacyImporter.fileImport(legacyOutput.string(), &legacyReadback, false)
        || legacyReadback.dimStyles.empty()
        || exportData.dwgReadOutcome.observations.entityParseFailures != 1)
        return false;
    {
        std::ifstream exported(legacyOutput, std::ios::binary);
        dxfReaderAscii tags(&exported);
        bool requestedVersion = false;
        int code = 0;
        while (tags.readRec(&code)) {
            if (code == 9 && tags.getString() == "$ACADVER") {
                requestedVersion = tags.readRec(&code) && code == 1
                    && tags.getString() == "AC1018";
                break;
            }
        }
        if (!requestedVersion) return false;
    }
    if (exportData.dimStyles.empty()) return false;
    auto& dimstyle = exportData.dimStyles.front();
    const int originalFillColor = dimstyle.dimtfillclr;
    const auto originalFillMethod = dimstyle.dimtfillclrMethod;
    dimstyle.dimtfillclr = 3;
    dimstyle.dimtfillclrMethod = dwgColor::ACI;
    { std::ofstream file(legacyOutput, std::ios::binary); file << legacySentinel; }
    const bool nondefaultRejected = !exporter.fileExport(
        legacyOutput.string(), DRW::AC1018, false, &exportData, false);
    dimstyle.dimtfillclr = originalFillColor;
    dimstyle.dimtfillclrMethod = originalFillMethod;
    if (!nondefaultRejected) return false;
    {
        std::ifstream file(legacyOutput, std::ios::binary);
        if (std::string(std::istreambuf_iterator<char>(file), {}) != legacySentinel)
            return false;
    }
    if (!exporter.fileExport(legacyOutput.string(), DRW::AC1018, false,
                             &exportData, false)
        || exportData.dwgReadOutcome.observations.entityParseFailures != 1)
        return false;
    dx_data legacyRetryReadback;
    dx_iface legacyRetryImporter;
    if (!legacyRetryImporter.fileImport(legacyOutput.string(), &legacyRetryReadback, false)
        || legacyRetryReadback.dimStyles.empty())
        return false;
    const auto strictOutput = directory / "read-outcome-strict-export.dxf";
    const std::string strictSentinel = "preserve strict complete destination\n";
    {
        std::ofstream sentinel(strictOutput, std::ios::binary | std::ios::trunc);
        sentinel << strictSentinel;
        if (!sentinel.good()) return false;
    }
    if (exporter.fileExport(strictOutput.string(), DRW::AC1018, false,
                            &exportData, false, true))
        return false;
    {
        std::ifstream input(strictOutput, std::ios::binary);
        const std::string retained{std::istreambuf_iterator<char>(input),
                                   std::istreambuf_iterator<char>()};
        if (input.bad() || retained != strictSentinel) return false;
    }
    // Partial mode relaxes semantic completeness, not the AC1027 source
    // reference graph guard. This source contains a malformed HATCH and an
    // unqualified AC1027 graph, so the optional partial export remains
    // atomically refused until reference closure is implemented.
    stage = 7;
    if (exporter.fileExport(strictOutput.string(), DRW::AC1018, false,
                            &exportData, false, true,
                            dx_dxfSourceTextPolicy::RequireValidSource,
                            DRW::DxfTextWritePolicy::RequireLossless,
                            dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                            dx_dwgReadCompletenessPolicy::AllowPartial)
        || capture.errors.str().find(
               "AC1027 DWG source references are not fully qualified")
            == std::string::npos)
        return false;
    {
        std::ifstream input(strictOutput, std::ios::binary);
        const std::string retained{std::istreambuf_iterator<char>(input),
                                   std::istreambuf_iterator<char>()};
        if (input.bad() || retained != strictSentinel) return false;
    }

    const auto boundedRejectedOutput = directory / "read-outcome-bounded-rejected.dxf";
    const std::string boundedSentinel = "preserve unfinished frame ledger\n";
    {
        std::ofstream sentinel(boundedRejectedOutput, std::ios::binary | std::ios::trunc);
        sentinel << boundedSentinel;
        if (!sentinel.good()) return false;
    }
    auto& dispositions = exportData.dwgReadOutcome.observations.frames.dispositions;
    const auto publishedIndex = static_cast<std::size_t>(DRW_DwgFrameDisposition::Published);
    const auto pendingIndex = static_cast<std::size_t>(DRW_DwgFrameDisposition::Pending);
    if (dispositions[publishedIndex] == 0) return false;
    --dispositions[publishedIndex];
    ++dispositions[pendingIndex];
    const bool boundedRejected = !exporter.fileExport(
        boundedRejectedOutput.string(), DRW::AC1018, false, &exportData, false, true,
        dx_dxfSourceTextPolicy::RequireValidSource,
        DRW::DxfTextWritePolicy::RequireLossless,
        dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
        dx_dwgReadCompletenessPolicy::AllowPartial);
    --dispositions[pendingIndex];
    ++dispositions[publishedIndex];
    if (!boundedRejected) return false;
    {
        std::ifstream input(boundedRejectedOutput, std::ios::binary);
        const std::string retained{std::istreambuf_iterator<char>(input),
                                   std::istreambuf_iterator<char>()};
        if (input.bad() || retained != boundedSentinel) return false;
    }

    const auto invalidPolicyOutput = directory / "read-outcome-invalid-policy.dxf";
    const std::string invalidPolicySentinel = "preserve unknown policy destination\n";
    {
        std::ofstream sentinel(invalidPolicyOutput, std::ios::binary | std::ios::trunc);
        sentinel << invalidPolicySentinel;
        if (!sentinel.good()) return false;
    }
    const bool invalidPolicyRejected = !exporter.fileExport(
        invalidPolicyOutput.string(), DRW::AC1018, false, &exportData, false, true,
        dx_dxfSourceTextPolicy::RequireValidSource,
        DRW::DxfTextWritePolicy::RequireLossless,
        dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
        static_cast<dx_dwgReadCompletenessPolicy>(255u));
    if (!invalidPolicyRejected) return false;
    {
        std::ifstream input(invalidPolicyOutput, std::ios::binary);
        const std::string retained{std::istreambuf_iterator<char>(input),
                                   std::istreambuf_iterator<char>()};
        if (input.bad() || retained != invalidPolicySentinel) return false;
    }

    const auto ownerRejectedOutput = directory / "read-outcome-owner-rejected.dxf";
    const std::string ownerSentinel = "preserve owner closure destination\n";
    {
        std::ofstream sentinel(ownerRejectedOutput, std::ios::binary | std::ios::trunc);
        sentinel << ownerSentinel;
        if (!sentinel.good()) return false;
    }
    exportData.unmodeledDxfObjectSeen = true;
    const bool ownerRejected = !exporter.fileExport(
        ownerRejectedOutput.string(), DRW::AC1018, false, &exportData, false, true,
        dx_dxfSourceTextPolicy::RequireValidSource,
        DRW::DxfTextWritePolicy::RequireLossless,
        dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
        dx_dwgReadCompletenessPolicy::AllowPartial);
    exportData.unmodeledDxfObjectSeen = false;
    if (!ownerRejected) return false;
    {
        std::ifstream input(ownerRejectedOutput, std::ios::binary);
        const std::string retained{std::istreambuf_iterator<char>(input),
                                   std::istreambuf_iterator<char>()};
        if (input.bad() || retained != ownerSentinel) return false;
    }
    const auto dxfPath = directory / "read-outcome-reset.dxf";
    stage = 8;
    // fileImport historically appends callbacks to the supplied model. Do
    // not confuse duplicate accumulated handles with outcome-reset behavior.
    dx_data freshDxf;
    if (!exporter.fileExport(dxfPath.string(), DRW::AC1027, false, &freshDxf, false)
            || !importer.fileImport(dxfPath.string(), &data, false)
            || data.dwgReadOutcome.attempted) return false;
    completed = true;
    return true;
}

class DwgEedBoundaryFileWriter final : public dx_iface {
public:
    DwgEedBoundaryFileWriter(dwgRW* writer,
                             const std::vector<std::string>& values)
        : writer_(writer), values_(values) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }

    void collectDwgAppIds() override {
        DRW_AppId app;
        app.name = "EED_BOUNDARY_APP";
        appRegistered = writer_ != nullptr && writer_->addAppId(&app);
    }

    void writeEntities() override {
        if (writer_ == nullptr || !appRegistered)
            return;
        DRW_Line payloadLine;
        payloadLine.basePoint = {1.0, 2.0, 3.0};
        payloadLine.secPoint = {4.0, 5.0, 6.0};
        payloadLine.extData.push_back(std::make_shared<DRW_Variant>(
            1001, "EED_BOUNDARY_APP"));
        for (const std::string& value : values_)
            payloadLine.extData.push_back(
                std::make_shared<DRW_Variant>(1000, value));
        wrotePayloadLine = writer_->writeLine(&payloadLine);

        DRW_Line followingLine;
        followingLine.basePoint = {901.0, 902.0, 903.0};
        followingLine.secPoint = {904.0, 905.0, 906.0};
        wroteFollowingLine = writer_->writeLine(&followingLine);
    }

    bool appRegistered{false};
    bool wrotePayloadLine{false};
    bool wroteFollowingLine{false};

private:
    dwgRW* writer_;
    const std::vector<std::string>& values_;
    dx_data data_;
};

bool runDwgEedBoundaryFollowingObject() {
    constexpr std::size_t repeatedItems = 256u;
    constexpr std::uint32_t encodedDataBytes = 65536u;
    const auto nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const std::filesystem::path output = std::filesystem::temp_directory_path()
        / ("libdxfrw-dwg-eed-following-object-"
           + std::to_string(nonce) + ".dwg");
    struct RemoveOutput {
        std::filesystem::path path;
        ~RemoveOutput() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{output};

    std::vector<std::string> values;
    values.reserve(repeatedItems + 2u);
    for (std::size_t index = 0; index < repeatedItems; ++index) {
        const char marker = static_cast<char>('A' + index % 26u);
        values.emplace_back(126u, marker);
    }
    values.emplace_back(62u, 'X');
    values.emplace_back(63u, 'Y');
    std::size_t actualEncodedDataBytes = 0;
    for (const std::string& value : values)
        actualEncodedDataBytes += 3u + 2u * value.size();
    if (actualEncodedDataBytes != encodedDataBytes)
        return false;

    dwgRW writer(output.string().c_str());
    DwgEedBoundaryFileWriter source(&writer, values);
    const bool written = writer.write(&source, DRW::AC1021, true)
        && source.appRegistered && source.wrotePayloadLine
        && source.wroteFollowingLine;
    if (!written) {
        const DRW_OperationDiagnostic diagnostic = writer.getLastDiagnostic();
        std::cerr << "DWG EED boundary write failed: app="
                  << source.appRegistered << " payload="
                  << source.wrotePayloadLine << " following="
                  << source.wroteFollowingLine << " diagnostic="
                  << diagnostic.code << " — " << diagnostic.message << '\n';
        return false;
    }

    dx_data readback;
    dx_iface sink;
    sink.cData = &readback;
    sink.currentBlock = readback.mBlock;
    dwgRW reader(output.string().c_str());
    const bool read = reader.read(&sink, false);
    if (!read || readback.mBlock == nullptr) {
        std::cerr << "DWG EED boundary read failed: read=" << read
                  << " block=" << (readback.mBlock != nullptr)
                  << " error=" << reader.getError() << '\n';
        return false;
    }

    std::vector<const DRW_Line*> lines;
    for (const DRW_Entity* entity : readback.mBlock->ent) {
        const auto* line = dynamic_cast<const DRW_Line*>(entity);
        if (line != nullptr)
            lines.push_back(line);
    }
    if (lines.size() != 2u
        || lines[0]->basePoint.x != 1.0
        || lines[1]->basePoint.x != 901.0
        || lines[1]->secPoint.z != 906.0
        || lines[0]->extData.size() != values.size() + 1u
        || !lines[1]->extData.empty()) {
        std::cerr << "DWG EED boundary projection failed: lines="
                  << lines.size() << " payload-items="
                  << (lines.empty() ? 0u : lines[0]->extData.size())
                  << " following-items="
                  << (lines.size() < 2u ? 0u : lines[1]->extData.size())
                  << " error=" << reader.getError() << '\n';
        return false;
    }

    // The writer emits a second physical EED chunk for the 129-byte final
    // item rather than splitting an item. The local reader coalesces physical
    // repeats into one logical APPID group while preserving item order; this
    // is a structural round-trip observation, not independent semantic
    // acceptance.
    std::size_t valueIndex = 0;
    for (std::size_t index = 0; index < lines[0]->extData.size(); ++index) {
        const auto& item = lines[0]->extData[index];
        if (index == 0u) {
            if (item == nullptr || item->code() != 1001
                || item->type() != DRW_Variant::STRING
                || std::string(item->c_str()) != "EED_BOUNDARY_APP") {
                std::cerr << "DWG EED boundary APPID marker mismatch at "
                          << index << '\n';
                return false;
            }
        } else {
            if (valueIndex >= values.size() || item == nullptr
                || item->code() != 1000
                || item->type() != DRW_Variant::STRING
                || item->c_str() != values[valueIndex]) {
                std::cerr << "DWG EED boundary item mismatch at " << index
                          << " value=" << valueIndex << " code="
                          << (item == nullptr ? -1 : item->code()) << '\n';
                return false;
            }
            ++valueIndex;
        }
    }
    const bool passed = valueIndex == values.size()
        && lines[0]->extData.size() == values.size() + 1u;
    if (!passed)
        std::cerr << "DWG EED boundary logical group mismatch: values="
                  << valueIndex << " expected=" << values.size()
                  << " items=" << lines[0]->extData.size() << '\n';
    return passed;
}

bool runDwgReadReportBounds() {
    dx_dwgReadOutcome outcome;
    outcome.attempted = true;
    outcome.operationSucceeded = true;
    outcome.sourceVersion = DRW::AC1027;
    const auto maximum = std::numeric_limits<std::size_t>::max();
    for (auto* named : {&outcome.observations.skippedCustomClasses,
                        &outcome.observations.skippedUnsupportedObjects}) {
        named->retained = maximum; // Public-input clamp, not trusted array length.
        named->sourceNames = maximum;
        named->instances = maximum;
        named->omittedNames = maximum;
        named->omittedInstances = maximum;
        named->truncatedRetainedNames = maximum;
        named->omittedNameBytes = maximum;
        named->aggregateSaturated = true;
        for (auto& row : named->rows) {
            row.name.bytes.fill(0xff);
            row.name.bytes[0] = 0; row.name.bytes[1] = '\n';
            row.name.length = maximum;
            row.name.sourceBytes = maximum;
            row.instances = maximum;
        }
    }
    auto& integrity = outcome.observations.integrity;
    integrity.retained = maximum;
    integrity.sourceRecorded = maximum;
    integrity.extractionOmitted = maximum;
    integrity.reportedUpstreamDropped = maximum;
    integrity.truncatedRetainedNames = maximum;
    integrity.omittedNameBytes = maximum;
    for (auto& row : integrity.rows) {
        row.sectionName = outcome.observations.skippedCustomClasses.rows[0].name;
        row.logicalSectionId = std::numeric_limits<std::int32_t>::min();
        row.sectionDescriptorId = std::numeric_limits<std::int32_t>::min();
        row.pageId = row.fileOffset = row.expected = row.observed =
            std::numeric_limits<std::uint64_t>::max();
        row.logicalHandle = std::numeric_limits<std::uint32_t>::max();
        row.hasPageId = row.hasFileOffset = row.hasLogicalHandle =
            row.hasExpected = row.hasObserved = true;
    }
    std::ostringstream report;
    dx_iface::reportDwgReadOutcome(report, outcome);
    const auto text = report.str();
    if (text.empty() || text.size() > dx_iface::DwgReadReportMaxBytes
            || text.find("\\x00\\x0a\\xff") == std::string::npos
            || text.find("fileOffset=18446744073709551615") == std::string::npos
            || std::any_of(text.begin(), text.end(), [](unsigned char byte) { return byte > 127 || byte == 0; }))
        return false;
    outcome.sourceVersion = DRW::AC14;
    std::ostringstream legacyReport;
    dx_iface::reportDwgReadOutcome(legacyReport, outcome);
    if (legacyReport.str().find("sourceVersion=AC1.40 sourceVersionEnum=3") == std::string::npos)
        return false;
    struct FailingBuffer : std::streambuf {
        std::streamsize xsputn(const char*, std::streamsize) override {
            throw std::ios_base::failure("optional report sink failed");
        }
    } failingBuffer;
    std::ostream throwing(&failingBuffer);
    throwing.exceptions(std::ios::badbit | std::ios::failbit);
    dx_iface::reportDwgReadOutcome(throwing, outcome);
    return true;
}

bool writeHatchTangentLiteral(const std::filesystem::path& path, bool binary, int variant) {
    const auto hatch = makeHatchTangentControl(variant);
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (binary) stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
    std::unique_ptr<dxfWriter> tags;
    if (binary) tags = std::make_unique<dxfWriterBinary>(&stream);
    else tags = std::make_unique<dxfWriterAscii>(&stream);
    tags->setVersion("AC1027", true);
    tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
    tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1027");
    tags->writeString(0, "ENDSEC");
    tags->writeString(0, "SECTION"); tags->writeString(2, "ENTITIES");
    tags->writeString(0, "HATCH"); tags->writeString(5, "A0");
    tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
    tags->writeString(100, "AcDbHatch");
    tags->writeDouble(10, 0); tags->writeDouble(20, 0); tags->writeDouble(30, 5);
    tags->writeDouble(210, 0); tags->writeDouble(220, .6); tags->writeDouble(230, .8);
    tags->writeString(2, "SOLID"); tags->writeInt16(70, 1); tags->writeInt16(71, 0);
    tags->writeInt32(91, 1); tags->writeInt32(92, 1);
    tags->writeInt32(93, static_cast<int>(hatch->looplist.front()->objlist.size()));
    for (const auto& edge : hatch->looplist.front()->objlist) {
        const auto* spline = dynamic_cast<const DRW_Spline*>(edge.get());
        if (spline) {
            tags->writeInt16(72, 4); tags->writeInt32(94, 2);
            tags->writeInt16(73, 1); tags->writeInt16(74, 0);
            tags->writeInt32(95, 6); tags->writeInt32(96, 3);
            for (double knot : spline->knotslist) tags->writeDouble(40, knot);
            for (const auto& point : spline->controllist) {
                tags->writeDouble(10, point->x); tags->writeDouble(20, point->y);
            }
            tags->writeInt32(97, variant == 10 ? 1 : static_cast<int>(spline->fitlist.size()));
            for (const auto& point : spline->fitlist) {
                tags->writeDouble(11, point->x); tags->writeDouble(21, point->y);
            }
            if (variant == 14) {
                tags->writeDouble(11, 0); tags->writeDouble(21, 0); // Exceeds declared zero.
            }
            if (variant == 9) tags->writeDouble(22, 3); // Orphan Y, not a default X.
            if (spline->tgStart.x != 0 || spline->tgStart.y != 0 || variant == 7) {
                tags->writeDouble(12, spline->tgStart.x);
                if (variant == 12) return !tags->hasWriteError() && stream.good();
                if (variant != 8) tags->writeDouble(22, spline->tgStart.y);
            }
            if (spline->tgEnd.x != 0 || spline->tgEnd.y != 0 || variant == 7) {
                tags->writeDouble(13, spline->tgEnd.x); tags->writeDouble(23, spline->tgEnd.y);
            }
        } else {
            const auto& line = *static_cast<const DRW_Line*>(edge.get());
            tags->writeInt16(72, 1);
            tags->writeDouble(10, line.basePoint.x); tags->writeDouble(20, line.basePoint.y);
            tags->writeDouble(11, line.secPoint.x); tags->writeDouble(21, line.secPoint.y);
        }
    }
    const bool hasBoundaryHandle = variant == 6;
    tags->writeInt32(97, hasBoundaryHandle || variant == 11 ? 1 : 0);
    if (hasBoundaryHandle) tags->writeString(330, "B0");
    if (variant == 13) tags->writeInt32(97, 0); // Repeated loop boundary count.
    tags->writeInt16(75, 0); tags->writeInt16(76, 1); tags->writeInt32(98, 0);
    if (hasBoundaryHandle) {
        tags->writeString(0, "LINE"); tags->writeString(5, "B0");
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, "AcDbLine");
        tags->writeDouble(10, 0); tags->writeDouble(20, 3); tags->writeDouble(30, 4);
        tags->writeDouble(11, -2); tags->writeDouble(21, 3); tags->writeDouble(31, 4);
    }
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

bool verifyHatchTangentFile(const std::filesystem::path& path, int variant) {
    dx_data data;
    dx_iface reader;
    if (!reader.fileImport(path.string(), &data, false)
        || data.mBlock->ent.size() != (variant == 6 ? 2u : 1u))
        return false;
    const auto* hatch = dynamic_cast<const DRW_Hatch*>(data.mBlock->ent.front());
    return hatch && matchesHatchTangentControl(*hatch, variant);
}

bool runDxfHatchTangents(bool binary, const std::filesystem::path& directory, bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    bool valid = true;
    std::error_code ec;
    for (int variant = 0; variant != 15; ++variant) {
        const std::string stem = "libdxfrw-hatch-tangents-" + encoding + "-" + std::to_string(variant);
        const auto input = directory / (stem + "-input.dxf");
        const bool created = writeHatchTangentLiteral(input, binary, variant);
        bool readMatches;
        if (variant < 8) readMatches = created && verifyHatchTangentFile(input, variant);
        else {
            dx_data rejected;
            dx_iface reader;
            readMatches = created && !reader.fileImport(input.string(), &rejected, false)
                && rejected.mBlock->ent.empty();
        }
        if (!readMatches)
            std::cerr << "HATCH tangent literal " << variant << ' ' << encoding << " failed\n";
        valid = readMatches && valid;
        if (variant < 8 && variant != 6) {
            auto source = std::make_unique<dx_data>();
            source->mBlock->ent.push_back(makeHatchTangentControl(variant).release());
            for (int pass = 0; pass != 2; ++pass) {
                const auto output = directory / (stem + "-pass" + std::to_string(pass) + ".dxf");
                dx_iface writer;
                const bool written = writer.fileExport(output.string(), DRW::AC1027, binary, source.get(), false);
                const auto* original = dynamic_cast<const DRW_Hatch*>(source->mBlock->ent.front());
                const bool matches = written && original && matchesHatchTangentControl(*original, variant)
                    && verifyHatchTangentFile(output, variant);
                if (!matches)
                    std::cerr << "HATCH tangent model " << variant << ' ' << encoding
                              << " pass " << pass << " failed\n";
                valid = matches && valid;
                if (pass == 0 && written) {
                    source = std::make_unique<dx_data>();
                    dx_iface reader;
                    valid = reader.fileImport(output.string(), source.get(), false) && valid;
                }
                if (!keepOutput) std::filesystem::remove(output, ec);
                if (!written || source->mBlock->ent.empty()) break;
            }
        }
        if (!keepOutput || variant >= 8) std::filesystem::remove(input, ec);
    }
    for (int tangent = 0; tangent != 2; ++tangent) {
        dx_data source;
        auto hatch = makeHatchTangentControl(0);
        auto* spline = static_cast<DRW_Spline*>(hatch->looplist.front()->objlist.front().get());
        if (tangent == 0) spline->tgStart.x = std::numeric_limits<double>::quiet_NaN();
        else spline->tgEnd.y = std::numeric_limits<double>::infinity();
        source.mBlock->ent.push_back(hatch.release());
        const auto output = directory / ("libdxfrw-hatch-tangents-invalid-" + encoding + ".dxf");
        const std::string sentinel = "prior HATCH tangent destination\n";
        { std::ofstream previous(output, std::ios::binary | std::ios::trunc); previous << sentinel; }
        dx_iface writer;
        const bool written = writer.fileExport(output.string(), DRW::AC1027, binary, &source, false);
        std::ifstream saved(output, std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(saved)), {});
        valid = !written && bytes == sentinel && valid;
        std::filesystem::remove(output, ec);
    }
    return valid;
}
}
