namespace {
void LocalDwgInterface::writeBlocks()  {
        if (writer_ == nullptr)
            return;
        const std::uint32_t blockHandle = writer_->defineBlock(
            "LOCAL_BLOCK", DRW_Coord(0.0, 0.0, 0.0));
        if (blockHandle == 0 || !writer_->beginBlockContent(blockHandle))
            return;
        DRW_Line blockLine;
        blockLine.basePoint = DRW_Coord(80.0, 81.0, 0.0);
        blockLine.secPoint = DRW_Coord(82.0, 83.0, 0.0);
        wroteBlock_ = writer_->writeLine(&blockLine) && blockLine.handle != 0;
        DRW_Polyline blockPolyline;
        blockPolyline.vertexcount = 2;
        blockPolyline.addVertex(DRW_Vertex(86.0, 87.0, 0.0, 0.0));
        blockPolyline.addVertex(DRW_Vertex(88.0, 89.0, 0.0, 0.0));
        wroteBlockPolyline_ = writer_->writePolyline(&blockPolyline)
            && blockPolyline.handle != 0;
        if (wroteBlockPolyline_)
            recordWrittenPolyline(blockPolyline);
        if (expectedVersion_ >= DRW::AC1032 && writeOuterAnnotativeAttdef_) {
            DRW_Attdef annotativeAttdef;
            annotativeAttdef.tag = "LOCAL_ANNOTATIVE_ATTDEF";
            annotativeAttdef.prompt = "LOCAL_ANNOTATIVE_PROMPT";
            annotativeAttdef.text = "LOCAL_ATTDEF_VALUE";
            annotativeAttdef.basePoint = DRW_Coord(90.0, 91.0, 2.0);
            annotativeAttdef.height = 2.5;
            annotativeAttdef.attVersion = 1;
            annotativeAttdef.m_attributeType = 4;
            annotativeAttdef.attribFlags = 2;
            annotativeAttdef.m_fieldLength = 293;
            annotativeAttdef.lockPosition = true;
            annotativeAttdef.mtext = std::make_unique<DRW_MText>();
            annotativeAttdef.mtext->text = "LOCAL_ATTDEF_MTEXT";
            annotativeAttdef.mtext->basePoint = DRW_Coord(90.0, 91.0, 2.0);
            annotativeAttdef.m_r2018OuterAnnotativeData =
                {0xA5u, 0x5Au, 0xC3u, 0x3Cu};
            annotativeAttdef.m_r2018OuterAnnotativeAppHandle = 0xF00DCAFDu;
            annotativeAttdef.m_r2018OuterAnnotativeAppIdName =
                "LOCAL_ANNOTATIVE_APP";
            wroteOuterAnnotativeAttdef_ = writer_->writeAttdef(&annotativeAttdef)
                && annotativeAttdef.handle != 0;
            outerAnnotativeAttdefSourceHandlePreserved_ =
                annotativeAttdef.m_r2018OuterAnnotativeAppHandle == 0xF00DCAFDu;
        }
        if (expectedVersion_ >= DRW::AC1032) {
            DRW_Line lineAfterAnnotativeAttdef;
            lineAfterAnnotativeAttdef.basePoint = DRW_Coord(92.0, 93.0, 4.0);
            lineAfterAnnotativeAttdef.secPoint = DRW_Coord(94.0, 95.0, 6.0);
            wroteLineAfterOuterAnnotativeAttdef_ =
                writer_->writeLine(&lineAfterAnnotativeAttdef)
                && lineAfterAnnotativeAttdef.handle != 0;
        }
        wroteBlockContent_ = writer_->endBlockContent();
    }

void LocalDwgInterface::writeBlockRecords()  {}

void LocalDwgInterface::writeLTypes()  {}

void LocalDwgInterface::writeLayers()  {}

void LocalDwgInterface::writeTextstyles()  {
        if (writer_ == nullptr || expectedVersion_ < DRW::AC1018)
            return;
        shapeStyle_.name = "LOCAL_SHAPE_FILE";
        shapeStyle_.flags = 1;
        shapeStyle_.font = "local-shape.shx";
        if (!writer_->addTextstyle(&shapeStyle_))
            shapeStyle_.handle = 0;
    }

void LocalDwgInterface::writeVports()  {
        // Keep the synthesized *ACTIVE record as the default-value control in
        // every generated DWG. Add one named record in AC1024 to prove that a
        // caller-provided ambient color is not replaced by that default.
        if (writer_ == nullptr || expectedVersion_ != DRW::AC1024)
            return;
        DRW_Vport vport;
        vport.name = "LOCAL_NONACTIVE";
        vport.ambientColor = 42;
        wroteVport_ = writer_->addVport(&vport);
    }

void LocalDwgInterface::writeDimstyles()  {}

void LocalDwgInterface::writeObjects()  {
        if (writer_ == nullptr || modelSpaceLineHandle_ == 0)
            return;
        DRW_Dictionary dictionary;
        writeNamedDictionariesAndRecords(dictionary);
        writeMaterialAndIndexObjects(dictionary);
        writeTableStylesAndSpatialFilter(dictionary);
        writeGeoDataProfiles(dictionary);
        writeUnderlayPointCloudAndNavisworks(dictionary);
        writeEnvironmentAndUtilityObjects(dictionary);
    }

void LocalDwgInterface::writeNamedDictionariesAndRecords(DRW_Dictionary& dictionary) {
        // Exercise the full production OBJECT stream. The custom dictionary
        // owns the ordinary carriers; LAYOUT is stored in its canonical
        // ACAD_LAYOUT dictionary with the required paper-space owner graph.
        dictionary.handle = 0xA601u;
        dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        dictionary.cloning = 1;
        dictionary.hardOwner = 1;
        dictionary.m_entries = {
            {"LOCAL_XRECORD", 0xA602u},
            {"LOCAL_PLOTSETTINGS", 0u},
            {"LOCAL_LAYOUT_PLACEHOLDER", 0u},
            {"LOCAL_MLINESTYLE", 0xA800u},
            {"LOCAL_MLEADERSTYLE", 0xA900u},
            {"LOCAL_DICTIONARYVAR", 0xB000u},
            {"LOCAL_DICTIONARYWDFLT", 0xB100u},
            {"LOCAL_SORTENTSTABLE", 0xB200u},
            {"LOCAL_FIELDLIST", 0xB300u},
            {"LOCAL_FIELD", 0xB400u},
            {"LOCAL_RASTERVARIABLES", 0xB500u},
            {"LOCAL_WIPEOUTVARIABLES", 0xB600u},
            {"LOCAL_VISUALSTYLE", 0xC000u},
            {"LOCAL_RENDERSETTINGS", 0xC100u},
            {"LOCAL_RENDER_ENVIRONMENT", 0xC200u},
            {"LOCAL_RENDER_GLOBAL", 0xC300u},
            {"LOCAL_RENDER_ENTRY", 0xC400u},
            {"LOCAL_RENDER_RAPIDRT", 0xC600u},
            {"LOCAL_RENDER_MENTALRAY", 0xC700u},
            // Modern MATERIAL output requires an exact source-bound profile.
            // Keep the slot explicit but empty in this authored broad fixture.
            {"LOCAL_MATERIAL", expectedVersion_ <= DRW::AC1018 ? 0xC800u : 0u},
            {"LOCAL_DBCOLOR", 0xC900u},
            {"LOCAL_LIGHTLIST", 0xCA00u},
            {"LOCAL_SCALE", 0xCB00u},
            {"LOCAL_IDBUFFER", 0xCC00u},
            {"LOCAL_LAYER_INDEX", 0xCD00u},
            {"LOCAL_SPATIAL_INDEX", 0xCE00u},
            {"LOCAL_TABLESTYLE", 0xCF00u},
            {"LOCAL_SPATIAL_FILTER", 0xD000u},
            {"LOCAL_GEODATA", 0xD100u},
            {"LOCAL_GEODATA_V2", 0xD200u},
            {"LOCAL_PDFDEFINITION", 0xD300u},
            {"LOCAL_DGNDEFINITION", 0xD400u},
            {"LOCAL_DWFDEFINITION", 0xD500u},
            {"LOCAL_POINTCLOUDDEFINITION", 0xD600u},
            {"LOCAL_POINTCLOUDDEFINITIONEX", 0xD601u},
            {"LOCAL_POINTCLOUDCOLORMAP", 0xD800u},
            {"LOCAL_NAVISWORKSMODELDEF", 0xD900u},
            {"LOCAL_SUNSTUDY", 0xDA00u},
            {"LOCAL_MOTIONPATH", 0xDB00u},
            {"LOCAL_CURVEPATH", 0xDC00u},
            {"LOCAL_POINTPATH", 0xDD00u},
            {"LOCAL_OBJECT_PTR", 0xDE00u},
            {"LOCAL_PARTIAL_VIEWING_INDEX", 0xDF00u},
            {"LOCAL_SOLID_BACKGROUND", 0xE000u},
            {"LOCAL_GRADIENT_BACKGROUND", 0xE100u},
            {"LOCAL_GROUNDPLANE_BACKGROUND", 0xE200u},
            {"LOCAL_IMAGE_BACKGROUND", 0xE300u},
            {"LOCAL_IBL_BACKGROUND", 0xE400u},
            {"LOCAL_SKYLIGHT_BACKGROUND", 0xE500u},
            {"LOCAL_TVDEVICEPROPERTIES", 0xEA00u},
            {"LOCAL_VXCONTROL", 0xEB00u},
            {"LOCAL_VXTABLERECORD", 0xEC00u},
        };
        if (expectedVersion_ >= DRW::AC1021) {
            dictionary.m_entries.push_back(
                DRW_Dictionary::Entry{"LOCAL_SECTION_MANAGER", 0xE700u});
            dictionary.m_entries.push_back(
                DRW_Dictionary::Entry{"LOCAL_SECTION_SETTINGS", 0xE800u});
        }
        dictionary.m_entries.push_back(
            DRW_Dictionary::Entry{"LOCAL_NULL_ENTRY", 0u});
        wroteDictionary_ = registeredDictionary_
            && writer_->writeDictionary(&dictionary)
            && dictionary.handle != 0;

        DRW_Dictionary layoutDictionary;
        layoutDictionary.handle = kLayoutDictionaryHandle;
        layoutDictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        layoutDictionary.cloning = 1;
        layoutDictionary.hardOwner = 1;
        layoutDictionary.m_entries = {
            {"LOCAL_LAYOUT", 0xA700u},
        };
        wroteLayoutDictionary_ = registeredLayoutDictionary_
            && writer_->writeDictionary(&layoutDictionary)
            && layoutDictionary.handle != 0;

        DRW_Dictionary plotSettingsDictionary;
        plotSettingsDictionary.handle = kPlotSettingsDictionaryHandle;
        plotSettingsDictionary.parentHandle =
            DRW::DwgNamedObjectsDictionaryHandle;
        plotSettingsDictionary.cloning = 1;
        plotSettingsDictionary.hardOwner = 1;
        plotSettingsDictionary.m_entries = {
            {"LOCAL_PAGE", 0xA603u},
        };
        wrotePlotSettingsDictionary_ = registeredPlotSettingsDictionary_
            && writer_->writeDictionary(&plotSettingsDictionary)
            && plotSettingsDictionary.handle != 0;

        DRW_XRecord xrecord;
        xrecord.handle = 0xA602u;
        xrecord.parentHandle = dictionary.handle;
        xrecord.m_values.emplace_back(40, 1.25);
        xrecord.m_values.emplace_back(1, UTF8STRING("LOCAL_XRECORD"));
        xrecord.m_values.emplace_back(
            310, std::vector<std::uint8_t>{0x01, 0x02, 0x03});
        xrecord.m_handleValues.emplace_back(0, modelSpaceLineHandle_);
        wroteXRecord_ = writer_->writeXRecord(&xrecord)
            && xrecord.handle != 0;

        DRW_PlotSettings plotSettings;
        plotSettings.handle = 0xA603u;
        plotSettings.parentHandle = kPlotSettingsDictionaryHandle;
        plotSettings.pageSetupName = "LOCAL_PAGE";
        plotSettings.printerConfig = "LOCAL_PRINTER";
        plotSettings.plotLayoutFlags = 1;
        plotSettings.marginLeft = 1.0;
        plotSettings.marginBottom = 2.0;
        plotSettings.marginRight = 3.0;
        plotSettings.marginTop = 4.0;
        plotSettings.paperWidth = 210.0;
        plotSettings.paperHeight = 297.0;
        plotSettings.paperSize = "A4";
        plotSettings.plotOriginX = 0.0;
        plotSettings.plotOriginY = 0.0;
        plotSettings.paperUnits = 1;
        plotSettings.plotRotation = 0;
        plotSettings.plotType = 0;
        plotSettings.windowMinX = -10.0;
        plotSettings.windowMinY = -20.0;
        plotSettings.windowMaxX = 10.0;
        plotSettings.windowMaxY = 20.0;
        plotSettings.plotViewName = "LOCAL_VIEW";
        plotSettings.realWorldUnits = 1.0;
        plotSettings.drawingUnits = 1.0;
        plotSettings.currentStyleSheet = "LOCAL_STYLE";
        plotSettings.scaleType = 1;
        plotSettings.scaleFactor = 1.0;
        plotSettings.shadePlotMode = 1;
        plotSettings.shadePlotResLevel = 2;
        plotSettings.shadePlotCustomDPI = 300;
        wrotePlotSettings_ = registeredPlotSettings_
            && writer_->writePlotSettings(&plotSettings)
            && plotSettings.handle != 0;

        if (expectedVersion_ >= DRW::AC1021) {
            DRW_DimensionAssociation dimAssoc;
            dimAssoc.handle = 0xF000u;
            dimAssoc.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            dimAssoc.m_dimensionHandle = modelSpaceLineHandle_;
            dimAssoc.m_associativityFlags = 1;
            dimAssoc.m_isTransSpace = false;
            dimAssoc.m_rotatedDimensionType = 2;
            DRW_DimensionAssociationOsnapRef osnap;
            // The OSNAP payload class is AcDbOsnapPointRef; the associated
            // geometry class is carried by the referenced handle below.
            osnap.m_className = "AcDbOsnapPointRef";
            osnap.m_objectHandle = modelSpaceLineHandle_;
            dimAssoc.m_osnapRefs.push_back(std::move(osnap));
            wroteDimensionAssociation_ = registeredDimensionAssociation_
                && writer_->writeDimensionAssociation(&dimAssoc)
                && dimAssoc.handle == 0xF000u;

            DRW_DimensionAssociation invalidDimAssoc = dimAssoc;
            invalidDimAssoc.handle = 0xF001u;
            invalidDimAssoc.m_associativityFlags = 2;
            invalidDimAssoc.m_osnapRefs.clear();
            rejectedMalformedDimensionAssociation_ =
                !writer_->writeDimensionAssociation(&invalidDimAssoc)
                && invalidDimAssoc.handle == 0xF001u;

            DRW_EvaluationGraph evaluationGraph;
            evaluationGraph.handle = 0xF100u;
            evaluationGraph.parentHandle =
                DRW::DwgNamedObjectsDictionaryHandle;
            evaluationGraph.m_value96 = 96;
            evaluationGraph.m_value97 = 97;
            DRW_EvaluationGraphNode node;
            node.m_index = 1;
            node.m_flags = 2;
            node.m_nextNodeIndex = 0;
            node.m_expressionHandle = modelSpaceLineHandle_;
            node.m_data1 = 11;
            node.m_data2 = 12;
            node.m_data3 = 13;
            node.m_data4 = 14;
            evaluationGraph.m_nodes.push_back(node);
            DRW_EvaluationGraphEdge edge;
            edge.m_value92 = 92;
            edge.m_value93 = 93;
            edge.m_value94 = 94;
            edge.m_value91a = 91;
            edge.m_value91b = 910;
            edge.m_value92a = 921;
            edge.m_value92b = 922;
            edge.m_value92c = 923;
            edge.m_value92d = 924;
            edge.m_value92e = 925;
            evaluationGraph.m_edges.push_back(edge);
            wroteEvaluationGraph_ = registeredEvaluationGraph_
                && writer_->writeEvaluationGraph(&evaluationGraph)
                && evaluationGraph.handle == 0xF100u;

            DRW_EvaluationGraph invalidEvaluationGraph = evaluationGraph;
            invalidEvaluationGraph.handle = 0xF101u;
            invalidEvaluationGraph.reactorHandles.resize(1000001u);
            rejectedMalformedEvaluationGraph_ =
                !writer_->writeEvaluationGraph(&invalidEvaluationGraph)
                && invalidEvaluationGraph.handle == 0xF101u;
        }

    }

void LocalDwgInterface::writeMalformedMaterialAndIndexObjects(
        DRW_Dictionary& dictionary, bool rejectedRasterFrameBeforeFirstWrite) {
        // A failed object write must not poison the following valid frames or
        // publish a partial object.  The writer's public transaction wrapper
        // owns the rollback boundary; this assertion keeps that contract in
        // the runtime lane without retaining a malformed drawing.
        DRW_XRecord invalidXRecord;
        invalidXRecord.handle = 0xA701u;
        invalidXRecord.parentHandle = dictionary.handle;
        invalidXRecord.m_values.emplace_back(
            40, std::numeric_limits<double>::quiet_NaN());
        rejectedMalformedObject_ = !writer_->writeXRecord(&invalidXRecord);

        DRW_MLineStyle invalidMLineStyle;
        invalidMLineStyle.handle = 0xA801u;
        invalidMLineStyle.parentHandle = dictionary.handle;
        invalidMLineStyle.name = "LOCAL_BAD_MLINESTYLE";
        DRW_MLineElement invalidMLineElement;
        invalidMLineElement.offset = std::numeric_limits<double>::quiet_NaN();
        invalidMLineStyle.elements.push_back(invalidMLineElement);
        rejectedMalformedStyle_ = !writer_->writeMLineStyle(&invalidMLineStyle);

        DRW_MLineStyle unsupportedMLineStyleCmc;
        unsupportedMLineStyleCmc.handle = 0xA802u;
        unsupportedMLineStyleCmc.parentHandle = dictionary.handle;
        unsupportedMLineStyleCmc.name = "LOCAL_UNSUPPORTED_MLINESTYLE_CMC";
        unsupportedMLineStyleCmc.fillColor = 7;
        unsupportedMLineStyleCmc.fillColorMethod = 0xC5u;
        rejectedUnmappedMLineStyleCmc_ =
            !writer_->writeMLineStyle(&unsupportedMLineStyleCmc);

        DRW_MLeaderStyle invalidMLeaderStyle;
        invalidMLeaderStyle.handle = 0xA901u;
        invalidMLeaderStyle.parentHandle = dictionary.handle;
        invalidMLeaderStyle.name = "LOCAL_BAD_MLEADERSTYLE";
        invalidMLeaderStyle.firstSegmentAngle =
            std::numeric_limits<double>::quiet_NaN();
        const bool rejectedInvalidGeometry =
            !writer_->writeMLeaderStyle(&invalidMLeaderStyle);
        DRW_MLeaderStyle invalidMLeaderStyleColor;
        invalidMLeaderStyleColor.handle = 0xA902u;
        invalidMLeaderStyleColor.parentHandle = dictionary.handle;
        invalidMLeaderStyleColor.name = "LOCAL_BAD_MLEADERSTYLE_COLOR";
        invalidMLeaderStyleColor.leaderColor = 7;
        invalidMLeaderStyleColor.leaderColorRgb = 0x00123456;
        rejectedMalformedMLeaderStyle_ = rejectedInvalidGeometry
            && !writer_->writeMLeaderStyle(&invalidMLeaderStyleColor);

        DRW_DictionaryVar invalidDictionaryVar;
        invalidDictionaryVar.handle = 0xB001u;
        invalidDictionaryVar.parentHandle = dictionary.handle;
        invalidDictionaryVar.name = "LOCAL_BAD_DICTIONARYVAR";
        invalidDictionaryVar.m_schema = 256;
        rejectedMalformedDictionaryVar_ =
            !writer_->writeDictionaryVar(&invalidDictionaryVar);

        DRW_DictionaryWithDefault invalidDictionaryWithDefault;
        invalidDictionaryWithDefault.handle = 0xB101u;
        invalidDictionaryWithDefault.parentHandle = dictionary.handle;
        invalidDictionaryWithDefault.cloning = 1;
        invalidDictionaryWithDefault.hardOwner = 1;
        invalidDictionaryWithDefault.m_defaultEntryHandle = 0;
        rejectedMalformedDictionaryWithDefault_ =
            !writer_->writeDictionaryWithDefault(&invalidDictionaryWithDefault);

        DRW_SortEntsTable invalidSortEnts;
        invalidSortEnts.handle = 0xB201u;
        invalidSortEnts.parentHandle = DRW::DwgModelSpaceBlockRecordHandle;
        invalidSortEnts.m_blockOwnerHandle = DRW::DwgModelSpaceBlockRecordHandle;
        // Equal-cardinality arrays with a null target isolate the wire-domain
        // guard; DWG SORTENTSTABLE targets must resolve before DXF output.
        invalidSortEnts.m_sortHandles = {modelSpaceLineHandle_};
        invalidSortEnts.m_entityHandles = {DRW::NoHandle};
        rejectedMalformedSortEntsTable_ = !writer_->writeSortEntsTable(&invalidSortEnts);

        DRW_FieldList invalidFieldList;
        invalidFieldList.handle = 0xB301u;
        invalidFieldList.parentHandle = dictionary.handle;
        invalidFieldList.m_unknown = 2;
        rejectedMalformedFieldList_ = !writer_->writeFieldList(&invalidFieldList);

        DRW_Field invalidField;
        invalidField.handle = 0xB401u;
        invalidField.parentHandle = dictionary.handle;
        invalidField.m_evaluatorId = "ACAD";
        invalidField.m_fieldCode = "LOCAL_BAD_FIELD";
        invalidField.m_value.m_dataType = 99;
        rejectedMalformedField_ = !writer_->writeField(&invalidField);

        DRW_RasterVariables invalidRasterVariables;
        invalidRasterVariables.handle = 0xB501u;
        invalidRasterVariables.parentHandle = dictionary.handle;
        invalidRasterVariables.m_classVersion = 11;
        bool rejectedInvalidRasterVersion =
            !writer_->writeRasterVariables(&invalidRasterVariables);
        DRW_RasterVariables invalidRasterQuality;
        invalidRasterQuality.handle = 0xB503u;
        invalidRasterQuality.parentHandle = dictionary.handle;
        invalidRasterQuality.m_classVersion = 1;
        invalidRasterQuality.m_imageQuality = 2;
        invalidRasterQuality.m_units = 3;
        const bool rejectedInvalidRasterQuality =
            !writer_->writeRasterVariables(&invalidRasterQuality);
        DRW_RasterVariables invalidRasterUnits;
        invalidRasterUnits.handle = 0xB504u;
        invalidRasterUnits.parentHandle = dictionary.handle;
        invalidRasterUnits.m_classVersion = 1;
        invalidRasterUnits.m_imageQuality = 1;
        invalidRasterUnits.m_units = 9;
        const bool rejectedInvalidRasterUnits =
            !writer_->writeRasterVariables(&invalidRasterUnits);
        rejectedMalformedRasterVariables_ = rejectedInvalidRasterVersion
            && rejectedRasterFrameBeforeFirstWrite && rejectedInvalidRasterQuality
            && rejectedInvalidRasterUnits;

        DRW_WipeoutVariables invalidWipeoutVariables;
        invalidWipeoutVariables.handle = 0xB601u;
        invalidWipeoutVariables.parentHandle = dictionary.handle;
        invalidWipeoutVariables.setDwgCommonObjectState(0, 2, false);
        const bool rejectedMalformedWipeoutCommonState =
            !writer_->writeWipeoutVariables(&invalidWipeoutVariables);
        DRW_WipeoutVariables invalidWipeoutFrame;
        invalidWipeoutFrame.handle = 0xB602u;
        invalidWipeoutFrame.parentHandle = dictionary.handle;
        invalidWipeoutFrame.m_displayFrame = 2;
        const bool rejectedInvalidWipeoutFrame =
            !writer_->writeWipeoutVariables(&invalidWipeoutFrame);
        rejectedMalformedWipeoutVariables_ =
            rejectedMalformedWipeoutCommonState && rejectedInvalidWipeoutFrame;

        DRW_VisualStyle invalidVisualStyle;
        invalidVisualStyle.handle = 0xC001u;
        invalidVisualStyle.parentHandle = dictionary.handle;
        invalidVisualStyle.desc = "LOCAL_BAD_VISUALSTYLE";
        invalidVisualStyle.m_body.faceOpacity =
            std::numeric_limits<double>::quiet_NaN();
        rejectedMalformedVisualStyle_ =
            !writer_->writeVisualStyle(&invalidVisualStyle);

        DRW_RenderSettings invalidRenderSettings;
        invalidRenderSettings.handle = 0xC101u;
        invalidRenderSettings.parentHandle = dictionary.handle;
        invalidRenderSettings.m_kind = DRW_RenderSettings::Settings;
        invalidRenderSettings.setDwgCommonObjectState(0, 2, false);
        rejectedMalformedRenderSettings_ =
            !writer_->writeRenderSettings(&invalidRenderSettings);

        DRW_RenderSettings invalidRenderEnvironment;
        invalidRenderEnvironment.handle = 0xC201u;
        invalidRenderEnvironment.parentHandle = dictionary.handle;
        invalidRenderEnvironment.m_kind = DRW_RenderSettings::Environment;
        invalidRenderEnvironment.m_doubles = {
            std::numeric_limits<double>::quiet_NaN()};
        rejectedMalformedRenderEnvironment_ =
            !writer_->writeRenderSettings(&invalidRenderEnvironment);

        DRW_RenderSettings invalidRenderGlobal;
        invalidRenderGlobal.handle = 0xC301u;
        invalidRenderGlobal.parentHandle = dictionary.handle;
        invalidRenderGlobal.m_kind = DRW_RenderSettings::Global;
        invalidRenderGlobal.setDwgCommonObjectState(0, 2, false);
        rejectedMalformedRenderGlobal_ =
            !writer_->writeRenderSettings(&invalidRenderGlobal);

        DRW_RenderSettings invalidRenderEntry;
        invalidRenderEntry.handle = 0xC401u;
        invalidRenderEntry.parentHandle = dictionary.handle;
        invalidRenderEntry.m_kind = DRW_RenderSettings::Entry;
        invalidRenderEntry.m_shorts = {70000};
        rejectedMalformedRenderEntry_ =
            !writer_->writeRenderSettings(&invalidRenderEntry);

        DRW_RenderSettings invalidRenderRapid;
        invalidRenderRapid.handle = 0xC601u;
        invalidRenderRapid.parentHandle = dictionary.handle;
        invalidRenderRapid.m_kind = DRW_RenderSettings::RapidRT;
        invalidRenderRapid.m_doubles = {
            std::numeric_limits<double>::quiet_NaN()};
        rejectedMalformedRenderRapid_ =
            !writer_->writeRenderSettings(&invalidRenderRapid);

        DRW_RenderSettings invalidRenderMental;
        invalidRenderMental.handle = 0xC701u;
        invalidRenderMental.parentHandle = dictionary.handle;
        invalidRenderMental.m_kind = DRW_RenderSettings::MentalRay;
        invalidRenderMental.m_doubles = {
            std::numeric_limits<double>::quiet_NaN()};
        rejectedMalformedRenderMental_ =
            !writer_->writeRenderSettings(&invalidRenderMental);

        DRW_Material invalidMaterial;
        invalidMaterial.handle = 0xC801u;
        invalidMaterial.parentHandle = dictionary.handle;
        invalidMaterial.m_name = "LOCAL_BAD_MATERIAL";
        invalidMaterial.setDwgCommonObjectState(0, 2, false);
        if (expectedVersion_ <= DRW::AC1018)
            rejectedMalformedMaterial_ = !writer_->writeMaterial(&invalidMaterial);

        DRW_DbColor invalidDbColor;
        invalidDbColor.handle = 0xC901u;
        invalidDbColor.parentHandle = dictionary.handle;
        invalidDbColor.rgb = 0x123456;
        invalidDbColor.colorMethod = dwgColor::RGB;
        invalidDbColor.setDwgCommonObjectState(0, 2, false);
        rejectedMalformedDbColor_ = !writer_->writeDbColor(&invalidDbColor);

    }

void LocalDwgInterface::writeMaterialAndIndexObjects(DRW_Dictionary& dictionary) {
        DRW_BlockRepresentationData blockRepresentation;
        blockRepresentation.handle = 0xF200u;
        blockRepresentation.parentHandle =
            DRW::DwgNamedObjectsDictionaryHandle;
        blockRepresentation.m_flag = 7;
        blockRepresentation.m_blockHandle = modelSpaceLineHandle_;
        wroteBlockRepresentationData_ =
            writer_->writeBlockRepresentationData(&blockRepresentation)
            && blockRepresentation.handle == 0xF200u;

        DRW_BlockRepresentationData invalidBlockRepresentation =
            blockRepresentation;
        invalidBlockRepresentation.handle = 0xF201u;
        invalidBlockRepresentation.reactorHandles.resize(1000001u);
        rejectedMalformedBlockRepresentationData_ =
            !writer_->writeBlockRepresentationData(&invalidBlockRepresentation)
            && invalidBlockRepresentation.handle == 0xF201u;

        DRW_Layout layout;
        layout.handle = 0xA700u;
        layout.parentHandle = kLayoutDictionaryHandle;
        layout.pageSetupName = "LOCAL_LAYOUT_PAGE";
        layout.printerConfig = "LOCAL_LAYOUT_PRINTER";
        layout.paperSize = "A4";
        layout.marginLeft = 1.0;
        layout.marginBottom = 2.0;
        layout.marginRight = 3.0;
        layout.marginTop = 4.0;
        layout.paperWidth = 210.0;
        layout.paperHeight = 297.0;
        layout.name = "LOCAL_LAYOUT";
        layout.tabOrder = 1;
        layout.layoutFlags = 1;
        layout.ucsXAxis = DRW_Coord(1.0, 0.0, 0.0);
        layout.ucsYAxis = DRW_Coord(0.0, 1.0, 0.0);
        layout.extMax = DRW_Coord(100.0, 100.0, 0.0);
        // The full-file writer requires a reciprocal paper-space owner. The
        // remaining optional references are null here; dedicated layout
        // graph controls exercise populated viewport and plot references.
        layout.paperSpaceBlockRecordHandle.ref =
            DRW::DwgPaperSpaceBlockRecordHandle;
        wroteLayout_ = writer_->writeLayout(&layout)
            && layout.handle != 0;

        DRW_MLineStyle mlineStyle;
        mlineStyle.handle = 0xA800u;
        mlineStyle.parentHandle = dictionary.handle;
        mlineStyle.name = "LOCAL_MLINESTYLE";
        mlineStyle.description = "LOCAL_MLINESTYLE_DESC";
        mlineStyle.startAngle = 0.0;
        mlineStyle.endAngle = 90.0;
        DRW_MLineElement mlineElement;
        mlineElement.offset = 0.5;
        mlineElement.color = 256;
        mlineElement.color24 = -1;
        mlineElement.linetypeIndex = 0;
        mlineStyle.elements.push_back(mlineElement);
        wroteMLineStyle_ = writer_->writeMLineStyle(&mlineStyle)
            && mlineStyle.handle != 0;

        DRW_MLeaderStyle mleaderStyle;
        mleaderStyle.handle = 0xA900u;
        mleaderStyle.parentHandle = dictionary.handle;
        mleaderStyle.name = "LOCAL_MLEADERSTYLE";
        mleaderStyle.description = "LOCAL_MLEADERSTYLE_DESC";
        mleaderStyle.contentType = 2;
        mleaderStyle.leaderType = 1;
        mleaderStyle.landingGap = 0.25;
        mleaderStyle.textDefault = "LOCAL_MLEADER_TEXT";
        mleaderStyle.textHeight = 2.5;
        mleaderStyle.scaleFactor = 1.0;
        const bool mleaderStyleRgb = expectedVersion_ >= DRW::AC1018;
        mleaderStyle.leaderColor = mleaderStyleRgb ? 256 : 41;
        mleaderStyle.leaderColorRgb = mleaderStyleRgb ? 0x001A2B3C : -1;
        mleaderStyle.textColor = mleaderStyleRgb ? 256 : 42;
        mleaderStyle.textColorRgb = mleaderStyleRgb ? 0 : -1;
        mleaderStyle.blockColor = mleaderStyleRgb ? 256 : 43;
        mleaderStyle.blockColorRgb = mleaderStyleRgb ? 0x00D4E5F6 : -1;
        wroteMLeaderStyle_ = registeredMLeaderStyle_
            && writer_->writeMLeaderStyle(&mleaderStyle)
            && mleaderStyle.handle != 0;

        DRW_DictionaryVar dictionaryVar;
        dictionaryVar.handle = 0xB000u;
        dictionaryVar.parentHandle = dictionary.handle;
        dictionaryVar.name = "LOCAL_DICTIONARYVAR";
        dictionaryVar.m_schema = 7;
        dictionaryVar.m_value = "LOCAL_DICTIONARYVAR_VALUE";
        wroteDictionaryVar_ = registeredDictionaryVar_
            && writer_->writeDictionaryVar(&dictionaryVar)
            && dictionaryVar.handle != 0;

        DRW_DictionaryWithDefault dictionaryWithDefault;
        dictionaryWithDefault.handle = 0xB100u;
        dictionaryWithDefault.parentHandle = dictionary.handle;
        dictionaryWithDefault.cloning = 1;
        dictionaryWithDefault.hardOwner = 1;
        dictionaryWithDefault.m_entries = {
            {"LOCAL_DEFAULT", 0xB000u}, {"LOCAL_NULL_DEFAULT_MEMBER", 0u}};
        dictionaryWithDefault.m_defaultEntryHandle = 0xB000u;
        wroteDictionaryWithDefault_ = registeredDictionaryWithDefault_
            && writer_->writeDictionaryWithDefault(&dictionaryWithDefault)
            && dictionaryWithDefault.handle != 0;

        DRW_SortEntsTable sortEnts;
        sortEnts.handle = 0xB200u;
        sortEnts.parentHandle = DRW::DwgModelSpaceBlockRecordHandle;
        sortEnts.m_blockOwnerHandle = DRW::DwgModelSpaceBlockRecordHandle;
        sortEnts.m_entityHandles = {modelSpaceLineHandle_};
        sortEnts.m_sortHandles = {modelSpaceLineHandle_};
        wroteSortEntsTable_ = registeredSortEntsTable_
            && writer_->writeSortEntsTable(&sortEnts)
            && sortEnts.handle != 0;

        DRW_FieldList fieldList;
        fieldList.handle = 0xB300u;
        fieldList.parentHandle = dictionary.handle;
        fieldList.m_unknown = 0;
        fieldList.m_fieldHandles = {0xB400u};
        wroteFieldList_ = registeredFieldList_
            && writer_->writeFieldList(&fieldList)
            && fieldList.handle != 0;

        DRW_Field field;
        field.handle = 0xB400u;
        field.parentHandle = dictionary.handle;
        field.m_evaluatorId = "ACAD";
        field.m_fieldCode = "LOCAL_FIELD_CODE";
        field.m_value.m_dataType = 1;
        field.m_value.m_value = DRW_Variant(0, 42);
        field.m_value.m_unitType = 12;
        field.m_valueString = "42";
        field.m_valueStringLength = 2;
        wroteField_ = registeredField_ && writer_->writeField(&field)
            && field.handle != 0;

        DRW_RasterVariables rasterVariables;
        rasterVariables.handle = 0xB500u;
        rasterVariables.parentHandle = dictionary.handle;
        rasterVariables.m_classVersion = 1;
        rasterVariables.m_imageFrame = 2;
        rasterVariables.m_imageQuality = 1;
        rasterVariables.m_units = 8;
        const bool rejectedRasterFrameBeforeFirstWrite =
            registeredRasterVariables_
            && !writer_->writeRasterVariables(&rasterVariables);
        rasterDomainRetriesSucceeded_ = rejectedRasterFrameBeforeFirstWrite
            && rasterVariables.handle == 0xB500u;
        rasterVariables.m_imageFrame = 1;
        wroteRasterVariables_ = rasterDomainRetriesSucceeded_
            && writer_->writeRasterVariables(&rasterVariables)
            && rasterVariables.handle != 0;
        rasterDomainRetriesSucceeded_ = rasterDomainRetriesSucceeded_
            && wroteRasterVariables_;

        DRW_WipeoutVariables wipeoutVariables;
        wipeoutVariables.handle = 0xB600u;
        wipeoutVariables.parentHandle = dictionary.handle;
        wipeoutVariables.m_displayFrame = 1;
        wroteWipeoutVariables_ = registeredWipeoutVariables_
            && writer_->writeWipeoutVariables(&wipeoutVariables)
            && wipeoutVariables.handle != 0;

        DRW_VisualStyle visualStyle;
        visualStyle.handle = 0xC000u;
        visualStyle.parentHandle = dictionary.handle;
        visualStyle.desc = "LOCAL_VISUALSTYLE_DESC";
        visualStyle.type = 1;
        visualStyle.m_body.faceLightingModel = 2;
        visualStyle.m_body.faceOpacity = 0.75;
        visualStyle.m_body.faceSpecular = 0.25;
        visualStyle.m_body.edgeModel = 1;
        visualStyle.m_body.edgeStyle = 2;
        visualStyle.m_body.edgeOpacity = 0.5;
        visualStyle.m_body.edgeIsolines = 3;
        visualStyle.m_body.displaySettings = 4;
        visualStyle.m_body.displayBrightness = 0.8;
        visualStyle.m_body.extLightingModel = 1;
        visualStyle.m_body.hasR2013bExpansion = true;
        visualStyle.m_body.bProp1c = true;
        visualStyle.m_body.blProp25 = 5;
        visualStyle.m_body.bdProp26 = 1.25;
        visualStyle.m_body.bdProp27 = 2.5;
        visualStyle.m_body.blProp28 = 6;
        visualStyle.m_body.cProp29 = 7;
        visualStyle.m_body.bdProp34 = 3.5;
        visualStyle.m_body.bdProp38 = 4.5;
        visualStyle.m_body.bdProp39 = 5.5;
        wroteVisualStyle_ = registeredVisualStyle_
            && writer_->writeVisualStyle(&visualStyle)
            && visualStyle.handle != 0;

        const auto ownerFrame = [this](const DRW_TableEntry& object, std::uint32_t handle) {
            DRW::DwgObjectFrameReceipt frame;
            return object.handle == handle
                && writer_->getLastDwgObjectFrame(frame) && frame.objectHandle == handle
                && frame.occurrences.size() == 3u && frame.occurrences[1].token.code == 4u
                && frame.occurrences[1].token.reference == object.parentHandle
                && frame.occurrences[2].token.code == 3u && frame.occurrences[2].token.reference == 0u;
        };

        const auto writeRender = [&](DRW_RenderSettings& object, std::uint32_t handle) {
            return writer_->writeRenderSettings(&object) && ownerFrame(object, handle);
        };
        const auto refusesRenderFlag = [this](DRW_RenderSettings object) {
            if (expectedVersion_ != DRW::AC1032) return true;
            object.m_hasPredefinedPresent = true;
            if (writer_->writeRenderSettings(&object)) return false;
            object.m_hasPredefined = true;
            return !writer_->writeRenderSettings(&object) && historicalRenderFlag(object);
        };

        DRW_RenderSettings renderSettings;
        renderSettings.handle = 0xC100u;
        renderSettings.parentHandle = dictionary.handle;
        renderSettings.m_kind = DRW_RenderSettings::Settings;
        renderSettings.m_classVersion = 1;
        renderSettings.m_name = "LOCAL_RENDERSETTINGS";
        renderSettings.m_strings = {"LOCAL_RENDERSETTINGS", "", "LOCAL_RENDER_DESC"};
        renderSettings.m_longs = {1, 2};
        renderSettings.m_bools = {true, false, true, false};
        renderSettings.m_description = "LOCAL_RENDER_DESC";
        wroteRenderSettings_ = registeredRenderSettings_ && refusesRenderFlag(renderSettings)
            && writeRender(renderSettings, 0xC100u);

        DRW_RenderSettings renderEnvironment;
        renderEnvironment.handle = 0xC200u;
        renderEnvironment.parentHandle = dictionary.handle;
        renderEnvironment.m_kind = DRW_RenderSettings::Environment;
        renderEnvironment.m_classVersion = 1;
        renderEnvironment.m_name = "LOCAL_RENDER_ENVIRONMENT";
        renderEnvironment.m_strings = {"LOCAL_RENDER_ENVIRONMENT"};
        renderEnvironment.m_bools = {true, false, true};
        renderEnvironment.m_bytes = {10, 20, 30};
        renderEnvironment.m_doubles = {0.1, 0.9, 2.0, 3.0};
        wroteRenderEnvironment_ = registeredRenderEnvironment_
            && writeRender(renderEnvironment, 0xC200u);

        DRW_RenderSettings renderGlobal;
        renderGlobal.handle = 0xC300u;
        renderGlobal.parentHandle = dictionary.handle;
        renderGlobal.m_kind = DRW_RenderSettings::Global;
        renderGlobal.m_classVersion = 1;
        renderGlobal.m_name = "LOCAL_RENDER_GLOBAL";
        renderGlobal.m_strings = {"LOCAL_RENDER_GLOBAL"};
        renderGlobal.m_longs = {1, 7, 8};
        wroteRenderGlobal_ = registeredRenderGlobal_
            && writeRender(renderGlobal, 0xC300u);

        DRW_RenderSettings renderEntry;
        renderEntry.handle = 0xC400u;
        renderEntry.parentHandle = dictionary.handle;
        renderEntry.m_kind = DRW_RenderSettings::Entry;
        renderEntry.m_classVersion = 1;
        renderEntry.m_name = "LOCAL_RENDER_ENTRY";
        renderEntry.m_strings = {"LOCAL_RENDER_ENTRY", "", ""};
        renderEntry.m_longs = {1, 11, 12, 13, 14, 15, 16, 17};
        renderEntry.m_shorts = {1, 2, 3, 4, 5, 6};
        renderEntry.m_doubles = {1.5};
        wroteRenderEntry_ = registeredRenderEntry_
            && writeRender(renderEntry, 0xC400u);

        DRW_RenderSettings renderRapid;
        renderRapid.handle = 0xC600u;
        renderRapid.parentHandle = dictionary.handle;
        renderRapid.m_kind = DRW_RenderSettings::RapidRT;
        renderRapid.m_classVersion = 1;
        renderRapid.m_name = "LOCAL_RENDER_RAPIDRT";
        renderRapid.m_strings = {"LOCAL_RENDER_RAPIDRT", "", "LOCAL_RAPID_DESC"};
        renderRapid.m_longs = {1, 9, 2, 3, 4, 5, 6, 7};
        renderRapid.m_bools = {true, false, true, false};
        renderRapid.m_doubles = {0.25, 0.75};
        // Revision 2 has no predefined bit, including an explicit false.
        renderRapid.m_hasPredefinedPresent = true;
        const bool rejectedFalse = !writer_->writeRenderSettings(&renderRapid);
        renderRapid.m_hasPredefinedPresent = false;
        renderRapid.m_hasPredefined = true;
        const bool rejectedTrue = !writer_->writeRenderSettings(&renderRapid);
        renderRapid.m_longs[2] = 3;
        wroteRenderRapid_ = registeredRenderRapid_ && rejectedFalse && rejectedTrue
            && writeRender(renderRapid, 0xC600u);

        DRW_RenderSettings renderMental;
        renderMental.handle = 0xC700u;
        renderMental.parentHandle = dictionary.handle;
        renderMental.m_kind = DRW_RenderSettings::MentalRay;
        renderMental.m_classVersion = 1;
        renderMental.m_name = "LOCAL_RENDER_MENTALRAY";
        renderMental.m_strings = {"LOCAL_RENDER_MENTALRAY", "", "LOCAL_MENTAL_DESC"};
        renderMental.m_longs = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
        renderMental.m_shorts = {1, 2, 3, 4, 5, 6, 7};
        renderMental.m_bools = {true, false, true, false, true, false, true, false};
        renderMental.m_doubles = {
            0.1, 0.2, 0.3, 0.4, 0.5, 0.6,
            0.7, 0.8, 0.9, 1.0, 1.1, 1.2};
        const bool validMentalBoundary = refusesRenderFlag(renderMental);
        if (expectedVersion_ >= DRW::AC1032) {
            renderMental.m_classVersion = renderMental.m_longs[0] = 2; // wire revision 3
            renderMental.m_hasPredefined = renderMental.m_hasPredefinedPresent = true;
        }
        wroteRenderMental_ = registeredRenderMental_ && validMentalBoundary
            && writeRender(renderMental, 0xC700u);

        DRW_Material material;
        material.handle = 0xC800u;
        material.parentHandle = dictionary.handle;
        material.m_name = "LOCAL_MATERIAL";
        material.m_description = "LOCAL_MATERIAL_DESC";
        if (expectedVersion_ <= DRW::AC1018)
            wroteMaterial_ = registeredMaterial_ && writer_->writeMaterial(&material)
                && material.handle != 0;

        DbColorBodyProbe dbColor;
        dbColor.handle = 0xC900u;
        dbColor.parentHandle = dictionary.handle;
        dbColor.rgb = 0x123456;
        dbColor.colorMethod = dwgColor::RGB;
        dbColor.name = "LOCAL_COLOR";
        dbColor.bookName = "LOCAL_BOOK";
        const bool dbColorWrite = writer_->writeDbColor(&dbColor);
        dwgBufferW colorBody, colorStrings, colorHandles;
        wroteDbColor_ = expectedVersion_ >= DRW::AC1018 && registeredDbColor_ && dbColorWrite
            && ownerFrame(dbColor, 0xC900u)
            && dbColor.encodeDwg(expectedVersion_, &colorBody, &colorStrings, &colorHandles)
            && colorHandles.data() == std::vector<std::uint8_t>({0x42u, 0xA6u, 0x01u, 0u});
        rejectedUnsupportedDbColor_ = writer_->getVersion() < DRW::AC1018
            && !dbColorWrite;

        writeMalformedMaterialAndIndexObjects(
            dictionary, rejectedRasterFrameBeforeFirstWrite);

        DRW_LightList lightList;
        lightList.handle = 0xCA00u;
        lightList.parentHandle = dictionary.handle;
        lightList.m_classVersion = 1;
        lightList.m_lightCount = 1;
        lightList.m_lights.push_back({modelSpaceLineHandle_, "LOCAL_LIGHT"});
        wroteLightList_ = registeredLightList_ && writer_->writeLightList(&lightList)
            && lightList.handle != 0;

        DRW_LightList invalidLightList;
        invalidLightList.handle = 0xCA01u;
        invalidLightList.parentHandle = dictionary.handle;
        invalidLightList.m_lightCount = 2;
        invalidLightList.m_lights.push_back({modelSpaceLineHandle_, "LOCAL_LIGHT"});
        rejectedMalformedLightList_ = !writer_->writeLightList(&invalidLightList);

        DRW_Scale scale;
        scale.handle = 0xCB00u;
        scale.parentHandle = dictionary.handle;
        scale.flag = 0;
        scale.name = "LOCAL_SCALE";
        scale.paperUnits = 1.0;
        scale.drawingUnits = 48.0;
        scale.isUnitScale = false;
        wroteScale_ = registeredScale_ && writer_->writeScale(&scale)
            && scale.handle != 0;

        DRW_Scale invalidScale;
        invalidScale.handle = 0xCB01u;
        invalidScale.parentHandle = dictionary.handle;
        invalidScale.name = "LOCAL_BAD_SCALE";
        invalidScale.paperUnits = std::numeric_limits<double>::quiet_NaN();
        rejectedMalformedScale_ = !writer_->writeScale(&invalidScale);

        DRW_IDBuffer idBuffer;
        idBuffer.handle = 0xCC00u;
        idBuffer.parentHandle = dictionary.handle;
        idBuffer.classVersion = 0;
        idBuffer.objIds = {modelSpaceLineHandle_};
        wroteIDBuffer_ = registeredIDBuffer_ && writer_->writeIDBuffer(&idBuffer)
            && idBuffer.handle != 0;

        DRW_IDBuffer invalidIDBuffer;
        invalidIDBuffer.handle = 0xCC01u;
        invalidIDBuffer.parentHandle = dictionary.handle;
        invalidIDBuffer.objIds.assign(DRW_IDBuffer::kMaxObjectIds + 1, 0u);
        rejectedMalformedIDBuffer_ = !writer_->writeIDBuffer(&invalidIDBuffer);

        DRW_LayerIndex layerIndex;
        layerIndex.handle = 0xCD00u;
        layerIndex.parentHandle = dictionary.handle;
        layerIndex.timestamp1 = 100;
        layerIndex.timestamp2 = 200;
        layerIndex.entries.push_back({1, "LOCAL_LAYER", idBuffer.handle});
        wroteLayerIndex_ = registeredLayerIndex_
            && writer_->writeLayerIndex(&layerIndex)
            && layerIndex.handle != 0;

        DRW_LayerIndex invalidLayerIndex;
        invalidLayerIndex.handle = 0xCD01u;
        invalidLayerIndex.parentHandle = dictionary.handle;
        invalidLayerIndex.entries.push_back({1, "LOCAL_BAD_LAYER", 0});
        invalidLayerIndex.setDwgCommonObjectState(0, 2, false);
        rejectedMalformedLayerIndex_ = !writer_->writeLayerIndex(&invalidLayerIndex);

        DRW_SpatialIndex spatialIndex;
        spatialIndex.handle = 0xCE00u;
        spatialIndex.parentHandle = dictionary.handle;
        spatialIndex.timestamp1 = 300;
        spatialIndex.timestamp2 = 400;
        wroteSpatialIndex_ = registeredSpatialIndex_
            && writer_->writeSpatialIndex(&spatialIndex)
            && spatialIndex.handle != 0;

        DRW_SpatialIndex invalidSpatialIndex;
        invalidSpatialIndex.handle = 0xCE01u;
        invalidSpatialIndex.parentHandle = dictionary.handle;
        invalidSpatialIndex.setDwgCommonObjectState(0, 2, false);
        rejectedMalformedSpatialIndex_ =
            !writer_->writeSpatialIndex(&invalidSpatialIndex);

    }

void LocalDwgInterface::writeTableStylesAndSpatialFilter(DRW_Dictionary& dictionary) {
        DRW_TableStyle tableStyle;
        tableStyle.handle = 0xCF00u;
        tableStyle.parentHandle = dictionary.handle;
        constexpr std::uint32_t tableStyleCellStyleMapDictionaryHandle =
            0xCF20u;
        if (writer_->getVersion() == DRW::AC1021) {
            tableStyle.xDictHandle =
                tableStyleCellStyleMapDictionaryHandle;
            // DWG's flag is inverted: zero advertises the following hard
            // extension-dictionary handle; one suppresses that handle.
            tableStyle.setDwgCommonObjectState(0, 0, false);
        }
        tableStyle.m_name = "LOCAL_TABLESTYLE";
        if (writer_->getVersion() == DRW::AC1024 ||
            writer_->getVersion() == DRW::AC1027 ||
            writer_->getVersion() == DRW::AC1032) {
          tableStyle.m_r24PrefixPresent = true;
          tableStyle.m_r24ClassVersion = 0u;
          tableStyle.m_r24UnknownValue1 = 8;
          tableStyle.m_r24UnknownValue2 = 101;
          tableStyle.m_tableCellStyle.m_type = 5;
          tableStyle.m_tableCellStyle.m_id = 4;
          tableStyle.m_tableCellStyle.m_styleClass = 2;
          tableStyle.m_tableCellStyle.m_name = "Table";
          constexpr int styleClasses[] = {1, 1, 2};
          constexpr const char *styleNames[] = {"_TITLE", "_HEADER", "_DATA"};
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
              border.m_lineTypeHandle = DRW::DwgLtypeByBlockHandle;
              style.m_borders.push_back(border);
            }
            tableStyle.m_cellStyles.push_back(std::move(style));
          }
        } else {
        tableStyle.m_flowDirection = 0;
        tableStyle.m_flags = 0;
        tableStyle.m_horizontalCellMargin = 0.1;
        tableStyle.m_verticalCellMargin = 0.2;
        tableStyle.m_titleSuppressed = false;
        tableStyle.m_headerSuppressed = false;
        for (int rowIndex = 0; rowIndex < 3; ++rowIndex) {
            DRW_TableStyleRowStyle row;
            row.m_textHeight = 1.0 + rowIndex;
            row.m_textAlignment = rowIndex + 1;
            row.m_textStyleHandle = DRW::DwgStandardTextStyleHandle;
            row.m_textColor = rowIndex == 0 ? 256 : rowIndex * 20;
            row.m_fillColor = rowIndex == 0 ? 256 : rowIndex * 30;
            if (rowIndex == 0) {
                row.m_textColorCmc.m_rgb = 0x00123456;
                row.m_textColorCmc.m_name = "named text";
                row.m_textColorCmc.m_bookName = "style palette";
                row.m_textColorCmc.m_method = 0xC2u;
                row.m_textColorCmc.m_flags = 3u;
                row.m_fillColorCmc.m_rgb = 0x00654321;
                row.m_fillColorCmc.m_method = 0xC2u;
            }
            row.m_hasBackgroundColor = false;
            const int valueDataTypes[] = {0, 1, 2};
            const int valueUnitTypes[] = {1, 2, 4};
            row.m_valueDataType = valueDataTypes[rowIndex];
            row.m_valueUnitType = valueUnitTypes[rowIndex];
            row.m_valueFormatString = "LOCAL_FORMAT";
            for (int borderIndex = 0; borderIndex < 6; ++borderIndex) {
                DRW_TableStyleBorder border;
                border.m_edgeFlags = 1 << borderIndex;
                border.m_lineWeight = borderIndex;
                border.m_color = rowIndex == 0 && borderIndex == 0 ? 256 : 0;
                border.m_visible = 1;
                if (rowIndex == 0 && borderIndex == 0) {
                    border.m_colorCmc.m_rgb = 0;
                    border.m_colorCmc.m_name = "black edge";
                    border.m_colorCmc.m_bookName = "style palette";
                    border.m_colorCmc.m_method = 0xC2u;
                    border.m_colorCmc.m_flags = 3u;
                }
                row.m_borders.push_back(border);
            }
            tableStyle.m_rowStyles.push_back(row);
        }
        }
        const bool r24TableStyle = writer_->getVersion() == DRW::AC1024 ||
                                   writer_->getVersion() == DRW::AC1027 ||
                                   writer_->getVersion() == DRW::AC1032;
        const bool tableStyleSupported =
            writer_->getVersion() <= DRW::AC1021 || r24TableStyle;
        if (tableStyleSupported) {
            // AC1021 writes its real extension dictionary as a graph below.
            DRW::DwgObjectFrameReceipt frame;
            wroteTableStyle_ = writer_->getVersion() != DRW::AC1021
                && registeredTableStyle_ && writer_->writeTableStyle(&tableStyle)
                && writer_->getLastDwgObjectFrame(frame)
                && frame.objectHandle == 0xCF00u && frame.occurrences.size() >= 3u
                && frame.occurrences[2].token.code == DRW::DwgHardOwnership
                && frame.occurrences[2].token.reference == 0u;
            DRW_TableStyle invalidTableStyle = tableStyle;
            invalidTableStyle.handle = 0xCF01u;
            if (r24TableStyle)
                invalidTableStyle.m_cellStyles.pop_back();
            else
                invalidTableStyle.m_rowStyles.pop_back();
            rejectedMalformedTableStyle_ =
                !writer_->writeTableStyle(&invalidTableStyle);
            if (r24TableStyle) {
                DRW_TableStyle correctedTableStyle = tableStyle;
                correctedTableStyle.handle = invalidTableStyle.handle;
                retriedTableStyleAfterCountRefusal_ =
                    rejectedMalformedTableStyle_
                    && writer_->writeTableStyle(&correctedTableStyle);
            }
            DRW_TableStyle invalidCmcTableStyle = tableStyle;
            invalidCmcTableStyle.handle = 0xCF02u;
            if (r24TableStyle)
                invalidCmcTableStyle.m_cellStyles.front()
                    .m_contentFormat.m_contentColorCmc.m_method = 0xC5u;
            else
                invalidCmcTableStyle.m_rowStyles.front().m_textColorCmc.m_method =
                    0xC5u;
            rejectedUnsupportedTableStyleColor_ =
                !writer_->writeTableStyle(&invalidCmcTableStyle);
            if (r24TableStyle) {
                DRW_TableStyle correctedTableStyle = tableStyle;
                correctedTableStyle.handle = invalidCmcTableStyle.handle;
                const bool correctedWriteSucceeded =
                    writer_->writeTableStyle(&correctedTableStyle);
                retriedTableStyleAfterCmcRefusal_ =
                    rejectedUnsupportedTableStyleColor_
                    && correctedWriteSucceeded;
            }
        } else {
            rejectedUnsupportedTableStyle_ =
                !writer_->writeTableStyle(&tableStyle);
        }

        DRW_CellStyleMap cellStyleMap;
        cellStyleMap.handle = 0xCF10u;
        cellStyleMap.parentHandle =
            writer_->getVersion() == DRW::AC1021
                ? tableStyleCellStyleMapDictionaryHandle
                : dictionary.handle;
        DRW_TableStyleCellStyle customCellStyle;
        customCellStyle.m_type = 2;
        customCellStyle.m_hasData = true;
        customCellStyle.m_propertyOverrideFlags = 0x20u;
        customCellStyle.m_backgroundColor = 256;
        customCellStyle.m_backgroundColorCmc.m_rgb = 0x00123456u;
        customCellStyle.m_id = 101;
        customCellStyle.m_styleClass = 1;
        customCellStyle.m_name = "LOCAL_CUSTOM_CELL_STYLE";
        customCellStyle.m_contentFormat.m_valueDataType = 1;
        customCellStyle.m_contentFormat.m_valueUnitType = 1;
        customCellStyle.m_contentFormat.m_cellAlignment = 5;
        cellStyleMap.m_cellStyles.push_back(customCellStyle);
        if (writer_->getVersion() == DRW::AC1021) {
            DRW_Dictionary tableStyleExtensionDictionary;
            tableStyleExtensionDictionary.handle =
                tableStyleCellStyleMapDictionaryHandle;
            tableStyleExtensionDictionary.parentHandle = tableStyle.handle;
            tableStyleExtensionDictionary.cloning = 1;
            tableStyleExtensionDictionary.hardOwner = 1;
            tableStyleExtensionDictionary.m_entries.push_back(
                {"ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP",
                 cellStyleMap.handle});

            DRW_Dictionary wrongKeyDictionary =
                tableStyleExtensionDictionary;
            wrongKeyDictionary.m_entries.front().m_name += "_BAD";
            DRW_Dictionary wrongDictionaryOwner =
                tableStyleExtensionDictionary;
            ++wrongDictionaryOwner.parentHandle;
            DRW_Dictionary duplicateMapTargetDictionary =
                tableStyleExtensionDictionary;
            duplicateMapTargetDictionary.m_entries.push_back(
                {"LOCAL_DUPLICATE_CELL_STYLE_MAP", cellStyleMap.handle});
            DRW_CellStyleMap wrongMapOwner = cellStyleMap;
            ++wrongMapOwner.parentHandle;
            DRW_TableStyle suppressedExtensionDictionary = tableStyle;
            suppressedExtensionDictionary.setDwgCommonObjectState(
                0, 1, false);
            DRW_CellStyleMap invalidGraphPayload = cellStyleMap;
            invalidGraphPayload.m_cellStyles.front()
                .m_contentFormat.m_valueUnitType = 0x10;
            rejectedMalformedCellStyleMapGraph_ =
                !writer_->writeTableStyleCellStyleMapGraph(
                    &tableStyle, &wrongKeyDictionary, &cellStyleMap)
                && !writer_->writeTableStyleCellStyleMapGraph(
                    &tableStyle, &wrongDictionaryOwner, &cellStyleMap)
                && !writer_->writeTableStyleCellStyleMapGraph(
                    &tableStyle, &duplicateMapTargetDictionary, &cellStyleMap)
                && !writer_->writeTableStyleCellStyleMapGraph(
                    &tableStyle, &tableStyleExtensionDictionary,
                    &wrongMapOwner)
                && !writer_->writeTableStyleCellStyleMapGraph(
                    &suppressedExtensionDictionary,
                    &tableStyleExtensionDictionary, &cellStyleMap)
                && !writer_->writeTableStyleCellStyleMapGraph(
                    &tableStyle, &tableStyleExtensionDictionary,
                    &invalidGraphPayload);
            wroteCellStyleMap_ = registeredCellStyleMap_
                && writer_->writeTableStyleCellStyleMapGraph(
                    &tableStyle, &tableStyleExtensionDictionary,
                    &cellStyleMap)
                && cellStyleMap.handle == 0xCF10u;
            wroteTableStyle_ = wroteCellStyleMap_;
            DRW_CellStyleMap invalidCellStyleMap = cellStyleMap;
            invalidCellStyleMap.handle = 0xCF11u;
            invalidCellStyleMap.m_cellStyles.front()
                .m_contentFormat.m_valueUnitType = 0x10;
            rejectedMalformedCellStyleMap_ =
                !writer_->writeCellStyleMap(&invalidCellStyleMap);
        } else {
            DRW_TableStyle unsupportedGraphTableStyle = tableStyle;
            unsupportedGraphTableStyle.xDictHandle =
                tableStyleCellStyleMapDictionaryHandle;
            unsupportedGraphTableStyle.setDwgCommonObjectState(0, 0, false);
            DRW_Dictionary unsupportedGraphDictionary;
            unsupportedGraphDictionary.handle =
                tableStyleCellStyleMapDictionaryHandle;
            unsupportedGraphDictionary.parentHandle = tableStyle.handle;
            unsupportedGraphDictionary.hardOwner = 1;
            unsupportedGraphDictionary.m_entries.push_back(
                {"ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP",
                 cellStyleMap.handle});
            DRW_CellStyleMap unsupportedGraphCellStyleMap = cellStyleMap;
            unsupportedGraphCellStyleMap.parentHandle =
                tableStyleCellStyleMapDictionaryHandle;
            rejectedUnsupportedCellStyleMap_ =
                !writer_->writeTableStyleCellStyleMapGraph(
                    &unsupportedGraphTableStyle,
                    &unsupportedGraphDictionary,
                    &unsupportedGraphCellStyleMap)
                && !writer_->writeCellStyleMap(
                    &unsupportedGraphCellStyleMap);
        }

        DRW_SpatialFilter spatialFilter;
        spatialFilter.handle = 0xD000u;
        spatialFilter.parentHandle = dictionary.handle;
        spatialFilter.m_boundaryPoints = {
            DRW_Coord{1.0, 2.0, 0.0}, DRW_Coord{3.0, 4.0, 0.0}};
        spatialFilter.m_normal = DRW_Coord{0.0, 0.0, 1.0};
        spatialFilter.m_origin = DRW_Coord{10.0, 20.0, 30.0};
        spatialFilter.m_displayBoundary = true;
        spatialFilter.m_clipFrontPlane = true;
        spatialFilter.m_frontDistance = 5.0;
        spatialFilter.m_inverseInsertTransform.assign(12, 0.0);
        spatialFilter.m_insertTransform.assign(12, 0.0);
        spatialFilter.m_inverseInsertTransform[0] = 1.0;
        spatialFilter.m_inverseInsertTransform[5] = 1.0;
        spatialFilter.m_inverseInsertTransform[10] = 1.0;
        spatialFilter.m_insertTransform[0] = 1.0;
        spatialFilter.m_insertTransform[5] = 1.0;
        spatialFilter.m_insertTransform[10] = 1.0;
        wroteSpatialFilter_ = registeredSpatialFilter_
            && writer_->writeSpatialFilter(&spatialFilter)
            && spatialFilter.handle != 0;

        DRW_SpatialFilter invalidSpatialFilter = spatialFilter;
        invalidSpatialFilter.handle = 0xD001u;
        invalidSpatialFilter.m_boundaryPoints.assign(
            DRW_SpatialFilter::kMaxBoundaryPoints + 1,
            DRW_Coord{0.0, 0.0, 0.0});
        rejectedMalformedSpatialFilter_ =
            !writer_->writeSpatialFilter(&invalidSpatialFilter);

    }

