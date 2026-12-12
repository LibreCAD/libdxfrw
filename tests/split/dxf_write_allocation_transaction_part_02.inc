#line 4135 "tests/dxf_write_allocation_transaction_tests.cpp"
namespace {
class ReadbackChecks {
public:
    explicit ReadbackChecks(Readback& value) : adapter(value) {
        const auto view = std::find_if(
            adapter.storage.views.begin(), adapter.storage.views.end(),
            [](const DRW_View& item) {
                return item.name == "WHOLE_OPERATION_DIRECT_VIEW";
            });
        if (view != adapter.storage.views.end()) directView = &*view;
        const auto appId = std::find_if(
            adapter.storage.appIds.begin(), adapter.storage.appIds.end(),
            [](const DRW_AppId& item) {
                return item.name == "WHOLE_OPERATION_APPID";
            });
        if (appId != adapter.storage.appIds.end()) directAppId = &*appId;
        const auto vport = std::find_if(
            adapter.storage.VPorts.begin(), adapter.storage.VPorts.end(),
            [](const DRW_Vport& item) {
                return item.name == "WHOLE_OPERATION_DIRECT_VPORT";
            });
        if (vport != adapter.storage.VPorts.end()) directVport = &*vport;
        const auto layer = std::find_if(
            adapter.storage.layers.begin(), adapter.storage.layers.end(),
            [](const DRW_Layer& item) {
                return item.name == "WHOLE_OPERATION_LAYER";
            });
        if (layer != adapter.storage.layers.end()) directLayer = &*layer;
        const auto dimstyle = std::find_if(
            adapter.storage.dimStyles.begin(), adapter.storage.dimStyles.end(),
            [](const DRW_Dimstyle& item) {
                return item.name == "WHOLE_OPERATION_DIMSTYLE";
            });
        if (dimstyle != adapter.storage.dimStyles.end()) directDimstyle = &*dimstyle;
        const auto textStyle = std::find_if(
            adapter.storage.textStyles.begin(), adapter.storage.textStyles.end(),
            [](const DRW_Textstyle& item) {
                return item.name == "WHOLE_OPERATION_TEXT_STYLE";
            });
        if (textStyle != adapter.storage.textStyles.end())
            customTextStyle = &*textStyle;
        const auto xrecord = std::find_if(
            adapter.objects.begin(), adapter.objects.end(),
            [](const DRW_RawDxfObject& item) {
                return item.name == "XRECORD"
                    && std::any_of(
                        item.groups.begin(), item.groups.end(),
                        [](const DRW_Variant& group) {
                            return group.stringEquals("whole operation payload");
                        });
            });
        if (xrecord != adapter.objects.end()) rawXrecord = &*xrecord;
        const auto placeholder = std::find_if(
            adapter.objects.begin(), adapter.objects.end(),
            [](const DRW_RawDxfObject& item) {
                return item.name == "ACDBPLACEHOLDER"
                    && item.handle == kDirectPlaceholderHandle;
            });
        if (placeholder != adapter.objects.end()) rawPlaceholder = &*placeholder;
        const auto dataLink = std::find_if(
            adapter.dataLinks.begin(), adapter.dataLinks.end(),
            [](const DRW_DataLink& item) {
                return item.handle == kMainDataLinkHandle;
            });
        if (dataLink != adapter.dataLinks.end()) mainDataLink = &*dataLink;
        const auto alpha = std::find_if(
            adapter.dataLinks.begin(), adapter.dataLinks.end(),
            [](const DRW_DataLink& item) {
                return item.handle == kTargetAlphaHandle;
            });
        if (alpha != adapter.dataLinks.end()) targetAlpha = &*alpha;
        const auto beta = std::find_if(
            adapter.dataLinks.begin(), adapter.dataLinks.end(),
            [](const DRW_DataLink& item) {
                return item.handle == kTargetBetaHandle;
            });
        if (beta != adapter.dataLinks.end()) targetBeta = &*beta;
        const auto type = std::find_if(
            adapter.storage.lineTypes.begin(), adapter.storage.lineTypes.end(),
            [](const DRW_LType& item) {
                return item.name == "WHOLE_OPERATION_LTYPE";
            });
        if (type != adapter.storage.lineTypes.end()) lineType = &*type;
        lineTypeCount = static_cast<std::size_t>(std::count_if(
            adapter.storage.lineTypes.begin(), adapter.storage.lineTypes.end(),
            [](const DRW_LType& item) {
                return item.name == "WHOLE_OPERATION_LTYPE";
            }));
        const auto block = std::find_if(
            adapter.storage.blocks.begin(), adapter.storage.blocks.end(),
            [](const dx_ifaceBlock* item) {
                return item != nullptr && item->name == kInsertBlockName;
            });
        if (block != adapter.storage.blocks.end()) insertBlock = *block;
        if (adapter.storage.mBlock != nullptr) {
            for (const dx_ifaceRawEntityEvent& event
                 : adapter.storage.mBlock->rawEntities) {
                if (event.record.name == "WHOLE_OPERATION_RAW_ENTITY") {
                    if (rawEntity != nullptr) {
                        rawEntityUnique = false;
                        return;
                    }
                    rawEntity = &event.record;
                }
            }
        }
        imageDefinition = adapter.storage.findImageDefinition(
            adapter.storage.importGeneration, adapter.image.ref);
    }

    bool rawEntityUnique = true;
    const DRW_RawDxfObject* rawXrecord = nullptr;
    const DRW_RawDxfObject* rawPlaceholder = nullptr;
    const DRW_DataLink* mainDataLink = nullptr;
    const DRW_DataLink* targetAlpha = nullptr;
    const DRW_DataLink* targetBeta = nullptr;
    const DRW_LType* lineType = nullptr;
    const dx_ifaceBlock* insertBlock = nullptr;
    const DRW_RawDxfObject* rawEntity = nullptr;
    const DRW_ImageDef* imageDefinition = nullptr;
    std::size_t lineTypeCount = 0u;

    bool countsTablesAndSimpleEntitiesMismatch() const {
        return
        adapter.lineCount != 1u || adapter.circleCount != 1u
        || adapter.polylineCount != 1u
        || adapter.imageCount != 1u
        || adapter.wipeoutCount != 1u
        || adapter.pointCloudCount != 1u
        || adapter.pointCloudExCount != 1u
        || adapter.navisworksModelCount != 1u
        || adapter.meshCount != 1u
        || adapter.splineCount != 1u
        || adapter.hatchCount != 1u
        || adapter.leaderCount != 1u
        || adapter.mlineCount != 1u
        || adapter.mlineStyleCount != 1u
        || adapter.dimensionCount != 1u
        || adapter.dynamicConstraintDimensionCount != 1u
        || adapter.legacyDynamicConstraintDimensionCount != 1u
        || adapter.linearDimensionCount != 1u
        || adapter.radialDimensionCount != 1u
        || adapter.diametricDimensionCount != 1u
        || adapter.angularDimensionCount != 1u
        || adapter.angular3pDimensionCount != 1u
        || adapter.ordinateDimensionCount != 1u
        || adapter.arcDimensionCount != 1u
        || adapter.largeRadialDimensionCount != 1u
        || adapter.toleranceCount != 1u
        || adapter.rtextCount != 1u
        || adapter.arcAlignedTextCount != 1u
        || adapter.lightCount != 1u
        || adapter.cameraCount != 1u
        || adapter.viewCount != 2u
        || adapter.directViewCount != 1u
        || adapter.ucsCount != 1u
        || adapter.directAppIdCount != 1u
        || directAppId == nullptr
        || directAppId->handle == DRW::NoHandle
        || directAppId->flags != 0
        || adapter.directVportCount != 1u
        || adapter.storage.VPorts.size() != 2u
        || directVport == nullptr
        || directVport->handle == DRW::NoHandle
        || directVport->center.x != 12.0 || directVport->center.y != 14.0
        || directVport->snapBase.x != 1.0 || directVport->snapBase.y != 2.0
        || directVport->snapSpacing.x != 3.0
        || directVport->snapSpacing.y != 4.0
        || directVport->gridSpacing.x != 5.0
        || directVport->gridSpacing.y != 6.0
        || directVport->viewTarget.x != 7.0
        || directVport->viewTarget.y != 8.0
        || directVport->viewTarget.z != 9.0
        || directVport->height != 75.0 || directVport->ratio != 1.6
        || directVport->twistAngle != 30.0
        || directVport->snap != 1 || directVport->grid != 1
        || directLayer == nullptr
        || directLayer->handle == DRW::NoHandle
        || directLayer->color != 3
        || directLayer->lineType != "CONTINUOUS"
        || directLayer->lWeight != DRW_LW_Conv::width07
        || directDimstyle == nullptr
        || directDimstyle->handle == DRW::NoHandle
        || customTextStyle == nullptr
        || customTextStyle->handle == DRW::NoHandle
        || directDimstyle->dimtxstyH.ref == 0u
        || directDimstyle->dimtxstyH.ref != customTextStyle->handle
        || customTextStyle->font != "simplex.shx"
        || customTextStyle->width != 0.9
        || customTextStyle->oblique != 0.1
        || customTextStyle->genFlag != 2
        || customTextStyle->lastHeight != 2.0
        || directDimstyle->dimpost != "<> mm"
        || directDimstyle->dimscale != 2.0
        || directDimstyle->dimasz != 2.75
        || directDimstyle->dimtxt != 3.5
        || directDimstyle->dimdec != 3
        || directDimstyle->dimazin != 2
        || adapter.geoPositionMarkerCount != 2u
        || adapter.line.basePoint.x != 1.25
        || adapter.line.layer != "WHOLE_OPERATION_LAYER"
        || adapter.line.secPoint.z != -6.0
        || adapter.circle.basePoint.x != -7.0
        || adapter.circle.basePoint.y != 8.5;
    }

    bool pointCloudAndLeaderMetadataMismatch() const {
        return
        adapter.circle.basePoint.z != 9.25
        || adapter.circle.radious != 2.75
        || adapter.polyline.handle == 0u
        || adapter.polyline.flags != 1
        || adapter.polyline.vertlist.size() != 3u
        || !adapter.polyline.vertlist[0]
        || adapter.polyline.vertlist[0]->x != 1.0
        || adapter.polyline.vertlist[0]->y != 1.5
        || !adapter.polyline.vertlist[1]
        || adapter.polyline.vertlist[1]->x != 4.0
        || adapter.polyline.vertlist[1]->y != 5.5
        || adapter.polyline.vertlist[1]->bulge != 0.5
        || !adapter.polyline.vertlist[2]
        || adapter.polyline.vertlist[2]->x != 8.0
        || adapter.polyline.vertlist[2]->y != 9.5
        || adapter.image.handle == 0u || adapter.image.ref == 0u
        || adapter.image.basePoint.x != 2.0
        || adapter.image.basePoint.y != 3.0
        || adapter.image.basePoint.z != 4.0
        || adapter.image.sizeu != 640.0
        || adapter.image.sizev != 480.0
        || adapter.wipeout.handle == 0u
        || adapter.wipeout.basePoint.x != 21.0
        || adapter.wipeout.basePoint.y != 22.0
        || adapter.wipeout.basePoint.z != 23.0
        || adapter.wipeout.secPoint.x != 4.0
        || adapter.wipeout.vVector.y != 3.0
        || adapter.wipeout.sizeu != 320.0
        || adapter.wipeout.sizev != 240.0
        || adapter.wipeout.clip != 1
        || adapter.wipeout.brightness != 60
        || adapter.wipeout.contrast != 70
        || adapter.wipeout.fade != 10
        || adapter.wipeout.m_clipBoundaryType != 2
        || adapter.wipeout.clipPath.size() != 4u
        || adapter.wipeout.clipPath[2].x != 24.0
        || adapter.wipeout.clipPath[2].y != 18.0
        || !adapter.wipeout.clipMode
        || adapter.pointCloud.handle == 0u
        || adapter.pointCloud.classVersion != 2u
        || adapter.pointCloud.origin.x != 11.0
        || adapter.pointCloud.origin.y != 12.0
        || adapter.pointCloud.origin.z != 13.0
        || adapter.pointCloud.savedFilename != "clouds/whole-operation.rcs"
        || adapter.pointCloud.sourceFileCount != 2
        || adapter.pointCloud.sourceFiles
            != std::vector<UTF8STRING>{"clouds/part-a.rcs", "clouds/part-b.rcs"}
        || adapter.pointCloud.extentsMin.x != -10.0
        || adapter.pointCloud.extentsMin.y != -20.0
        || adapter.pointCloud.extentsMin.z != -30.0
        || adapter.pointCloud.extentsMax.x != 40.0
        || adapter.pointCloud.extentsMax.y != 50.0
        || adapter.pointCloud.extentsMax.z != 60.0
        || adapter.pointCloud.pointCount != 987654u
        || adapter.pointCloud.ucsName != "WHOLE_OPERATION_POINTCLOUD_UCS"
        || adapter.pointCloud.ucsOrigin.x != 1.0
        || adapter.pointCloud.ucsOrigin.y != 2.0
        || adapter.pointCloud.ucsOrigin.z != 3.0
        || adapter.pointCloud.ucsXDirection.y != 1.0
        || adapter.pointCloud.ucsYDirection.x != -1.0
        || adapter.pointCloud.ucsZDirection.z != 1.0
        || adapter.pointCloud.definitionHandle != kPointCloudDefinitionHandle
        || adapter.pointCloud.reactorHandle != kPointCloudReactorHandle
        || adapter.pointCloudEx.handle == 0u
        || adapter.pointCloudEx.classVersion != 3u
        || adapter.pointCloudEx.extentsMin.x != -100.0
        || adapter.pointCloudEx.extentsMax.z != 600.0
        || adapter.pointCloudEx.ucsOrigin.x != 7.0
        || adapter.pointCloudEx.ucsYDirection.x != -1.0
        || !adapter.pointCloudEx.isLocked
        || adapter.pointCloudEx.definitionHandle != kPointCloudDefinitionExHandle
        || adapter.pointCloudEx.reactorHandle != kPointCloudReactorExHandle
        || adapter.pointCloudEx.name != "whole-operation pointcloud-ex"
        || !adapter.pointCloudEx.showIntensity
        || !adapter.pointCloudEx.showCropping
        || adapter.pointCloudEx.croppingCount != 1
        || adapter.pointCloudEx.stylizationType != 2
        || adapter.pointCloudEx.intensityColorScheme != "intensity"
        || adapter.pointCloudEx.currentColorScheme != "current"
        || adapter.pointCloudEx.classificationColorScheme != "classification"
        || adapter.pointCloudEx.elevationMin != -5.5
        || adapter.pointCloudEx.elevationMax != 25.5
        || adapter.pointCloudEx.intensityMin != 0.0
        || adapter.pointCloudEx.intensityMax != 65535.0
        || adapter.pointCloudEx.intensityOutOfRangeBehavior != 1
        || adapter.pointCloudEx.elevationOutOfRangeBehavior != 2
        || !adapter.pointCloudEx.elevationApplyToFixedRange
        || !adapter.pointCloudEx.intensityAsGradient
        || !adapter.pointCloudEx.elevationAsGradient
        || adapter.pointCloudEx.croppings.size() != 1u
        || adapter.pointCloudEx.croppings[0].type != 1
        || !adapter.pointCloudEx.croppings[0].isInside
        || adapter.pointCloudEx.croppings[0].isInverted
        || adapter.pointCloudEx.croppings[0].cropPlane.x != 1.0
        || adapter.pointCloudEx.croppings[0].cropXDirection.x != 1.0
        || adapter.pointCloudEx.croppings[0].cropYDirection.y != 1.0
        || adapter.pointCloudEx.croppings[0].pointCount != 3
        || adapter.pointCloudEx.croppings[0].points.size() != 3u
        || adapter.pointCloudEx.croppings[0].points[0].x != 1.0
        || adapter.pointCloudEx.croppings[0].points[1].y != 5.0
        || adapter.pointCloudEx.croppings[0].points[2].z != 9.0
        || adapter.navisworksModel.handle == 0u
        || adapter.navisworksModel.flags != 5u
        || adapter.navisworksModel.definitionHandle != kNavisworksModelDefHandle
        || adapter.navisworksModel.transform
            != std::array<double, 16>{1.0, 0.0, 0.0, 2.0,
                0.0, 1.0, 0.0, 3.0, 0.0, 0.0, 1.0, 4.0,
                5.0, 6.0, 7.0, 1.0}
        || adapter.navisworksModel.unitFactor != 0.25
        || lineTypeCount != 1u
        || lineType == nullptr
        || lineType->handle == 0u
        || lineType->desc != "whole-operation line type"
        || lineType->path != std::vector<double>{10.0, -5.0}
        || lineType->size != 2
        || lineType->length != 15.0
        || adapter.typedXRecordCount != 1u
        || adapter.typedXRecord.handle == 0u
        || adapter.typedXRecord.parentHandle != kCustomDictionaryHandle
        || adapter.typedXRecord.m_values.size() != 2u
        || adapter.typedXRecord.m_values[0].code() != 1
        || adapter.typedXRecord.m_values[0].type() != DRW_Variant::STRING
        || !adapter.typedXRecord.m_values[0].stringEquals(
            "whole-operation typed XRECORD")
        || adapter.typedXRecord.m_values[1].code() != 90
        || adapter.typedXRecord.m_values[1].type() != DRW_Variant::INTEGER
        || adapter.typedXRecord.m_values[1].i_val() != 42
        || adapter.multiLeaderCount != 2u
        || adapter.multiLeader.handle == 0u
        || !adapter.multiLeader.isDxfContextClosed()
        || !adapter.multiLeader.context.hasTextContents
        || adapter.multiLeader.context.textLabel
            != "whole-operation multi-leader text"
        || adapter.multiLeader.context.contentBasePoint.x != 2.0
        || adapter.multiLeader.context.contentBasePoint.y != 3.0
        || adapter.multiLeader.context.contentBasePoint.z != 4.0
        || adapter.multiLeader.context.textLocation.x != 5.0
        || adapter.multiLeader.context.textLocation.y != 6.0
        || adapter.multiLeader.context.textLocation.z != 7.0
        || adapter.multiLeader.context.textHeight != 1.5;
    }

