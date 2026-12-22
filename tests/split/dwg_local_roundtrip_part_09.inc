namespace {
bool finishDxfSurfaceReadback(const std::filesystem::path& output,
        const std::string& encoding, bool keepOutput, std::error_code& ec,
        const std::array<bool, 6>& seen, bool fieldsMatch) {
    if (!keepOutput)
        std::filesystem::remove(output, ec);
    const bool result =
        std::all_of(seen.begin(), seen.end(), [](bool value) { return value; })
        && fieldsMatch;
    if (!result)
        std::cerr << "DXF surface semantic mismatch (" << encoding
                  << "), seen=" << seen[0] << seen[1] << seen[2]
                  << seen[3] << seen[4] << seen[5]
                  << ", fields=" << fieldsMatch << '\n';
    return result;
}

template<class SourceEntities>
bool verifyDxfSurfaceRoundTripReadback(
        const std::filesystem::path& output, const std::string& encoding,
        bool keepOutput, std::error_code& ec,
        const std::array<const DRW_Surface*, 6>& sourceSurfaces,
        const SourceEntities& sourceEntities) {
    const auto* plane = std::get<0>(sourceEntities);
    const auto* extruded = std::get<1>(sourceEntities);
    const auto* revolved = std::get<2>(sourceEntities);
    const auto* swept = std::get<3>(sourceEntities);
    const auto* lofted = std::get<4>(sourceEntities);
    const auto* nurbs = std::get<5>(sourceEntities);
    const auto* camera = std::get<6>(sourceEntities);
    const auto* geoMarker = std::get<7>(sourceEntities);
    const auto* section = std::get<8>(sourceEntities);
    const auto* ole2 = std::get<9>(sourceEntities);
    const auto* ole = std::get<10>(sourceEntities);
    const auto* shape = std::get<11>(sourceEntities);
    dx_data imported;
    dx_iface importer;
    if (!importer.fileImport(output.string(), &imported, false)) {
        std::cerr << "DXF surface import failed (" << encoding << ")\n";
        if (!keepOutput) {
            std::filesystem::remove(output, ec);
        }
        return false;
    }
    std::array<bool, 6> seen{};
    const auto sameCoord = [](const DRW_Coord& a, const DRW_Coord& b) {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    };
    const auto sameMatrix = [](const auto& a, const auto& b) {
        return a == b;
    };
    const auto blockTailMatches = [&](const dx_ifaceBlock* target,
                                      std::size_t prefixCount) {
        if (target == nullptr || target->ent.size() != prefixCount + 6u)
            return false;
        auto entityIt = target->ent.begin();
        for (std::size_t index = 0; index < prefixCount; ++index)
            ++entityIt;
        const auto* capturedCamera =
            dynamic_cast<const DRW_Camera*>(*entityIt++);
        if (capturedCamera == nullptr
            || capturedCamera->eType != DRW::CAMERA
            || capturedCamera->m_viewHandle != camera->m_viewHandle)
            return false;
        const auto* capturedMarker =
            dynamic_cast<const DRW_GeoPositionMarker*>(*entityIt++);
        if (capturedMarker == nullptr
            || capturedMarker->eType != DRW::GEOPOSITIONMARKER
            || capturedMarker->m_classVersion != geoMarker->m_classVersion
            || !sameCoord(capturedMarker->m_position, geoMarker->m_position)
            || capturedMarker->m_radius != geoMarker->m_radius
            || capturedMarker->m_notes != geoMarker->m_notes
            || capturedMarker->m_landingGap != geoMarker->m_landingGap
            || capturedMarker->m_mtextVisible != geoMarker->m_mtextVisible
            || capturedMarker->m_textAlignment != geoMarker->m_textAlignment
            || capturedMarker->m_enableFrameText != geoMarker->m_enableFrameText
            || capturedMarker->mtext == nullptr
            || capturedMarker->mtext->text != geoMarker->mtext->text
            || capturedMarker->mtext->height != geoMarker->mtext->height)
            return false;
        const auto* capturedSection =
            dynamic_cast<const DRW_SectionObject*>(*entityIt++);
        if (capturedSection == nullptr
            || capturedSection->eType != DRW::SECTION
            || capturedSection->m_state != section->m_state
            || capturedSection->m_flags != section->m_flags
            || capturedSection->m_name != section->m_name
            || !sameCoord(capturedSection->m_vertDir, section->m_vertDir)
            || capturedSection->m_topHeight != section->m_topHeight
            || capturedSection->m_bottomHeight != section->m_bottomHeight
            || capturedSection->m_indicatorAlpha != section->m_indicatorAlpha
            || capturedSection->m_indicatorColor != section->m_indicatorColor
            || capturedSection->m_verts.size() != section->m_verts.size()
            || capturedSection->m_blVerts.size() != section->m_blVerts.size())
            return false;
        for (std::size_t point = 0; point < section->m_verts.size(); ++point) {
            if (!sameCoord(capturedSection->m_verts[point],
                           section->m_verts[point]))
                return false;
        }
        for (std::size_t point = 0; point < section->m_blVerts.size(); ++point) {
            if (!sameCoord(capturedSection->m_blVerts[point],
                           section->m_blVerts[point]))
                return false;
        }
        const auto* capturedOle2 =
            dynamic_cast<const DRW_Ole2Frame*>(*entityIt++);
        if (capturedOle2 == nullptr
            || capturedOle2->eType != DRW::OLE2FRAME
            || capturedOle2->m_oleVersion != ole2->m_oleVersion
            || capturedOle2->m_oleClient != ole2->m_oleClient
            || !sameCoord(capturedOle2->m_pt1, ole2->m_pt1)
            || !sameCoord(capturedOle2->m_pt2, ole2->m_pt2)
            || capturedOle2->m_flags != ole2->m_flags
            || capturedOle2->m_mode != ole2->m_mode
            || capturedOle2->m_lockAspect != ole2->m_lockAspect
            || capturedOle2->m_payloadBytes != ole2->m_payloadBytes
            || !capturedOle2->m_payloadPresent
            || capturedOle2->m_declaredPayloadLength
                != ole2->m_declaredPayloadLength)
            return false;
        const auto* capturedOle =
            dynamic_cast<const DRW_OleFrame*>(*entityIt++);
        if (capturedOle == nullptr || capturedOle->eType != DRW::OLEFRAME
            || capturedOle->m_flags != ole->m_flags
            || capturedOle->m_payloadBytes != ole->m_payloadBytes
            || !capturedOle->m_payloadPresent
            || capturedOle->m_declaredPayloadLength
                != ole->m_declaredPayloadLength)
            return false;
        const auto* capturedShape =
            dynamic_cast<const DRW_Shape*>(*entityIt);
        if (capturedShape == nullptr || capturedShape->eType != DRW::SHAPE
            || capturedShape->m_styleName != shape->m_styleName
            || !sameCoord(capturedShape->m_insertionPoint,
                          shape->m_insertionPoint)
            || capturedShape->m_scale != shape->m_scale
            || capturedShape->m_rotation != shape->m_rotation
            || capturedShape->m_widthFactor != shape->m_widthFactor
            || capturedShape->m_oblique != shape->m_oblique
            || capturedShape->m_thickness != shape->m_thickness)
            return false;
        return true;
    };
    const auto blockEntitiesMatch = [&](const dx_data& data) {
        const dx_ifaceBlock* target = nullptr;
        for (const dx_ifaceBlock* block : data.blocks) {
            if (block != nullptr && block->name == "SURFACE_BLOCK") {
                if (target != nullptr)
                    return false;
                target = block;
            }
        }
        if (target == nullptr
            || target->ent.size() != sourceSurfaces.size() + 6u)
            return false;
        const std::array<DRW::ETYPE, 6> expectedTypes {{
            DRW::PLANESURFACE, DRW::EXTRUDEDSURFACE,
            DRW::REVOLVEDSURFACE, DRW::SWEPTSURFACE,
            DRW::LOFTEDSURFACE, DRW::NURBSURFACE
        }};
        std::size_t index = 0u;
        auto entityIt = target->ent.begin();
        for (index = 0u; index < sourceSurfaces.size();
             ++index, ++entityIt) {
            const DRW_Entity* entity = *entityIt;
            if (entity == nullptr || entity->eType != expectedTypes[index]
                || dynamic_cast<const DRW_Surface*>(entity) == nullptr)
                return false;
            const auto* surface = static_cast<const DRW_Surface*>(entity);
            bool subtypeMatches = false;
            switch (index) {
            case 0:
                subtypeMatches = dynamic_cast<const DRW_PlaneSurface*>(entity)
                    != nullptr;
                break;
            case 1: {
                const auto* value = dynamic_cast<const DRW_ExtrudedSurface*>(entity);
                subtypeMatches = value != nullptr
                    && value->classId == extruded->classId
                    && value->dxfBinaryData == extruded->dxfBinaryData
                    && sameCoord(value->sweepVector, extruded->sweepVector);
                break;
            }
            case 2: {
                const auto* value = dynamic_cast<const DRW_RevolvedSurface*>(entity);
                subtypeMatches = value != nullptr
                    && value->id == revolved->id
                    && value->dxfBinaryData == revolved->dxfBinaryData
                    && sameCoord(value->axisPoint, revolved->axisPoint);
                break;
            }
            case 3: {
                const auto* value = dynamic_cast<const DRW_SweptSurface*>(entity);
                subtypeMatches = value != nullptr
                    && value->sweepEntityId == swept->sweepEntityId
                    && value->sweepData == swept->sweepData
                    && value->pathEntityId == swept->pathEntityId
                    && value->pathData == swept->pathData;
                break;
            }
            case 4: {
                const auto* value = dynamic_cast<const DRW_LoftedSurface*>(entity);
                subtypeMatches = value != nullptr
                    && value->pathCurveHandle == lofted->pathCurveHandle
                    && value->dxfReferenceData.size()
                        == lofted->dxfReferenceData.size();
                break;
            }
            case 5: {
                const auto* value = dynamic_cast<const DRW_NurbsSurface*>(entity);
                subtypeMatches = value != nullptr
                    && value->short170 == nurbs->short170
                    && sameCoord(value->uvec1, nurbs->uvec1)
                    && sameCoord(value->vvec2, nurbs->vvec2);
                break;
            }
            default:
                return false;
            }
            if (!subtypeMatches
                || surface->modelerFormatVersion
                    != sourceSurfaces[index]->modelerFormatVersion
                || surface->uIsolines != sourceSurfaces[index]->uIsolines
                || surface->vIsolines != sourceSurfaces[index]->vIsolines)
                return false;
        }
        return blockTailMatches(target, sourceSurfaces.size());
    };
    const auto importBlockEntities = [&](const std::filesystem::path& input,
                                         bool applyExtrusion) {
        dx_data blockImported;
        dx_iface blockImporter;
        blockImporter.cData = &blockImported;
        blockImporter.currentBlock = blockImported.mBlock;
        const std::string inputName = input.string();
        dxfRW reader(inputName.c_str());
        return reader.read(&blockImporter, applyExtrusion)
            && !blockImported.typedEntityCaptureFailed
            && blockEntitiesMatch(blockImported);
    };
    dx_data oversizedSectionCaptureData;
    dx_iface oversizedSectionCapture;
    oversizedSectionCapture.cData = &oversizedSectionCaptureData;
    oversizedSectionCapture.currentBlock =
        oversizedSectionCaptureData.mBlock;
    DRW_SectionObject oversizedSection;
    oversizedSection.m_verts.resize(DRW_SectionObject::kMaxVertices + 1u);
    oversizedSectionCapture.addSectionObject(oversizedSection);
    const bool oversizedSectionCaptureRejected =
        oversizedSectionCaptureData.typedEntityCaptureFailed
        && oversizedSectionCaptureData.mBlock->ent.empty();
    const bool capturedBlockMatches = blockEntitiesMatch(imported);
    const bool directBlockReadMatches = importBlockEntities(output, true);
    if (!capturedBlockMatches || !directBlockReadMatches
        || !oversizedSectionCaptureRejected) {
        std::cerr << "DXF BLOCK typed-entity callback staging/replay mismatch ("
                  << encoding << "): captured=" << capturedBlockMatches
                  << " direct-callback=" << directBlockReadMatches
                  << " oversized-section-rejected="
                  << oversizedSectionCaptureRejected << '\n';
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }
    bool fieldsMatch = true;
    for (const DRW_Entity* entity : imported.mBlock->ent) {
        if (entity == nullptr)
            continue;
        switch (entity->eType) {
        case DRW::PLANESURFACE: {
            seen[0] = true;
            const auto* value = static_cast<const DRW_PlaneSurface*>(entity);
            fieldsMatch = fieldsMatch
                && value->modelerFormatVersion == plane->modelerFormatVersion
                && value->uIsolines == plane->uIsolines
                && value->vIsolines == plane->vIsolines;
            break;
        }
        case DRW::EXTRUDEDSURFACE: {
            seen[1] = true;
            const auto* value = static_cast<const DRW_ExtrudedSurface*>(entity);
            fieldsMatch = fieldsMatch
                && value->modelerFormatVersion == extruded->modelerFormatVersion
                && value->uIsolines == extruded->uIsolines
                && value->vIsolines == extruded->vIsolines
                && value->classId == extruded->classId
                && value->dxfBinaryData == extruded->dxfBinaryData
                && sameCoord(value->sweepVector, extruded->sweepVector)
                && sameCoord(value->referenceVector, extruded->referenceVector)
                && sameMatrix(value->extrudedTransform, extruded->extrudedTransform)
                && sameMatrix(value->sweepEntityTransform, extruded->sweepEntityTransform)
                && sameMatrix(value->pathEntityTransform, extruded->pathEntityTransform)
                && value->draftAngle == extruded->draftAngle
                && value->draftStartDistance == extruded->draftStartDistance
                && value->draftEndDistance == extruded->draftEndDistance
                && value->twistAngle == extruded->twistAngle
                && value->scaleFactor == extruded->scaleFactor
                && value->alignAngle == extruded->alignAngle
                && value->solid == extruded->solid
                && value->sweepAlignmentFlags == extruded->sweepAlignmentFlags
                && value->pathFlags == extruded->pathFlags
                && value->alignStart == extruded->alignStart
                && value->bank == extruded->bank
                && value->basePointSet == extruded->basePointSet
                && value->sweepEntityTransformComputed
                       == extruded->sweepEntityTransformComputed
                && value->pathEntityTransformComputed
                       == extruded->pathEntityTransformComputed;
            break;
        }
        case DRW::REVOLVEDSURFACE: {
            seen[2] = true;
            const auto* value = static_cast<const DRW_RevolvedSurface*>(entity);
            fieldsMatch = fieldsMatch
                && value->modelerFormatVersion == revolved->modelerFormatVersion
                && value->uIsolines == revolved->uIsolines
                && value->vIsolines == revolved->vIsolines
                && value->id == revolved->id
                && value->dxfBinaryData == revolved->dxfBinaryData
                && sameCoord(value->axisPoint, revolved->axisPoint)
                && sameCoord(value->axisVector, revolved->axisVector)
                && value->revolveAngle == revolved->revolveAngle
                && value->startAngle == revolved->startAngle
                && sameMatrix(value->transform, revolved->transform)
                && value->draftAngle == revolved->draftAngle
                && value->draftStartDistance == revolved->draftStartDistance
                && value->draftEndDistance == revolved->draftEndDistance
                && value->twistAngle == revolved->twistAngle
                && value->solid == revolved->solid
                && value->closeToAxis == revolved->closeToAxis;
            break;
        }
        case DRW::SWEPTSURFACE: {
            seen[3] = true;
            const auto* value = static_cast<const DRW_SweptSurface*>(entity);
            fieldsMatch = fieldsMatch
                && value->modelerFormatVersion == swept->modelerFormatVersion
                && value->uIsolines == swept->uIsolines
                && value->vIsolines == swept->vIsolines
                && value->sweepEntityId == swept->sweepEntityId
                && value->sweepData == swept->sweepData
                && value->pathEntityId == swept->pathEntityId
                && value->pathData == swept->pathData
                && sameCoord(value->referenceVector, swept->referenceVector)
                && sameMatrix(value->sweepEntityTransform, swept->sweepEntityTransform)
                && sameMatrix(value->pathEntityTransform, swept->pathEntityTransform)
                && sameMatrix(value->sweepEntityTransformed, swept->sweepEntityTransformed)
                && sameMatrix(value->pathEntityTransformed, swept->pathEntityTransformed)
                && value->draftAngle == swept->draftAngle
                && value->draftStartDistance == swept->draftStartDistance
                && value->draftEndDistance == swept->draftEndDistance
                && value->twistAngle == swept->twistAngle
                && value->scaleFactor == swept->scaleFactor
                && value->alignAngle == swept->alignAngle
                && value->solid == swept->solid
                && value->sweepAlignmentFlags == swept->sweepAlignmentFlags
                && value->pathFlags == swept->pathFlags
                && value->alignStart == swept->alignStart
                && value->bank == swept->bank
                && value->basePointSet == swept->basePointSet
                && value->sweepEntityTransformComputed
                       == swept->sweepEntityTransformComputed
                && value->pathEntityTransformComputed
                       == swept->pathEntityTransformComputed;
            break;
        }
        case DRW::LOFTEDSURFACE: {
            seen[4] = true;
            const auto* value = static_cast<const DRW_LoftedSurface*>(entity);
            fieldsMatch = fieldsMatch
                && value->modelerFormatVersion == lofted->modelerFormatVersion
                && value->uIsolines == lofted->uIsolines
                && value->vIsolines == lofted->vIsolines
                && value->planeNormalLoftingType == lofted->planeNormalLoftingType
                && value->startDraftAngle == lofted->startDraftAngle
                && value->endDraftAngle == lofted->endDraftAngle
                && value->startDraftMagnitude == lofted->startDraftMagnitude
                && value->endDraftMagnitude == lofted->endDraftMagnitude
                && value->arcLengthParameterization == lofted->arcLengthParameterization
                && value->noTwist == lofted->noTwist
                && value->alignDirection == lofted->alignDirection
                && value->simpleSurfaces == lofted->simpleSurfaces
                && value->closedSurfaces == lofted->closedSurfaces
                && value->solid == lofted->solid
                && value->ruledSurface == lofted->ruledSurface
                && value->virtualGuide == lofted->virtualGuide
                && value->pathCurveHandle == lofted->pathCurveHandle
                && sameMatrix(value->loftEntityTransform, lofted->loftEntityTransform)
                && value->dxfReferenceData.size() == lofted->dxfReferenceData.size()
                && value->dxfReferenceData[0].code() == 90
                && value->dxfReferenceData[0].i_val() == 2
                && value->dxfReferenceData[1].code() == 310
                && value->dxfReferenceData[1].binary()
                && *value->dxfReferenceData[1].binary()
                       == std::vector<std::uint8_t>{0x12u, 0x34u};
            break;
        }
        case DRW::NURBSURFACE: {
            seen[5] = true;
            const auto* value = static_cast<const DRW_NurbsSurface*>(entity);
            fieldsMatch = fieldsMatch
                && value->modelerFormatVersion == nurbs->modelerFormatVersion
                && value->uIsolines == nurbs->uIsolines
                && value->vIsolines == nurbs->vIsolines
                && value->short170 == nurbs->short170
                && value->cvHullDisplay == nurbs->cvHullDisplay
                && sameCoord(value->uvec1, nurbs->uvec1)
                && sameCoord(value->vvec1, nurbs->vvec1)
                && sameCoord(value->uvec2, nurbs->uvec2)
                && sameCoord(value->vvec2, nurbs->vvec2);
            break;
        }
        default: break;
        }
    }
    return finishDxfSurfaceReadback(output, encoding, keepOutput, ec,
                                    seen, fieldsMatch);
}

bool runDxfSurfaceRoundTrip(bool binary,
                            const std::filesystem::path& directory,
                            bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output =
        directory / ("libdxfrw-surface-roundtrip-" + encoding + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    dx_data source;
    auto plane = new DRW_PlaneSurface();
    plane->handle = 0xFB00u;
    plane->modelerFormatVersion = 1;
    plane->uIsolines = 2;
    plane->vIsolines = 3;
    source.mBlock->ent.push_back(plane);
    auto extruded = new DRW_ExtrudedSurface();
    extruded->handle = 0xFB01u;
    extruded->modelerFormatVersion = 1;
    extruded->uIsolines = 4;
    extruded->vIsolines = 5;
    extruded->classId = 2;
    extruded->dxfBinaryData = {0x21u, 0x43u};
    extruded->sweepVector = DRW_Coord(0.0, 0.0, 1.0);
    extruded->draftAngle = 0.1;
    extruded->draftStartDistance = 0.25;
    extruded->draftEndDistance = 0.5;
    extruded->twistAngle = 0.75;
    extruded->scaleFactor = 1.25;
    extruded->alignAngle = 0.5;
    extruded->solid = true;
    extruded->sweepAlignmentFlags = 3;
    extruded->pathFlags = 7;
    extruded->alignStart = true;
    extruded->bank = true;
    extruded->basePointSet = true;
    extruded->sweepEntityTransformComputed = true;
    extruded->pathEntityTransformComputed = true;
    extruded->referenceVector = DRW_Coord(1.0, 2.0, 3.0);
    extruded->extrudedTransform[3] = 0.25;
    extruded->extrudedTransform[7] = 0.5;
    extruded->extrudedTransform[11] = 0.75;
    extruded->sweepEntityTransform[3] = 1.25;
    extruded->pathEntityTransform[7] = 1.5;
    source.mBlock->ent.push_back(extruded);
    auto revolved = new DRW_RevolvedSurface();
    revolved->handle = 0xFB02u;
    revolved->modelerFormatVersion = 1;
    revolved->uIsolines = 6;
    revolved->vIsolines = 7;
    revolved->id = 2;
    revolved->dxfBinaryData = {0x65u, 0x87u};
    revolved->axisPoint = DRW_Coord(1.0, 2.0, 3.0);
    revolved->axisVector = DRW_Coord(0.0, 1.0, 2.0);
    revolved->revolveAngle = 1.5;
    revolved->startAngle = 0.25;
    revolved->draftAngle = 0.5;
    revolved->draftStartDistance = 0.75;
    revolved->draftEndDistance = 1.0;
    revolved->twistAngle = 1.25;
    revolved->solid = true;
    revolved->closeToAxis = true;
    revolved->transform[3] = 0.25;
    revolved->transform[7] = 0.5;
    revolved->transform[11] = 0.75;
    source.mBlock->ent.push_back(revolved);
    auto swept = new DRW_SweptSurface();
    swept->handle = 0xFB03u;
    swept->modelerFormatVersion = 1;
    swept->uIsolines = 8;
    swept->vIsolines = 9;
    swept->sweepEntityId = 4;
    swept->sweepData = {0x01u, 0xA5u};
    swept->pathEntityId = 5;
    swept->pathData = {0xFEu, 0x7Fu};
    swept->referenceVector = DRW_Coord(1.0, 2.0, 3.0);
    swept->sweepEntityTransform[3] = 0.25;
    swept->pathEntityTransform[7] = 0.5;
    swept->sweepEntityTransformed[11] = 0.75;
    swept->pathEntityTransformed[3] = 1.0;
    swept->draftAngle = 0.125;
    swept->draftStartDistance = 0.25;
    swept->draftEndDistance = 0.5;
    swept->twistAngle = 0.75;
    swept->scaleFactor = 1.1;
    swept->alignAngle = 0.875;
    swept->solid = true;
    swept->sweepAlignmentFlags = 2;
    swept->pathFlags = 9;
    swept->alignStart = true;
    swept->bank = true;
    swept->basePointSet = true;
    swept->sweepEntityTransformComputed = true;
    swept->pathEntityTransformComputed = true;
    source.mBlock->ent.push_back(swept);
    auto lofted = new DRW_LoftedSurface();
    lofted->handle = 0xFB04u;
    lofted->modelerFormatVersion = 1;
    lofted->uIsolines = 10;
    lofted->vIsolines = 11;
    lofted->planeNormalLoftingType = 1;
    lofted->startDraftAngle = 0.2;
    lofted->endDraftAngle = 0.3;
    lofted->startDraftMagnitude = 0.4;
    lofted->endDraftMagnitude = 0.5;
    lofted->arcLengthParameterization = true;
    lofted->noTwist = false;
    lofted->alignDirection = false;
    lofted->simpleSurfaces = false;
    lofted->closedSurfaces = true;
    lofted->solid = true;
    lofted->ruledSurface = true;
    lofted->virtualGuide = true;
    // A DWG path handle has no qualified DXF token mapping. The valid
    // round-trip profile carries only the explicitly supplied DXF tokens.
    lofted->pathCurveHandle = 0u;
    lofted->loftEntityTransform[3] = 0.25;
    lofted->loftEntityTransform[7] = 0.5;
    lofted->loftEntityTransform[11] = 0.75;
    lofted->dxfReferenceData.emplace_back(90, std::int32_t{2});
    lofted->dxfReferenceData.emplace_back(
        310, std::vector<std::uint8_t>{0x12u, 0x34u});
    source.mBlock->ent.push_back(lofted);
    auto nurbs = new DRW_NurbsSurface();
    nurbs->handle = 0xFB05u;
    nurbs->modelerFormatVersion = 1;
    nurbs->uIsolines = 12;
    nurbs->vIsolines = 13;
    nurbs->short170 = 14;
    nurbs->cvHullDisplay = true;
    nurbs->uvec1 = DRW_Coord(1.0, 0.0, 0.0);
    nurbs->vvec1 = DRW_Coord(0.0, 1.0, 0.0);
    nurbs->uvec2 = DRW_Coord(2.0, 0.0, 0.0);
    nurbs->vvec2 = DRW_Coord(0.0, 2.0, 0.0);
    source.mBlock->ent.push_back(nurbs);

    // Exercise the BLOCK callback staging/replay path separately from the
    // top-level ENTITIES controls above. Preserve the exact derived subtype
    // and subtype-only sentinels across both paths.
    constexpr std::uint32_t surfaceBlockRecordHandle = 0xFA00u;
    DRW_Block_Record surfaceBlockRecord;
    surfaceBlockRecord.handle = surfaceBlockRecordHandle;
    surfaceBlockRecord.name = "SURFACE_BLOCK";
    source.blockRecords.push_back(surfaceBlockRecord);
    auto* surfaceBlock = new dx_ifaceBlock();
    surfaceBlock->handle = 0xFA01u;
    surfaceBlock->parentHandle = surfaceBlockRecordHandle;
    surfaceBlock->name = surfaceBlockRecord.name;
    const std::array<const DRW_Surface*, 6> sourceSurfaces {{
        plane, extruded, revolved, swept, lofted, nurbs
    }};
    for (std::size_t index = 0; index < sourceSurfaces.size(); ++index) {
        const DRW_Surface* input = sourceSurfaces[index];
        DRW_Surface* copy = nullptr;
        switch (input->eType) {
        case DRW::PLANESURFACE:
            copy = new DRW_PlaneSurface(
                *static_cast<const DRW_PlaneSurface*>(input));
            break;
        case DRW::EXTRUDEDSURFACE:
            copy = new DRW_ExtrudedSurface(
                *static_cast<const DRW_ExtrudedSurface*>(input));
            break;
        case DRW::REVOLVEDSURFACE:
            copy = new DRW_RevolvedSurface(
                *static_cast<const DRW_RevolvedSurface*>(input));
            break;
        case DRW::SWEPTSURFACE:
            copy = new DRW_SweptSurface(
                *static_cast<const DRW_SweptSurface*>(input));
            break;
        case DRW::LOFTEDSURFACE:
            copy = new DRW_LoftedSurface(
                *static_cast<const DRW_LoftedSurface*>(input));
            break;
        case DRW::NURBSURFACE:
            copy = new DRW_NurbsSurface(
                *static_cast<const DRW_NurbsSurface*>(input));
            break;
        default:
            delete surfaceBlock;
            return false;
        }
        copy->handle = 0xFC00u + static_cast<std::uint32_t>(index);
        copy->parentHandle = surfaceBlockRecordHandle;
        surfaceBlock->ent.push_back(copy);
    }
    auto* camera = new DRW_Camera();
    camera->handle = 0xFC06u;
    camera->parentHandle = surfaceBlockRecordHandle;
    camera->m_viewHandle = 0u;
    surfaceBlock->ent.push_back(camera);
    auto* geoMarker = new DRW_GeoPositionMarker();
    geoMarker->handle = 0xFC07u;
    geoMarker->parentHandle = surfaceBlockRecordHandle;
    geoMarker->m_classVersion = 2u;
    geoMarker->m_position = DRW_Coord(11.0, 12.0, 13.0);
    geoMarker->m_radius = 1.5;
    geoMarker->m_notes = "BLOCK marker";
    geoMarker->m_landingGap = 0.25;
    geoMarker->m_mtextVisible = true;
    geoMarker->m_textAlignment = 3u;
    geoMarker->m_enableFrameText = true;
    geoMarker->mtext = std::make_unique<DRW_MText>();
    geoMarker->mtext->text = "embedded BLOCK marker text";
    geoMarker->mtext->height = 0.75;
    surfaceBlock->ent.push_back(geoMarker);
    auto* section = new DRW_SectionObject();
    section->handle = 0xFC08u;
    section->parentHandle = surfaceBlockRecordHandle;
    section->m_state = 3u;
    section->m_flags = 5u;
    section->m_name = "BLOCK section";
    section->m_vertDir = DRW_Coord(0.0, 0.0, 1.0);
    section->m_topHeight = 4.0;
    section->m_bottomHeight = -2.0;
    section->m_indicatorAlpha = 17u;
    section->m_indicatorColor = 6u;
    section->m_verts = {DRW_Coord(1.0, 2.0, 3.0),
                        DRW_Coord(4.0, 5.0, 6.0)};
    section->m_blVerts = {DRW_Coord(-1.0, -2.0, -3.0)};
    surfaceBlock->ent.push_back(section);
    auto* ole2 = new DRW_Ole2Frame();
    ole2->handle = 0xFC09u;
    ole2->parentHandle = surfaceBlockRecordHandle;
    ole2->m_oleVersion = 2u;
    ole2->m_oleClient = "BLOCK-OLE2";
    ole2->m_pt1 = DRW_Coord(2.0, 3.0, 0.0);
    ole2->m_pt2 = DRW_Coord(7.0, 9.0, 0.0);
    ole2->m_flags = 3u;
    ole2->m_mode = 1u;
    ole2->m_lockAspect = 1u;
    ole2->m_payloadPresent = true;
    ole2->m_payloadBytes = {0x00u, 0x1Fu, 0x80u, 0xFFu, 0x35u};
    ole2->m_payloadByteCount =
        static_cast<std::uint32_t>(ole2->m_payloadBytes.size());
    ole2->m_declaredPayloadLength = ole2->m_payloadByteCount;
    surfaceBlock->ent.push_back(ole2);
    auto* ole = new DRW_OleFrame();
    ole->handle = 0xFC0Au;
    ole->parentHandle = surfaceBlockRecordHandle;
    ole->m_flags = 2u;
    ole->m_payloadPresent = true;
    ole->m_payloadBytes = {0x80u, 0x00u, 0xFFu, 0xA5u};
    ole->m_payloadByteCount =
        static_cast<std::uint32_t>(ole->m_payloadBytes.size());
    ole->m_declaredPayloadLength = ole->m_payloadByteCount;
    surfaceBlock->ent.push_back(ole);
    auto* shape = new DRW_Shape();
    shape->handle = 0xFC0Bu;
    shape->parentHandle = surfaceBlockRecordHandle;
    shape->m_insertionPoint = DRW_Coord(8.0, 9.0, 10.0);
    shape->m_scale = 1.75;
    shape->m_rotation = 0.5;
    shape->m_widthFactor = 0.8;
    shape->m_oblique = 0.1;
    shape->m_thickness = 0.25;
    shape->m_extrusion = DRW_Coord(0.0, 0.0, 1.0);
    surfaceBlock->ent.push_back(shape);
    source.blocks.push_back(surfaceBlock);

    dx_iface exporter;
    const std::string rejectedDestination = "SHAPE_DESTINATION_SENTINEL";
    {
        std::ofstream prior(output, std::ios::binary);
        prior << rejectedDestination;
    }
    const bool namelessShapeAccepted = exporter.fileExport(
        output.string(), DRW::AC1027, binary, &source, false);
    std::ifstream priorInput(output, std::ios::binary);
    const std::string priorContents(
        std::istreambuf_iterator<char>{priorInput},
        std::istreambuf_iterator<char>{});
    priorInput.close();
    if (namelessShapeAccepted || priorContents != rejectedDestination) {
        std::cerr << "Nameless DXF SHAPE was emitted or changed the existing "
                     "destination ("
                  << encoding << ")\n";
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }
    shape->m_styleName = "BLOCK_GLYPH";
    lofted->pathCurveHandle = 0x1234u;
    const bool unmappedPathAccepted = exporter.fileExport(
        output.string(), DRW::AC1027, binary, &source, false);
    std::ifstream pathPriorInput(output, std::ios::binary);
    const std::string pathPriorContents(
        std::istreambuf_iterator<char>{pathPriorInput},
        std::istreambuf_iterator<char>{});
    pathPriorInput.close();
    if (unmappedPathAccepted || pathPriorContents != rejectedDestination) {
        std::cerr << "Unmapped DWG loft path was emitted or changed the destination ("
                  << encoding << ")\n";
        if (!keepOutput) std::filesystem::remove(output, ec);
        return false;
    }
    lofted->pathCurveHandle = 0u;
    if (!exporter.fileExport(output.string(), DRW::AC1027, binary, &source,
                             false)) {
        std::cerr << "DXF surface/shape export or corrected retry failed ("
                  << encoding << ")\n";
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }
    const auto sourceEntities = std::tie(plane, extruded, revolved, swept,
        lofted, nurbs, camera, geoMarker, section, ole2, ole, shape);
    return verifyDxfSurfaceRoundTripReadback(output, encoding, keepOutput, ec,
        sourceSurfaces, sourceEntities);
}

bool runDxfSurfaceRejectsMalformed(const std::filesystem::path& directory) {
    const std::filesystem::path sourcePath =
        directory / "libdxfrw-surface-malformed-source.dxf";
    std::error_code ec;
    std::filesystem::remove(sourcePath, ec);

    dx_data source;
    auto* extruded = new DRW_ExtrudedSurface();
    extruded->handle = 0xFBD0u;
    extruded->classId = 7;
    extruded->dxfBinaryData = {0x12u, 0x34u};
    extruded->solid = true;
    source.mBlock->ent.push_back(extruded);
    auto* lofted = new DRW_LoftedSurface();
    lofted->handle = 0xFBD1u;
    lofted->loftEntityTransform[3] = 0.25;
    source.mBlock->ent.push_back(lofted);

    dx_iface exporter;
    if (!exporter.fileExport(sourcePath.string(), DRW::AC1027, false, &source,
                             false)) {
        std::filesystem::remove(sourcePath, ec);
        return false;
    }
    std::ifstream input(sourcePath, std::ios::binary);
    if (!input) {
        std::filesystem::remove(sourcePath, ec);
        return false;
    }
    std::string original{std::istreambuf_iterator<char>{input},
                         std::istreambuf_iterator<char>{}};
    std::filesystem::remove(sourcePath, ec);

    // Windows text-mode output expands LF to CRLF; normalize before the exact
    // group-code edits below so the malformed cases are platform-independent.
    original.erase(std::remove(original.begin(), original.end(), '\r'),
                   original.end());

    const auto writeText = [](const std::filesystem::path& path,
                              const std::string& text) {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(text.data(), static_cast<std::streamsize>(text.size()));
        return output.good();
    };
    const auto rejects = [&](std::string text, const char* suffix) {
        const std::filesystem::path malformed = directory /
            (std::string("libdxfrw-surface-malformed-") + suffix + ".dxf");
        std::filesystem::remove(malformed, ec);
        if (!writeText(malformed, text)) {
            std::filesystem::remove(malformed, ec);
            return false;
        }
        dx_data imported;
        dx_iface importer;
        const bool rejected =
            !importer.fileImport(malformed.string(), &imported, false);
        std::filesystem::remove(malformed, ec);
        return rejected;
    };

    std::string badSize = original;
    const std::size_t extrudedAt = badSize.find("AcDbExtrudedSurface");
    const std::string group90 = "\n 90\n";
    const std::size_t classIdAt = extrudedAt == std::string::npos
        ? std::string::npos : badSize.find(group90, extrudedAt);
    const std::size_t sizeAt = classIdAt == std::string::npos
        ? std::string::npos : badSize.find(group90, classIdAt + group90.size());
    bool sizeChanged = false;
    if (sizeAt != std::string::npos) {
        const std::size_t valueStart = sizeAt + group90.size();
        const std::size_t valueDigit = badSize.find_first_not_of(" \t", valueStart);
        const std::size_t valueEnd = badSize.find('\n', valueStart);
        if (valueDigit != std::string::npos && valueDigit < valueEnd
            && badSize[valueDigit] == '2') {
            badSize[valueDigit] = '3';
            sizeChanged = true;
        }
    }

    std::string badBoolean = original;
    const std::size_t solidAt = badBoolean.find("\n290\n1\n", extrudedAt);
    const bool booleanChanged = solidAt != std::string::npos
        && (badBoolean[solidAt + 5] = '2') == '2';

    std::string partialMatrix = original;
    const std::size_t loftedAt = partialMatrix.find("AcDbLoftedSurface");
    std::size_t matrixAt = loftedAt == std::string::npos
        ? std::string::npos : partialMatrix.find("\n 40\n", loftedAt);
    for (int index = 1; matrixAt != std::string::npos && index < 16; ++index)
        matrixAt = partialMatrix.find("\n 40\n", matrixAt + 1);
    bool matrixRemoved = false;
    if (matrixAt != std::string::npos) {
        const std::size_t valueEnd = partialMatrix.find('\n', matrixAt + 5);
        if (valueEnd != std::string::npos) {
            partialMatrix.erase(matrixAt, valueEnd - matrixAt + 1);
            matrixRemoved = true;
        }
    }

    return sizeChanged && booleanChanged && matrixRemoved
        && rejects(std::move(badSize), "size")
        && rejects(std::move(badBoolean), "boolean")
        && rejects(std::move(partialMatrix), "matrix");
}

bool runDxfSplineSurfaceRejectsInvalidPayload(
        const std::filesystem::path& directory) {
    const auto rejects = [&](DRW_Entity* entity, const char* suffix) {
        const std::filesystem::path output = directory /
            (std::string("libdxfrw-invalid-3d-payload-") + suffix + ".dxf");
        std::error_code ec;
        std::filesystem::remove(output, ec);
        dx_data source;
        source.mBlock->ent.push_back(entity);
        dx_iface exporter;
        const bool rejected = !exporter.fileExport(output.string(),
            DRW::AC1027, false, &source, false);
        std::filesystem::remove(output, ec);
        return rejected;
    };

    auto* invalidHelix = new DRW_Helix();
    invalidHelix->degree = 2;
    invalidHelix->knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    invalidHelix->controllist = {
        std::make_shared<DRW_Coord>(0.0, 0.0, 0.0),
        std::make_shared<DRW_Coord>(1.0, 1.0, 1.0),
        std::make_shared<DRW_Coord>(2.0, 2.0, 2.0)};
    invalidHelix->constraintType = 3;

    auto* partialWeights = new DRW_Spline();
    partialWeights->degree = 2;
    partialWeights->flags = 4;
    partialWeights->knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    partialWeights->controllist = {
        std::make_shared<DRW_Coord>(0.0, 0.0, 0.0),
        std::make_shared<DRW_Coord>(1.0, 1.0, 1.0),
        std::make_shared<DRW_Coord>(2.0, 2.0, 2.0)};
    partialWeights->weightlist = {1.0, 2.0};

    auto* invalidSurface = new DRW_ExtrudedSurface();
    invalidSurface->sweepAlignmentFlags = 4;

    return rejects(invalidHelix, "helix-constraint")
        && rejects(partialWeights, "spline-weights")
        && rejects(invalidSurface, "surface-alignment");
}

bool runDxfSplineImplicitUnitWeights(bool binary,
                                     const std::filesystem::path& directory,
                                     bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path input = directory /
        ("libdxfrw-spline-unit-weights-input-" + encoding + ".dxf");
    const std::filesystem::path output = directory /
        ("libdxfrw-spline-unit-weights-output-" + encoding + ".dxf");
    const std::filesystem::path rejected = directory /
        ("libdxfrw-spline-partial-weights-" + encoding + ".dxf");
    std::error_code ec;
    // Write literal tags rather than using writeSpline(): the input must test
    // reading omitted unit weights independently of the entity writer gate.
    {
        std::ofstream stream(input, std::ios::binary | std::ios::trunc);
        if (binary)
            stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
        std::unique_ptr<dxfWriter> tags;
        if (binary)
            tags = std::make_unique<dxfWriterBinary>(&stream);
        else
            tags = std::make_unique<dxfWriterAscii>(&stream);
        tags->setVersion("AC1027", true);
        tags->writeString(0, "SECTION");
        tags->writeString(2, "HEADER");
        tags->writeString(9, "$ACADVER");
        tags->writeString(1, "AC1027");
        tags->writeString(0, "ENDSEC");
        writeLiteralDxfLayerZeroTable(*tags);
        tags->writeString(0, "SECTION");
        tags->writeString(2, "ENTITIES");
        tags->writeString(0, "SPLINE");
        tags->writeString(5, "FC09");
        tags->writeString(100, "AcDbEntity");
        tags->writeString(8, "0");
        tags->writeString(100, "AcDbSpline");
        tags->writeInt16(70, 4);
        tags->writeInt16(71, 2);
        tags->writeInt16(72, 6);
        tags->writeInt16(73, 3);
        tags->writeInt16(74, 0);
        for (double knot : {0.0, 0.0, 0.0, 1.0, 1.0, 1.0})
            tags->writeDouble(40, knot);
        for (const DRW_Coord point : {DRW_Coord(0.0, 0.0, 0.0),
                                      DRW_Coord(1.0, 1.0, 0.0),
                                      DRW_Coord(2.0, 0.0, 0.0)}) {
            tags->writeDouble(10, point.x);
            tags->writeDouble(20, point.y);
            tags->writeDouble(30, point.z);
        }
        tags->writeString(0, "ENDSEC");
        tags->writeString(0, "EOF");
        if (tags->hasWriteError() || !stream.good())
            return false;
    }

    dx_data source;
    dx_iface importer;
    const bool readOk = importer.fileImport(input.string(), &source, false);
    const auto cleanup = [&]() {
        if (!keepOutput) {
            std::filesystem::remove(input, ec);
            std::filesystem::remove(output, ec);
        }
        std::filesystem::remove(rejected, ec);
    };
    if (!readOk || source.mBlock->ent.size() != 1u
        || source.mBlock->ent.front()->eType != DRW::SPLINE) {
        std::cerr << "omitted unit SPLINE weights rejected on read: "
                  << encoding << '\n';
        cleanup();
        return false;
    }
    auto* implicit = static_cast<DRW_Spline*>(source.mBlock->ent.front());
    if (implicit->flags != 4 || !implicit->weightlist.empty()) {
        cleanup();
        return false;
    }
    auto* explicitUnits = new DRW_Spline(*implicit);
    explicitUnits->handle = 0;
    explicitUnits->weightlist = {1.0, 1.0, 1.0};
    source.mBlock->ent.push_back(explicitUnits);
    dx_iface exporter;
    const bool writeOk = exporter.fileExport(output.string(), DRW::AC1027,
                                              binary, &source, false);
    dx_data reopened;
    dx_iface reimporter;
    bool valid = writeOk
        && reimporter.fileImport(output.string(), &reopened, false)
        && reopened.mBlock->ent.size() == 2u;
    std::size_t splineIndex = 0;
    for (const DRW_Entity* entity : reopened.mBlock->ent) {
        if (!valid)
            break;
        if (entity == nullptr || entity->eType != DRW::SPLINE) {
            valid = false;
            break;
        }
        const auto& spline = *static_cast<const DRW_Spline*>(entity);
        valid = spline.flags == 4 && spline.degree == 2
            && spline.knotslist == std::vector<double>({0, 0, 0, 1, 1, 1})
            && spline.controllist.size() == 3u
            && spline.weightlist == (splineIndex == 0u ? std::vector<double>{}
                                             : std::vector<double>{1, 1, 1});
        // Independent quadratic Bernstein basis at t=.5. Missing group 41
        // means unit weights, so both encodings describe exactly this point.
        DRW_Coord numerator;
        double denominator = 0.0;
        for (std::size_t j = 0; valid && j < 3u; ++j) {
            const double basis = j == 1u ? 0.5 : 0.25;
            const double weight = spline.weightlist.empty()
                ? 1.0 : spline.weightlist[j];
            valid = spline.controllist[j] != nullptr;
            if (!valid)
                break;
            numerator.x += basis * weight * spline.controllist[j]->x;
            numerator.y += basis * weight * spline.controllist[j]->y;
            numerator.z += basis * weight * spline.controllist[j]->z;
            denominator += basis * weight;
        }
        valid = valid && std::abs(numerator.x / denominator - 1.0) < 1e-12
            && std::abs(numerator.y / denominator - 0.5) < 1e-12
            && std::abs(numerator.z / denominator) < 1e-12;
        ++splineIndex;
    }
    // Absence means implicit units; a nonempty incomplete array is malformed.
    // Retain the count and finite-value checks when widening that one case.
    for (int corruption = 0; corruption < 3; ++corruption) {
        dx_data invalidSource;
        auto* invalid = new DRW_Spline(*implicit);
        if (corruption == 0)
            invalid->weightlist = {1.0, 2.0};
        else if (corruption == 1)
            invalid->knotslist.pop_back();
        else
            invalid->weightlist = {1.0,
                std::numeric_limits<double>::quiet_NaN(), 1.0};
        invalidSource.mBlock->ent.push_back(invalid);
        std::filesystem::remove(rejected, ec);
        dx_iface invalidExporter;
        valid = !invalidExporter.fileExport(rejected.string(), DRW::AC1027,
                                            binary, &invalidSource, false)
            && !std::filesystem::exists(rejected) && valid;
    }
    if (!valid)
        std::cerr << "implicit/explicit unit SPLINE weights differ: "
                  << encoding << '\n';
    cleanup();
    return valid;
}

bool runDxfHatchSplineWeights(bool binary,
                              const std::filesystem::path& directory,
                              bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    const double quarterWeight = std::sqrt(0.5);
    const std::vector<double> knots {0, 0, 0, 1, 1, 1};
    const auto makeBoundary = [&](bool mpolygon, int variant) {
        DRW_Hatch* hatch = mpolygon
            ? static_cast<DRW_Hatch*>(new DRW_MPolygon()) : new DRW_Hatch();
        hatch->handle = 0xA0u + static_cast<std::uint32_t>(variant);
        hatch->name = "SOLID";
        hatch->solid = 1;
        // Weight output qualification is deliberately non-associative. The
        // separate handle-remapping slice owns exported boundary330 closure.
        hatch->associative = 0;
        hatch->basePoint.z = 5.0;
        hatch->extPoint = DRW_Coord(0.0, 0.6, 0.8);
        auto loop = std::make_shared<DRW_HatchLoop>(17);
        auto spline = std::make_shared<DRW_Spline>();
        spline->degree = 2;
        spline->flags = variant < 2 ? 4 : 0;
        spline->knotslist = knots;
        spline->controllist = {
            std::make_shared<DRW_Coord>(1.0, 0.0, 0.0),
            std::make_shared<DRW_Coord>(1.0, 1.0, 0.0),
            std::make_shared<DRW_Coord>(0.0, 1.0, 0.0)};
        if (variant != 0 && variant != 5)
            spline->weightlist = {1.0, variant == 2 ? quarterWeight
                : variant == 3 ? 1.0 - 1e-13 : 1.0, 1.0};
        auto line = std::make_shared<DRW_Line>();
        line->basePoint = DRW_Coord(0.0, 1.0, 0.0);
        line->secPoint = DRW_Coord(1.0, 0.0, 0.0);
        loop->objlist = {spline, line};
        loop->update();
        hatch->appendLoop(loop);
        return hatch;
    };
    const auto validBoundary = [&](const DRW_Hatch& hatch,
                                    const std::vector<double>& weights,
                                    bool rational = true,
                                    bool associative = true,
                                    bool boundaryReference = true) {
        if (hatch.associative != (associative ? 1 : 0) || hatch.basePoint.z != 5.0
            || hatch.extPoint.x != 0.0 || hatch.extPoint.y != 0.6
            || hatch.extPoint.z != 0.8 || hatch.looplist.size() != 1u)
            return false;
        const auto& loop = hatch.looplist.front();
        if (!loop || loop->type != 17 || loop->objlist.size() != 2u
            || loop->m_boundaryHandles != (boundaryReference
                ? std::vector<std::uint32_t>{0xB0u} : std::vector<std::uint32_t>{}))
            return false;
        const auto* spline = dynamic_cast<const DRW_Spline*>(loop->objlist[0].get());
        const auto* line = dynamic_cast<const DRW_Line*>(loop->objlist[1].get());
        if (!spline || !line || spline->degree != 2
            || spline->flags != (rational ? 4 : 0)
            || spline->knotslist != knots || spline->controllist.size() != 3u
            || spline->weightlist != weights
            || line->basePoint.x != 0.0 || line->basePoint.y != 1.0
            || line->secPoint.x != 1.0 || line->secPoint.y != 0.0)
            return false;
        // Independent quadratic Bernstein evaluation, not a libdxfrw curve
        // evaluator. Omitted group 42 is precisely the explicit-unit curve.
        double x = 0.0, y = 0.0, denominator = 0.0;
        for (std::size_t i = 0; i != 3u; ++i) {
            if (!spline->controllist[i]
                || spline->controllist[i]->x != (i == 2u ? 0.0 : 1.0)
                || spline->controllist[i]->y != (i == 0u ? 0.0 : 1.0)
                || spline->controllist[i]->z != 0.0)
                return false;
            const double factor = (i == 1u ? 0.5 : 0.25)
                * (weights.empty() ? 1.0 : weights[i]);
            x += factor * spline->controllist[i]->x;
            y += factor * spline->controllist[i]->y;
            denominator += factor;
        }
        const bool quarter = weights.size() == 3u && weights[1] == quarterWeight;
        const double expected = quarter ? quarterWeight
            : weights.size() == 3u && weights[1] != 1.0
                ? (0.25 + 0.5 * weights[1]) / (0.5 + 0.5 * weights[1]) : 0.75;
        return std::abs(x / denominator - expected) < 1e-12
            && std::abs(y / denominator - expected) < 1e-12;
    };
    const auto writeLiteral = [&](const std::filesystem::path& path,
                                   bool mpolygon, int variant) {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        if (binary)
            stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
        std::unique_ptr<dxfWriter> tags;
        if (binary)
            tags = std::make_unique<dxfWriterBinary>(&stream);
        else
            tags = std::make_unique<dxfWriterAscii>(&stream);
        tags->setVersion("AC1027", true);
        tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
        tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1027");
        tags->writeString(0, "ENDSEC");
        tags->writeString(0, "SECTION"); tags->writeString(2, "ENTITIES");
        tags->writeString(0, mpolygon ? "MPOLYGON" : "HATCH");
        tags->writeString(5, "A0");
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, mpolygon ? "AcDbMPolygon" : "AcDbHatch");
        tags->writeDouble(10, 0.0); tags->writeDouble(20, 0.0);
        tags->writeDouble(30, 5.0);
        tags->writeDouble(210, 0.0); tags->writeDouble(220, 0.6);
        tags->writeDouble(230, 0.8); tags->writeString(2, "SOLID");
        tags->writeInt16(70, 1); tags->writeInt16(71, 1);
        tags->writeInt32(91, 1); tags->writeInt32(92, 17);
        tags->writeInt32(93, 2); tags->writeInt16(72, 4);
        tags->writeInt32(94, variant == 6 ? 3 : 2);
        tags->writeInt16(73, variant == 8 ? 0 : 1);
        tags->writeInt16(74, 0);
        tags->writeInt32(95, variant == 5 ? 4 : 6);
        tags->writeInt32(96, 3);
        // Control/weight pairs before knots are legitimate; validate only
        // when the edge is complete, not upon seeing the declared counts.
        for (std::size_t i = 0; i != 3u; ++i) {
            tags->writeDouble(10, i == 2u ? 0.0 : 1.0);
            tags->writeDouble(20, i == 0u ? 0.0 : 1.0);
            if (variant != 0 && !(variant == 4 && i == 2u))
                tags->writeDouble(42, i == 1u && (variant == 2 || variant == 8)
                    ? quarterWeight : 1.0);
        }
        for (std::size_t i = 0; i != (variant == 5 ? 4u : 6u); ++i)
            tags->writeDouble(40, knots[i]);
        const int fits = variant == 3 ? 3 : variant == 7 ? 1 : variant == 9 ? 2 : 0;
        tags->writeInt32(97, fits);
        for (int i = 0; i != (variant == 9 ? 1 : fits); ++i) {
            tags->writeDouble(11, i == 2 ? 0.0 : 1.0);
            tags->writeDouble(21, i == 0 ? 0.0 : 1.0);
        }
        if (fits != 0) {
            tags->writeDouble(12, 0.0); tags->writeDouble(22, 1.0);
            tags->writeDouble(13, -1.0); tags->writeDouble(23, 0.0);
        }
        tags->writeInt16(72, 1);
        tags->writeDouble(10, 0.0); tags->writeDouble(20, 1.0);
        tags->writeDouble(11, 1.0); tags->writeDouble(21, 0.0);
        tags->writeInt32(97, 1); tags->writeString(330, "B0");
        tags->writeInt16(75, 0); tags->writeInt16(76, 1);
        tags->writeInt32(98, 0);
        tags->writeString(0, "LINE"); tags->writeString(5, "B0");
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, "AcDbLine");
        // Associated source line is the return edge in WCS for this OCS.
        tags->writeDouble(10, 0.0); tags->writeDouble(20, 2.2);
        tags->writeDouble(30, 4.6); tags->writeDouble(11, -1.0);
        tags->writeDouble(21, 3.0); tags->writeDouble(31, 4.0);
        tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
        return !tags->hasWriteError() && stream.good();
    };
    bool valid = true;
    std::error_code ec;
    for (bool mpolygon : {false, true}) {
        const std::string family = mpolygon ? "mpolygon" : "hatch";
        for (int variant = 0; variant != 10; ++variant) {
            const auto input = directory / ("libdxfrw-" + family + "-spline-input-"
                + encoding + "-" + std::to_string(variant) + ".dxf");
            const bool written = writeLiteral(input, mpolygon, variant);
            dx_data imported;
            dx_iface reader;
            const bool read = written && reader.fileImport(input.string(), &imported, false);
            const bool negative = variant >= 4 && variant != 7;
            bool matches = negative ? !read && imported.mBlock->ent.empty()
                : read && imported.mBlock->ent.size() == 2u;
            if (matches && !negative) {
                const auto* hatch = dynamic_cast<const DRW_Hatch*>(imported.mBlock->ent.front());
                const std::vector<double> weights = variant == 0 ? std::vector<double>{}
                    : std::vector<double>{1.0, variant == 2 ? quarterWeight : 1.0, 1.0};
                matches = hatch && hatch->eType == (mpolygon ? DRW::MPOLYGON : DRW::HATCH)
                    && validBoundary(*hatch, weights, true, !mpolygon);
                if (matches && (variant == 3 || variant == 7)) {
                    const auto* spline = dynamic_cast<const DRW_Spline*>(
                        hatch->looplist.front()->objlist.front().get());
                    matches = spline && spline->fitlist.size() == (variant == 3 ? 3u : 1u)
                        && spline->tgStart.y == 1.0 && spline->tgEnd.x == -1.0;
                }
            }
            if (!matches)
                std::cerr << family << " spline literal variant " << variant
                          << " failed (" << encoding << ") read=" << read << '\n';
            valid = matches && valid;
            if (!keepOutput || negative)
                std::filesystem::remove(input, ec);
        }
        const auto output = directory / ("libdxfrw-" + family
            + "-spline-output-" + encoding + ".dxf");
        dx_data source;
        for (int variant = 0; variant != 6; ++variant)
            source.mBlock->ent.push_back(makeBoundary(mpolygon, variant));
        auto* boundarySource = new DRW_Line();
        boundarySource->handle = 0xB0u;
        boundarySource->basePoint = DRW_Coord(0.0, 2.2, 4.6);
        boundarySource->secPoint = DRW_Coord(-1.0, 3.0, 4.0);
        source.mBlock->ent.push_back(boundarySource);
        dx_iface writer;
        const bool written = writer.fileExport(output.string(), DRW::AC1027,
                                               binary, &source, false);
        auto original = source.mBlock->ent.cbegin();
        bool sourceUnchanged = true;
        for (int i = 0; i != 6; ++i, ++original) {
            const auto* hatch = static_cast<const DRW_Hatch*>(*original);
            const auto* spline = static_cast<const DRW_Spline*>(
                hatch->looplist.front()->objlist.front().get());
            sourceUnchanged = sourceUnchanged && spline->flags == (i < 2 ? 4 : 0);
        }
        dx_data reopened;
        dx_iface reader;
        bool matches = written && sourceUnchanged
            && reader.fileImport(output.string(), &reopened, false)
            && reopened.mBlock->ent.size() == 7u;
        auto entity = reopened.mBlock->ent.cbegin();
        for (std::size_t i = 0; matches && i != 6u; ++i, ++entity) {
            const auto* hatch = dynamic_cast<const DRW_Hatch*>(*entity);
            const std::vector<double> weights = i == 0 || i == 5 ? std::vector<double>{}
                : std::vector<double>{1.0, i == 2 ? quarterWeight
                    : i == 3 ? 1.0 - 1e-13 : 1.0, 1.0};
            matches = hatch && validBoundary(*hatch, weights, i != 5, false, false);
        }
        if (!matches)
            std::cerr << family << " spline writer lost optional/nonunit weights ("
                      << encoding << ") written=" << written << '\n';
        valid = matches && valid;
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        // Preflight must reject a partial array, not silently fill it with units.
        for (int corruption = 0; corruption != 4; ++corruption) {
            dx_data invalid;
            auto* hatch = makeBoundary(mpolygon, 1);
            auto* spline = static_cast<DRW_Spline*>(hatch->looplist[0]->objlist[0].get());
            if (corruption == 0) spline->weightlist.pop_back();
            else if (corruption == 1) spline->knotslist.pop_back();
            else if (corruption == 2) spline->degree = 3;
            else spline->weightlist[1] = std::numeric_limits<double>::quiet_NaN();
            invalid.mBlock->ent.push_back(hatch);
            const auto rejected = directory / ("libdxfrw-" + family
                + "-spline-rejected-" + encoding + ".dxf");
            std::filesystem::remove(rejected, ec);
            dx_iface exporter;
            const bool rejectedCleanly = !exporter.fileExport(rejected.string(),
                DRW::AC1027, binary, &invalid, false)
                && !std::filesystem::exists(rejected);
            if (!rejectedCleanly)
                std::cerr << family << " spline model corruption " << corruption
                          << " was not rejected transactionally\n";
            valid = rejectedCleanly && valid;
            std::filesystem::remove(rejected, ec);
        }
    }
    return valid;
}