void LocalDwgInterface::writeGeoDataProfiles(DRW_Dictionary& dictionary) {
        DRW_GeoData geoData;
        geoData.handle = 0xD100u;
        geoData.parentHandle = 0x17u;
        geoData.xDictHandle = dictionary.handle;
        geoData.m_version = 1;
        geoData.m_hostBlockHandle = 0x17u;
        geoData.m_coordinatesType = 1;
        geoData.m_designPoint = DRW_Coord{100.0, 200.0, 300.0};
        geoData.m_referencePoint = DRW_Coord{10.0, 20.0, 30.0};
        geoData.m_upDirection = DRW_Coord{0.0, 0.0, 1.0};
        geoData.m_northDirection = DRW_Coord{0.0, 1.0, 0.0};
        geoData.m_horizontalUnitScale = 1.5;
        geoData.m_horizontalUnits = 2;
        geoData.m_coordinateSystemDefinition = "LOCAL_COORD_SYS";
        geoData.m_geoRssTag = "LOCAL_GEO_TAG";
        geoData.m_observationFromTag = "LOCAL_FROM";
        geoData.m_observationToTag = "LOCAL_TO";
        geoData.m_observationCoverageTag = "LOCAL_COVERAGE";
        const bool targetWritesGeoDataCivilTail =
            writer_->getVersion() == DRW::AC1021
            || writer_->getVersion() == DRW::AC1024;
        if (targetWritesGeoDataCivilTail) {
            geoData.m_civilTail.m_northDirectionDegrees = 30.0;
            geoData.m_civilTail.m_northDirectionRadians = M_PI / 6.0;
            geoData.m_civilTail.m_scaleEstimationMethod = 3;
            geoData.m_civilTail.m_userSpecifiedScaleFactor = 2.75;
            geoData.m_civilTail.m_enableSeaLevelCorrection = true;
            geoData.m_civilTail.m_seaLevelElevation = 123.5;
            geoData.m_civilTail.m_coordinateProjectionRadius = 456.75;
        }
        wroteGeoData_ = registeredGeoData_ && writer_->writeGeoData(&geoData)
            && geoData.handle != 0;

        DRW_GeoData invalidGeoData = geoData;
        invalidGeoData.handle = 0xD101u;
        invalidGeoData.m_designPoint.x = std::numeric_limits<double>::quiet_NaN();
        rejectedMalformedGeoData_ = !writer_->writeGeoData(&invalidGeoData);

        DRW_GeoData geoDataV2;
        geoDataV2.handle = 0xD200u;
        geoDataV2.parentHandle = 0x17u;
        geoDataV2.xDictHandle = dictionary.handle;
        geoDataV2.m_version = 2;
        geoDataV2.m_hostBlockHandle = 0x17u;
        geoDataV2.m_coordinatesType = 2;
        geoDataV2.m_designPoint = DRW_Coord{100.0, 200.0, 300.0};
        geoDataV2.m_referencePoint = DRW_Coord{10.0, 20.0, 30.0};
        geoDataV2.m_upDirection = DRW_Coord{0.0, 0.0, 1.0};
        geoDataV2.m_northDirection = DRW_Coord{0.0, 1.0, 0.0};
        geoDataV2.m_horizontalUnitScale = 1.5;
        geoDataV2.m_horizontalUnits = 2;
        geoDataV2.m_verticalUnitScale = 2.5;
        geoDataV2.m_verticalUnits = 3;
        geoDataV2.m_scaleEstimationMethod = 1;
        geoDataV2.m_userSpecifiedScaleFactor = 1.25;
        geoDataV2.m_enableSeaLevelCorrection = true;
        geoDataV2.m_seaLevelElevation = 4.5;
        geoDataV2.m_coordinateProjectionRadius = 6.5;
        geoDataV2.m_coordinateSystemDefinition = "LOCAL_COORD_SYS_V2";
        geoDataV2.m_geoRssTag = "LOCAL_GEO_TAG_V2";
        geoDataV2.m_observationFromTag = "LOCAL_FROM_V2";
        geoDataV2.m_observationToTag = "LOCAL_TO_V2";
        geoDataV2.m_observationCoverageTag = "LOCAL_COVERAGE_V2";
        if (targetWritesGeoDataCivilTail) {
            geoDataV2.m_civilTail.m_northDirectionDegrees = 45.0;
            geoDataV2.m_civilTail.m_northDirectionRadians = M_PI / 4.0;
            geoDataV2.m_civilTail.m_scaleEstimationMethod = 2;
            geoDataV2.m_civilTail.m_userSpecifiedScaleFactor = 3.75;
            geoDataV2.m_civilTail.m_enableSeaLevelCorrection = false;
            geoDataV2.m_civilTail.m_seaLevelElevation = 321.5;
            geoDataV2.m_civilTail.m_coordinateProjectionRadius = 654.25;
        }
        geoDataV2.m_coordinatesType = 4;
        const bool rejectedInvalidGeoDataCoordinateType =
            registeredGeoDataV2_
            && !writer_->writeGeoData(&geoDataV2)
            && geoDataV2.handle == 0xD200u;
        geoDataV2.m_coordinatesType = 2;
        geoDataV2DomainRetrySucceeded_ = rejectedInvalidGeoDataCoordinateType
            && writer_->writeGeoData(&geoDataV2)
            && geoDataV2.handle != 0;
        wroteGeoDataV2_ = geoDataV2DomainRetrySucceeded_;

    }