    bool multiLeaderAndObjectRecordsMismatch() const {
        return
        adapter.multiLeader.context.roots.size() != 1u
        || adapter.multiLeader.context.roots[0].leaderIndex != 2
        || adapter.multiLeader.context.roots[0].connectionPoint.x != 1.0
        || adapter.multiLeader.context.roots[0].connectionPoint.y != 2.0
        || adapter.multiLeader.context.roots[0].connectionPoint.z != 3.0
        || adapter.multiLeader.context.roots[0].direction.y != 1.0
        || adapter.multiLeader.context.roots[0].landingDistance != 4.5
        || adapter.multiLeader.context.roots[0].leaderLines.size() != 1u
        || adapter.multiLeader.context.roots[0].leaderLines[0].points.size() != 3u
        || adapter.multiLeader.context.roots[0].leaderLines[0].points[0].x != 1.0
        || adapter.multiLeader.context.roots[0].leaderLines[0].points[2].z != 9.0
        || adapter.multiLeader.context.roots[0].leaderLines[0].segmentIndex != 1
        || adapter.multiLeader.context.roots[0].leaderLines[0].leaderLineIndex != 3
        || adapter.multiLeader.context.roots[0].leaderLines[0].color != 4
        || adapter.multiLeader.context.roots[0].leaderLines[0].lineWeight != 25
        || adapter.multiLeader.context.roots[0].leaderLines[0].arrowSize != 2.25
        || adapter.multiLeaderStyleCount != 2u
        || adapter.multiLeader.styleHandle.ref
            != adapter.multiLeaderStyle.handle
        || adapter.multiLeaderStyle.handle == 0u
        || adapter.multiLeaderStyle.parentHandle != kCustomDictionaryHandle
        || adapter.multiLeaderStyle.textStyleHandle.ref
            != customTextStyle->handle
        || adapter.multiLeaderStyle.description
            != "whole-operation MLEADERSTYLE"
        || adapter.multiLeaderStyle.textDefault != "callout"
        || adapter.multiLeaderStyle.textHeight != 2.25
        || adapter.multiLeaderStyle.arrowHeadSize != 1.75
        || adapter.multiLeaderStyle.maxLeaderPoints != 5
        || adapter.blockMultiLeader.handle == 0u
        || adapter.blockMultiLeader.parentHandle
            != DRW::DxfModelSpaceBlockRecordHandle
        || adapter.blockMultiLeader.styleHandle.ref
            != adapter.blockMultiLeaderStyle.handle
        || adapter.blockMultiLeader.styleContentType != 1u
        || adapter.blockMultiLeader.context.hasTextContents
        || !adapter.blockMultiLeader.context.hasContentsBlock
        || insertBlock == nullptr
        || adapter.blockMultiLeader.context.blockTableRecordHandle.ref
            != insertBlock->handle
        || adapter.blockMultiLeader.context.blockLocation.x != 21.0
        || adapter.blockMultiLeader.context.blockLocation.y != 22.0
        || adapter.blockMultiLeader.context.blockLocation.z != 23.0
        || adapter.blockMultiLeader.context.blockScale.x != 1.25
        || adapter.blockMultiLeader.context.blockScale.y != 1.5
        || adapter.blockMultiLeader.context.blockScale.z != 1.75
        || adapter.blockMultiLeader.context.blockRotation != 0.625
        || adapter.blockMultiLeader.context.blockNormal.z != 1.0
        || adapter.blockMultiLeader.context.blockTransform.size() != 16u
        || adapter.blockMultiLeader.context.blockTransform
            != std::array<double, 16>{
                1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0,
                0.0, 0.0, 1.0, 0.0, 21.0, 22.0, 23.0, 1.0}
        || adapter.blockMultiLeader.context.roots.size() != 2u
        || adapter.blockMultiLeader.context.roots[0].leaderIndex != 4
        || adapter.blockMultiLeader.context.roots[0].connectionPoint.x != 24.0
        || adapter.blockMultiLeader.context.roots[0].breaks.size() != 1u
        || adapter.blockMultiLeader.context.roots[0].leaderLines.size() != 1u
        || adapter.blockMultiLeader.context.roots[0].leaderLines[0].points.size()
            != 2u
        || adapter.blockMultiLeader.context.roots[0].leaderLines[0]
            .points[1].z != 29.0
        || adapter.blockMultiLeader.context.roots[0].leaderLines[0]
            .breaks.size() != 1u
        || adapter.blockMultiLeader.context.roots[1].leaderIndex != 6
        || adapter.blockMultiLeader.context.roots[1].leaderLines.size() != 1u
        || adapter.blockMultiLeader.context.roots[1].leaderLines[0]
            .points[1].z != 47.0
        || adapter.blockMultiLeader.context.blockColor != 4
        || adapter.multiLeaderStyleCount != 2u
        || adapter.blockMultiLeaderStyle.handle != kBlockMLeaderStyleHandle
        || adapter.blockMultiLeaderStyle.parentHandle
            != kCustomDictionaryHandle
        || adapter.blockMultiLeaderStyle.contentType != 1
        || adapter.blockMultiLeaderStyle.blockHandle.ref != insertBlock->handle
        || adapter.blockMultiLeaderStyle.blockScale.x != 1.25
        || adapter.blockMultiLeaderStyle.blockScale.y != 1.5
        || adapter.blockMultiLeaderStyle.blockScale.z != 1.75
        || !adapter.blockMultiLeaderStyle.blockScaleEnabled
        || adapter.ole2FrameCount != 1u
        || adapter.ole2Frame.handle == 0u
        || adapter.ole2Frame.m_oleVersion != 2u
        || adapter.ole2Frame.m_oleClient != "WHOLE_OPERATION_OLE2"
        || adapter.ole2Frame.m_pt1.x != 1.0
        || adapter.ole2Frame.m_pt1.y != 2.0
        || adapter.ole2Frame.m_pt2.x != 7.0
        || adapter.ole2Frame.m_pt2.y != 9.0
        || adapter.ole2Frame.m_flags != 3u
        || adapter.ole2Frame.m_mode != 1u
        || adapter.ole2Frame.m_lockAspect != 1u
        || !adapter.ole2Frame.m_payloadPresent
        || adapter.ole2Frame.m_payloadBytes
            != std::vector<std::uint8_t>{0x00u, 0x1Fu, 0x80u, 0xFFu, 0x35u}
        || adapter.ole2Frame.m_declaredPayloadLength != 5u
        || adapter.oleFrameCount != 1u
        || adapter.oleFrame.handle == 0u
        || adapter.oleFrame.m_flags != 2u
        || !adapter.oleFrame.m_payloadPresent
        || adapter.oleFrame.m_payloadBytes
            != std::vector<std::uint8_t>{0x80u, 0x00u, 0xFFu, 0xA5u}
        || adapter.oleFrame.m_declaredPayloadLength != 4u
        || adapter.shapeCount != 1u
        || adapter.shape.handle == 0u
        || adapter.shape.m_styleName != "STANDARD"
        || adapter.shape.m_insertionPoint.x != 8.0
        || adapter.shape.m_insertionPoint.y != 9.0
        || adapter.shape.m_insertionPoint.z != 10.0
        || adapter.shape.m_scale != 1.75
        || std::abs(adapter.shape.m_rotation - 0.5) > 1.0e-12
        || adapter.shape.m_widthFactor != 0.8
        || std::abs(adapter.shape.m_oblique - 0.1) > 1.0e-12
        || adapter.shape.m_thickness != 0.25
        || adapter.shape.m_extrusion.z != 1.0
        || adapter.rasterVariablesCount != 1u
        || adapter.rasterVariables.handle == 0u
        || adapter.rasterVariables.parentHandle
            != DRW::DwgNamedObjectsDictionaryHandle
        || adapter.rasterVariables.m_classVersion != 0
        || adapter.rasterVariables.m_imageFrame != 1
        || adapter.rasterVariables.m_imageQuality != 1
        || adapter.rasterVariables.m_units != 4
        || adapter.dictionaryVarCount != 1u
        || adapter.dictionaryVar.handle != kDictionaryVarHandle
        || adapter.dictionaryVar.parentHandle
            != DRW::DwgNamedObjectsDictionaryHandle
        || adapter.dictionaryVar.m_schema != 1
        || adapter.dictionaryVar.m_value
            != "whole-operation dictionary value"
        || adapter.dbColorCount != 1u
        || adapter.dbColor.handle != kDbColorHandle
        || adapter.dbColor.parentHandle
            != DRW::DwgNamedObjectsDictionaryHandle
        || adapter.dbColor.rgb != 0x123456
        || !adapter.dbColor.hasDxfColorIndex()
        || adapter.dbColor.colorIndex != 7u
        || adapter.dbColor.bookName != "WHOLE_OPERATION_BOOK"
        || adapter.dbColor.name != "ACCENT"
        || adapter.underlayDefinitionCount != 1u
        || adapter.underlayDefinition.handle != kUnderlayDefinitionHandle
        || adapter.underlayDefinition.parentHandle
            != DRW::DwgNamedObjectsDictionaryHandle;
    }