// Pattern fields are already-defined data, not a request to regenerate a
// catalog pattern from global41/52. This tests preservation, not rendering or
// an affine/INSERT expansion (which has a separate peer-calibration gate).
std::unique_ptr<DRW_Hatch> makePatternedHatchControl() {
    auto hatch = std::make_unique<DRW_Hatch>();
    hatch->name = "LOCAL_PHASE";
    hatch->solid = 0;
    hatch->associative = 0;
    hatch->hpattern = 2;
    hatch->angle = 17.0 / ARAD;
    hatch->scale = 2.5;
    hatch->basePoint.z = 5;
    hatch->extPoint = {0, .6, .8};
    hatch->deflines = 2;
    hatch->patternLines = {{30.0 / ARAD, 2, 3, 4, 7, {1, -2, 0}},
                           {120.0 / ARAD, -5, 11, 9, -6, {3, 0, -4}}};
    auto loop = std::make_shared<DRW_HatchLoop>(2);
    auto boundary = std::make_shared<DRW_LWPolyline>();
    boundary->flags = 1;
    for (const auto& point : std::array<std::array<double, 2>, 4>{{
             {{2, 3}}, {{10, 3}}, {{10, 10}}, {{2, 10}}}})
        boundary->addVertex(DRW_Vertex2D(point[0], point[1], 0));
    loop->objlist.push_back(boundary);
    loop->update();
    hatch->appendLoop(loop);
    hatch->loopsnum = 1;
    return hatch;
}