void LocalDwgInterface::writeUnderlayPointCloudAndNavisworks(DRW_Dictionary& dictionary) {
        DRW_UnderlayDefinition pdfDefinition;
        pdfDefinition.handle = 0xD300u;
        pdfDefinition.parentHandle = dictionary.handle;
        pdfDefinition.kind = DRW_UnderlayDefinition::PDF;
        pdfDefinition.filename = "LOCAL_PDF.pdf";
        pdfDefinition.sheetName = "LOCAL_PDF_SHEET";
        wrotePdfUnderlay_ = registeredPdfUnderlay_
            && writer_->writeUnderlayDefinition(&pdfDefinition)
            && pdfDefinition.handle != 0;

        DRW_UnderlayDefinition dgnDefinition;
        dgnDefinition.handle = 0xD400u;
        dgnDefinition.parentHandle = dictionary.handle;
        dgnDefinition.kind = DRW_UnderlayDefinition::DGN;
        dgnDefinition.filename = "LOCAL_DGN.dgn";
        dgnDefinition.sheetName = "LOCAL_DGN_SHEET";
        wroteDgnUnderlay_ = registeredDgnUnderlay_
            && writer_->writeUnderlayDefinition(&dgnDefinition)
            && dgnDefinition.handle != 0;

        DRW_UnderlayDefinition dwfDefinition;
        dwfDefinition.handle = 0xD500u;
        dwfDefinition.parentHandle = dictionary.handle;
        dwfDefinition.kind = DRW_UnderlayDefinition::DWF;
        dwfDefinition.filename = "LOCAL_DWF.dwf";
        dwfDefinition.sheetName = "LOCAL_DWF_SHEET";
        wroteDwfUnderlay_ = registeredDwfUnderlay_
            && writer_->writeUnderlayDefinition(&dwfDefinition)
            && dwfDefinition.handle != 0;

        DRW_UnderlayDefinition invalidUnderlay = pdfDefinition;
        invalidUnderlay.handle = 0xD301u;
        invalidUnderlay.setDwgCommonObjectState(0, 2, false);
        rejectedMalformedUnderlay_ =
            !writer_->writeUnderlayDefinition(&invalidUnderlay);

        DRW_PointCloudDef pointCloudDefinition;
        pointCloudDefinition.handle = 0xD600u;
        pointCloudDefinition.parentHandle = dictionary.handle;
        pointCloudDefinition.m_kind = DRW_PointCloudDef::Definition;
        pointCloudDefinition.m_classVersion = 2;
        pointCloudDefinition.m_sourceFilename = "LOCAL_POINTCLOUD.rcs";
        pointCloudDefinition.m_isLoaded = true;
        pointCloudDefinition.m_pointCount = 1234;
        pointCloudDefinition.m_extentsMin = DRW_Coord{-1.0, -2.0, -3.0};
        pointCloudDefinition.m_extentsMax = DRW_Coord{10.0, 20.0, 30.0};
        wrotePointCloudDefinition_ = registeredPointCloudDefinition_
            && writer_->writePointCloudDef(&pointCloudDefinition)
            && pointCloudDefinition.handle != 0;

        DRW_PointCloudDef pointCloudDefinitionEx = pointCloudDefinition;
        pointCloudDefinitionEx.handle = 0xD601u;
        pointCloudDefinitionEx.m_kind = DRW_PointCloudDef::DefinitionEx;
        pointCloudDefinitionEx.m_sourceFilename = "LOCAL_POINTCLOUD_EX.rcs";
        pointCloudDefinitionEx.m_pointCount = 5678;
        wrotePointCloudDefinitionEx_ = registeredPointCloudDefinitionEx_
            && writer_->writePointCloudDef(&pointCloudDefinitionEx)
            && pointCloudDefinitionEx.handle != 0;

        DRW_PointCloudDef pointCloudReactor;
        pointCloudReactor.handle = 0xD602u;
        pointCloudReactor.parentHandle = pointCloudDefinition.handle;
        pointCloudReactor.m_kind = DRW_PointCloudDef::Reactor;
        pointCloudReactor.m_classVersion = 2;
        wrotePointCloudReactor_ = registeredPointCloudReactor_
            && writer_->writePointCloudDef(&pointCloudReactor)
            && pointCloudReactor.handle != 0;

        DRW_PointCloudDef pointCloudReactorEx = pointCloudReactor;
        pointCloudReactorEx.handle = 0xD603u;
        pointCloudReactorEx.parentHandle = pointCloudDefinitionEx.handle;
        pointCloudReactorEx.m_kind = DRW_PointCloudDef::ReactorEx;
        wrotePointCloudReactorEx_ = registeredPointCloudReactorEx_
            && writer_->writePointCloudDef(&pointCloudReactorEx)
            && pointCloudReactorEx.handle != 0;

        DRW_PointCloudDef invalidPointCloud = pointCloudDefinition;
        invalidPointCloud.handle = 0xD604u;
        invalidPointCloud.m_extentsMin.x =
            std::numeric_limits<double>::quiet_NaN();
        rejectedMalformedPointCloud_ =
            !writer_->writePointCloudDef(&invalidPointCloud);

        DRW_PointCloudColorMap colorMap;
        colorMap.handle = 0xD800u;
        colorMap.parentHandle = dictionary.handle;
        colorMap.m_classVersion = 1;
        colorMap.m_defaultIntensityColorScheme = "LOCAL_INTENSITY";
        colorMap.m_defaultElevationColorScheme = "LOCAL_ELEVATION";
        colorMap.m_defaultClassificationColorScheme = "LOCAL_CLASSIFICATION";
        colorMap.m_colorRampCount = 1;
        DRW_PointCloudColorMapRamp colorRamp;
        colorRamp.m_classVersion = 2;
        colorRamp.m_rampCount = 2;
        colorRamp.m_colorSchemes = {"LOCAL_RAMP_LOW", "LOCAL_RAMP_HIGH"};
        colorMap.m_colorRamps.push_back(colorRamp);
        colorMap.m_classificationColorRampCount = 1;
        DRW_PointCloudColorMapRamp classificationRamp;
        classificationRamp.m_classVersion = 3;
        classificationRamp.m_rampCount = 1;
        classificationRamp.m_colorSchemes = {"LOCAL_CLASS_A"};
        colorMap.m_classificationColorRamps.push_back(classificationRamp);
        wrotePointCloudColorMap_ = registeredPointCloudColorMap_
            && writer_->writePointCloudColorMap(&colorMap)
            && colorMap.handle != 0;

        DRW_PointCloudColorMap invalidColorMap = colorMap;
        invalidColorMap.handle = 0xD801u;
        invalidColorMap.m_colorRampCount = 2;
        rejectedMalformedPointCloudColorMap_ =
            !writer_->writePointCloudColorMap(&invalidColorMap);

        DRW_NavisworksModelDef navisworksDefinition;
        navisworksDefinition.handle = 0xD900u;
        navisworksDefinition.parentHandle = dictionary.handle;
        navisworksDefinition.m_flags = 3;
        navisworksDefinition.m_path = "LOCAL_NAVISWORKS.nwd";
        navisworksDefinition.m_status = true;
        navisworksDefinition.m_minExtent = DRW_Coord{-4.0, -5.0, -6.0};
        navisworksDefinition.m_maxExtent = DRW_Coord{40.0, 50.0, 60.0};
        navisworksDefinition.m_hostDrawingVisibility = true;
        wroteNavisworksModelDef_ = registeredNavisworksModelDef_
            && writer_->writeNavisworksModelDef(&navisworksDefinition)
            && navisworksDefinition.handle != 0;

        DRW_NavisworksModelDef invalidNavisworks = navisworksDefinition;
        invalidNavisworks.handle = 0xD901u;
        invalidNavisworks.m_maxExtent.x =
            std::numeric_limits<double>::quiet_NaN();
        rejectedMalformedNavisworksModelDef_ =
            !writer_->writeNavisworksModelDef(&invalidNavisworks);

    }