    bool underlayAndPrimitiveRecordsMismatch() const {
        return
        adapter.underlayDefinition.kind != DRW_UnderlayDefinition::PDF
        || adapter.underlayDefinition.filename
            != "whole-operation-underlay.pdf"
        || adapter.underlayDefinition.sheetName != "sheet-1"
        || adapter.underlayCount != 1u
        || adapter.underlay.handle == 0u
        || adapter.underlay.kind != DRW_Underlay::PDF
        || adapter.underlay.definitionHandle != kUnderlayDefinitionHandle
        || adapter.underlay.position.x != 141.0
        || adapter.underlay.position.y != 142.0
        || adapter.underlay.position.z != 143.0
        || adapter.underlay.scale.x != 2.0
        || adapter.underlay.scale.y != 3.0
        || adapter.underlay.rotation != 0.25
        || adapter.underlay.contrast != 80u
        || adapter.underlay.fade != 5u
        || adapter.underlay.flags != 0x12u
        || adapter.underlay.clipBoundary.size() != 4u
        || adapter.underlay.clipBoundary[2].x != 64.0
        || adapter.underlay.clipBoundary[2].y != 48.0
        || adapter.underlay.inverseClipBoundary.size() != 4u
        || adapter.underlay.inverseClipBoundary[2].x != 56.0
        || adapter.underlay.inverseClipBoundary[2].y != 40.0
        || adapter.mesh.handle == 0u
        || adapter.mesh.vertices.size() != 3u
        || adapter.mesh.vertices[0].x != 0.0
        || adapter.mesh.vertices[1].x != 2.0
        || adapter.mesh.vertices[2].y != 3.0
        || adapter.mesh.faces != std::vector<std::vector<std::int32_t>>{{0, 1, 2}}
        || adapter.mesh.edges
            != std::vector<std::pair<std::int32_t, std::int32_t>>{{0, 1}, {1, 2}, {2, 0}}
        || adapter.mesh.creases != std::vector<double>{0.5}
        || adapter.mesh.propertyOverrides.size() != 1u
        || adapter.mesh.propertyOverrides.front().subEntityMarker != 7
        || adapter.mesh.propertyOverrides.front().propertyTypes
            != std::vector<std::int32_t>{0, 2}
        || adapter.spline.handle == 0u
        || adapter.spline.degree != 1
        || adapter.spline.controllist.size() != 2u
        || !adapter.spline.controllist[0]
        || adapter.spline.controllist[0]->x != -1.0
        || adapter.spline.controllist[0]->z != 2.0
        || !adapter.spline.controllist[1]
        || adapter.spline.controllist[1]->y != 4.0
        || adapter.spline.knotslist != std::vector<double>{0.0, 0.0, 1.0, 1.0}
        || adapter.hatch.handle == 0u
        || adapter.hatch.name != "ANSI31"
        || adapter.hatch.solid != 0
        || adapter.hatch.hpattern != 0
        || adapter.hatch.looplist.size() != 1u
        || !adapter.hatch.looplist.front()
        || adapter.hatch.looplist.front()->objlist.size() != 1u
        || dynamic_cast<const DRW_LWPolyline*>(
            adapter.hatch.looplist.front()->objlist.front().get()) == nullptr
        || dynamic_cast<const DRW_LWPolyline*>(
            adapter.hatch.looplist.front()->objlist.front().get())->vertlist.size() != 4u
        || adapter.hatch.patternLines.size() != 1u
        || adapter.hatch.patternLines.front().dashList
            != std::vector<double>{0.5, -0.25, 1.0}
        || adapter.hatch.seedPoints.size() != 1u
        || adapter.hatch.seedPoints.front().x != 0.5
        || adapter.hatch.seedPoints.front().y != 0.5
        || adapter.leader.handle == 0u
        || adapter.leader.style != "STANDARD"
        || adapter.leader.vertnum != 3
        || adapter.leader.vertexlist.size() != 3u
        || !adapter.leader.vertexlist[0]
        || adapter.leader.vertexlist[0]->x != 1.0
        || !adapter.leader.vertexlist[1]
        || adapter.leader.vertexlist[1]->y != 5.0
        || !adapter.leader.vertexlist[2]
        || adapter.leader.vertexlist[2]->z != 9.0
        || adapter.leader.offsetblock.x != 0.25
        || adapter.leader.offsetblock.y != 0.5
        || adapter.leader.offsetblock.z != 0.75
        || adapter.mline.handle == 0u
        || adapter.mline.styleName != "WHOLE_OPERATION_MLINESTYLE"
        || adapter.mline.styleHandle == 0u
        || adapter.mline.numLines != 1
        || adapter.mline.numVerts != 2
        || adapter.mline.vertlist.size() != 2u
        || adapter.mline.vertlist[0].position.x != 2.0
        || adapter.mline.vertlist[0].vertexDir.x != 1.0
        || adapter.mline.vertlist[0].miterDir.y != 1.0
        || adapter.mline.vertlist[0].segParms
            != std::vector<std::vector<double>>{{0.25}}
        || adapter.mline.vertlist[0].areaFillParms
            != std::vector<std::vector<double>>{{0.0}}
        || adapter.mline.vertlist[1].position.x != 7.0
        || adapter.mline.vertlist[1].segParms
            != std::vector<std::vector<double>>{{-0.5, 0.75}}
        || adapter.mline.vertlist[1].areaFillParms
            != std::vector<std::vector<double>>{{0.125}}
        || adapter.mlineStyle.handle == 0u
        || adapter.mlineStyle.name != "WHOLE_OPERATION_MLINESTYLE"
        || adapter.mlineStyle.elements.size() != 1u
        || adapter.mlineStyle.elements.front().offset != 0.5
        || adapter.mlineStyle.elements.front().linetype != "BYLAYER"
        || adapter.polyline3Count != 1u
        || adapter.polyline3.handle == 0u
        || adapter.polyline3.flags != 0
        || adapter.polyline3.basePoint.z != 2.5
        || adapter.polyline3.vertlist.size() != 2u
        || !adapter.polyline3.vertlist[0]
        || adapter.polyline3.vertlist[0]->handle == 0u
        || adapter.polyline3.vertlist[0]->basePoint.x != 1.0
        || adapter.polyline3.vertlist[0]->basePoint.y != 2.0
        || adapter.polyline3.vertlist[0]->bulge != 0.25
        || !adapter.polyline3.vertlist[1]
        || adapter.polyline3.vertlist[1]->handle == 0u
        || adapter.polyline3.vertlist[1]->basePoint.x != 4.0
        || adapter.polyline3.vertlist[1]->basePoint.y != 6.0
        || adapter.insertCount != 1u
        || adapter.insert.handle == 0u
        || adapter.insert.name != kInsertBlockName
        || adapter.insert.basePoint.x != 10.0
        || adapter.insert.basePoint.y != 20.0
        || adapter.insert.attlist.size() != 2u
        || !adapter.insert.attlist.front()
        || adapter.insert.attlist.front()->handle == 0u
        || adapter.insert.attlist.front()->tag != "WHOLE_OPERATION_TAG"
        || adapter.insert.attlist.front()->text != "whole operation attribute"
        || adapter.insert.attlist.front()->basePoint.x != 11.0
        || adapter.insert.attlist.front()->height != 2.5
        || !adapter.insert.attlist.back()
        || adapter.insert.attlist.back()->handle == 0u
        || adapter.insert.attlist.back()->tag != "WHOLE_OPERATION_TAG2"
        || adapter.insert.attlist.back()->text
            != "second whole operation attribute"
        || adapter.insert.attlist.back()->basePoint.x != 12.0
        || adapter.insert.attlist.back()->height != 1.25
        || adapter.faceCount != 1u
        || adapter.face.handle == 0u
        || adapter.face.basePoint.z != 1.0
        || adapter.face.secPoint.x != 3.0
        || adapter.face.secPoint.z != 2.0
        || adapter.face.thirdPoint.y != 4.0
        || adapter.face.thirdPoint.z != 3.0
        || adapter.face.fourPoint.y != 4.0;
    }

    bool dimensionAndAnnotationRecordsMismatch() const {
        return
        adapter.face.fourPoint.z != 4.0
        || adapter.face.invisibleflag
            != (DRW_3Dface::FirstEdge | DRW_3Dface::ThirdEdge)
        || adapter.dimensionCount != 1u
        || adapter.dimension.handle == 0u
        || adapter.dimension.getDefPoint().x != -3.0
        || adapter.dimension.getDefPoint().y != 4.0
        || adapter.dimension.getDefPoint().z != 5.0
        || adapter.dimension.getTextPoint().x != 1.5
        || adapter.dimension.getTextPoint().y != 2.5
        || adapter.dimension.getText() != "whole-operation dimension"
        || adapter.dimension.getStyle() != "STANDARD"
        || adapter.dynamicConstraintDimensionCount != 1u
        || adapter.dynamicConstraintDimension.handle == 0u
        || adapter.dynamicConstraintDimension.layer != "*ADSK_CONSTRAINTS"
        || adapter.dynamicConstraintDimension.getDefPoint().x != 15.0
        || adapter.dynamicConstraintDimension.getDefPoint().y != 16.0
        || adapter.dynamicConstraintDimension.getDefPoint().z != 17.0
        || adapter.dynamicConstraintDimension.getTextPoint().x != 15.5
        || adapter.dynamicConstraintDimension.getTextPoint().y != 16.5
        || adapter.dynamicConstraintDimension.getText()
            != "whole-operation dynamic constraint"
        || adapter.dynamicConstraintDimension.getStyle() != "STANDARD"
        || !DxfDimensionDstyleTestAccess::matchesOverrides(
            adapter.dynamicConstraintDimension)
        || adapter.legacyDynamicConstraintDimension.handle == 0u
        || adapter.legacyDynamicConstraintDimension.layer
            != "*ADSK_CONSTRAINTS"
        || adapter.legacyDynamicConstraintDimension.getDefPoint().x != 18.0
        || adapter.legacyDynamicConstraintDimension.getDefPoint().y != 19.0
        || adapter.legacyDynamicConstraintDimension.getDefPoint().z != 20.0
        || adapter.legacyDynamicConstraintDimension.getTextPoint().x != 18.5
        || adapter.legacyDynamicConstraintDimension.getTextPoint().y != 19.5
        || adapter.legacyDynamicConstraintDimension.getText()
            != "whole-operation legacy dynamic constraint"
        || adapter.legacyDynamicConstraintDimension.getStyle() != "STANDARD"
        || !commonDimensionMatches(adapter.linearDimension, 10.0)
        || adapter.linearDimension.getDef1Point().z != 12.0
        || adapter.linearDimension.getDef2Point().x != 13.0
        || !commonDimensionMatches(adapter.radialDimension, 20.0)
        || adapter.radialDimension.getDiameterPoint().x != 22.0
        || adapter.radialDimension.getLeaderLength() != 3.0
        || !commonDimensionMatches(adapter.diametricDimension, 30.0)
        || adapter.diametricDimension.getDiameter1Point().x != 32.0
        || adapter.diametricDimension.getLeaderLength() != 4.0
        || !commonDimensionMatches(adapter.angularDimension, 40.0, false)
        || adapter.angularDimension.getDefPoint().x != 41.0
        || adapter.angularDimension.getDefPoint().y != 41.0
        || adapter.angularDimension.getDefPoint().z != 0.0
        || adapter.angularDimension.getFirstLine1().x != 40.0
        || adapter.angularDimension.getSecondLine2().y != 41.0
        || adapter.angularDimension.getDimPoint().x != 40.5
        || !commonDimensionMatches(adapter.angular3pDimension, 50.0, false)
        || adapter.angular3pDimension.getDefPoint().x != 50.5
        || adapter.angular3pDimension.getDefPoint().y != 50.5
        || adapter.angular3pDimension.getDefPoint().z != 0.0
        || adapter.angular3pDimension.getFirstLine().x != 50.0
        || adapter.angular3pDimension.getVertexPoint().y != 51.0
        || adapter.angular3pDimension.getDimPoint().x != 50.5
        || !commonDimensionMatches(adapter.ordinateDimension, 60.0)
        || adapter.ordinateDimension.getFirstLine().x != 61.0
        || adapter.ordinateDimension.getSecondLine().z != 66.0
        || adapter.arcDimension.handle == 0u
        || adapter.arcDimension.getArcDefPoint().x != 70.0
        || adapter.arcDimension.getArcDefPoint().y != 71.0
        || adapter.arcDimension.getArcDefPoint().z != 72.0
        || adapter.arcDimension.getTextPoint().x != 70.5
        || adapter.arcDimension.getTextPoint().y != 71.5
        || adapter.arcDimension.getText() != "whole-operation arc dimension"
        || adapter.arcDimension.getStyle() != "STANDARD"
        || adapter.arcDimension.getExtLine1().x != 71.0
        || adapter.arcDimension.getExtLine2().y != 72.0
        || adapter.arcDimension.getArcCenter().x != 70.0
        || adapter.arcDimension.getLeaderPt1().x != 72.0
        || adapter.arcDimension.leaderPt2.x != 73.0
        || adapter.arcDimension.arcStartAngle != 0.25
        || adapter.arcDimension.arcEndAngle != 1.75
        || !adapter.arcDimension.isPartial
        || !adapter.arcDimension.hasLeader
        || adapter.largeRadialDimension.handle == 0u
        || adapter.largeRadialDimension.getCenterPoint().x != 80.0
        || adapter.largeRadialDimension.getCenterPoint().y != 81.0
        || adapter.largeRadialDimension.getCenterPoint().z != 82.0
        || adapter.largeRadialDimension.getTextPoint().x != 80.5
        || adapter.largeRadialDimension.getChordPoint().x != 83.0
        || adapter.largeRadialDimension.overrideCenterPoint.y != 81.0
        || adapter.largeRadialDimension.jogPoint.x != 84.0
        || adapter.largeRadialDimension.jogAngle != 0.375
        || adapter.tolerance.handle == 0u
        || adapter.tolerance.dimStyleName != "STANDARD"
        || adapter.tolerance.insertionPoint.x != 90.0
        || adapter.tolerance.insertionPoint.y != 91.0
        || adapter.tolerance.insertionPoint.z != 92.0
        || adapter.tolerance.text != "whole-operation tolerance"
        || adapter.tolerance.extPoint.x != 0.0
        || adapter.tolerance.extPoint.y != 0.0
        || adapter.tolerance.extPoint.z != 1.0
        || adapter.tolerance.xAxisDirectionVector.x != 1.0
        || adapter.tolerance.xAxisDirectionVector.y != 0.0
        || adapter.tolerance.xAxisDirectionVector.z != 0.0
        || adapter.rtext.handle == 0u
        || adapter.rtext.basePoint.x != 95.0
        || adapter.rtext.basePoint.y != 96.0
        || adapter.rtext.text != "whole-operation RTEXT"
        || adapter.rtext.height != 2.5
        || adapter.rtext.angle != 30.0
        || adapter.rtext.style != "STANDARD"
        || adapter.rtext.m_rTextFlags != 1
        || adapter.rtext.extPoint.x != 0.0
        || adapter.rtext.extPoint.y != 0.0
        || adapter.rtext.extPoint.z != 1.0
        || adapter.arcAlignedText.handle == 0u
        || adapter.arcAlignedText.text != "whole-operation arc-aligned text"
        || adapter.arcAlignedText.style != "STANDARD"
        || adapter.arcAlignedText.m_fontName != "SIMPLEX.SHX"
        || adapter.arcAlignedText.m_bigFontName != "BIGFONT.SHX"
        || adapter.arcAlignedText.m_center.x != 100.0
        || adapter.arcAlignedText.m_center.y != 101.0
        || adapter.arcAlignedText.m_radius != 12.0
        || adapter.arcAlignedText.m_startAngle != 0.25
        || adapter.arcAlignedText.m_endAngle != 1.25
        || adapter.arcAlignedText.m_xScale != "1.2"
        || adapter.arcAlignedText.m_textSize != "2.25"
        || adapter.arcAlignedText.m_charSpacing != "0.75"
        || adapter.arcAlignedText.m_offsetFromArc != "0.5"
        || adapter.arcAlignedText.m_rightOffset != "0.25"
        || adapter.arcAlignedText.m_leftOffset != "0.125"
        || adapter.arcAlignedText.m_rawColor != 0x010203
        || adapter.arcAlignedText.m_characterSet != 1
        || adapter.arcAlignedText.m_pitchAndFamily != 2
        || adapter.arcAlignedText.m_isShx != 1
        || adapter.arcAlignedText.m_isBold != 1
        || adapter.arcAlignedText.m_isItalic != 1
        || adapter.arcAlignedText.m_isUnderlined != 1
        || adapter.arcAlignedText.m_alignment != 2
        || adapter.arcAlignedText.m_isReverse != 1
        || adapter.arcAlignedText.m_wizardFlag != 1
        || adapter.arcAlignedText.m_textPosition != 1
        || adapter.arcAlignedText.m_textDirection != 1
        || adapter.light.handle == 0u;
    }