bool patternedHatchMatches(const DRW_Hatch& value) {
    const auto expected = makePatternedHatchControl();
    if (value.eType != DRW::HATCH || value.name != expected->name
        || value.solid != 0 || value.associative != 0 || value.hpattern != 2
        || std::abs(value.angle - expected->angle) > 1e-12
        || value.scale != 2.5 || value.deflines != 2
        || value.basePoint.x != 0 || value.basePoint.y != 0 || value.basePoint.z != 5
        || value.extPoint.x != 0 || value.extPoint.y != .6 || value.extPoint.z != .8
        || value.patternLines.size() != 2 || value.loopsnum != 1
        || value.looplist.size() != 1 || value.looplist.front()->objlist.size() != 1)
        return false;
    for (std::size_t i = 0; i != 2; ++i) {
        const auto& line = value.patternLines[i];
        const auto& wanted = expected->patternLines[i];
        if (std::abs(line.angle - wanted.angle) > 1e-12 || line.baseX != wanted.baseX
            || line.baseY != wanted.baseY || line.offsetX != wanted.offsetX
            || line.offsetY != wanted.offsetY || line.dashList != wanted.dashList)
            return false;
    }
    const auto* boundary = dynamic_cast<const DRW_LWPolyline*>(
        value.looplist.front()->objlist.front().get());
    const auto* wanted = static_cast<const DRW_LWPolyline*>(
        expected->looplist.front()->objlist.front().get());
    if (boundary == nullptr || boundary->flags != 1 || boundary->vertlist.size() != 4)
        return false;
    for (std::size_t i = 0; i != 4; ++i)
        if (boundary->vertlist[i]->x != wanted->vertlist[i]->x
            || boundary->vertlist[i]->y != wanted->vertlist[i]->y
            || boundary->vertlist[i]->bulge != 0)
            return false;
    return true;
}