void LocalDwgInterface::writeEnvironmentAndUtilityObjects(DRW_Dictionary& dictionary) {
        DRW_SunStudy sunStudy;
        sunStudy.handle = 0xDA00u;
        sunStudy.parentHandle = dictionary.handle;
        sunStudy.m_classVersion = 1;
        sunStudy.m_setupName = "LOCAL_SUNSTUDY";
        sunStudy.m_description = "LOCAL_SUN_DESC";
        sunStudy.m_sheetSetName = "LOCAL_SHEETSET";
        sunStudy.m_sheetSubsetName = "LOCAL_SUBSET";
        sunStudy.m_outputType = 0;
        sunStudy.m_useSubset = true;
        sunStudy.m_selectDatesFromCalendar = true;
        sunStudy.m_selectRangeOfDates = true;
        sunStudy.m_lockViewports = true;
        sunStudy.m_labelViewports = false;
        sunStudy.m_startTime = 10;
        sunStudy.m_endTime = 20;
        sunStudy.m_interval = 5;
        sunStudy.m_shadePlotType = 2;
        sunStudy.m_viewportCount = 3;
        sunStudy.m_rowCount = 4;
        sunStudy.m_columnCount = 5;
        sunStudy.m_spacing = 1.5;
        sunStudy.m_dates = {{2451545, 3600000}};
        sunStudy.m_hours = {true, false, true};
        sunStudy.m_pageSetupWizardHandle = 0xA603u;
        sunStudy.m_viewHandle = 0xA700u;
        sunStudy.m_visualStyleHandle = 0xC000u;
        sunStudy.m_textStyleHandle = 0xA800u;
        wroteSunStudy_ = registeredSunStudy_
            && writer_->writeSunStudy(&sunStudy)
            && sunStudy.handle != 0;

        DRW_SunStudy invalidSunStudy = sunStudy;
        invalidSunStudy.handle = 0xDA01u;
        invalidSunStudy.m_spacing = std::numeric_limits<double>::quiet_NaN();
        rejectedMalformedSunStudy_ = !writer_->writeSunStudy(&invalidSunStudy);

        DRW_MotionPath motionPath;
        motionPath.handle = 0xDB00u;
        motionPath.parentHandle = dictionary.handle;
        motionPath.m_classVersion = 2;
        motionPath.m_cameraPathHandle = 0xD925u;
        motionPath.m_targetPathHandle = 0xD926u;
        motionPath.m_viewTableHandle = 0xA700u;
        motionPath.m_frames = 120;
        motionPath.m_frameRate = 30;
        motionPath.m_cornerDeceleration = true;
        wroteMotionPath_ = registeredMotionPath_
            && writer_->writeMotionPath(&motionPath)
            && motionPath.handle != 0;

        DRW_MotionPath invalidMotionPath = motionPath;
        invalidMotionPath.handle = 0xDB01u;
        invalidMotionPath.m_frames = std::numeric_limits<std::int32_t>::max();
        rejectedMalformedMotionPath_ =
            !writer_->writeMotionPath(&invalidMotionPath);

        DRW_CurvePath curvePath;
        curvePath.handle = 0xDC00u;
        curvePath.parentHandle = dictionary.handle;
        curvePath.m_classVersion = 2;
        curvePath.m_entityHandle = modelSpaceLineHandle_;
        wroteCurvePath_ = registeredCurvePath_
            && writer_->writeCurvePath(&curvePath)
            && curvePath.handle != 0;

        DRW_CurvePath invalidCurvePath = curvePath;
        invalidCurvePath.handle = 0xDC01u;
        invalidCurvePath.setDwgCommonObjectState(0, 2, false);
        rejectedMalformedCurvePath_ = !writer_->writeCurvePath(&invalidCurvePath);

        DRW_PointPath pointPath;
        pointPath.handle = 0xDD00u;
        pointPath.parentHandle = dictionary.handle;
        pointPath.m_classVersion = 3;
        pointPath.m_point = DRW_Coord{7.0, 8.0, 9.0};
        wrotePointPath_ = registeredPointPath_
            && writer_->writePointPath(&pointPath)
            && pointPath.handle != 0;

        DRW_PointPath invalidPointPath = pointPath;
        invalidPointPath.handle = 0xDD01u;
        invalidPointPath.m_point.x = std::numeric_limits<double>::quiet_NaN();
        rejectedMalformedPointPath_ = !writer_->writePointPath(&invalidPointPath);

        DRW_ObjectPtr objectPtr;
        objectPtr.handle = 0xDE00u;
        objectPtr.parentHandle = dictionary.handle;
        wroteObjectPtr_ = registeredObjectPtr_
            && writer_->writeObjectPtr(&objectPtr)
            && objectPtr.handle != 0;

        DRW_ObjectPtr invalidObjectPtr = objectPtr;
        invalidObjectPtr.handle = 0xDE01u;
        invalidObjectPtr.setDwgCommonObjectState(0, 2, false);
        rejectedMalformedObjectPtr_ = !writer_->writeObjectPtr(&invalidObjectPtr);

        DRW_PartialViewingIndex partialViewingIndex;
        partialViewingIndex.handle = 0xDF00u;
        partialViewingIndex.parentHandle = dictionary.handle;
        partialViewingIndex.m_entries = {
            {DRW_Coord{-1.0, -2.0, -3.0}, DRW_Coord{10.0, 20.0, 30.0},
             modelSpaceLineHandle_},
            {DRW_Coord{40.0, 50.0, 60.0}, DRW_Coord{70.0, 80.0, 90.0},
             0xD925u},
        };
        wrotePartialViewingIndex_ = registeredPartialViewingIndex_
            && writer_->writePartialViewingIndex(&partialViewingIndex)
            && partialViewingIndex.handle != 0;

        DRW_PartialViewingIndex invalidPartialViewingIndex = partialViewingIndex;
        invalidPartialViewingIndex.handle = 0xDF01u;
        invalidPartialViewingIndex.m_entries.front().extentsMax.x =
            std::numeric_limits<double>::quiet_NaN();
        rejectedMalformedPartialViewingIndex_ =
            !writer_->writePartialViewingIndex(&invalidPartialViewingIndex);

        DRW_Background solidBackground;
        solidBackground.handle = 0xE000u;
        solidBackground.parentHandle = dictionary.handle;
        solidBackground.m_kind = DRW_Background::Solid;
        solidBackground.m_classVersion = 1;
        solidBackground.m_solidColor = static_cast<int>(0xC2010203u);
        wroteSolidBackground_ = registeredSolidBackground_
            && writer_->writeBackground(&solidBackground)
            && solidBackground.handle != 0;

        DRW_Background gradientBackground;
        gradientBackground.handle = 0xE100u;
        gradientBackground.parentHandle = dictionary.handle;
        gradientBackground.m_kind = DRW_Background::Gradient;
        gradientBackground.m_classVersion = 1;
        gradientBackground.m_colorTop = static_cast<int>(0xC2101112u);
        gradientBackground.m_colorMiddle = static_cast<int>(0xC2202122u);
        gradientBackground.m_colorBottom = static_cast<int>(0xC2303132u);
        gradientBackground.m_horizon = 0.1;
        gradientBackground.m_height = 0.2;
        gradientBackground.m_rotation = 0.3;
        wroteGradientBackground_ = registeredGradientBackground_
            && writer_->writeBackground(&gradientBackground)
            && gradientBackground.handle != 0;

        DRW_Background groundPlaneBackground;
        groundPlaneBackground.handle = 0xE200u;
        groundPlaneBackground.parentHandle = dictionary.handle;
        groundPlaneBackground.m_kind = DRW_Background::GroundPlane;
        groundPlaneBackground.m_classVersion = 1;
        groundPlaneBackground.m_colorSkyZenith = static_cast<int>(0xC2404142u);
        groundPlaneBackground.m_colorSkyHorizon = static_cast<int>(0xC2505152u);
        groundPlaneBackground.m_colorUndergroundHorizon = static_cast<int>(0xC2606162u);
        groundPlaneBackground.m_colorUndergroundAzimuth = static_cast<int>(0xC2707172u);
        groundPlaneBackground.m_colorNear = static_cast<int>(0xC2808182u);
        groundPlaneBackground.m_colorFar = static_cast<int>(0xC2909192u);
        wroteGroundPlaneBackground_ = registeredGroundPlaneBackground_
            && writer_->writeBackground(&groundPlaneBackground)
            && groundPlaneBackground.handle != 0;

        DRW_Background imageBackground;
        imageBackground.handle = 0xE300u;
        imageBackground.parentHandle = dictionary.handle;
        imageBackground.m_kind = DRW_Background::Image;
        imageBackground.m_classVersion = 1;
        imageBackground.m_fileName = "LOCAL_BACKGROUND_IMAGE.png";
        imageBackground.m_fitToScreen = true;
        imageBackground.m_maintainAspect = true;
        imageBackground.m_useTiling = false;
        imageBackground.m_offset = DRW_Coord{1.0, 2.0, 0.0};
        imageBackground.m_scale = DRW_Coord{3.0, 4.0, 0.0};
        wroteImageBackground_ = registeredImageBackground_
            && writer_->writeBackground(&imageBackground)
            && imageBackground.handle != 0;

        DRW_Background iblBackground;
        iblBackground.handle = 0xE400u;
        iblBackground.parentHandle = dictionary.handle;
        iblBackground.m_kind = DRW_Background::Ibl;
        iblBackground.m_classVersion = 1;
        iblBackground.m_iblName = "LOCAL_IBL";
        iblBackground.m_enabled = true;
        iblBackground.m_displayImage = true;
        iblBackground.m_rotation = 0.4;
        iblBackground.m_secondaryBackgroundHandle = imageBackground.handle;
        wroteIblBackground_ = registeredIblBackground_
            && writer_->writeBackground(&iblBackground)
            && iblBackground.handle != 0;

        DRW_Background skylightBackground;
        skylightBackground.handle = 0xE500u;
        skylightBackground.parentHandle = dictionary.handle;
        skylightBackground.m_kind = DRW_Background::Skylight;
        skylightBackground.m_classVersion = 1;
        skylightBackground.m_sunHandle = 0xDA00u;
        wroteSkylightBackground_ = registeredSkylightBackground_
            && writer_->writeBackground(&skylightBackground)
            && skylightBackground.handle != 0;

        DRW_Background invalidGradientBackground = gradientBackground;
        invalidGradientBackground.handle = 0xE600u;
        invalidGradientBackground.m_rotation =
            std::numeric_limits<double>::quiet_NaN();
        rejectedMalformedBackground_ =
            !writer_->writeBackground(&invalidGradientBackground);

        if (expectedVersion_ >= DRW::AC1021) {
            DRW_Section sectionManager;
            sectionManager.handle = 0xE700u;
            sectionManager.parentHandle = dictionary.handle;
            sectionManager.m_kind = DRW_Section::Manager;
            sectionManager.m_isLive = true;
            sectionManager.m_sectionHandles = {0xE800u};
            wroteSectionManager_ = registeredSectionManager_
                && writer_->writeSection(&sectionManager)
                && sectionManager.handle != 0;

            DRW_Section sectionSettings;
            sectionSettings.handle = 0xE800u;
            sectionSettings.parentHandle = dictionary.handle;
            sectionSettings.m_kind = DRW_Section::Settings;
            sectionSettings.m_currentType = 1;
            DRW_SectionTypeSettings sectionType;
            sectionType.m_type = 2;
            sectionType.m_generation = 3;
            sectionType.m_sourceHandles = {modelSpaceLineHandle_};
            sectionType.m_destinationBlockHandle = 0x17u;
            sectionType.m_destinationFile = "LOCAL_SECTION.dwg";
            DRW_SectionGeometrySettings sectionGeometry;
            sectionGeometry.m_numGeometries = 1;
            sectionGeometry.m_hexIndex = 4;
            sectionGeometry.m_flags = 5;
            sectionGeometry.m_color = 6;
            sectionGeometry.m_layer = "LOCAL_LAYER";
            sectionGeometry.m_lineType = "CONTINUOUS";
            sectionGeometry.m_lineTypeScale = 0.5;
            sectionGeometry.m_plotStyle = "LOCAL_STYLE";
            sectionGeometry.m_lineWeight = 7;
            sectionGeometry.m_faceTransparency = 8;
            sectionGeometry.m_edgeTransparency = 9;
            sectionGeometry.m_hatchType = 1;
            sectionGeometry.m_hatchPattern = "SOLID";
            sectionGeometry.m_hatchAngle = 0.25;
            sectionGeometry.m_hatchSpacing = 0.75;
            sectionGeometry.m_hatchScale = 1.25;
            sectionType.m_geometry.push_back(sectionGeometry);
            sectionSettings.m_types.push_back(sectionType);
            wroteSectionSettings_ = registeredSectionSettings_
                && writer_->writeSection(&sectionSettings)
                && sectionSettings.handle != 0;

            DRW_Section invalidSection = sectionSettings;
            invalidSection.handle = 0xE900u;
            invalidSection.m_types.resize(
                static_cast<std::size_t>(DRW_Section::kMaxSectionTypeCount) + 1u);
            rejectedMalformedSection_ = !writer_->writeSection(&invalidSection);
        } else {
            DRW_Section unsupportedManager;
            unsupportedManager.handle = 0xE700u;
            unsupportedManager.m_kind = DRW_Section::Manager;
            DRW_Section unsupportedSettings;
            unsupportedSettings.handle = 0xE800u;
            unsupportedSettings.m_kind = DRW_Section::Settings;
            rejectedUnsupportedSection_ = !writer_->writeSection(&unsupportedManager)
                && !writer_->writeSection(&unsupportedSettings);
        }

        DRW_TvDeviceProperties tvDevice;
        tvDevice.handle = 0xEA00u;
        tvDevice.parentHandle = dictionary.handle;
        tvDevice.flags = 1;
        tvDevice.maxRegenThreads = 2;
        tvDevice.useLutPalette = 3;
        tvDevice.alternateHighlight = 4;
        tvDevice.alternateHighlightColor = 5;
        tvDevice.geometryShaderUsage = 6;
        tvDevice.blendingMode = 7;
        tvDevice.antialiasingLevel = 0.25;
        tvDevice.valueBd2 = 0.75;
        wroteTvDeviceProperties_ = registeredTvDeviceProperties_
            && writer_->writeTvDeviceProperties(&tvDevice)
            && tvDevice.handle != 0;
        DRW_TvDeviceProperties invalidTvDevice = tvDevice;
        invalidTvDevice.handle = 0xEA01u;
        invalidTvDevice.antialiasingLevel =
            std::numeric_limits<double>::quiet_NaN();
        rejectedMalformedTvDeviceProperties_ =
            !writer_->writeTvDeviceProperties(&invalidTvDevice);

        DRW_VxControl vxControl;
        vxControl.handle = 0xEB00u;
        vxControl.parentHandle = dictionary.handle;
        vxControl.classVersion = 8;
        vxControl.flags = 9;
        vxControl.recordHandles = expectedVersion_ > DRW::AC1018
            ? std::vector<std::uint32_t>{modelSpaceLineHandle_}
            : std::vector<std::uint32_t>{};
        wroteVxControl_ = registeredVxControl_
            && writer_->writeVxControl(&vxControl)
            && vxControl.handle != 0;
        DRW_VxControl invalidVxControl = vxControl;
        invalidVxControl.handle = 0xEB01u;
        invalidVxControl.recordHandles.resize(1000001u);
        rejectedMalformedVxControl_ =
            !writer_->writeVxControl(&invalidVxControl);

        DRW_VxTableRecord vxTableRecord;
        vxTableRecord.handle = 0xEC00u;
        vxTableRecord.parentHandle = dictionary.handle;
        vxTableRecord.classVersion = 10;
        vxTableRecord.flags = 11;
        vxTableRecord.name = "LOCAL_VX_RECORD";
        wroteVxTableRecord_ = registeredVxTableRecord_
            && writer_->writeVxTableRecord(&vxTableRecord)
            && vxTableRecord.handle != 0;
        DRW_VxTableRecord invalidVxTableRecord = vxTableRecord;
        invalidVxTableRecord.handle = 0xEC01u;
        invalidVxTableRecord.reactorHandles.resize(1000001u);
        rejectedMalformedVxTableRecord_ =
            !writer_->writeVxTableRecord(&invalidVxTableRecord);

        DRW_Group group;
        group.handle = 0xA600u;
        group.parentHandle = DRW::DwgAcadGroupDictionaryHandle;
        group.name = "LOCAL_GROUP";
        group.m_description = "GROUP_DESCRIPTION_IS_DISTINCT";
        group.m_entityHandles = {modelSpaceLineHandle_};
        wroteGroup_ = registeredGroup_ && writer_->writeGroup(&group)
            && group.handle != 0;
    }

void LocalDwgInterface::collectDwgAppIds()  {
        if (writer_ == nullptr || expectedVersion_ < DRW::AC1032
            || !registerOuterAnnotativeAppId_)
            return;
        DRW_AppId appId;
        appId.name = "LOCAL_ANNOTATIVE_APP";
        registeredOuterAnnotativeAppId_ = writer_->addAppId(&appId);
        outerAnnotativeAppIdHandle_ = appId.handle;
    }

void LocalDwgInterface::writeAppId()  {}
}