    bool viewAndGeospatialRecordsMismatch() const {
        return
        adapter.light.m_classVersion != 1u
        || adapter.light.m_name != "WHOLE_OPERATION_LIGHT"
        || adapter.light.m_type != 2u
        || !adapter.light.m_status
        || adapter.light.m_color != 3u
        || !adapter.light.m_plotGlyph
        || adapter.light.m_intensity != 2.5
        || adapter.light.m_position.x != 110.0
        || adapter.light.m_position.y != 111.0
        || adapter.light.m_position.z != 112.0
        || adapter.light.m_target.x != 113.0
        || adapter.light.m_target.y != 114.0
        || adapter.light.m_target.z != 115.0
        || adapter.light.m_attenuationType != 1u
        || !adapter.light.m_useAttenuationLimits
        || adapter.light.m_attenuationStartLimit != 0.5
        || adapter.light.m_attenuationEndLimit != 12.5
        || adapter.light.m_hotspotAngle != 0.25
        || adapter.light.m_falloffAngle != 0.75
        || !adapter.light.m_castShadows
        || adapter.light.m_shadowType != 1u
        || adapter.light.m_shadowMapSize != 512u
        || adapter.light.m_shadowMapSoftness != 2u
        || adapter.camera.handle == 0u
        || adapter.view.handle == 0u
        || adapter.view.name != "WHOLE_OPERATION_CAMERA_VIEW"
        || adapter.view.size.x != 640.0
        || adapter.view.size.y != 480.0
        || adapter.view.targetPoint.x != 10.0
        || adapter.view.targetPoint.y != 20.0
        || adapter.view.targetPoint.z != 30.0
        || adapter.camera.m_viewHandle != adapter.view.handle
        || adapter.storage.views.size() != 2u
        || directView == nullptr
        || directView->handle == DRW::NoHandle
        || directView->size.x != 320.0 || directView->size.y != 200.0
        || directView->center.x != 12.0 || directView->center.y != 18.0
        || directView->targetPoint.x != -4.0
        || directView->targetPoint.y != 8.0
        || directView->targetPoint.z != 12.0
        || directView->lensLen != 42.0
        || directView->twistAngle != 15.0
        || directView->viewMode != 1 || directView->renderMode != 2u
        || !directView->cameraPlottable
        || adapter.storage.ucsList.size() != 1u
        || adapter.directUcs.handle == DRW::NoHandle
        || adapter.directUcs.name != "WHOLE_OPERATION_DIRECT_UCS"
        || adapter.directUcs.origin.x != 4.0
        || adapter.directUcs.origin.y != 5.0
        || adapter.directUcs.origin.z != 6.0
        || adapter.directUcs.xAxisDirection.x != 1.0
        || adapter.directUcs.yAxisDirection.y != 1.0
        || adapter.directUcs.orthoOrigin.x != 1.0
        || adapter.directUcs.orthoOrigin.y != 2.0
        || adapter.directUcs.orthoOrigin.z != 3.0
        || adapter.directUcs.elevation != 2.5
        || adapter.directUcs.orthographicOptions.size() != 2u
        || adapter.directUcs.orthographicOptions[0].type != 2
        || adapter.directUcs.orthographicOptions[0].point.x != 1.0
        || adapter.directUcs.orthographicOptions[0].point.y != 2.0
        || adapter.directUcs.orthographicOptions[0].point.z != 3.0
        || adapter.directUcs.orthographicOptions[1].type != 5
        || adapter.directUcs.orthographicOptions[1].point.x != 4.0
        || adapter.directUcs.orthographicOptions[1].point.y != 5.0
        || adapter.directUcs.orthographicOptions[1].point.z != 6.0
        || adapter.geoPositionMarker.handle == 0u
        || adapter.geoPositionMarker.m_classVersion != 1u
        || adapter.geoPositionMarker.m_position.x != 120.0
        || adapter.geoPositionMarker.m_position.y != 121.0
        || adapter.geoPositionMarker.m_position.z != 122.0
        || adapter.geoPositionMarker.m_radius != 6.5
        || adapter.geoPositionMarker.m_notes != "whole-operation geo marker"
        || adapter.geoPositionMarker.m_landingGap != 0.75
        || !adapter.geoPositionMarker.m_mtextVisible
        || adapter.geoPositionMarker.m_textAlignment != 2u
        || adapter.geoPositionMarker.m_enableFrameText
        || adapter.geoPositionMarkerEmbedded.handle == 0u
        || adapter.geoPositionMarkerEmbedded.m_classVersion != 1u
        || adapter.geoPositionMarkerEmbedded.m_position.x != 123.0
        || adapter.geoPositionMarkerEmbedded.m_position.y != 124.0
        || adapter.geoPositionMarkerEmbedded.m_position.z != 125.0
        || adapter.geoPositionMarkerEmbedded.m_radius != 8.5
        || adapter.geoPositionMarkerEmbedded.m_notes != "whole-operation embedded geo marker"
        || adapter.geoPositionMarkerEmbedded.m_landingGap != 1.25
        || !adapter.geoPositionMarkerEmbedded.m_mtextVisible
        || adapter.geoPositionMarkerEmbedded.m_textAlignment != 1u
        || !adapter.geoPositionMarkerEmbedded.m_enableFrameText
        || !adapter.geoPositionMarkerEmbedded.mtext
        || adapter.geoPositionMarkerEmbedded.mtext->text
            != "whole-operation embedded frame"
        || adapter.geoPositionMarkerEmbedded.mtext->basePoint.x != 123.0
        || adapter.geoPositionMarkerEmbedded.mtext->basePoint.y != 124.0
        || adapter.geoPositionMarkerEmbedded.mtext->basePoint.z != 125.0
        || adapter.geoPositionMarkerEmbedded.mtext->height != 1.75
        || adapter.geoPositionMarkerEmbedded.mtext->widthscale != 5.0
        || adapter.geoPositionMarkerEmbedded.mtext->style != "STANDARD"
        || adapter.sectionObjectCount != 1u
        || adapter.sectionObject.handle == 0u
        || adapter.sectionObject.m_state != 3u
        || adapter.sectionObject.m_flags != 5u
        || adapter.sectionObject.m_name != "WHOLE_OPERATION_SECTION"
        || adapter.sectionObject.m_vertDir.x != 0.0
        || adapter.sectionObject.m_vertDir.y != 0.0
        || adapter.sectionObject.m_vertDir.z != 1.0
        || adapter.sectionObject.m_topHeight != 12.0
        || adapter.sectionObject.m_bottomHeight != -4.0
        || adapter.sectionObject.m_indicatorAlpha != 128u
        || adapter.sectionObject.m_indicatorColor != 6u
        || adapter.sectionObject.m_verts.size() != 2u
        || adapter.sectionObject.m_verts[0].x != 1.0
        || adapter.sectionObject.m_verts[0].y != 2.0
        || adapter.sectionObject.m_verts[0].z != 3.0
        || adapter.sectionObject.m_verts[1].x != 4.0
        || adapter.sectionObject.m_verts[1].y != 5.0
        || adapter.sectionObject.m_verts[1].z != 6.0
        || adapter.sectionObject.m_blVerts.size() != 1u
        || adapter.sectionObject.m_blVerts[0].x != -1.0
        || adapter.sectionObject.m_blVerts[0].y != -2.0
        || adapter.sectionObject.m_blVerts[0].z != -3.0
        || adapter.mpolygonCount != 1u
        || adapter.mpolygon.handle == 0u
        || adapter.mpolygon.dxfVersion != 1
        || adapter.mpolygon.name != "SOLID"
        || adapter.mpolygon.solid != 1
        || adapter.mpolygon.basePoint.z != 2.0
        || adapter.mpolygon.fillColorAci != 5
        || adapter.mpolygon.annotatedBoundary != 1
        || adapter.mpolygon.xDirX != 1.0
        || adapter.mpolygon.looplist.size() != 1u
        || !adapter.mpolygon.looplist[0]
        || adapter.mpolygon.looplist[0]->objlist.size() != 1u
        || !adapter.mpolygon.looplist[0]->objlist[0]
        || dynamic_cast<const DRW_LWPolyline*>(
            adapter.mpolygon.looplist[0]->objlist[0].get()) == nullptr
        || dynamic_cast<const DRW_LWPolyline*>(
            adapter.mpolygon.looplist[0]->objlist[0].get())->vertlist.size() != 4u
        || dynamic_cast<const DRW_LWPolyline*>(
            adapter.mpolygon.looplist[0]->objlist[0].get())->vertlist[2]->x != 4.0
        || dynamic_cast<const DRW_LWPolyline*>(
            adapter.mpolygon.looplist[0]->objlist[0].get())->vertlist[2]->y != 3.0;
    }

    bool viewportAndTextRecordsMismatch() const {
        return
        adapter.viewportCount != 1u
        || adapter.viewport.handle == 0u
        || adapter.viewport.pswidth != 210.0
        || adapter.viewport.psheight != 148.0
        || adapter.viewport.vpstatus != 1
        || adapter.viewport.vpID != 2
        || adapter.viewport.centerPX != 105.0
        || adapter.viewport.centerPY != 74.0
        || adapter.viewport.viewDir.x != 0.0
        || adapter.viewport.viewDir.y != 0.0
        || adapter.viewport.viewDir.z != 1.0
        || adapter.viewport.viewTarget.x != 10.0
        || adapter.viewport.viewTarget.y != 20.0
        || adapter.viewport.viewTarget.z != 30.0
        || adapter.viewport.viewHeight != 100.0
        || adapter.viewport.snapSpPX != 5.0
        || adapter.viewport.snapSpPY != 6.0
        || adapter.viewport.gridSpX != 10.0
        || adapter.viewport.gridSpY != 12.0
        || adapter.viewport.styleSheet != "WHOLE_OPERATION_STYLE"
        || adapter.arcCount != 1u
        || adapter.arc.handle == 0u
        || adapter.arc.basePoint.x != -3.0
        || adapter.arc.basePoint.y != 2.0
        || adapter.arc.basePoint.z != 5.0
        || adapter.arc.radious != 6.5
        || std::abs(adapter.arc.staangle - 0.25) > 1.0e-12
        || std::abs(adapter.arc.endangle - 2.75) > 1.0e-12
        || adapter.arc.thickness != 1.25
        || adapter.ellipseCount != 1u
        || adapter.ellipse.handle == 0u
        || adapter.ellipse.basePoint.x != 7.0
        || adapter.ellipse.basePoint.y != -4.0
        || adapter.ellipse.basePoint.z != 2.0
        || adapter.ellipse.secPoint.x != 4.0
        || adapter.ellipse.secPoint.y != 1.0
        || adapter.ellipse.secPoint.z != 0.0
        || adapter.ellipse.ratio != 0.5
        || std::abs(adapter.ellipse.staparam - 0.2) > 1.0e-12
        || std::abs(adapter.ellipse.endparam - 2.4) > 1.0e-12
        || adapter.pointCount != 2u
        || adapter.point.handle == 0u
        || adapter.point.basePoint.x != -2.0
        || adapter.point.basePoint.y != 3.0
        || adapter.point.basePoint.z != 4.0
        || std::abs(adapter.point.xAxisAngle - 0.75) > 1.0e-12
        || adapter.line3dCount != 1u
        || adapter.line3d.handle == 0u
        || adapter.line3d.basePoint.x != 1.0
        || adapter.line3d.basePoint.y != 2.0
        || adapter.line3d.basePoint.z != 3.0
        || adapter.line3d.secPoint.x != 4.0
        || adapter.line3d.secPoint.y != 5.0
        || adapter.line3d.secPoint.z != 6.0
        || adapter.solidCount != 1u
        || adapter.solid.handle == 0u
        || adapter.solid.basePoint.z != 1.5
        || adapter.solid.secPoint.x != 3.0
        || adapter.solid.thirdPoint.y != 2.0
        || adapter.solid.fourPoint.y != 2.0
        || adapter.traceCount != 1u
        || adapter.trace.handle == 0u
        || adapter.trace.basePoint.z != 2.0
        || adapter.trace.secPoint.x != 3.0
        || adapter.trace.thirdPoint.x != 3.0
        || adapter.trace.thirdPoint.y != 2.0
        || adapter.trace.fourPoint.y != 2.0
        || adapter.textCount != 1u
        || adapter.text.handle == 0u
        || adapter.text.basePoint.x != 12.0
        || adapter.text.basePoint.y != -3.0
        || adapter.text.basePoint.z != 1.0
        || adapter.text.text != "whole-operation TEXT"
        || adapter.text.height != 2.0
        || std::abs(adapter.text.angle - 15.0) > 1.0e-12
        || adapter.text.widthscale != 1.2
        || adapter.text.style != "STANDARD"
        || adapter.mtextCount != 1u
        || adapter.mtext.handle == 0u
        || adapter.mtext.basePoint.x != 4.0
        || adapter.mtext.basePoint.y != 5.0
        || adapter.mtext.basePoint.z != 6.0
        || adapter.mtext.text != "whole-operation MTEXT"
        || adapter.mtext.height != 1.5
        || adapter.mtext.widthscale != 12.0
        || adapter.mtext.style != "STANDARD"
        || adapter.mtext.m_definedHeight != 2.25
        || !adapter.mtext.m_definedHeightPresent
        || adapter.mtext.m_backgroundFlags != 1
        || adapter.mtext.m_backgroundScale != 1.35
        || adapter.mtext.m_backgroundColor != 3
        || adapter.mtext.m_backgroundColorTrue != 0x123456
        || adapter.mtext.m_backgroundTrueColor != 0x123456
        || adapter.mtext.m_backgroundColorName
            != "WHOLE_OPERATION_BACKGROUND_COLOR"
        || adapter.mtext.m_backgroundTransparency != 0x02000000
        || adapter.rayCount != 1u
        || adapter.ray.handle == 0u
        || adapter.ray.basePoint.x != -5.0
        || adapter.ray.basePoint.y != 7.0
        || adapter.ray.basePoint.z != 2.0
        || std::abs(adapter.ray.secPoint.x - 1.0 / std::sqrt(14.0)) > 1.0e-12
        || std::abs(adapter.ray.secPoint.y - 2.0 / std::sqrt(14.0)) > 1.0e-12
        || std::abs(adapter.ray.secPoint.z - 3.0 / std::sqrt(14.0)) > 1.0e-12
        || adapter.xlineCount != 1u
        || adapter.xline.handle == 0u
        || adapter.xline.basePoint.x != 8.0
        || adapter.xline.basePoint.y != -6.0
        || adapter.xline.basePoint.z != 4.0
        || std::abs(adapter.xline.secPoint.x - -2.0 / std::sqrt(5.25)) > 1.0e-12
        || std::abs(adapter.xline.secPoint.y - 1.0 / std::sqrt(5.25)) > 1.0e-12
        || std::abs(adapter.xline.secPoint.z - 0.5 / std::sqrt(5.25)) > 1.0e-12
        || adapter.helixCount != 1u
        || adapter.helix.handle == 0u
        || adapter.helix.m_majorVersion != 1
        || adapter.helix.m_maintVersion != 2
        || adapter.helix.degree != 2
        || adapter.helix.flags != 8
        || adapter.helix.knotslist != std::vector<double>{0.0, 0.0, 0.0, 1.0, 1.0, 1.0}
        || adapter.helix.controllist.size() != 3u
        || !adapter.helix.controllist.front()
        || adapter.helix.controllist.front()->x != 1.0
        || !adapter.helix.controllist.back()
        || adapter.helix.controllist.back()->z != 4.0
        || adapter.helix.axisBasePt.x != 2.0
        || adapter.helix.axisBasePt.y != 3.0
        || adapter.helix.axisBasePt.z != 4.0
        || adapter.helix.startPt.x != 3.0
        || adapter.helix.startPt.y != 3.0
        || adapter.helix.startPt.z != 4.0
        || adapter.helix.axisVector.z != 1.0
        || adapter.helix.radius != 1.0
        || adapter.helix.turns != 2.5
        || adapter.helix.turnHeight != 3.0
        || !adapter.helix.handedness
        || adapter.helix.constraintType != 1
        || adapter.materialCount != 1u
        || adapter.material.handle == 0u
        || adapter.material.m_name != "WHOLE_OPERATION_MATERIAL"
        || adapter.material.m_description != "material allocation retry";
    }