using HatchPatternTags = std::vector<std::pair<int, double>>;

HatchPatternTags expectedHatchPatternTags() {
    // Independent literal denominator includes exact field presence, counts,
    // line order and signed/zero dash order, not only peer/typed defaults.
    return {{52, 17}, {41, 2.5}, {78, 2},
            {53, 30}, {43, 2}, {44, 3}, {45, 4}, {46, 7}, {79, 3},
            {49, 1}, {49, -2}, {49, 0},
            {53, 120}, {43, -5}, {44, 11}, {45, 9}, {46, -6}, {79, 3},
            {49, 3}, {49, 0}, {49, -4}};
}

bool hatchPatternTagsMatch(const HatchPatternTags& tags) {
    const auto expected = expectedHatchPatternTags();
    if (tags.size() != expected.size())
        return false;
    for (std::size_t i = 0; i < tags.size(); ++i) {
        if (tags[i].first != expected[i].first)
            return false;
        const bool angle = tags[i].first == 52 || tags[i].first == 53;
        if (angle ? std::abs(tags[i].second - expected[i].second) > 1e-12
                  : tags[i].second != expected[i].second)
            return false;
    }
    return true;
}

struct HatchPatternWireRecord {
    std::string section, block;
    std::uint32_t owner{0};
    int ownerCount{0};
    HatchPatternTags tags;
};