    bool materialAndSurfaceRecordsMismatch() const {
        return
        adapter.pointCloudColorMapCount != 1u
        || adapter.pointCloudColorMap.handle == 0u
        || adapter.pointCloudColorMap.parentHandle
            != DRW::DwgNamedObjectsDictionaryHandle
        || adapter.pointCloudColorMap.m_classVersion != 4
        || adapter.pointCloudColorMap.m_defaultIntensityColorScheme
            != "intensity ramp"
        || adapter.pointCloudColorMap.m_defaultElevationColorScheme
            != "elevation ramp"
        || adapter.pointCloudColorMap.m_defaultClassificationColorScheme
            != "classification ramp"
        || adapter.pointCloudColorMap.m_colorRampCount != 2u
        || adapter.pointCloudColorMap.m_colorRamps.size() != 2u
        || adapter.pointCloudColorMap.m_colorRamps[0].m_classVersion != 2
        || adapter.pointCloudColorMap.m_colorRamps[0].m_rampCount != 3u
        || adapter.pointCloudColorMap.m_colorRamps[0].m_colorSchemes
            != std::vector<UTF8STRING>{"ground", "canopy", "roof"}
        || adapter.pointCloudColorMap.m_colorRamps[1].m_classVersion != 3
        || adapter.pointCloudColorMap.m_colorRamps[1].m_rampCount != 2u
        || adapter.pointCloudColorMap.m_colorRamps[1].m_colorSchemes
            != std::vector<UTF8STRING>{"low", "high"}
        || adapter.pointCloudColorMap.m_classificationColorRampCount != 1u
        || adapter.pointCloudColorMap.m_classificationColorRamps.size() != 1u
        || adapter.pointCloudColorMap.m_classificationColorRamps[0].m_classVersion != 4
        || adapter.pointCloudColorMap.m_classificationColorRamps[0].m_rampCount != 2u
        || adapter.pointCloudColorMap.m_classificationColorRamps[0].m_colorSchemes
            != std::vector<UTF8STRING>{"road", "rail"}
        || adapter.pointCloudDefs.size() != 4u
        || pointCloudDefinitionFor(kPointCloudDefinitionHandle) == nullptr
        || !pointCloudDefinitionMatches(
            *pointCloudDefinitionFor(kPointCloudDefinitionHandle),
            kPointCloudDefinitionHandle, DRW_PointCloudDef::Definition, 1,
            "pointcloud/" + std::string(96u, 'a') + ".rcs", true, 123456u,
            DRW_Coord(-1.0, -2.0, -3.0), DRW_Coord(4.0, 5.0, 6.0))
        || pointCloudDefinitionFor(kPointCloudDefinitionExHandle) == nullptr
        || !pointCloudDefinitionMatches(
            *pointCloudDefinitionFor(kPointCloudDefinitionExHandle),
            kPointCloudDefinitionExHandle, DRW_PointCloudDef::DefinitionEx, 2,
            "pointcloud-ex/" + std::string(80u, 'b') + ".rcs", true, 654321u,
            DRW_Coord(-7.0, -8.0, -9.0), DRW_Coord(10.0, 11.0, 12.0))
        || pointCloudDefinitionFor(kPointCloudReactorHandle) == nullptr
        || !pointCloudDefinitionMatches(
            *pointCloudDefinitionFor(kPointCloudReactorHandle),
            kPointCloudReactorHandle, DRW_PointCloudDef::Reactor, 3,
            "", false, 0u, DRW_Coord(), DRW_Coord())
        || pointCloudDefinitionFor(kPointCloudReactorExHandle) == nullptr
        || !pointCloudDefinitionMatches(
            *pointCloudDefinitionFor(kPointCloudReactorExHandle),
            kPointCloudReactorExHandle, DRW_PointCloudDef::ReactorEx, 4,
            "", false, 0u, DRW_Coord(), DRW_Coord())
        || adapter.navisworksModelDefCount != 1u
        || adapter.navisworksModelDef.handle == 0u
        || adapter.navisworksModelDef.parentHandle
            != DRW::DwgNamedObjectsDictionaryHandle
        || adapter.navisworksModelDef.m_flags != 3
        || adapter.navisworksModelDef.m_path
            != "models/" + std::string(160u, 'n') + ".nwd"
        || !adapter.navisworksModelDef.m_status
        || adapter.navisworksModelDef.m_minExtent.x != -1.5
        || adapter.navisworksModelDef.m_minExtent.y != -2.5
        || adapter.navisworksModelDef.m_minExtent.z != -3.5
        || adapter.navisworksModelDef.m_maxExtent.x != 4.5
        || adapter.navisworksModelDef.m_maxExtent.y != 5.5
        || adapter.navisworksModelDef.m_maxExtent.z != 6.5
        || !adapter.navisworksModelDef.m_hostDrawingVisibility
        || adapter.loftedSurfaceCount != 1u
        || adapter.loftedSurface.handle == 0u
        || adapter.loftedSurface.modelerFormatVersion != 1
        || adapter.loftedSurface.uIsolines != 10
        || adapter.loftedSurface.vIsolines != 11
        || adapter.loftedSurface.planeNormalLoftingType != 1
        || adapter.loftedSurface.startDraftAngle != 0.2
        || adapter.loftedSurface.endDraftAngle != 0.3
        || adapter.loftedSurface.startDraftMagnitude != 0.4
        || adapter.loftedSurface.endDraftMagnitude != 0.5
        || !adapter.loftedSurface.arcLengthParameterization
        || !adapter.loftedSurface.closedSurfaces
        || !adapter.loftedSurface.solid
        || !adapter.loftedSurface.ruledSurface
        || !adapter.loftedSurface.virtualGuide
        || adapter.loftedSurface.loftEntityTransform[3] != 0.25
        || adapter.loftedSurface.loftEntityTransform[7] != 0.5
        || adapter.loftedSurface.loftEntityTransform[11] != 0.75
        || adapter.loftedSurface.dxfReferenceData.size() != 2u
        || adapter.loftedSurface.dxfReferenceData[0].code() != 90
        || adapter.loftedSurface.dxfReferenceData[0].i_val() != 2
        || adapter.loftedSurface.dxfReferenceData[1].code() != 310
        || !adapter.loftedSurface.dxfReferenceData[1].binary()
        || *adapter.loftedSurface.dxfReferenceData[1].binary()
            != std::vector<std::uint8_t>{0x12u, 0x34u}
        || adapter.sweptSurfaceCount != 1u
        || adapter.sweptSurface.handle == 0u
        || adapter.sweptSurface.modelerFormatVersion != 1
        || adapter.sweptSurface.uIsolines != 12
        || adapter.sweptSurface.vIsolines != 13
        || adapter.sweptSurface.sweepEntityId != 101u
        || adapter.sweptSurface.sweepData
            != std::vector<std::uint8_t>{0x21u, 0x22u}
        || adapter.sweptSurface.pathEntityId != 202u
        || adapter.sweptSurface.pathData
            != std::vector<std::uint8_t>{0x31u, 0x32u, 0x33u}
        || adapter.sweptSurface.referenceVector.x != 1.0
        || adapter.sweptSurface.referenceVector.y != 2.0
        || adapter.sweptSurface.referenceVector.z != 3.0
        || adapter.sweptSurface.sweepAlignmentFlags != 2
        || adapter.sweptSurface.pathFlags != 3
        || adapter.sweptSurface.draftAngle != 0.125
        || adapter.sweptSurface.draftStartDistance != 0.25
        || adapter.sweptSurface.draftEndDistance != 0.5
        || adapter.sweptSurface.twistAngle != 0.75
        || adapter.sweptSurface.scaleFactor != 1.25
        || adapter.sweptSurface.alignAngle != 0.875
        || adapter.sweptSurface.sweepEntityTransform[3] != 0.5
        || adapter.sweptSurface.pathEntityTransform[7] != 0.75
        || adapter.sweptSurface.sweepEntityTransformed[11] != 1.0
        || adapter.sweptSurface.pathEntityTransformed[15] != 1.25
        || !adapter.sweptSurface.solid
        || !adapter.sweptSurface.alignStart
        || !adapter.sweptSurface.bank
        || !adapter.sweptSurface.basePointSet
        || !adapter.sweptSurface.sweepEntityTransformComputed
        || !adapter.sweptSurface.pathEntityTransformComputed
        || adapter.planeSurfaceCount != 1u
        || adapter.planeSurface.handle == 0u
        || adapter.planeSurface.modelerFormatVersion != 1
        || adapter.planeSurface.uIsolines != 2
        || adapter.planeSurface.vIsolines != 3
        || adapter.extrudedSurfaceCount != 1u
        || adapter.extrudedSurface.handle == 0u
        || adapter.extrudedSurface.classId != 2u
        || adapter.extrudedSurface.dxfBinaryData
            != std::vector<std::uint8_t>{0x21u, 0x43u}
        || adapter.extrudedSurface.sweepVector.z != 1.0
        || adapter.extrudedSurface.referenceVector.x != 1.0
        || adapter.extrudedSurface.sweepAlignmentFlags != 3
        || adapter.extrudedSurface.pathFlags != 7
        || adapter.extrudedSurface.draftAngle != 0.1
        || adapter.extrudedSurface.draftStartDistance != 0.25
        || adapter.extrudedSurface.draftEndDistance != 0.5
        || adapter.extrudedSurface.twistAngle != 0.75;
    }

    bool surfaceAndSystemObjectRecordsMismatch() const {
        return
        adapter.extrudedSurface.scaleFactor != 1.25
        || adapter.extrudedSurface.alignAngle != 0.5
        || !adapter.extrudedSurface.solid
        || !adapter.extrudedSurface.alignStart
        || !adapter.extrudedSurface.bank
        || !adapter.extrudedSurface.basePointSet
        || !adapter.extrudedSurface.sweepEntityTransformComputed
        || !adapter.extrudedSurface.pathEntityTransformComputed
        || adapter.extrudedSurface.extrudedTransform[3] != 0.25
        || adapter.extrudedSurface.sweepEntityTransform[3] != 1.25
        || adapter.extrudedSurface.pathEntityTransform[7] != 1.5
        || adapter.revolvedSurfaceCount != 1u
        || adapter.revolvedSurface.handle == 0u
        || adapter.revolvedSurface.id != 2u
        || adapter.revolvedSurface.dxfBinaryData
            != std::vector<std::uint8_t>{0x65u, 0x87u}
        || adapter.revolvedSurface.axisPoint.x != 1.0
        || adapter.revolvedSurface.axisVector.y != 1.0
        || adapter.revolvedSurface.revolveAngle != 1.5
        || adapter.revolvedSurface.startAngle != 0.25
        || adapter.revolvedSurface.draftAngle != 0.5
        || adapter.revolvedSurface.draftStartDistance != 0.75
        || adapter.revolvedSurface.draftEndDistance != 1.0
        || adapter.revolvedSurface.twistAngle != 1.25
        || !adapter.revolvedSurface.solid
        || !adapter.revolvedSurface.closeToAxis
        || adapter.revolvedSurface.transform[3] != 0.25
        || adapter.revolvedSurface.transform[7] != 0.5
        || adapter.revolvedSurface.transform[11] != 0.75
        || adapter.nurbsSurfaceCount != 1u
        || adapter.nurbsSurface.handle == 0u
        || adapter.nurbsSurface.short170 != 16u
        || !adapter.nurbsSurface.cvHullDisplay
        || adapter.nurbsSurface.uvec1.x != 1.0
        || adapter.nurbsSurface.vvec1.y != 1.0
        || adapter.nurbsSurface.uvec2.x != 2.0
        || adapter.nurbsSurface.vvec2.y != 2.0
        || adapter.scaleCount != 1u
        || adapter.scale.handle == 0u
        || adapter.scale.parentHandle != DRW::DwgNamedObjectsDictionaryHandle
        || adapter.scale.name != "WHOLE_OPERATION_SCALE"
        || adapter.scale.flag != 0
        || adapter.scale.paperUnits != 2.0
        || adapter.scale.drawingUnits != 5.0
        || adapter.scale.isUnitScale
        || adapter.backgroundCount != 1u
        || adapter.background.handle == 0u
        || adapter.background.parentHandle != DRW::DwgNamedObjectsDictionaryHandle
        || adapter.background.m_kind != DRW_Background::Solid
        || adapter.background.m_classVersion != 1
        || adapter.background.m_solidColor != 0x010203
        || adapter.plotSettingsCount != 1u
        || adapter.plotSettings.handle == 0u
        || adapter.plotSettings.parentHandle != DRW::DwgNamedObjectsDictionaryHandle
        || adapter.plotSettings.pageSetupName != "WHOLE_OPERATION_PAGE_SETUP"
        || adapter.plotSettings.printerConfig != "WHOLE_OPERATION_PRINTER"
        || adapter.plotSettings.paperSize != "ISO_A4_(210.00_x_297.00_MM)"
        || adapter.plotSettings.paperWidth != 210.0
        || adapter.plotSettings.paperHeight != 297.0
        || adapter.plotSettings.marginLeft != 4.0
        || adapter.plotSettings.marginBottom != 5.0
        || adapter.plotSettings.marginRight != 6.0
        || adapter.plotSettings.marginTop != 7.0
        || adapter.plotSettings.plotOriginX != 1.0
        || adapter.plotSettings.plotOriginY != 2.0
        || adapter.plotSettings.paperUnits != 1
        || adapter.plotSettings.plotRotation != 2
        || adapter.plotSettings.plotType != 1
        || adapter.plotSettings.windowMinX != 10.0
        || adapter.plotSettings.windowMinY != 11.0
        || adapter.plotSettings.windowMaxX != 20.0
        || adapter.plotSettings.windowMaxY != 21.0
        || adapter.plotSettings.realWorldUnits != 1.0
        || adapter.plotSettings.drawingUnits != 2.0
        || adapter.plotSettings.currentStyleSheet != "WHOLE_OPERATION_STYLE"
        || adapter.plotSettings.scaleType != 3
        || adapter.plotSettings.scaleFactor != 0.5
        || adapter.plotSettings.paperImageOriginX != 0.25
        || adapter.plotSettings.paperImageOriginY != 0.75
        || adapter.plotSettings.shadePlotMode != 1
        || adapter.plotSettings.shadePlotResLevel != 2
        || adapter.plotSettings.shadePlotCustomDPI != 150
        || adapter.wipeoutVariablesCount != 1u
        || adapter.wipeoutVariables.handle == 0u
        || adapter.wipeoutVariables.parentHandle != DRW::DwgNamedObjectsDictionaryHandle
        || adapter.wipeoutVariables.m_classVersion != 0
        || adapter.wipeoutVariables.m_displayFrame != 1u
        || adapter.sunCount != 1u
        || adapter.sun.handle == 0u
        || adapter.sun.parentHandle != DRW::DwgNamedObjectsDictionaryHandle
        || adapter.sun.m_classVersion != 0
        || !adapter.sun.m_isOn
        || adapter.sun.m_color != 7u
        || adapter.sun.m_intensity != 0.625
        || !adapter.sun.m_hasShadow
        || adapter.sun.m_julianDay != 2460000
        || adapter.sun.m_milliseconds != 43210000
        || !adapter.sun.m_isDaylightSavings
        || adapter.sun.m_shadowType != 2u
        || adapter.sun.m_shadowMapSize != 1024u
        || adapter.sun.m_shadowSoftness != 3u
        || adapter.geoDataCount != 1u
        || adapter.geoData.handle == 0u
        || adapter.geoData.parentHandle != 0x2Fu
        || adapter.geoData.m_version != 2
        || adapter.geoData.m_hostBlockHandle != 0x17u
        || adapter.geoData.m_designPoint.x != 100.0
        || adapter.geoData.m_designPoint.y != 200.0
        || adapter.geoData.m_referencePoint.x != 10.0
        || adapter.geoData.m_referencePoint.y != 20.0
        || adapter.geoData.m_coordinateSystemDefinition
            != "LOCAL_GRID_PROFILE"
        || adapter.geoData.m_geoRssTag != "LOCAL_GEODATA_TAG"
        || adapter.storage.layouts.size() != 1u
        || adapter.storage.layouts.front().handle == 0u
        || adapter.storage.layouts.front().parentHandle
            != kCustomDictionaryHandle
        || adapter.storage.layouts.front().name != "WHOLE_OPERATION_LAYOUT"
        || adapter.storage.layouts.front().tabOrder != 4
        || adapter.storage.layouts.front().layoutFlags != 1
        || adapter.storage.layouts.front().paperWidth != 210.0
        || adapter.storage.layouts.front().paperHeight != 297.0
        || adapter.storage.layouts.front().limMinX != -2.0
        || adapter.storage.layouts.front().limMinY != -3.0
        || adapter.storage.layouts.front().limMaxX != 20.0
        || adapter.storage.layouts.front().limMaxY != 30.0
        || adapter.storage.layouts.front().paperSize
            != "ISO_A4_(210.00_x_297.00_MM)"
        || adapter.storage.layouts.front().currentStyleSheet
            != "WHOLE_OPERATION_STYLE"
        || rawEntity == nullptr
        || rawEntity->handle != kDirectRawEntityHandle
        || rawEntity->parentHandle
            != DRW::DxfModelSpaceBlockRecordHandle
        || rawEntity->m_version != DRW::AC1027
        || rawEntity->groups.size() != 6u
        || rawEntity->groups[0].code() != 5
        || !rawEntity->groups[0].stringEquals("D980")
        || rawEntity->groups[1].code() != 330
        || !rawEntity->groups[1].stringEquals("1F");
    }