bool readHatchPatternWire(const std::filesystem::path& path,
                         std::vector<HatchPatternWireRecord>& records) {
    std::ifstream input(path, std::ios::binary);
    char prefix[22]{};
    input.read(prefix, sizeof(prefix));
    if (input.gcount() != sizeof(prefix)) return false;
    const bool binary = std::memcmp(prefix, "AutoCAD Binary DXF\r\n\032\0", 22) == 0;
    input.clear();
    input.seekg(binary ? 22 : 0);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
    std::string kind, section, block;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            kind = reader->getString();
            if (kind == "EOF") return records.size() == 2;
            if (kind == "ENDSEC") section.clear();
            if (kind == "ENDBLK") block.clear();
            if (kind == "HATCH") records.push_back({section, block, 0, 0, {}});
        } else if (code == 2 && kind == "SECTION") section = reader->getString();
        else if (code == 2 && kind == "BLOCK") block = reader->getString();
        else if (kind == "HATCH") {
            if (code == 330) {
                records.back().owner = reader->getHandleString();
                ++records.back().ownerCount;
            } else if (code == 78 || code == 79)
                records.back().tags.emplace_back(code, reader->getInt32());
            else if (code == 41 || code == 52 || code == 53 || code == 43
                     || code == 44 || code == 45 || code == 46 || code == 49)
                records.back().tags.emplace_back(code, reader->getDouble());
        }
    }
    return false; // A successful physical scan must reach the actual EOF tag.
}