    bool rawObjectAndDataLinkRecordsMismatch() const {
        return
        rawEntity->groups[5].code() != 90
        || rawEntity->groups[5].i_val() != 77
        || insertBlock == nullptr
        || insertBlock->ent.size() != 2u
        || insertBlock->ent.front()->handle == 0u
        || insertBlock->ent.back()->handle == 0u
        || dynamic_cast<const DRW_Attdef*>(insertBlock->ent.back()) == nullptr
        || dynamic_cast<const DRW_Attdef*>(
            insertBlock->ent.back())->tag != "BLOCK_TAG"
        || dynamic_cast<const DRW_Attdef*>(
            insertBlock->ent.back())->prompt != "Enter block value"
        || adapter.attdefCount != 1u
        || adapter.attdef.handle == 0u
        || adapter.attdef.tag != "BLOCK_TAG"
        || adapter.attdef.prompt != "Enter block value"
        || adapter.attdef.text != "Default value"
        || adapter.attdef.basePoint.x != 2.0
        || adapter.attdef.basePoint.y != 4.0
        || adapter.attdef.height != 1.75
        || adapter.directAttdefCount != 1u
        || adapter.directAttdef.handle == 0u
        || adapter.directAttdef.tag != "WHOLE_OPERATION_DIRECT_ATTDEF"
        || adapter.directAttdef.prompt
            != "Long direct attribute prompt for allocation rollback"
        || adapter.directAttdef.text
            != "Long direct attribute default value for retry"
        || adapter.directAttdef.basePoint.x != 3.0
        || adapter.directAttdef.basePoint.y != 5.0
        || adapter.directAttdef.height != 2.25
        || adapter.directAttdef.style != "STANDARD"
        || adapter.directAttdef.attribFlags != 1
        || adapter.directAttdef.m_fieldLength != 48
        || adapter.tableStyleCount != 1u
        || !tableStyleReadbackMatches(adapter.tableStyle)
        || adapter.cellStyleMapCount != 1u
        || !cellStyleMapReadbackMatches(adapter.cellStyleMap,
                                        adapter.storage)
        || rawPlaceholder == nullptr
        || rawPlaceholder->parentHandle != kCustomDictionaryHandle
        || rawPlaceholder->groups.size() != 2u
        || rawPlaceholder->groups[0].code() != 5
        || rawPlaceholder->groups[0].c_str() == nullptr
        || std::string(rawPlaceholder->groups[0].c_str()) != "D97C"
        || rawPlaceholder->groups[1].code() != 330
        || rawPlaceholder->groups[1].c_str() == nullptr
        || std::string(rawPlaceholder->groups[1].c_str()) != "D914"
        || imageDefinition == nullptr
        || imageDefinition->name != "whole-operation-image.png"
        || imageDefinition->u != 640.0 || imageDefinition->v != 480.0
        || imageDefinition->loaded != 1 || imageDefinition->resolution != 5
        || rawXrecord == nullptr
        || rawXrecord->groups.size() != 4u
        || !rawXrecord->groups[3].stringEquals("whole operation payload")
        || adapter.dataLinks.size() != 3u
        || mainDataLink == nullptr
        || targetAlpha == nullptr
        || targetBeta == nullptr
        || mainDataLink->parentHandle != 0xD914u
        || mainDataLink->m_customDataCount != 2
        || mainDataLink->m_customData.size() != 2u
        || mainDataLink->m_customData[0].m_targetHandle
            != targetAlpha->handle
        || mainDataLink->m_customData[0].m_text != "sheet alpha"
        || mainDataLink->m_customData[1].m_targetHandle
            != targetBeta->handle
        || mainDataLink->m_customData[1].m_text != "sheet beta"
        || targetAlpha->parentHandle != 0xD914u
        || targetBeta->parentHandle != 0xD914u;
    }

private:
    bool commonDimensionMatches(const DRW_Dimension& value,
                                double coordinate,
                                bool checkDefinition = true) const {
        const DRW_Coord definition = value.getDefPoint();
        const DRW_Coord text = value.getTextPoint();
        return value.handle != 0u
            && (!checkDefinition
                || (definition.x == coordinate
                    && definition.y == coordinate + 1.0
                    && definition.z == coordinate + 2.0))
            && text.x == coordinate + 0.5
            && text.y == coordinate + 1.5
            && value.getText() == "whole-operation subtype dimension"
            && value.getStyle() == "STANDARD";
    }

    const DRW_PointCloudDef* pointCloudDefinitionFor(std::uint32_t handle) const {
        const auto found = std::find_if(
            adapter.pointCloudDefs.begin(), adapter.pointCloudDefs.end(),
            [handle](const DRW_PointCloudDef& item) {
                return item.handle == handle;
            });
        return found == adapter.pointCloudDefs.end() ? nullptr : &*found;
    }

public:
    const DRW_View* directView = nullptr;
    const DRW_AppId* directAppId = nullptr;
    const DRW_Vport* directVport = nullptr;
    const DRW_Layer* directLayer = nullptr;
    const DRW_Dimstyle* directDimstyle = nullptr;
    const DRW_Textstyle* customTextStyle = nullptr;
    Readback& adapter;
};

bool matchesReadback(const std::filesystem::path& path) {
    dxfRW reader(path.string().c_str());
    Readback adapter;
    const bool read = reader.read(&adapter, false);
    const ReadbackChecks checks(adapter);
    if (!checks.rawEntityUnique)
        return false;
    const DRW_RawDxfObject* rawXrecord = checks.rawXrecord;
    const DRW_ImageDef* imageDefinition = checks.imageDefinition;
    if (!read
        || checks.countsTablesAndSimpleEntitiesMismatch()
        || checks.pointCloudAndLeaderMetadataMismatch()
        || checks.multiLeaderAndObjectRecordsMismatch()
        || checks.underlayAndPrimitiveRecordsMismatch()
        || checks.dimensionAndAnnotationRecordsMismatch()
        || checks.viewAndGeospatialRecordsMismatch()
        || checks.viewportAndTextRecordsMismatch()
        || checks.materialAndSurfaceRecordsMismatch()
        || checks.surfaceAndSystemObjectRecordsMismatch()
        || checks.rawObjectAndDataLinkRecordsMismatch()) {
        std::cerr << "readback read=" << read << " version=" << reader.getVersion()
                  << " lines=" << adapter.lineCount << " circles="
                  << adapter.circleCount << " images=" << adapter.imageCount
                  << " objects=" << adapter.objectCount
                  << " polylines=" << adapter.polylineCount
                  << " polylineHandle=" << adapter.polyline.handle
                  << " polylineFlags=" << adapter.polyline.flags
                  << " polylineVertices=" << adapter.polyline.vertlist.size()
                  << " insertCount=" << adapter.insertCount
                  << " insertName=" << adapter.insert.name
                  << " insertHandle=" << adapter.insert.handle
                  << " attribs=" << adapter.insert.attlist.size()
                  << " arcs=" << adapter.arcCount << " arcHandle="
                  << adapter.arc.handle << " arcRadius=" << adapter.arc.radious
                  << " arcStart=" << adapter.arc.staangle << " arcEnd="
                  << adapter.arc.endangle << " arcThickness="
                  << adapter.arc.thickness << " ellipses="
                  << adapter.ellipseCount << " ellipseHandle="
                  << adapter.ellipse.handle << " ellipseRatio="
                  << adapter.ellipse.ratio << " ellipseStart="
                  << adapter.ellipse.staparam << " ellipseEnd="
                  << adapter.ellipse.endparam << " points="
                  << adapter.pointCount << " pointHandle=" << adapter.point.handle
                  << " point=" << adapter.point.basePoint.x << ','
                  << adapter.point.basePoint.y << ',' << adapter.point.basePoint.z
                  << " angle=" << adapter.point.xAxisAngle
                  << " rays=" << adapter.rayCount << " rayHandle="
                  << adapter.ray.handle << " rayBase="
                  << adapter.ray.basePoint.x << ',' << adapter.ray.basePoint.y
                  << ',' << adapter.ray.basePoint.z << " rayDir="
                  << adapter.ray.secPoint.x << ',' << adapter.ray.secPoint.y
                  << ',' << adapter.ray.secPoint.z << " xlines="
                  << adapter.xlineCount << " xlineHandle="
                  << adapter.xline.handle << " xlineBase="
                  << adapter.xline.basePoint.x << ',' << adapter.xline.basePoint.y
                  << ',' << adapter.xline.basePoint.z << " xlineDir="
                  << adapter.xline.secPoint.x << ',' << adapter.xline.secPoint.y
                  << ',' << adapter.xline.secPoint.z
                  << " blocks=" << adapter.storage.blocks.size()
                  << " lineHandle=" << adapter.line.handle
                  << " firstX=" << adapter.line.basePoint.x << " secondZ="
                  << adapter.line.secPoint.z << " rawGroups="
                  << adapter.objects.size() << " dimensions="
                  << adapter.dimensionCount << '/' << adapter.linearDimensionCount
                  << '/' << adapter.radialDimensionCount << '/'
                  << adapter.diametricDimensionCount << '/'
                  << adapter.angularDimensionCount << '/'
                  << adapter.angular3pDimensionCount << '/'
                  << adapter.ordinateDimensionCount << "/arc="
                  << adapter.arcDimensionCount << "/largeRadial="
                  << adapter.largeRadialDimensionCount;
        const auto printDimension = [](const char* name,
                                       const DRW_Dimension& value) {
            const DRW_Coord definition = value.getDefPoint();
            const DRW_Coord text = value.getTextPoint();
            std::cerr << ' ' << name << "[handle=" << value.handle
                      << ",type=" << value.eType << ",def="
                      << definition.x << ',' << definition.y << ','
                      << definition.z << ",textPoint=" << text.x << ','
                      << text.y << ',' << text.z << ",label="
                      << value.getText() << ",style=" << value.getStyle()
                      << ']';
        };
        printDimension("aligned", adapter.dimension);
        printDimension("linear", adapter.linearDimension);
        printDimension("radial", adapter.radialDimension);
        printDimension("diametric", adapter.diametricDimension);
        printDimension("angular", adapter.angularDimension);
        printDimension("angular3p", adapter.angular3pDimension);
        printDimension("ordinate", adapter.ordinateDimension);
        std::cerr << " large radial fields: handle="
                  << adapter.largeRadialDimension.handle << ", center="
                  << adapter.largeRadialDimension.getCenterPoint().x << ','
                  << adapter.largeRadialDimension.getCenterPoint().y << ','
                  << adapter.largeRadialDimension.getCenterPoint().z
                  << ", chord="
                  << adapter.largeRadialDimension.getChordPoint().x << ','
                  << adapter.largeRadialDimension.getChordPoint().y << ','
                  << adapter.largeRadialDimension.getChordPoint().z
                  << ", override="
                  << adapter.largeRadialDimension.overrideCenterPoint.x << ','
                  << adapter.largeRadialDimension.overrideCenterPoint.y << ','
                  << adapter.largeRadialDimension.overrideCenterPoint.z
                  << ", jog=" << adapter.largeRadialDimension.jogPoint.x << ','
                  << adapter.largeRadialDimension.jogPoint.y << ','
                  << adapter.largeRadialDimension.jogPoint.z << ','
                  << adapter.largeRadialDimension.jogAngle << '\n';
        std::cerr << " geoposition markers: count="
                  << adapter.geoPositionMarkerCount << " plain="
                  << adapter.geoPositionMarker.handle << ','
                  << adapter.geoPositionMarker.m_notes << ','
                  << adapter.geoPositionMarker.m_enableFrameText
                  << " embedded=" << adapter.geoPositionMarkerEmbedded.handle
                  << ',' << adapter.geoPositionMarkerEmbedded.m_notes << ','
                  << adapter.geoPositionMarkerEmbedded.m_enableFrameText;
        if (adapter.geoPositionMarkerEmbedded.mtext != nullptr) {
            std::cerr << " mtext="
                      << adapter.geoPositionMarkerEmbedded.mtext->text << ','
                      << adapter.geoPositionMarkerEmbedded.mtext->basePoint.x
                      << ','
                      << adapter.geoPositionMarkerEmbedded.mtext->basePoint.y
                      << ','
                      << adapter.geoPositionMarkerEmbedded.mtext->basePoint.z
                      << ','
                      << adapter.geoPositionMarkerEmbedded.mtext->height << ','
                      << adapter.geoPositionMarkerEmbedded.mtext->widthscale
                      << ','
                      << adapter.geoPositionMarkerEmbedded.mtext->style;
        }
        std::cerr << '\n';
        if (rawXrecord != nullptr
            && rawXrecord->groups.size() > 3u)
            std::cerr << " rawPayloadMatches="
                      << rawXrecord->groups[3].stringEquals(
                             "whole operation payload");
        std::cerr << " wipeouts=" << adapter.wipeoutCount
                  << " wipeoutHandle=" << adapter.wipeout.handle
                  << " wipeoutBoundary=" << adapter.wipeout.clipPath.size()
                  << ':' << adapter.wipeout.m_clipBoundaryType
                  << " wipeoutClip=" << adapter.wipeout.clip
                  << " wipeoutMode=" << adapter.wipeout.clipMode
                  << " wipeoutBrightness=" << adapter.wipeout.brightness
                  << " typed-xrecord=" << adapter.typedXRecordCount << '/'
                  << adapter.typedXRecord.handle << '/'
                  << adapter.typedXRecord.parentHandle << '/'
                  << adapter.typedXRecord.m_values.size();
        for (const DRW_Variant& value : adapter.typedXRecord.m_values)
            std::cerr << '[' << value.code() << ':' << value.type() << ':'
                      << value.stringEquals("whole-operation typed XRECORD")
                      << ':' << (value.type() == DRW_Variant::INTEGER
                                      ? value.i_val() : -999) << ']';
        std::cerr << " underlay-definitions=" << adapter.underlayDefinitionCount
                  << " underlay-entities=" << adapter.underlayCount
                  << " underlay-def-handle=" << adapter.underlayDefinition.handle
                  << " underlay-def-parent=" << adapter.underlayDefinition.parentHandle
                  << " underlay-def-name=" << adapter.underlayDefinition.filename
                  << '/' << adapter.underlayDefinition.sheetName
                  << " underlay-handle=" << adapter.underlay.handle
                  << " underlay-kind=" << adapter.underlay.kind
                  << " underlay-ref=" << adapter.underlay.definitionHandle
                  << " flags=" << static_cast<unsigned>(adapter.underlay.flags)
                  << " pos=" << adapter.underlay.position.x << ','
                  << adapter.underlay.position.y << ','
                  << adapter.underlay.position.z
                  << " scale=" << adapter.underlay.scale.x << ','
                  << adapter.underlay.scale.y << ','
                  << adapter.underlay.scale.z
                  << " rotation=" << adapter.underlay.rotation
                  << " contrast/fade=" << static_cast<unsigned>(adapter.underlay.contrast)
                  << '/' << static_cast<unsigned>(adapter.underlay.fade)
                  << " clip=" << adapter.underlay.clipBoundary.size()
                  << ':' << (adapter.underlay.clipBoundary.size() > 2u
                          ? adapter.underlay.clipBoundary[2].x : -1.0)
                  << ',' << (adapter.underlay.clipBoundary.size() > 2u
                          ? adapter.underlay.clipBoundary[2].y : -1.0)
                  << " inverse-clip="
                  << adapter.underlay.inverseClipBoundary.size()
                  << ':' << (adapter.underlay.inverseClipBoundary.size() > 2u
                          ? adapter.underlay.inverseClipBoundary[2].x : -1.0)
                  << ',' << (adapter.underlay.inverseClipBoundary.size() > 2u
                          ? adapter.underlay.inverseClipBoundary[2].y : -1.0);
        std::cerr << '\n';
        return false;
    }
    const DRW_Dictionary& root = adapter.storage.namedObjectDictionary;
    const auto groupRootEntry = std::find_if(
        root.m_entries.begin(), root.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_GROUP" && entry.m_handle == 0xDu;
        });
    const auto imageRootEntry = std::find_if(
        root.m_entries.begin(), root.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_IMAGE_DICT";
        });
    const auto customRootEntry = std::find_if(
        root.m_entries.begin(), root.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == kCustomDictionaryName
                && entry.m_handle == kCustomDictionaryHandle;
        });
    const auto dictionaryVarRootEntry = std::find_if(
        root.m_entries.begin(), root.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "WHOLE_OPERATION_DICTIONARYVAR"
                && entry.m_handle == kDictionaryVarHandle;
        });
    const auto dbColorRootEntry = std::find_if(
        root.m_entries.begin(), root.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "WHOLE_OPERATION_DBCOLOR"
                && entry.m_handle == kDbColorHandle;
        });
    const auto plotStyleRootEntry = std::find_if(
        root.m_entries.begin(), root.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_PLOTSTYLENAME" && entry.m_handle != 0u;
        });
    const bool rootMatches = adapter.storage.hasNamedObjectDictionary
        && root.handle == 0xCu && root.m_entries.size() == 6u
        && plotStyleRootEntry != root.m_entries.end()
        && groupRootEntry != root.m_entries.end()
        && imageRootEntry != root.m_entries.end()
        && customRootEntry != root.m_entries.end()
        && dictionaryVarRootEntry != root.m_entries.end()
        && dbColorRootEntry != root.m_entries.end();
    const auto child = std::find_if(
        adapter.dictionaries.begin(), adapter.dictionaries.end(),
        [](const DRW_Dictionary& value) {
            return value.handle == 0xDu && value.parentHandle == 0xCu
                && value.m_entries.size() == 1u
                && value.m_entries.front().m_name == kGroupName;
        });
    const auto imageDictionary = imageRootEntry == root.m_entries.end()
        ? adapter.dictionaries.end()
        : std::find_if(
              adapter.dictionaries.begin(), adapter.dictionaries.end(),
              [&root, &imageRootEntry, &imageDefinition](
                  const DRW_Dictionary& value) {
                  return value.handle == imageRootEntry->m_handle
                      && value.parentHandle == root.handle
                      && value.m_entries.size() == 1u
                      && imageDefinition != nullptr
                      && value.m_entries.front().m_handle
                          == imageDefinition->handle;
              });
    const auto customDictionary = customRootEntry == root.m_entries.end()
        ? adapter.dictionaries.end()
        : std::find_if(
              adapter.dictionaries.begin(), adapter.dictionaries.end(),
              [&root, &customRootEntry](const DRW_Dictionary& value) {
                  return value.handle == customRootEntry->m_handle
                      && value.parentHandle == root.handle
                      && value.m_entries.size() == 8u
                      && value.m_entries.front().m_name == kNestedXrecordName
                      && value.m_entries.front().m_handle == 0xD901u
                      && value.m_entries[1].m_name == "MAIN_DATALINK"
                      && value.m_entries[1].m_handle == kMainDataLinkHandle
                      && value.m_entries[2].m_name == "TARGET_ALPHA"
                      && value.m_entries[2].m_handle == kTargetAlphaHandle
                      && value.m_entries[3].m_name == "TARGET_BETA"
                      && value.m_entries[3].m_handle == kTargetBetaHandle
                      && value.m_entries[4].m_name
                          == "WHOLE_OPERATION_TYPED_XRECORD"
                      && value.m_entries[4].m_handle
                          == kTypedXRecordHandle
                      && value.m_entries[5].m_name
                          == "WHOLE_OPERATION_MLEADERSTYLE"
                      && value.m_entries[5].m_handle
                          == kDirectMLeaderStyleHandle
                      && value.m_entries[6].m_name
                          == "WHOLE_OPERATION_BLOCK_MLEADERSTYLE"
                      && value.m_entries[6].m_handle
                          == kBlockMLeaderStyleHandle
                      && value.m_entries[7].m_name
                          == "WHOLE_OPERATION_LAYOUT"
                      && value.m_entries[7].m_handle
                          == kDirectLayoutHandle;
              });
    const auto group = std::find_if(
        adapter.groups.begin(), adapter.groups.end(),
        [](const DRW_Group& value) {
            return value.handle != 0u && value.handle != DRW::NoHandle
                && value.m_entityHandles.size() == 2u;
        });
    const bool graphMatches = rootMatches
        && child != adapter.dictionaries.end()
        && imageDictionary != adapter.dictionaries.end()
        && customDictionary != adapter.dictionaries.end()
        && rawXrecord != nullptr
        && rawXrecord->parentHandle == customDictionary->handle
        && group != adapter.groups.end()
        && child->m_entries.front().m_handle == group->handle
        && group->m_entityHandles[0] == adapter.line.handle
        && group->m_entityHandles[1] == adapter.circle.handle;
    if (!graphMatches) {
        std::cerr << "graph dictionaries=" << adapter.dictionaries.size()
                  << " groups=" << adapter.groups.size()
                  << " root=" << rootMatches
                  << " child=" << (child != adapter.dictionaries.end())
                  << " group=" << (group != adapter.groups.end());
        std::cerr << " rootHandle=" << root.handle;
        if (child != adapter.dictionaries.end())
            std::cerr << " childHandle=" << child->handle << " groupRef="
                      << child->m_entries.front().m_handle;
        if (group != adapter.groups.end())
            std::cerr << " groupHandle=" << group->handle << " members="
                      << group->m_entityHandles.size();
        std::cerr << " imageRoot="
                  << (imageRootEntry != root.m_entries.end())
                  << " imageDict="
                  << (imageDictionary != adapter.dictionaries.end())
                  << " customRoot="
                  << (customRootEntry != root.m_entries.end())
                  << " customDict="
                  << (customDictionary != adapter.dictionaries.end())
                  << " xrecords=" << adapter.objects.size();
        if (customRootEntry != root.m_entries.end())
            std::cerr << " customRootHandle=" << customRootEntry->m_handle;
        if (customDictionary != adapter.dictionaries.end())
            std::cerr << " customParent=" << customDictionary->parentHandle
                      << " customEntryHandle="
                      << customDictionary->m_entries.front().m_handle;
        if (rawXrecord != nullptr)
            std::cerr << " xrecordParent=" << rawXrecord->parentHandle;
        std::cerr << " lineHandle=" << adapter.line.handle << '\n';
    }
    return graphMatches;
}