bool writePatternedHatchFile(const std::filesystem::path& path, bool binary) {
    dx_data source;
    DRW_Block_Record record;
    record.name = "PHASE_BLOCK";
    record.handle = 0xC600u;
    source.blockRecords.push_back(record);
    auto* block = new dx_ifaceBlock;
    block->name = record.name;
    block->handle = 0xC500u;
    block->parentHandle = record.handle;
    block->basePoint = {1, 2, 3};
    source.blocks.push_back(block);
    auto inside = makePatternedHatchControl();
    inside->parentHandle = record.handle;
    const auto* insideBefore = inside.get();
    block->ent.push_back(inside.release());
    auto outside = makePatternedHatchControl();
    const auto* outsideBefore = outside.get();
    source.mBlock->ent.push_back(outside.release());
    auto* insert = new DRW_Insert;
    insert->name = record.name;
    insert->basePoint = {37.5, 11, 2};
    insert->xscale = 2;
    insert->yscale = 3;
    source.mBlock->ent.push_back(insert);
    dx_iface writer;
    const bool exported = writer.fileExport(path.string(), DRW::AC1027, binary, &source, false);
    const bool insidePreserved = patternedHatchMatches(*insideBefore);
    const bool outsidePreserved = patternedHatchMatches(*outsideBefore);
    if (!exported || !insidePreserved || !outsidePreserved)
        std::cerr << "HATCH pattern source state: export=" << exported
                  << " inside=" << insidePreserved
                  << " outside=" << outsidePreserved << '\n';
    return exported && insidePreserved && outsidePreserved;
}

bool verifyPatternedHatchFile(const std::filesystem::path& path) {
    std::vector<HatchPatternWireRecord> physical;
    if (!readHatchPatternWire(path, physical)) return false;
    for (const auto& record : physical)
        if (!hatchPatternTagsMatch(record.tags) || record.ownerCount != 1 || record.owner == 0)
            return false;
    if (physical[0].section != "BLOCKS" || physical[0].block != "PHASE_BLOCK"
        || physical[1].section != "ENTITIES" || !physical[1].block.empty())
        return false;
    dx_data imported;
    dx_iface reader;
    if (!reader.fileImport(path.string(), &imported, false)
        || imported.mBlock->ent.size() != 2)
        return false;
    const auto block = std::find_if(imported.blocks.begin(), imported.blocks.end(),
        [](const auto* value) { return value->name == "PHASE_BLOCK"; });
    const auto record = std::find_if(imported.blockRecords.begin(), imported.blockRecords.end(),
        [](const auto& value) { return value.name == "PHASE_BLOCK"; });
    const auto modelRecord = std::find_if(imported.blockRecords.begin(), imported.blockRecords.end(),
        [](const auto& value) { return value.name == "*Model_Space"; });
    if (block == imported.blocks.end() || record == imported.blockRecords.end()
        || modelRecord == imported.blockRecords.end() || record->handle == modelRecord->handle
        || std::count_if(imported.blockRecords.begin(), imported.blockRecords.end(),
             [](const auto& value) { return value.name == "PHASE_BLOCK"; }) != 1
        || std::count_if(imported.blockRecords.begin(), imported.blockRecords.end(),
             [](const auto& value) { return value.name == "*Model_Space"; }) != 1
        || (*block)->ent.size() != 1 || (*block)->basePoint.x != 1
        || (*block)->basePoint.y != 2 || (*block)->basePoint.z != 3
        || (*block)->parentHandle != record->handle
        || std::count_if(imported.blocks.begin(), imported.blocks.end(),
             [](const auto* value) { return value->name == "PHASE_BLOCK"; }) != 1)
        return false;
    const auto* inside = dynamic_cast<const DRW_Hatch*>((*block)->ent.front());
    const auto* outside = dynamic_cast<const DRW_Hatch*>(imported.mBlock->ent.front());
    const auto* insert = dynamic_cast<const DRW_Insert*>(imported.mBlock->ent.back());
    return inside && outside && insert && patternedHatchMatches(*inside)
        && patternedHatchMatches(*outside) && inside->parentHandle == record->handle
        && physical[0].owner == record->handle && physical[1].owner == modelRecord->handle
        && outside->parentHandle == modelRecord->handle && insert->parentHandle == modelRecord->handle
        && insert->name == "PHASE_BLOCK" && insert->basePoint.x == 37.5
        && insert->basePoint.y == 11 && insert->basePoint.z == 2
        && insert->xscale == 2 && insert->yscale == 3 && insert->zscale == 1;
}

bool runHatchPatternPredicateControls() {
    const auto expected = expectedHatchPatternTags();
    if (!hatchPatternTagsMatch(expected)) return false;
    for (std::size_t i = 0; i != expected.size(); ++i) {
        auto changed = expected;
        changed.erase(changed.begin() + static_cast<std::ptrdiff_t>(i));
        if (hatchPatternTagsMatch(changed)) return false;
        changed = expected;
        changed[i].second += 1;
        if (hatchPatternTagsMatch(changed)) return false;
    }
    auto changed = expected;
    std::swap_ranges(changed.begin() + 3, changed.begin() + 12, changed.begin() + 12);
    if (hatchPatternTagsMatch(changed)) return false;
    changed = expected;
    std::swap(changed[9], changed[10]);
    if (hatchPatternTagsMatch(changed)) return false;
    auto typed = makePatternedHatchControl();
    if (!patternedHatchMatches(*typed)) return false;
    typed->patternLines[0].baseX += 1;
    if (patternedHatchMatches(*typed)) return false;
    typed = makePatternedHatchControl();
    std::swap(typed->patternLines[0], typed->patternLines[1]);
    if (patternedHatchMatches(*typed)) return false;
    typed = makePatternedHatchControl();
    typed->patternLines[1].dashList.pop_back();
    return !patternedHatchMatches(*typed);
}

bool runDxfHatchPatternPreservation(bool binary, const std::filesystem::path& directory,
                                    bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    const auto source = directory / ("libdxfrw-hatch-pattern-" + encoding + ".dxf");
    bool valid = writePatternedHatchFile(source, binary) && verifyPatternedHatchFile(source);
    auto previous = source;
    std::vector<std::filesystem::path> outputs{source};
    for (int pass = 1; pass != 3 && valid; ++pass) {
        const auto output = directory / ("libdxfrw-hatch-pattern-" + encoding
            + "-pass" + std::to_string(pass) + ".dxf");
        dx_data imported;
        dx_iface reader, writer;
        valid = reader.fileImport(previous.string(), &imported, false)
            && writer.fileExport(output.string(), DRW::AC1027, binary, &imported, false)
            && verifyPatternedHatchFile(output);
        outputs.push_back(output);
        previous = output;
    }
    if (!valid) std::cerr << "HATCH explicit pattern fields/order or block placement lost " << encoding << '\n';
    if (!keepOutput) {
        std::error_code error;
        for (const auto& output : outputs) std::filesystem::remove(output, error);
    }
    return valid;
}

std::unique_ptr<DRW_MPolygon> makeMPolygonHeaderControl(int fill) {
    auto polygon = std::make_unique<DRW_MPolygon>();
    polygon->solid = fill;
    polygon->associative = 0; // MPOLYGON has no HATCH associativity field.
    polygon->color = 2;
    polygon->fillColorAci = 4;
    polygon->name = fill ? "SOLID" : "LOCAL_PATTERN";
    polygon->basePoint.z = 5;
    polygon->extPoint = DRW_Coord(0, .6, .8);
    polygon->annotatedBoundary = 1;
    polygon->xDirX = .25;
    polygon->xDirY = -.5;
    if (!fill) {
        polygon->hpattern = 0;
        polygon->angle = 22.5 / ARAD;
        polygon->scale = 1;
        DRW_Hatch::PatternLine pattern;
        pattern.angle = 30.0 / ARAD;
        pattern.offsetY = 2;
        pattern.dashList = {1, -1};
        polygon->patternLines.push_back(pattern);
    }
    auto loop = std::make_shared<DRW_HatchLoop>(2);
    auto polyline = std::make_shared<DRW_LWPolyline>();
    polyline->flags = 1;
    polyline->addVertex(DRW_Vertex2D(0, 0, .5));
    polyline->addVertex(DRW_Vertex2D(2, 0, 0));
    polyline->addVertex(DRW_Vertex2D(1, 2, 0));
    loop->objlist.push_back(polyline);
    loop->update(); polygon->appendLoop(loop);
    return polygon;
}

bool writeMPolygonHeaderLiteral(const std::filesystem::path& path, bool binary, int polygonVersion = 1) {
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
    for (int fill : {0, 1}) {
        tags->writeString(0, "MPOLYGON"); tags->writeString(5, fill ? "A1" : "A0");
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0"); tags->writeInt16(62, 2);
        tags->writeString(100, "AcDbMPolygon");
        if (polygonVersion >= 0) tags->writeInt16(70, polygonVersion);
        tags->writeDouble(10, 0); tags->writeDouble(20, 0); tags->writeDouble(30, 5);
        tags->writeDouble(210, 0); tags->writeDouble(220, .6); tags->writeDouble(230, .8);
        tags->writeString(2, fill ? "SOLID" : "LOCAL_PATTERN"); tags->writeInt16(71, fill);
        tags->writeInt32(91, 1); tags->writeInt32(92, 2);
        tags->writeInt16(72, 1); tags->writeInt16(73, 1); tags->writeInt32(93, 3);
        tags->writeDouble(10, 0); tags->writeDouble(20, 0); tags->writeDouble(42, .5);
        tags->writeDouble(10, 2); tags->writeDouble(20, 0); tags->writeDouble(42, 0);
        tags->writeDouble(10, 1); tags->writeDouble(20, 2); tags->writeDouble(42, 0);
        tags->writeInt32(97, 0); tags->writeInt16(76, fill ? 1 : 0);
        if (!fill) {
            tags->writeDouble(52, 22.5); tags->writeDouble(41, 1); tags->writeInt16(77, 0);
        }
        tags->writeInt16(73, 1); tags->writeInt16(78, fill ? 0 : 1);
        if (!fill) {
            tags->writeDouble(53, 30); tags->writeDouble(43, 0); tags->writeDouble(44, 0);
            tags->writeDouble(45, 0); tags->writeDouble(46, 2); tags->writeInt16(79, 2);
            tags->writeDouble(49, 1); tags->writeDouble(49, -1);
        }
        tags->writeInt16(63, 4); tags->writeDouble(11, .25); tags->writeDouble(21, -.5);
        tags->writeInt32(99, 0);
    }
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

bool mpolygonWireHeaderMatches(const std::filesystem::path& path, bool binary) {
    std::ifstream stream(path, std::ios::binary);
    if (binary) stream.seekg(22);
    std::unique_ptr<dxfReader> tags;
    if (binary) tags = std::make_unique<dxfReaderBinary>(&stream);
    else tags = std::make_unique<dxfReaderAscii>(&stream);
    bool inPolygon = false;
    int polygonCount = 0, versionCount = 0, fillCount = 0, code = 0;
    while (tags->readRec(&code)) {
        if (code == 0) {
            inPolygon = tags->getString() == "MPOLYGON";
            if (inPolygon) ++polygonCount;
        } else if (inPolygon && code == 70) {
            if (tags->getInt32() != 1) return false;
            ++versionCount;
        } else if (inPolygon && code == 71) {
            if (tags->getInt32() != polygonCount - 1) return false;
            ++fillCount;
        }
    }
    return polygonCount == 2 && versionCount == 2 && fillCount == 2;
}

bool verifyMPolygonHeaderFile(const std::filesystem::path& path, int polygonVersion = 1) {
    dx_data data;
    dx_iface reader;
    if (!reader.fileImport(path.string(), &data, false) || data.mBlock->ent.size() != 2)
        return false;
    int fill = 0;
    for (const auto* entity : data.mBlock->ent) {
        const auto* polygon = dynamic_cast<const DRW_MPolygon*>(entity);
        if (!polygon || polygon->dxfVersion != polygonVersion
            || polygon->solid != fill || polygon->associative != 0
            || polygon->color != 2 || polygon->fillColorAci != 4
            || polygon->basePoint.z != 5 || polygon->extPoint.x != 0
            || polygon->extPoint.y != .6 || polygon->extPoint.z != .8
            || polygon->annotatedBoundary != 1 || polygon->xDirX != .25 || polygon->xDirY != -.5
            || polygon->looplist.size() != 1 || polygon->looplist.front()->objlist.size() != 1)
            return false;
        const auto* polyline = dynamic_cast<const DRW_LWPolyline*>(polygon->looplist.front()->objlist.front().get());
        if (!polyline || polyline->flags != 1 || polyline->vertlist.size() != 3
            || polyline->vertlist[0]->x != 0 || polyline->vertlist[0]->y != 0 || polyline->vertlist[0]->bulge != .5
            || polyline->vertlist[1]->x != 2 || polyline->vertlist[1]->y != 0
            || polyline->vertlist[2]->x != 1 || polyline->vertlist[2]->y != 2)
            return false;
        if (!fill && (polygon->hpattern != 0 || polygon->angle != 22.5 / ARAD || polygon->scale != 1
            || polygon->patternLines.size() != 1 || polygon->patternLines.front().angle != 30.0 / ARAD
            || polygon->patternLines.front().offsetY != 2
            || polygon->patternLines.front().dashList != std::vector<double>{1, -1}))
            return false;
        ++fill;
    }
    return true;
}

bool writeMPolygonMetadataFile(const std::filesystem::path& path, bool binary) {
    dx_data source;
    auto polygon = makeMPolygonHeaderControl(1);
    polygon->pixelSize = .125;
    polygon->seedPoints = {DRW_Coord(.5, .25, 0), DRW_Coord(1, .75, 0)};
    const auto* original = polygon.get();
    source.mBlock->ent.push_back(polygon.release());
    dx_iface writer;
    return writer.fileExport(path.string(), DRW::AC1027, binary, &source, false)
        && original->pixelSize == .125 && original->seedPoints.size() == 2u
        && original->seedPoints[0].x == .5 && original->seedPoints[0].y == .25
        && original->seedPoints[1].x == 1 && original->seedPoints[1].y == .75;
}

bool verifyMPolygonMetadataFile(const std::filesystem::path& path) {
    dx_data source;
    dx_iface reader;
    if (!reader.fileImport(path.string(), &source, false) || source.mBlock->ent.size() != 1)
        return false;
    const auto* polygon = dynamic_cast<const DRW_MPolygon*>(source.mBlock->ent.front());
    return polygon && polygon->dxfVersion == 1 && polygon->solid == 1
        && polygon->pixelSize == .125 && polygon->basePoint.z == 5
        && polygon->extPoint.x == 0 && polygon->extPoint.y == .6 && polygon->extPoint.z == .8
        && polygon->seedPoints.size() == 2
        && polygon->seedPoints[0].x == .5 && polygon->seedPoints[0].y == .25 && polygon->seedPoints[0].z == 0
        && polygon->seedPoints[1].x == 1 && polygon->seedPoints[1].y == .75 && polygon->seedPoints[1].z == 0;
}

bool runDxfMPolygonMetadata(bool binary, const std::filesystem::path& directory, bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    const auto metadata = directory / ("libdxfrw-mpolygon-metadata-" + encoding + ".dxf");
    bool valid = writeMPolygonMetadataFile(metadata, binary) && verifyMPolygonMetadataFile(metadata);
    if (!valid) std::cerr << "MPOLYGON pixel/seed metadata lost " << encoding << '\n';
    std::error_code ec;
    if (!keepOutput) std::filesystem::remove(metadata, ec);
    // Preserve the metadata while checking that linked boundary handles follow
    // the writer's collision-safe handle remapping. This local round trip does
    // not qualify compatibility with external CAD applications.
    for (int variant = 0; variant != 2; ++variant) {
        auto polygon = makeMPolygonHeaderControl(1);
        polygon->pixelSize = .125;
        polygon->seedPoints = {DRW_Coord(.5, .25, 0), DRW_Coord(1, .75, 0)};
        if (variant == 0) {
            auto& loop = *polygon->looplist.front();
            loop.type = 1; loop.objlist.clear();
            const std::array<DRW_Coord, 3> corners {{{0, 0, 0}, {2, 0, 0}, {1, 2, 0}}};
            for (std::size_t i = 0; i != corners.size(); ++i) {
                auto edge = std::make_shared<DRW_Line>();
                edge->basePoint = corners[i]; edge->secPoint = corners[(i + 1) % corners.size()];
                loop.objlist.push_back(edge);
            }
            loop.update();
        } else {
            polygon->handle = 0xB1u;
            polygon->looplist.front()->m_boundaryHandles = {0xB0u};
        }
        dx_data source;
        if (variant == 1) {
            auto* boundary = new DRW_LWPolyline(*static_cast<DRW_LWPolyline*>(
                polygon->looplist.front()->objlist.front().get()));
            boundary->handle = 0xB0u;
            boundary->elevation = 5; boundary->extPoint = polygon->extPoint;
            source.mBlock->ent.push_back(boundary);
        }
        source.mBlock->ent.push_back(polygon.release());
        const auto output = directory / ("libdxfrw-mpolygon-boundary-metadata-" + encoding
            + "-" + std::to_string(variant) + ".dxf");
        dx_iface writer;
        dx_data imported;
        dx_iface reader;
        const bool exportOk = writer.fileExport(output.string(), DRW::AC1027,
                                                binary, &source, false);
        const bool importOk = exportOk
            && reader.fileImport(output.string(), &imported, false);
        bool retained = importOk
            && imported.mBlock->ent.size() == (variant == 0 ? 1u : 2u);
        const auto* decoded = retained ? dynamic_cast<const DRW_MPolygon*>(
            imported.mBlock->ent.back()) : nullptr;
        retained = retained && decoded && decoded->pixelSize == .125
            && decoded->seedPoints.size() == 2u && decoded->looplist.size() == 1u;
        if (retained) {
            const auto& loop = *decoded->looplist.front();
            retained = decoded->seedPoints[0].x == .5 && decoded->seedPoints[0].y == .25
                && decoded->seedPoints[1].x == 1 && decoded->seedPoints[1].y == .75;
            if (variant == 0) {
                // Closed LINE loops are intentionally projected to a
                // geometrically equivalent closed polyline for MPOLYGON.
                retained = retained && loop.type == 3 && loop.objlist.size() == 1u;
                const auto* polyline = retained
                    ? dynamic_cast<const DRW_LWPolyline*>(loop.objlist.front().get())
                    : nullptr;
                retained = retained && polyline && (polyline->flags & 1) != 0
                    && polyline->vertlist.size() == 3u
                    && polyline->vertlist[0] && polyline->vertlist[1]
                    && polyline->vertlist[2]
                    && polyline->vertlist[0]->x == 0 && polyline->vertlist[0]->y == 0
                    && polyline->vertlist[1]->x == 2 && polyline->vertlist[1]->y == 0
                    && polyline->vertlist[2]->x == 1 && polyline->vertlist[2]->y == 2;
            } else {
                const auto* importedBoundary = dynamic_cast<const DRW_LWPolyline*>(
                    imported.mBlock->ent.front());
                retained = retained && loop.type == 2 && importedBoundary
                    && loop.m_boundaryHandles.size() == 1u
                    && loop.m_boundaryHandles.front() == importedBoundary->handle;
            }
        }
        if (!retained) {
            std::cerr << "MPOLYGON boundary metadata " << variant
                      << " not retained " << encoding
                      << " (export=" << exportOk
                      << ", import=" << importOk
                      << ", entities=" << imported.mBlock->ent.size()
                      << ", polygon=" << (decoded != nullptr);
            if (decoded && !decoded->looplist.empty()) {
                const auto& failedLoop = *decoded->looplist.front();
                std::cerr << ", loopType=" << failedLoop.type
                          << ", boundaryHandles=";
                for (const std::uint32_t handle : failedLoop.m_boundaryHandles)
                    std::cerr << std::hex << handle << ',' << std::dec;
                std::cerr << ", seeds=" << decoded->seedPoints.size()
                          << ", pixel=" << decoded->pixelSize;
            }
            std::cerr << ")\n";
        }
        valid = retained && valid;
        if (!keepOutput) std::filesystem::remove(output, ec);
    }
    for (int invalid = 0; invalid != 2; ++invalid) {
        dx_data source;
        auto polygon = makeMPolygonHeaderControl(1);
        if (invalid == 0) polygon->pixelSize = std::numeric_limits<double>::quiet_NaN();
        else polygon->seedPoints = {DRW_Coord(0, std::numeric_limits<double>::infinity(), 0)};
        source.mBlock->ent.push_back(polygon.release());
        const auto output = directory / ("libdxfrw-mpolygon-metadata-rejected-" + encoding + ".dxf");
        const std::string sentinel = "prior MPOLYGON metadata destination\n";
        { std::ofstream previous(output, std::ios::binary | std::ios::trunc); previous << sentinel; }
        dx_iface writer;
        const bool rejected = !writer.fileExport(output.string(), DRW::AC1027, binary, &source, false);
        std::ifstream previous(output, std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(previous)), {});
        valid = rejected && bytes == sentinel && valid;
        previous.close();
        std::filesystem::remove(output, ec);
    }
    return valid;
}

bool runDxfMPolygonHeader(bool binary, const std::filesystem::path& directory, bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    const auto input = directory / ("libdxfrw-mpolygon-header-" + encoding + "-input.dxf");
    bool valid = writeMPolygonHeaderLiteral(input, binary) && verifyMPolygonHeaderFile(input);
    dx_data source;
    for (int fill : {0, 1}) source.mBlock->ent.push_back(makeMPolygonHeaderControl(fill).release());
    const auto output = directory / ("libdxfrw-mpolygon-header-" + encoding + "-output.dxf");
    dx_iface writer;
    valid = writer.fileExport(output.string(), DRW::AC1027, binary, &source, false)
        && mpolygonWireHeaderMatches(output, binary) && verifyMPolygonHeaderFile(output) && valid;
    std::error_code ec;
    struct ResetProbe : DRW_MPolygon {
        void resetMetadata() { resetDwgState(); }
    };
    for (int polygonVersion : {-1, 0, 2}) {
        const auto versionInput = directory / ("libdxfrw-mpolygon-version-" + encoding
            + "-" + std::to_string(polygonVersion) + ".dxf");
        valid = writeMPolygonHeaderLiteral(versionInput, binary, polygonVersion)
            && verifyMPolygonHeaderFile(versionInput, polygonVersion < 0 ? 1 : polygonVersion) && valid;
        std::filesystem::remove(versionInput, ec);
        if (polygonVersion < 0) continue; // Missing version retains the version-1 default.
        auto unknown = makeMPolygonHeaderControl(1);
        unknown->dxfVersion = polygonVersion;
        const DRW_MPolygon copied(*unknown);
        DRW_MPolygon assigned;
        assigned = copied;
        valid = copied.dxfVersion == polygonVersion && assigned.dxfVersion == polygonVersion
            && copied.solid == 1 && assigned.solid == 1 && copied.fillColorAci == 4
            && assigned.xDirX == .25 && assigned.annotatedBoundary == 1 && valid;
        ResetProbe reset;
        reset.DRW_MPolygon::operator=(copied);
        reset.resetMetadata();
        valid = reset.dxfVersion == 1 && reset.solid == 1 && reset.fillColorAci == 0
            && reset.xDirX == 0 && reset.xDirY == 0 && reset.annotatedBoundary == 0
            && reset.looplist.empty() && valid;
        dx_data unsupported;
        unsupported.mBlock->ent.push_back(unknown.release());
        const auto rejected = directory / ("libdxfrw-mpolygon-version-rejected-" + encoding + ".dxf");
        const std::string sentinel = "prior MPOLYGON version destination\n";
        { std::ofstream previous(rejected, std::ios::binary | std::ios::trunc); previous << sentinel; }
        dx_iface exporter;
        const bool written = exporter.fileExport(rejected.string(), DRW::AC1027, binary, &unsupported, false);
        std::ifstream previous(rejected, std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(previous)), {});
        valid = !written && bytes == sentinel && valid;
        std::filesystem::remove(rejected, ec);
    }
    if (!keepOutput) {
        std::filesystem::remove(input, ec); std::filesystem::remove(output, ec);
    }
    return valid;
}