bool run(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "whole-operation DXF allocation transaction: "
                  << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");

    const auto output = directory / "whole-operation.dxf";
    const auto publicationTarget = directory / "publication-race-target.dxf";
    if (!clearStagedOutput(output) || !clearStagedOutput(publicationTarget))
        return fail("could not clear stale output staging files in test scratch");
    const std::string sentinel = "previous complete drawing\n";
    for (const bool binary : {false, true}) {
        // Flush any one-time writer/codec setup allocations before counting
        // allocations belonging to a normal operation.
        {
            dxfRW codec(output.string().c_str());
            Export adapter(codec);
            if (!installGeneratedGroupGraph(codec, adapter.line.handle,
                                            adapter.circle.handle)
                || !installGeneratedImageDefinition(codec)
                || !codec.write(&adapter, DRW::AC1027, binary)) {
                std::cerr << "warm-up binary=" << binary
                          << " entities=" << adapter.entitiesWritten
                          << " objects=" << adapter.objectsWritten
                          << " error=" << codec.getError() << '\n';
                return fail("warm-up write failed");
            }
        }
        std::error_code warmupError;
        std::filesystem::remove(output, warmupError);

        long allocationCount = 0;
        std::string expectedBytes;
        {
            {
                std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior.good())
                    return fail("could not seed calibration destination");
            }
            dxfRW codec(output.string().c_str());
            Export adapter(codec);
            if (!installGeneratedGroupGraph(codec, adapter.line.handle,
                                            adapter.circle.handle))
                return fail("could not install generated graph before calibration");
            if (!installGeneratedImageDefinition(codec))
                return fail("could not install generated IMAGEDEF before calibration");
            armAllocationFailure(1000000000L);
            const bool wrote = codec.write(&adapter, DRW::AC1027, binary);
            allocationCount = static_cast<long>(allocationAttempts);
            disarmAllocationFailure();
            const bool readback = matchesReadback(output);
            const bool bytesRead = readBytes(output, expectedBytes);
            if (!wrote || !adapter.entitiesWritten || !adapter.objectsWritten
                || !readback || !bytesRead
                || !callerRecordsUnchanged(adapter)) {
                std::cerr << "calibration wrote=" << wrote
                          << " entities=" << adapter.entitiesWritten
                          << " objects=" << adapter.objectsWritten
                          << " readback=" << readback
                          << " bytes=" << bytesRead
                          << " callerState="
                          << callerRecordsUnchanged(adapter)
                          << " error=" << codec.getError() << '\n';
                const auto printDimension = [](const char* name,
                                               const DRW_Dimension& value) {
                    const DRW_Coord definition = value.getDefPoint();
                    const DRW_Coord text = value.getTextPoint();
                    std::cerr << name << " input: handle=" << value.handle
                              << ", type=" << value.eType << ", def="
                              << definition.x << ',' << definition.y << ','
                              << definition.z << ", textPoint=" << text.x
                              << ',' << text.y << ',' << text.z << ", label="
                              << value.getText() << ", style="
                              << value.getStyle() << '\n';
                };
                printDimension("aligned", adapter.dimension);
                printDimension("linear", adapter.linearDimension);
                printDimension("radial", adapter.radialDimension);
                printDimension("diametric", adapter.diametricDimension);
                printDimension("angular", adapter.angularDimension);
                printDimension("angular3p", adapter.angular3pDimension);
                printDimension("ordinate", adapter.ordinateDimension);
                return fail("calibration write or readback failed");
            }
        }
        if (allocationCount <= 0)
            return fail("calibration observed no operation allocations");

        for (long offset = 0; offset < allocationCount; ++offset) {
            {
                std::ofstream prior(output,
                                   std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior)
                    return fail("could not initialize destination sentinel");
            }

            dxfRW codec(output.string().c_str());
            Export adapter(codec);
            if (!installGeneratedGroupGraph(codec, adapter.line.handle,
                                            adapter.circle.handle))
                return fail("could not install generated graph before injection");
            if (!installGeneratedImageDefinition(codec))
                return fail("could not install generated IMAGEDEF before injection");
            armAllocationFailure(offset);
            const bool wrote = codec.write(&adapter, DRW::AC1027, binary);
            const std::size_t reached = allocationAttempts;
            const bool injected = allocationFailed;
            disarmAllocationFailure();
            const auto& context = *codec.getWritingContext();
            const bool identitiesRolledBack =
                context.sourceHandleToMintedMap.empty()
                && context.sourceHandleToWrittenObjectMap.empty()
                && context.writtenSourceEntityHandles.empty()
                && context.ambiguousSourceHandles.empty();
            const bool stagingClean = !hasStagedOutput(output);
            if (!injected || wrote || reached != static_cast<std::size_t>(offset + 1)) {
                std::cerr << "offset=" << offset << " attempts=" << reached
                          << " fired=" << injected << " wrote=" << wrote
                          << '\n';
                return fail("allocation refusal was not atomic or missed its calibrated offset");
            }
            if (!stagingClean) {
                std::cerr << "offset=" << offset << " binary=" << binary
                          << " left an output staging file\n";
                return fail("failed whole-file write leaked its staged output");
            }

            std::string afterFailure;
            if (!identitiesRolledBack || !readBytes(output, afterFailure)
                || afterFailure != sentinel
                || !callerRecordsUnchanged(adapter)) {
                std::cerr << "rollback offset=" << offset
                          << " identities=" << identitiesRolledBack
                          << " destination=" << (afterFailure == sentinel)
                          << " caller=" << callerRecordsUnchanged(adapter)
                          << " insert/attrib/block/point handles="
                          << adapter.insert.handle << '/'
                          << adapter.insert.attlist.front()->handle << '/'
                          << adapter.storage.blocks.front()->handle << '/'
                          << adapter.storage.blocks.front()->ent.front()->handle
                          << '\n';
                return fail("failure published identities or changed destination/caller records");
            }

            const bool retried = codec.write(&adapter, DRW::AC1027, binary);
            std::string retryBytes;
            const bool retryReadBytes = readBytes(output, retryBytes);
            const bool retryReadback = matchesReadback(output);
            if (!retried || !adapter.entitiesWritten || !adapter.objectsWritten
                || !retryReadBytes || retryBytes != expectedBytes
                || !retryReadback || hasStagedOutput(output)) {
                std::cerr << "retry offset=" << offset << " retried=" << retried
                          << " entities=" << adapter.entitiesWritten
                          << " objects=" << adapter.objectsWritten
                          << " bytesRead=" << retryReadBytes
                          << " bytesMatch=" << (retryBytes == expectedBytes)
                          << " readback=" << retryReadback
                          << " error=" << codec.getError() << '\n';
                const std::size_t mismatch = std::mismatch(
                    expectedBytes.begin(), expectedBytes.end(), retryBytes.begin(),
                    retryBytes.end()).first - expectedBytes.begin();
                std::cerr << "first byte mismatch=" << mismatch
                          << " expected size=" << expectedBytes.size()
                          << " actual size=" << retryBytes.size()
                          << " blockHandle=" << adapter.storage.blocks.front()->handle
                          << " pointHandle="
                          << adapter.storage.blocks.front()->ent.front()->handle
                          << " insertHandle=" << adapter.insert.handle
                          << " attribHandle=" << adapter.insert.attlist.front()->handle
                          << '\n';
                const std::size_t left = mismatch > 80u ? mismatch - 80u : 0u;
                std::cerr << "expected slice=["
                          << expectedBytes.substr(left, 240u) << "]\nactual slice=["
                          << retryBytes.substr(left, 240u) << "]\n";
                return fail("same-codec retry did not reproduce clean output");
            }
        }
        std::cout << "whole DXF write " << (binary ? "Binary" : "ASCII")
                  << ": allocation offsets=" << allocationCount
                  << ", destination/caller rollback, retry/readback=PASS\n";
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
    }
    const auto marker = publicationTarget / "existing-destination";
    std::error_code cleanupError;
    std::filesystem::remove_all(publicationTarget, cleanupError);
    if (cleanupError)
        return fail("could not prepare publication-race destination");
    const std::string markerBytes = "destination created during write\n";
    dxfRW publicationCodec(publicationTarget.string().c_str());
    Export publicationAdapter(publicationCodec);
    if (!installGeneratedGroupGraph(publicationCodec,
                                    publicationAdapter.line.handle,
                                    publicationAdapter.circle.handle)
        || !installGeneratedImageDefinition(publicationCodec))
        return fail("could not install graph before publication-race control");
    publicationAdapter.finalizeHook = [&]() {
        std::error_code error;
        if (!std::filesystem::create_directory(publicationTarget, error)
            || error)
            return false;
        std::ofstream destination(marker, std::ios::binary);
        destination.write(markerBytes.data(),
                          static_cast<std::streamsize>(markerBytes.size()));
        destination.close();
        return destination.good();
    };
    const bool publicationAccepted = publicationCodec.write(
        &publicationAdapter, DRW::AC1027, false);
    std::string markerAfterRace;
    const bool markerPreserved = std::filesystem::is_directory(publicationTarget)
        && readBytes(marker, markerAfterRace) && markerAfterRace == markerBytes;
    if (publicationAccepted || !publicationAdapter.entitiesWritten
        || !publicationAdapter.objectsWritten || !markerPreserved
        || hasStagedOutput(publicationTarget)
        || publicationCodec.getError() != DRW::BAD_OPEN
        || !callerRecordsUnchanged(publicationAdapter))
        return fail("publication race overwrote or damaged the concurrent destination");

    std::filesystem::remove_all(publicationTarget, cleanupError);
    if (cleanupError)
        return fail("could not clear raced destination before same-codec retry");
    publicationAdapter.finalizeHook = {};
    const bool publicationRetry = publicationCodec.write(
        &publicationAdapter, DRW::AC1027, false);
    const bool publicationRetryReadback = matchesReadback(publicationTarget);
    if (!publicationRetry || !publicationAdapter.entitiesWritten
        || !publicationAdapter.objectsWritten || !publicationRetryReadback
        || hasStagedOutput(publicationTarget)
        || !callerRecordsUnchanged(publicationAdapter))
        return fail("whole-file publication failure did not allow corrected same-codec retry");
    std::filesystem::remove(publicationTarget, cleanupError);
    if (cleanupError)
        return fail("could not remove publication-race retry output");
    return true;
}

class HatchOnlyExport final : public dx_iface {
public:
    explicit HatchOnlyExport(dxfRW& output, bool useMPolygon = false,
                             bool useGradient = false)
        : output(output), useMPolygon(useMPolygon), useGradient(useGradient) {
        cData = &storage;
        currentBlock = storage.mBlock;
        dxfW = &output;
        hatch.handle = 0xDA50u;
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

        line = std::make_shared<DRW_Line>();
        line->basePoint = DRW_Coord(1.0, 2.0, 0.0);
        line->secPoint = DRW_Coord(4.0, 6.0, 0.0);
        auto lineLoop = std::make_shared<DRW_HatchLoop>(0);
        lineLoop->objlist.push_back(line);
        lineLoop->update();
        hatch.appendLoop(lineLoop);

        arc = std::make_shared<DRW_Arc>();
        arc->basePoint = DRW_Coord(2.0, 3.0, 0.0);
        arc->radious = 4.0;
        arc->staangle = 0.125;
        arc->endangle = 1.25;
        arc->isccw = 1;
        auto arcLoop = std::make_shared<DRW_HatchLoop>(0);
        arcLoop->objlist.push_back(arc);
        arcLoop->update();
        hatch.appendLoop(arcLoop);

        ellipse = std::make_shared<DRW_Ellipse>();
        ellipse->basePoint = DRW_Coord(5.0, 7.0, 0.0);
        ellipse->secPoint = DRW_Coord(3.0, 0.0, 0.0);
        ellipse->ratio = 0.5;
        ellipse->staparam = 0.25;
        ellipse->endparam = 1.5;
        ellipse->isccw = 1;
        auto ellipseLoop = std::make_shared<DRW_HatchLoop>(0);
        ellipseLoop->objlist.push_back(ellipse);
        ellipseLoop->update();
        hatch.appendLoop(ellipseLoop);

        spline = std::make_shared<DRW_Spline>();
        spline->degree = 2;
        spline->flags = 4;
        spline->knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
        spline->controllist = {
            std::make_shared<DRW_Coord>(0.0, 0.0, 0.0),
            std::make_shared<DRW_Coord>(1.0, 2.0, 0.0),
            std::make_shared<DRW_Coord>(3.0, 0.0, 0.0)};
        spline->weightlist = {1.0, 1.25, 1.0};
        spline->fitlist = {
            std::make_shared<DRW_Coord>(1.5, 1.0, 0.0)};
        auto splineLoop = std::make_shared<DRW_HatchLoop>(0);
        splineLoop->objlist.push_back(spline);
        splineLoop->update();
        hatch.appendLoop(splineLoop);
        hatch.seedPoints.emplace_back(0.5, 0.75, 0.0);
        if (useGradient) {
            hatch.solid = 1;
            hatch.patternLines.clear();
            hatch.isGradient = 1;
            hatch.gradReserved = 0;
            hatch.gradAngle = 0.75;
            hatch.gradShift = 0.25;
            hatch.singleColor = 0;
            hatch.gradName = "LINEAR";
            hatch.gradColors = {
                DRW_Hatch::GradientStop{0.0, 0x112233, 0, 0, "", ""},
                DRW_Hatch::GradientStop{1.0, 0x445566, 0, 0, "", ""}};
        }
        if (useMPolygon) {
            static_cast<DRW_Hatch&>(mpolygon) = hatch;
            mpolygon.eType = DRW::MPOLYGON;
            mpolygon.dxfVersion = 1;
            mpolygon.fillColorAci = 5;
            mpolygon.annotatedBoundary = 1;
            mpolygon.xDirX = 1.5;
            mpolygon.xDirY = -0.75;
        }
    }

    void writeEntities() override {
        entitiesWritten = useMPolygon ? output.writeMPolygon(&mpolygon)
                                      : output.writeHatch(&hatch);
    }

    bool sourceUnchanged() const {
        const DRW_Hatch& entity = useMPolygon
            ? static_cast<const DRW_Hatch&>(mpolygon) : hatch;
        if (entity.handle != 0xDA50u || entity.name != "ANSI31"
            || entity.solid != (useGradient ? 1 : 0) || entity.hpattern != 0
            || entity.angle != 0.25 || entity.scale != 1.5
            || entity.looplist.size() != 5u || !entity.looplist[0]
            || entity.looplist[0]->objlist.size() != 1u
            || !entity.looplist[1] || entity.looplist[1]->objlist.size() != 1u
            || !entity.looplist[2] || entity.looplist[2]->objlist.size() != 1u
            || !entity.looplist[3] || entity.looplist[3]->objlist.size() != 1u
            || !entity.looplist[4] || entity.looplist[4]->objlist.size() != 1u
            || entity.patternLines.size() != (useGradient ? 0u : 1u)
            || (!useGradient && entity.patternLines.front().dashList
                != std::vector<double>{0.5, -0.25, 1.0}
            )
            || entity.seedPoints.size() != 1u
            || entity.seedPoints.front().x != 0.5
            || entity.seedPoints.front().y != 0.75
            || entity.isGradient != (useGradient ? 1 : 0)
            || (useGradient && (entity.gradName != "LINEAR"
                || entity.gradReserved != 0 || entity.gradAngle != 0.75
                || entity.gradShift != 0.25 || entity.singleColor != 0
                || entity.gradTint != 0.0
                || entity.gradColors.size() != 2u
                || entity.gradColors[0].value != 0.0
                || entity.gradColors[0].rgb != 0x112233
                || entity.gradColors[1].value != 1.0
                || entity.gradColors[1].rgb != 0x445566))
            || (useMPolygon && (mpolygon.dxfVersion != 1
                || mpolygon.fillColorAci != 5
                || mpolygon.annotatedBoundary != 1
                || mpolygon.xDirX != 1.5 || mpolygon.xDirY != -0.75)))
            return false;
        const auto* boundary = dynamic_cast<const DRW_LWPolyline*>(
            entity.looplist[0]->objlist.front().get());
        const auto* lineEdge = dynamic_cast<const DRW_Line*>(
            entity.looplist[1]->objlist.front().get());
        const auto* arcEdge = dynamic_cast<const DRW_Arc*>(
            entity.looplist[2]->objlist.front().get());
        const auto* ellipseEdge = dynamic_cast<const DRW_Ellipse*>(
            entity.looplist[3]->objlist.front().get());
        const auto* splineEdge = dynamic_cast<const DRW_Spline*>(
            entity.looplist[4]->objlist.front().get());
        return boundary != nullptr && lineEdge != nullptr && arcEdge != nullptr
            && ellipseEdge != nullptr && splineEdge != nullptr
            && lineEdge->basePoint.x == 1.0 && lineEdge->secPoint.y == 6.0
            && arcEdge->basePoint.x == 2.0 && arcEdge->radious == 4.0
            && arcEdge->staangle == 0.125 && arcEdge->endangle == 1.25
            && ellipseEdge->basePoint.x == 5.0 && ellipseEdge->secPoint.x == 3.0
            && ellipseEdge->ratio == 0.5 && ellipseEdge->staparam == 0.25
            && ellipseEdge->endparam == 1.5
            && splineEdge->degree == 2
            && splineEdge->knotslist
                == std::vector<double>{0.0, 0.0, 0.0, 1.0, 1.0, 1.0}
            && splineEdge->weightlist == std::vector<double>{1.0, 1.25, 1.0}
            && boundary->flags == 1
            && boundary->vertlist.size() == 4u
            && boundary->vertlist[0]->x == 0.0
            && boundary->vertlist[1]->x == 2.0
            && boundary->vertlist[2]->y == 3.0
            && boundary->vertlist[3]->x == 0.0;
    }

    dxfRW& output;
    dx_data storage;
    DRW_Hatch hatch;
    DRW_MPolygon mpolygon;
    bool useMPolygon;
    bool useGradient;
    std::shared_ptr<DRW_Line> line;
    std::shared_ptr<DRW_Arc> arc;
    std::shared_ptr<DRW_Ellipse> ellipse;
    std::shared_ptr<DRW_Spline> spline;
    bool entitiesWritten = false;
};
}