// Runtime-authored HATCH controls. Variants 0..7 are valid, 8..14 malformed.
// Explicit whole-zero tangents retain the existing absent/default policy;
// individual zero components must remain usable in otherwise nonzero vectors.
std::unique_ptr<DRW_Hatch> makeHatchTangentControl(int variant) {
    auto hatch = std::make_unique<DRW_Hatch>();
    hatch->name = "SOLID";
    hatch->solid = 1;
    hatch->basePoint.z = 5;
    hatch->extPoint = DRW_Coord(0, .6, .8);
    auto loop = std::make_shared<DRW_HatchLoop>(1);
    const int splineCount = variant == 5 ? 2 : 1;
    for (int i = 0; i != splineCount; ++i) {
        auto spline = std::make_shared<DRW_Spline>();
        spline->degree = 2;
        spline->flags = 4; // Rational with omitted, implicitly unit weights.
        spline->knotslist = {0, 0, 0, 1, 1, 1};
        spline->controllist = {
            std::make_shared<DRW_Coord>(2 * i, 0, 0),
            std::make_shared<DRW_Coord>(2 * i + 1, 1, 0),
            std::make_shared<DRW_Coord>(variant == 6 ? 0 : 2 * i + 2, 0, 0)};
        if (variant == 4 || i == 1)
            spline->fitlist.push_back(std::make_shared<DRW_Coord>(2 * i, 0, 0));
        if (variant != 1 && variant != 3 && variant != 7)
            spline->tgStart = DRW_Coord(variant == 2 || i == 1 ? 0 : 2,
                                       i == 1 ? 7 : 3, 0);
        if (variant != 1 && variant != 2 && variant != 7)
            spline->tgEnd = DRW_Coord(i == 1 ? -2 : 4,
                                     variant == 3 || i == 1 ? 0 : 5, 0);
        loop->objlist.push_back(spline);
    }
    if (variant == 6) {
        // Native count/routing control only: 7R owns export remapping and
        // association closure. This vector is never used for API/CLI export.
        loop->m_boundaryHandles = {0xB0u};
    } else {
        auto line = std::make_shared<DRW_Line>();
        line->basePoint = DRW_Coord(2 * splineCount, 0, 0);
        line->secPoint = DRW_Coord(0, 0, 0);
        loop->objlist.push_back(line);
    }
    loop->update();
    hatch->appendLoop(loop);
    return hatch;
}

bool matchesHatchTangentControl(const DRW_Hatch& hatch, int variant) {
    const auto expected = makeHatchTangentControl(variant);
    const auto samePoint = [](const DRW_Coord& a, const DRW_Coord& b) {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    };
    if (!samePoint(hatch.basePoint, expected->basePoint)
        || !samePoint(hatch.extPoint, expected->extPoint)
        || hatch.looplist.size() != 1 || !hatch.looplist.front())
        return false;
    const auto& actualLoop = *hatch.looplist.front();
    const auto& expectedLoop = *expected->looplist.front();
    if (actualLoop.type != expectedLoop.type
        || actualLoop.m_boundaryHandles != expectedLoop.m_boundaryHandles
        || actualLoop.objlist.size() != expectedLoop.objlist.size())
        return false;
    for (std::size_t i = 0; i != actualLoop.objlist.size(); ++i) {
        const auto* spline = dynamic_cast<const DRW_Spline*>(actualLoop.objlist[i].get());
        const auto* wanted = dynamic_cast<const DRW_Spline*>(expectedLoop.objlist[i].get());
        if (wanted) {
            if (!spline || spline->degree != wanted->degree || spline->flags != wanted->flags
                || spline->knotslist != wanted->knotslist || !spline->weightlist.empty()
                || !samePoint(spline->tgStart, wanted->tgStart)
                || !samePoint(spline->tgEnd, wanted->tgEnd)
                || spline->controllist.size() != wanted->controllist.size()
                || spline->fitlist.size() != wanted->fitlist.size())
                return false;
            for (std::size_t p = 0; p != spline->controllist.size(); ++p)
                if (!spline->controllist[p]
                    || !samePoint(*spline->controllist[p], *wanted->controllist[p]))
                    return false;
            for (std::size_t p = 0; p != spline->fitlist.size(); ++p)
                if (!spline->fitlist[p] || !samePoint(*spline->fitlist[p], *wanted->fitlist[p]))
                    return false;
        } else {
            const auto* line = dynamic_cast<const DRW_Line*>(actualLoop.objlist[i].get());
            const auto* expectedLine = dynamic_cast<const DRW_Line*>(expectedLoop.objlist[i].get());
            if (!line || !expectedLine || !samePoint(line->basePoint, expectedLine->basePoint)
                || !samePoint(line->secPoint, expectedLine->secPoint))
                return false;
        }
    }
    return true;
}

class CommonObjectBodyProbe final : public DRW_Dictionary {
public:
    bool parseCommon(DRW::Version version, dwgBuffer* body,
                     dwgBuffer* strings, std::uint32_t bodyBitSize) {
        return DRW_TableEntry::parseDwg(version, body, strings, bodyBitSize);
    }
    bool parseCommonHandles(DRW::Version version, dwgBuffer* body) {
        return DRW_TableEntry::parseDwgCommonHandleData(
            version, body, false, false);
    }
    std::uint32_t objectDataBitSize() const { return objSize; }
};

class MLineStyleBodyProbe final : public DRW_MLineStyle {
public:
    using DRW_MLineStyle::parseDwg;
};

class FieldBodyProbe final : public DRW_Field {
public:
    using DRW_Field::parseDwg;
};

class FieldListBodyProbe final : public DRW_FieldList {
public:
    using DRW_FieldList::parseDwg;
};

class EvaluationGraphBodyProbe final : public DRW_EvaluationGraph {
public:
    using DRW_EvaluationGraph::parseDwg;
};

class DimensionAssociationBodyProbe final : public DRW_DimensionAssociation {
public:
    using DRW_DimensionAssociation::parseDwg;
};

class LayoutBodyProbe final : public DRW_Layout {
public:
    using DRW_Layout::parseDwg;
};

class DbColorBodyProbe final : public DRW_DbColor {
public:
    using DRW_DbColor::parseDwg;
    using DRW_DbColor::encodeDwg;
};

class XRecordBodyProbe final : public DRW_XRecord {
public:
    using DRW_XRecord::parseDwg;
};

class DictionaryVarBodyProbe final : public DRW_DictionaryVar {
public:
    using DRW_DictionaryVar::parseDwg;
};

class VbaProjectBodyProbe final : public DRW_VbaProject {
public:
    using DRW_VbaProject::parseDwg;
};

class BlockRepresentationBodyProbe final
    : public DRW_BlockRepresentationData {
public:
    using DRW_BlockRepresentationData::parseDwg;
};

class GroupBodyProbe final : public DRW_Group {
public:
    using DRW_Group::parseDwg;
};

class DictionaryBodyProbe final : public DRW_Dictionary {
public:
    using DRW_Dictionary::parseDwg;
};

class VxControlBodyProbe final : public DRW_VxControl {
public:
    using DRW_VxControl::parseDwg;
};

class VxTableRecordBodyProbe final : public DRW_VxTableRecord {
public:
    using DRW_VxTableRecord::parseDwg;
};

class TvDevicePropertiesBodyProbe final : public DRW_TvDeviceProperties {
public:
    using DRW_TvDeviceProperties::parseDwg;
};

class PointPathBodyProbe final : public DRW_PointPath {
public:
    using DRW_PointPath::parseDwg;
};

class PartialViewingIndexBodyProbe final : public DRW_PartialViewingIndex {
public:
    using DRW_PartialViewingIndex::parseDwg;
};

class CurvePathBodyProbe final : public DRW_CurvePath {
public:
    using DRW_CurvePath::parseDwg;
};

class PlotSettingsBodyProbe final : public DRW_PlotSettings {
public:
    using DRW_PlotSettings::parseDwg;
};

class UnderlayDefinitionBodyProbe final : public DRW_UnderlayDefinition {
public:
    using DRW_UnderlayDefinition::parseDwg;
};

class MaterialBodyProbe final : public DRW_Material {
public:
    using DRW_Material::parseDwg;
};

class VisualStyleBodyProbe final : public DRW_VisualStyle {
public:
    using DRW_VisualStyle::parseDwg;
};

class RenderSettingsBodyProbe final : public DRW_RenderSettings {
public:
    using DRW_RenderSettings::parseDwg;
    using DRW_RenderSettings::encodeDwg;
};

// Reproduce the old R2018 writer's revision 2 plus flag, without teaching
// the production writer to emit that historical layout again.
bool historicalRenderFlag(const DRW_RenderSettings& source) {
    RenderSettingsBodyProbe probe;
    static_cast<DRW_RenderSettings&>(probe) = source;
    probe.m_classVersion = probe.m_longs[0] = 2;
    probe.m_hasPredefinedPresent = probe.m_hasPredefined = true;
    const auto version = DRW::AC1032;
    dwgBufferW body, strings, handles;
    body.putObjType(version, source.m_kind == DRW_RenderSettings::Settings
                    ? DRW_RenderSettings::kDwgClassNumSettings : DRW_RenderSettings::kDwgClassNumMentalRay);
    putObliqueHandle(body, 0, source.handle);
    body.putBitShort(0); body.putBitLong(0); body.putBit(0); body.putBit(0);
    const auto revision = body.bitCount() + 2u; // BL short form, after the prefix
    const std::uint8_t oldRevision = 2;
    ObliqueLiteralFrame frame;
    if (!probe.encodeDwg(version, &body, &strings, &handles)
        || !body.patchRawBytesAtBit(revision, &oldRevision, 1)
        || !finishObliqueLiteral(version, body, strings, handles, 0, frame))
        return false;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    return probe.parseDwg(version, &input, frame.handleBits) && probe.m_classVersion == 1
        && probe.m_hasPredefinedPresent && probe.m_hasPredefined
        && probe.m_name == source.m_name && probe.parentHandle == source.parentHandle
        && probe.m_doubles == source.m_doubles;
}

class WipeoutVariablesBodyProbe final : public DRW_WipeoutVariables {
public:
    using DRW_WipeoutVariables::parseDwg;
};

class RasterVariablesBodyProbe final : public DRW_RasterVariables {
public:
    using DRW_RasterVariables::parseDwg;
};

class BackgroundBodyProbe final : public DRW_Background {
public:
    using DRW_Background::parseDwg;
};

class MotionPathBodyProbe final : public DRW_MotionPath {
public:
    using DRW_MotionPath::parseDwg;
};

class SunStudyBodyProbe final : public DRW_SunStudy {
public:
    using DRW_SunStudy::parseDwg;
};

class SunBodyProbe final : public DRW_Sun {
public:
    using DRW_Sun::parseDwg;
};

class NavisworksModelDefBodyProbe final : public DRW_NavisworksModelDef {
public:
    using DRW_NavisworksModelDef::parseDwg;
};

class SectionManagerBodyProbe final : public DRW_Section {
public:
    using DRW_Section::parseDwg;
};

class SectionSettingsBodyProbe final : public DRW_Section {
public:
    using DRW_Section::parseDwg;
};

class PointCloudColorMapBodyProbe final : public DRW_PointCloudColorMap {
public:
    using DRW_PointCloudColorMap::parseDwg;
};

class PointCloudDefinitionBodyProbe final : public DRW_PointCloudDef {
public:
    using DRW_PointCloudDef::parseDwg;
};

class MLeaderStyleBodyProbe final : public DRW_MLeaderStyle {
public:
    using DRW_MLeaderStyle::parseDwg;
};

class SpatialFilterBodyProbe final : public DRW_SpatialFilter {
public:
    using DRW_SpatialFilter::parseDwg;
};

class IdBufferBodyProbe final : public DRW_IDBuffer {
public:
    using DRW_IDBuffer::parseDwg;
};

class LayerIndexBodyProbe final : public DRW_LayerIndex {
public:
    using DRW_LayerIndex::parseDwg;
};

class SpatialIndexBodyProbe final : public DRW_SpatialIndex {
public:
    using DRW_SpatialIndex::parseDwg;
};

class LightListBodyProbe final : public DRW_LightList {
public:
    using DRW_LightList::parseDwg;
};

class GeoDataBodyProbe final : public DRW_GeoData {
public:
    using DRW_GeoData::parseDwg;
};

class TableStyleBodyProbe final : public DRW_TableStyle {
public:
    using DRW_TableStyle::parseDwg;
};

class CsacDocumentOptionsBodyProbe final : public DRW_CsacDocumentOptions {
public:
    using DRW_CsacDocumentOptions::parseDwg;
};

class DictionaryWithDefaultBodyProbe final
    : public DRW_DictionaryWithDefault {
public:
    using DRW_DictionaryWithDefault::parseDwg;
};

class LayerFilterBodyProbe final : public DRW_LayerFilter {
public:
    using DRW_LayerFilter::parseDwg;
};

class GeoMapImageBodyProbe final : public DRW_GeoMapImage {
public:
    using DRW_GeoMapImage::parseDwg;
};

class ProxyObjectBodyProbe final : public DRW_ProxyObject {
public:
    using DRW_ProxyObject::parseDwg;
};
}
