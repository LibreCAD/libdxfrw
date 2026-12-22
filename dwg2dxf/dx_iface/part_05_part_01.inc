namespace {

void retainSunStudy(dx_data* data, const DRW_SunStudy& study) noexcept {
    if (data == nullptr || data->sunStudyCaptureFailed)
        return;
    if (data->sunStudyRetainedRecords
        >= dx_iface::SunStudyCaptureMaxRecords) {
        data->sunStudyCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateSunStudyTypedRetainedBytes(study, estimatedBytes)
        || estimatedBytes > dx_iface::SunStudyCaptureMaxRetainedBytes
                - dx_iface::SunStudyListNodeBytes
        || data->sunStudyRetainedBytes
            > dx_iface::SunStudyCaptureMaxRetainedBytes
        || estimatedBytes + dx_iface::SunStudyListNodeBytes
            > dx_iface::SunStudyCaptureMaxRetainedBytes
                - data->sunStudyRetainedBytes) {
        data->sunStudyCaptureFailed = true;
        return;
    }

    estimatedBytes += dx_iface::SunStudyListNodeBytes;
    try {
        data->sunStudies.push_back(study);
        ++data->sunStudyRetainedRecords;
        data->sunStudyRetainedBytes += estimatedBytes;
    } catch (...) {
        data->sunStudyCaptureFailed = true;
    }
}

bool estimateLightListRetainedBytes(
        const DRW_LightList& lightList, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_LightList);
    if (lightList.m_lightCount > DRW_LightList::kMaxLightCount
        || lightList.m_lights.size() > DRW_LightList::kMaxLightCount
        || !addTableEntryRetainedBytes(lightList, estimate)
        || !addVectorPayloadBytes(lightList.m_lights, estimate))
        return false;
    for (const DRW_LightListEntry& light : lightList.m_lights) {
        if (!addStringPayloadBytes(light.m_name, estimate))
            return false;
    }
    return true;
}

void retainLightList(dx_data* data, const DRW_LightList& lightList) noexcept {
    if (data == nullptr || data->lightListCaptureFailed)
        return;
    if (data->lightListRetainedRecords
        >= dx_iface::LightListCaptureMaxRecords
        || data->lightListRetainedItems
            > dx_iface::LightListCaptureMaxItems
        || lightList.m_lights.size()
            > dx_iface::LightListCaptureMaxItems
                - data->lightListRetainedItems) {
        data->lightListCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateLightListRetainedBytes(lightList, estimatedBytes)
        || estimatedBytes > dx_iface::LightListCaptureMaxRetainedBytes
                - dx_iface::LightListNodeBytes
        || data->lightListRetainedBytes
            > dx_iface::LightListCaptureMaxRetainedBytes
        || estimatedBytes + dx_iface::LightListNodeBytes
            > dx_iface::LightListCaptureMaxRetainedBytes
                - data->lightListRetainedBytes) {
        data->lightListCaptureFailed = true;
        return;
    }

    estimatedBytes += dx_iface::LightListNodeBytes;
    try {
        data->lightLists.push_back(lightList);
        ++data->lightListRetainedRecords;
        data->lightListRetainedItems += lightList.m_lights.size();
        data->lightListRetainedBytes += estimatedBytes;
    } catch (...) {
        data->lightListCaptureFailed = true;
    }
}

bool estimateGeoMapImageRetainedBytes(
        const DRW_GeoMapImage& image, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_GeoMapImage);
    return addTableEntryRetainedBytes(image, estimate);
}

void retainGeoMapImage(dx_data* data, const DRW_GeoMapImage& image) noexcept {
    if (data == nullptr || data->geoMapImageCaptureFailed)
        return;
    if (data->geoMapImageRetainedRecords
        >= dx_iface::GeoMapImageCaptureMaxRecords) {
        data->geoMapImageCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateGeoMapImageRetainedBytes(image, estimatedBytes)
        || estimatedBytes > dx_iface::GeoMapImageCaptureMaxRetainedBytes
                - dx_iface::GeoMapImageListNodeBytes
        || data->geoMapImageRetainedBytes
            > dx_iface::GeoMapImageCaptureMaxRetainedBytes
        || estimatedBytes + dx_iface::GeoMapImageListNodeBytes
            > dx_iface::GeoMapImageCaptureMaxRetainedBytes
                - data->geoMapImageRetainedBytes) {
        data->geoMapImageCaptureFailed = true;
        return;
    }

    estimatedBytes += dx_iface::GeoMapImageListNodeBytes;
    try {
        data->geoMapImages.push_back(image);
        ++data->geoMapImageRetainedRecords;
        data->geoMapImageRetainedBytes += estimatedBytes;
    } catch (...) {
        data->geoMapImageCaptureFailed = true;
    }
}

template <typename T>
bool addNestedVectorPayloadBytes(
        const std::vector<std::vector<T>>& values,
        std::size_t& total) noexcept {
    if (!addAssociativeSlotBytes(values.size(), sizeof(std::vector<T>), total))
        return false;
    for (const std::vector<T>& inner : values) {
        if (!addVectorPayloadBytes(inner, total))
            return false;
    }
    return true;
}

bool addNestedStringVectorPayloadBytes(
        const std::vector<std::vector<UTF8STRING>>& values,
        std::size_t& total) noexcept {
    if (!addAssociativeSlotBytes(
            values.size(), sizeof(std::vector<UTF8STRING>), total))
        return false;
    for (const std::vector<UTF8STRING>& inner : values) {
        if (!addStringVectorPayloadBytes(inner, total))
            return false;
    }
    return true;
}

bool addEntityCommonRetainedBytes(
        const DRW_Entity& entity, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(entity.layer, estimate)
        || !addStringPayloadBytes(entity.lineType, estimate)
        || !addStringPayloadBytes(entity.proxyGraphics, estimate)
        || !addStringPayloadBytes(entity.colorName, estimate)
        || !addStringPayloadBytes(entity.dataStorageHandleKey, estimate)
        || !addStringPayloadBytes(
                entity.dataStoragePayloadMarkerSection, estimate)
        || !addStringPayloadBytes(
                entity.proxyGraphicsProvenance().sourceCodePage, estimate)
        || !addVectorPayloadBytes(entity.reactorHandles, estimate)
        || !addVectorPayloadBytes(entity.pendingAppIdResolutions, estimate)
        || !addVectorPayloadBytes(entity.pendingLayerRefResolutions, estimate)
        || !addVectorPayloadBytes(entity.dataStorageData, estimate)
        || !addVectorPayloadBytes(entity.extData, estimate))
        return false;

    for (const auto& value : entity.extData) {
        if (!estimateTableEntryVariantBytes(value.get(), estimate))
            return false;
    }

    if (!addAssociativeSlotBytes(entity.appData.size(),
            sizeof(std::list<DRW_Variant>) + 2u * sizeof(void*), estimate))
        return false;
    for (const auto& group : entity.appData) {
        if (!addAssociativeSlotBytes(group.size(),
                sizeof(DRW_Variant) + 2u * sizeof(void*), estimate))
            return false;
        for (const DRW_Variant& value : group) {
            if (!estimateTableEntryVariantBytes(&value, estimate))
                return false;
        }
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addAcisWireframeRetainedBytes(
        const DRW_AcisBrep& brep, std::size_t& estimate) noexcept {
    if (!addVectorPayloadBytes(brep.vertices, estimate)
        || !addVectorPayloadBytes(brep.edges, estimate)
        || !addVectorPayloadBytes(brep.faces, estimate)
        || !addStringVectorPayloadBytes(brep.diagnostics, estimate))
        return false;
    for (const DRW_AcisEdge& edge : brep.edges) {
        if (!addVectorPayloadBytes(edge.controlPoints, estimate))
            return false;
    }
    for (const DRW_AcisFace& face : brep.faces) {
        if (!addVectorPayloadBytes(face.loops, estimate))
            return false;
    }
    return true;
}

bool addModelerGeometryRetainedBytes(
        const DRW_ModelerGeometry& modeler,
        std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(modeler.m_dxfModelerUid, estimate)
        || !addVectorPayloadBytes(modeler.m_rawBytes, estimate)
        || !addVectorPayloadBytes(modeler.m_dwgAcisPayload, estimate)
        || !addVectorPayloadBytes(modeler.m_dxfPayloadChunks, estimate)
        || !addVectorPayloadBytes(modeler.m_payloadRanges, estimate)
        || !addAcisWireframeRetainedBytes(modeler.m_wireframe, estimate))
        return false;
    for (const DRW_ModelerPayloadRange& range : modeler.m_payloadRanges) {
        if (!addStringPayloadBytes(range.m_markerText, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addSurfaceRetainedBytes(
        const DRW_Surface& surface, std::size_t& estimate) noexcept {
    if (!addVectorPayloadBytes(surface.rawAcisData, estimate)
        || !addVectorPayloadBytes(surface.dxfPayloadChunks, estimate)
        || !addVectorPayloadBytes(surface.crossSectionHandles, estimate)
        || !addVectorPayloadBytes(surface.guideCurveHandles, estimate)
        || !addAcisWireframeRetainedBytes(surface.m_wireframe, estimate))
        return false;
    if (const auto* extruded =
            dynamic_cast<const DRW_ExtrudedSurface*>(&surface)) {
        if (!addVectorPayloadBytes(extruded->dxfBinaryData, estimate))
            return false;
    } else if (const auto* revolved =
            dynamic_cast<const DRW_RevolvedSurface*>(&surface)) {
        if (!addVectorPayloadBytes(revolved->dxfBinaryData, estimate))
            return false;
    } else if (const auto* swept =
            dynamic_cast<const DRW_SweptSurface*>(&surface)) {
        if (!addVectorPayloadBytes(swept->sweepData, estimate)
            || !addVectorPayloadBytes(swept->pathData, estimate))
            return false;
    } else if (const auto* lofted =
            dynamic_cast<const DRW_LoftedSurface*>(&surface)) {
        if (!addVectorPayloadBytes(lofted->dxfReferenceData, estimate))
            return false;
        for (const DRW_Variant& value : lofted->dxfReferenceData) {
            if (!estimateTableEntryVariantBytes(&value, estimate))
                return false;
        }
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addMeshRetainedBytes(
        const DRW_Mesh& mesh, std::size_t& estimate) noexcept {
    if (!addVectorPayloadBytes(mesh.subdivVertices, estimate)
        || !addVectorPayloadBytes(mesh.vertices, estimate)
        || !addNestedVectorPayloadBytes(mesh.faces, estimate)
        || !addVectorPayloadBytes(mesh.edges, estimate)
        || !addVectorPayloadBytes(mesh.creases, estimate)
        || !addVectorPayloadBytes(mesh.propertyOverrides, estimate))
        return false;
    for (const DRW_MeshPropertyOverride& overrideValue :
            mesh.propertyOverrides) {
        if (!addVectorPayloadBytes(
                overrideValue.propertyTypes, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addImageRetainedBytes(
        const DRW_Image& image, std::size_t& estimate) noexcept {
    return addVectorPayloadBytes(image.clipPath, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addViewportRetainedBytes(
        const DRW_Viewport& viewport, std::size_t& estimate) noexcept {
    return addStringPayloadBytes(viewport.styleSheet, estimate)
        && addStringPayloadBytes(viewport.ambientColorName, estimate)
        && addVectorPayloadBytes(viewport.frozenLayerHandles, estimate)
        && addVectorPayloadBytes(viewport.layerOverrideReferences, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addSplineRetainedBytes(
        const DRW_Spline& spline, std::size_t& estimate) noexcept {
    if (!addVectorPayloadBytes(spline.knotslist, estimate)
        || !addVectorPayloadBytes(spline.weightlist, estimate)
        || !addVectorPayloadBytes(spline.controllist, estimate)
        || !addVectorPayloadBytes(spline.fitlist, estimate))
        return false;
    for (const auto& point : spline.controllist) {
        if (point != nullptr
            && !addAssociativeRetainedBytes(sizeof(DRW_Coord), estimate))
            return false;
    }
    for (const auto& point : spline.fitlist) {
        if (point != nullptr
            && !addAssociativeRetainedBytes(sizeof(DRW_Coord), estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addLWPolylineRetainedBytes(
        const DRW_LWPolyline& polyline, std::size_t& estimate) noexcept {
    if (!addVectorPayloadBytes(polyline.vertlist, estimate))
        return false;
    for (const auto& vertex : polyline.vertlist) {
        if (vertex != nullptr
            && !addAssociativeRetainedBytes(sizeof(DRW_Vertex2D), estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addPolylineRetainedBytes(
        const DRW_Polyline& polyline, std::size_t& estimate) noexcept {
    if (!addVectorPayloadBytes(polyline.vertlist, estimate)
        || !addAssociativeSlotBytes(polyline.dwgHandleListSize(),
                sizeof(std::uint32_t) + 2u * sizeof(void*), estimate))
        return false;
    for (const auto& vertex : polyline.vertlist) {
        if (vertex == nullptr)
            continue;
        if (!addAssociativeRetainedBytes(sizeof(DRW_Vertex), estimate)
            || !addEntityCommonRetainedBytes(*vertex, estimate))
            return false;
    }
    if (polyline.seqEndEntity != nullptr) {
        if (!addAssociativeRetainedBytes(sizeof(DRW_SeqEnd), estimate)
            || !addEntityCommonRetainedBytes(
                    *polyline.seqEndEntity, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addMLineRetainedBytes(
        const DRW_MLine& mline, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(mline.styleName, estimate)
        || !addVectorPayloadBytes(mline.vertlist, estimate))
        return false;
    for (const DRW_MLineVertex& vertex : mline.vertlist) {
        if (!addNestedVectorPayloadBytes(vertex.segParms, estimate)
            || !addNestedVectorPayloadBytes(
                    vertex.areaFillParms, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addHatchBoundaryEntityRetainedBytes(
        const DRW_Entity& entity, std::size_t& estimate) noexcept {
    if (const auto* spline = dynamic_cast<const DRW_Spline*>(&entity)) {
        return addAssociativeRetainedBytes(sizeof(DRW_Spline), estimate)
            && addEntityCommonRetainedBytes(*spline, estimate)
            && addSplineRetainedBytes(*spline, estimate);
    }
    if (const auto* polyline =
            dynamic_cast<const DRW_LWPolyline*>(&entity)) {
        return addAssociativeRetainedBytes(sizeof(DRW_LWPolyline), estimate)
            && addEntityCommonRetainedBytes(*polyline, estimate)
            && addLWPolylineRetainedBytes(*polyline, estimate);
    }
    if (const auto* arc = dynamic_cast<const DRW_Arc*>(&entity)) {
        return addAssociativeRetainedBytes(sizeof(DRW_Arc), estimate)
            && addEntityCommonRetainedBytes(*arc, estimate);
    }
    if (const auto* ellipse = dynamic_cast<const DRW_Ellipse*>(&entity)) {
        return addAssociativeRetainedBytes(sizeof(DRW_Ellipse), estimate)
            && addEntityCommonRetainedBytes(*ellipse, estimate);
    }
    if (const auto* line = dynamic_cast<const DRW_Line*>(&entity)) {
        return addAssociativeRetainedBytes(sizeof(DRW_Line), estimate)
            && addEntityCommonRetainedBytes(*line, estimate);
    }
    return false;
}

bool addHatchRetainedBytes(
        const DRW_Hatch& hatch, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(hatch.name, estimate)
        || !addStringPayloadBytes(hatch.gradName, estimate)
        || !addVectorPayloadBytes(hatch.patternLines, estimate)
        || !addVectorPayloadBytes(hatch.looplist, estimate)
        || !addVectorPayloadBytes(hatch.gradColors, estimate)
        || !addVectorPayloadBytes(hatch.seedPoints, estimate))
        return false;
    for (const DRW_Hatch::PatternLine& line : hatch.patternLines) {
        if (!addVectorPayloadBytes(line.dashList, estimate))
            return false;
    }
    for (const DRW_Hatch::GradientStop& stop : hatch.gradColors) {
        if (!addStringPayloadBytes(stop.colorName, estimate)
            || !addStringPayloadBytes(stop.colorBookName, estimate))
            return false;
    }
    for (const auto& loop : hatch.looplist) {
        if (loop == nullptr)
            continue;
        if (!addAssociativeRetainedBytes(sizeof(DRW_HatchLoop), estimate)
            || !addVectorPayloadBytes(loop->objlist, estimate)
            || !addVectorPayloadBytes(loop->m_boundaryHandles, estimate))
            return false;
        for (const auto& entity : loop->objlist) {
            if (entity == nullptr
                || !addHatchBoundaryEntityRetainedBytes(*entity, estimate))
                return false;
        }
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addMPolygonRetainedBytes(
        const DRW_MPolygon& polygon, std::size_t& estimate) noexcept {
    return addStringPayloadBytes(polygon.fillColorName, estimate)
        && addStringPayloadBytes(polygon.fillColorBookName, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addMTextRetainedBytes(
        const DRW_MText& mtext, std::size_t& estimate) noexcept {
    return addStringPayloadBytes(mtext.m_backgroundColorName, estimate)
        && addVectorPayloadBytes(mtext.m_r2018ColumnHeights, estimate)
        && addVectorPayloadBytes(mtext.m_r2018AnnotativeData, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addArcAlignedTextRetainedBytes(
        const DRW_ArcAlignedText& text, std::size_t& estimate) noexcept {
    return addStringPayloadBytes(text.m_textSize, estimate)
        && addStringPayloadBytes(text.m_xScale, estimate)
        && addStringPayloadBytes(text.m_charSpacing, estimate)
        && addStringPayloadBytes(text.m_offsetFromArc, estimate)
        && addStringPayloadBytes(text.m_rightOffset, estimate)
        && addStringPayloadBytes(text.m_leftOffset, estimate)
        && addStringPayloadBytes(text.m_fontName, estimate)
        && addStringPayloadBytes(text.m_bigFontName, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addTextRetainedBytes(
        const DRW_Text& text, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(text.text, estimate)
        || !addStringPayloadBytes(text.style, estimate))
        return false;
    if (const auto* mtext = dynamic_cast<const DRW_MText*>(&text)) {
        if (!addMTextRetainedBytes(*mtext, estimate))
            return false;
    }
    if (const auto* columns = dynamic_cast<const DRW_MTextLegacyColumns*>(&text)) {
        if (columns->columnSource
            && (!addAssociativeRetainedBytes(sizeof(DRW_MTextLegacyColumns::Source), estimate)
                || !addVectorPayloadBytes(columns->columnSource->groups, estimate)))
            return false;
    }
    if (const auto* arcText =
            dynamic_cast<const DRW_ArcAlignedText*>(&text)) {
        if (!addArcAlignedTextRetainedBytes(*arcText, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addToleranceRetainedBytes(
        const DRW_Tolerance& tolerance, std::size_t& estimate) noexcept {
    return addStringPayloadBytes(tolerance.text, estimate)
        && addStringPayloadBytes(tolerance.dimStyleName, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addGeoPositionMarkerRetainedBytes(
        const DRW_GeoPositionMarker& marker,
        std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(marker.m_notes, estimate))
        return false;
    if (marker.mtext != nullptr) {
        // The callback copy owns a separate embedded MTEXT object, including
        // its common entity payload as well as text-specific storage.
        if (!addAssociativeRetainedBytes(sizeof(DRW_MText), estimate)
            || !addEntityCommonRetainedBytes(*marker.mtext, estimate)
            || !addTextRetainedBytes(*marker.mtext, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addSectionObjectRetainedBytes(
        const DRW_SectionObject& section,
        std::size_t& estimate) noexcept {
    return section.m_verts.size() <= DRW_SectionObject::kMaxVertices
        && section.m_blVerts.size() <= DRW_SectionObject::kMaxVertices
        && addStringPayloadBytes(section.m_name, estimate)
        && addVectorPayloadBytes(section.m_verts, estimate)
        && addVectorPayloadBytes(section.m_blVerts, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool estimateSectionRetainedBytes(
        const DRW_Section& section, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_Section);
    if (section.m_sectionHandles.size()
            > static_cast<std::size_t>(DRW_Section::kMaxSectionCount)
        || section.m_types.size()
            > static_cast<std::size_t>(DRW_Section::kMaxSectionTypeCount)
        || section.dwgRawData().size()
            > DRW::kMaxDxfBinaryPayloadBytes
        || !addTableEntryRetainedBytes(section, estimate)
        || !addVectorPayloadBytes(section.m_sectionHandles, estimate)
        || !addStringPayloadBytes(section.m_destinationFile, estimate)
        || !addVectorPayloadBytes(section.m_types, estimate)
        || !addVectorPayloadBytes(section.dwgRawData(), estimate))
        return false;

    for (const DRW_SectionTypeSettings& type : section.m_types) {
        if (type.m_sourceHandles.size()
                > static_cast<std::size_t>(DRW_Section::kMaxSectionSourceCount)
            || type.m_geometry.size()
                > static_cast<std::size_t>(DRW_Section::kMaxSectionGeometryCount)
            || !addVectorPayloadBytes(type.m_sourceHandles, estimate)
            || !addStringPayloadBytes(type.m_destinationFile, estimate)
            || !addVectorPayloadBytes(type.m_geometry, estimate))
            return false;
        for (const DRW_SectionGeometrySettings& geometry : type.m_geometry) {
            if (!addStringPayloadBytes(geometry.m_layer, estimate)
                || !addStringPayloadBytes(geometry.m_lineType, estimate)
                || !addStringPayloadBytes(geometry.m_plotStyle, estimate)
                || !addStringPayloadBytes(geometry.m_hatchPattern, estimate)
                || !addStringPayloadBytes(geometry.m_colorName, estimate)
                || !addStringPayloadBytes(geometry.m_colorBookName, estimate))
                return false;
        }
    }
    return estimate <= dx_iface::SectionCaptureMaxRetainedBytes;
}

bool addOle2FrameRetainedBytes(
        const DRW_Ole2Frame& frame, std::size_t& estimate) noexcept {
    return frame.m_payloadBytes.size() <= DRW_Ole2Frame::kMaxOlePayloadBytes
        && addStringPayloadBytes(frame.m_oleClient, estimate)
        && addVectorPayloadBytes(frame.m_rawBytes, estimate)
        && addVectorPayloadBytes(frame.m_payloadBytes, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addOleFrameRetainedBytes(
        const DRW_OleFrame& frame, std::size_t& estimate) noexcept {
    return frame.m_payloadBytes.size() <= DRW_OleFrame::kMaxOlePayloadBytes
        && addVectorPayloadBytes(frame.m_rawBytes, estimate)
        && addVectorPayloadBytes(frame.m_payloadBytes, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addShapeRetainedBytes(
        const DRW_Shape& shape, std::size_t& estimate) noexcept {
    return addStringPayloadBytes(shape.m_styleName, estimate)
        && addVectorPayloadBytes(shape.m_rawBytes, estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addAttributeRetainedBytes(
        const DRW_Attrib& attribute, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(attribute.tag, estimate)
        || !addStringPayloadBytes(attribute.m_r2018OuterAnnotativeAppIdName,
                                  estimate)
        || !addVectorPayloadBytes(
                attribute.m_r2018OuterAnnotativeData, estimate)
        || !addTextRetainedBytes(attribute, estimate))
        return false;
    if (attribute.mtext != nullptr) {
        if (!addAssociativeRetainedBytes(
                sizeof(DRW_MText), estimate)
            // Nested MTEXT owns the same common strings, variants and
            // metadata vectors as a standalone entity. Its copy retains all
            // of them, not only the text/column/background-specific payload.
            || !addEntityCommonRetainedBytes(*attribute.mtext, estimate)
            || !addMTextRetainedBytes(*attribute.mtext, estimate)
            || !addStringPayloadBytes(
                    attribute.mtext->text, estimate)
            || !addStringPayloadBytes(
                    attribute.mtext->style, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addInsertRetainedBytes(
        const DRW_Insert& insert, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(insert.name, estimate)
        || !addVectorPayloadBytes(insert.attribHandles, estimate)
        || !addVectorPayloadBytes(insert.attlist, estimate))
        return false;
    for (const auto& attribute : insert.attlist) {
        if (attribute == nullptr)
            continue;
        if (!addAssociativeRetainedBytes(sizeof(DRW_Attrib), estimate)
            || !addEntityCommonRetainedBytes(*attribute, estimate)
            || !addAttributeRetainedBytes(*attribute, estimate))
            return false;
    }
    if (insert.seqEndEntity != nullptr) {
        if (!addAssociativeRetainedBytes(sizeof(DRW_SeqEnd), estimate)
            || !addEntityCommonRetainedBytes(*insert.seqEndEntity, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addCadValueRetainedBytes(
        const DRW_CadValue& value, std::size_t& estimate) noexcept {
    return estimateTableEntryVariantBytes(&value.m_value, estimate)
        && addStringPayloadBytes(value.m_formatString, estimate)
        && addStringPayloadBytes(value.m_valueString, estimate)
        && addVectorPayloadBytes(value.m_rawData, estimate);
}

bool addTableContentRetainedBytes(
        const DRW_TableContent& content, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(content.m_name, estimate)
        || !addStringPayloadBytes(content.m_description, estimate)
        || !addVectorPayloadBytes(content.m_columns, estimate)
        || !addVectorPayloadBytes(content.m_rows, estimate)
        || !addVectorPayloadBytes(content.m_fieldHandles, estimate)
        || !addVectorPayloadBytes(content.m_mergedRanges, estimate)
        || !addVectorPayloadBytes(content.m_subrecordRanges, estimate))
        return false;
    for (const auto& range : content.m_subrecordRanges)
        if (!addStringPayloadBytes(range.m_name, estimate)) return false;
    for (const DRW_TableColumn& column : content.m_columns) {
        if (!addStringPayloadBytes(column.m_name, estimate))
            return false;
    }
    for (const DRW_TableRow& row : content.m_rows) {
        if (!addVectorPayloadBytes(row.m_cells, estimate))
            return false;
        for (const DRW_TableCell& cell : row.m_cells) {
            if (!addStringPayloadBytes(cell.m_toolTip, estimate)
                || !addStringPayloadBytes(cell.m_textStyleName, estimate)
                || !addVectorPayloadBytes(cell.m_attributes, estimate)
                || !addVectorPayloadBytes(cell.m_contents, estimate))
                return false;
            for (const DRW_TableCellAttribute& attribute :
                    cell.m_attributes) {
                if (!addStringPayloadBytes(attribute.m_text, estimate))
                    return false;
            }
            for (const DRW_TableCellContent& cellContent : cell.m_contents) {
                if (!addStringPayloadBytes(cellContent.m_text, estimate)
                    || !addCadValueRetainedBytes(
                            cellContent.m_value, estimate))
                    return false;
            }
        }
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addTableRetainedBytes(
        const DRW_Table& table, std::size_t& estimate) noexcept {
    return addTableContentRetainedBytes(table.m_content, estimate);
}

bool addTableSourceColorBytes(
        const DRW_TableStyleCmcColor& color, std::size_t& bytes) noexcept {
    return addStringPayloadBytes(color.m_name, bytes)
        && addStringPayloadBytes(color.m_bookName, bytes);
}

bool addTableSourceFormatBytes(
        const DRW_TableStyleContentFormat& format, std::size_t& bytes) noexcept {
    return addStringPayloadBytes(format.m_valueFormatString, bytes)
        && addTableSourceColorBytes(format.m_contentColorCmc, bytes);
}

bool addTableSourceStyleBytes(
        const DRW_TableStyleCellStyle& style, std::size_t& bytes) noexcept {
    if (!addStringPayloadBytes(style.m_name, bytes)
        || !addTableSourceColorBytes(style.m_backgroundColorCmc, bytes)
        || !addTableSourceFormatBytes(style.m_contentFormat, bytes)
        || !addVectorPayloadBytes(style.m_borders, bytes))
        return false;
    for (const auto& border : style.m_borders)
        if (!addTableSourceColorBytes(border.m_colorCmc, bytes)) return false;
    return true;
}

bool addTableSourceObjectNodeBytes(
        const DRW_TableEntry& object, std::size_t& bytes) noexcept {
    // The reusable object estimator charges the list headers and variants;
    // these source snapshots also charge both levels of list-node links.
    if (!addAssociativeSlotBytes(object.appData.size(), 2u * sizeof(void*), bytes)) return false;
    for (const auto& group : object.appData)
        if (!addAssociativeSlotBytes(group.size(), 2u * sizeof(void*), bytes)) return false;
    return true;
}

bool estimateTableContentSourceBytes(
        const DRW_TableContentObject& content, std::size_t& bytes) noexcept {
    bytes = sizeof(DRW_TableContentObject);
    if (!addTableEntryRetainedBytes(content, bytes)
        || !addTableSourceObjectNodeBytes(content, bytes)
        || !addTableContentRetainedBytes(content.m_content, bytes)) return false;
    if (!content.m_dxfMetadata) return true;
    const auto& metadata = *content.m_dxfMetadata;
    const auto scopeBytes = [&bytes](const DRW_TableContentDxfMetadata::Scope& scope) {
        if (!addVectorPayloadBytes(scope.m_customItems, bytes)
            || !addTableSourceStyleBytes(scope.m_style, bytes)) return false;
        for (const auto& item : scope.m_customItems)
            if (!addStringPayloadBytes(item.m_name, bytes)
                || !addCadValueRetainedBytes(item.m_value, bytes)) return false;
        return true;
    };
    // Charge the full shared companion per baseline, including its control
    // block/lease overhead. Sharing is never used to bypass adapter ceilings.
    if (!addAssociativeRetainedBytes(sizeof(DRW_TableContentDxfMetadata)
            + 8u * sizeof(void*), bytes)
        || !addVectorPayloadBytes(metadata.m_columns, bytes)
        || !addVectorPayloadBytes(metadata.m_rows, bytes)
        || !addTableSourceStyleBytes(metadata.m_tableStyle, bytes)) return false;
    for (const auto& column : metadata.m_columns)
        if (!scopeBytes(column)) return false;
    for (const auto& row : metadata.m_rows) {
        if (!scopeBytes(row.m_scope) || !addVectorPayloadBytes(row.m_cells, bytes)) return false;
        for (const auto& cell : row.m_cells) {
            if (!scopeBytes(cell.m_scope)
                || !addVectorPayloadBytes(cell.m_contentFormats, bytes)
                || !addVectorPayloadBytes(cell.m_geometry, bytes)) return false;
            for (const auto& format : cell.m_contentFormats) {
                if (format && (!addAssociativeRetainedBytes(
                        sizeof(DRW_TableStyleContentFormat) + 4u * sizeof(void*), bytes)
                    || !addTableSourceFormatBytes(*format, bytes))) return false;
            }
        }
    }
    return bytes <= kMaxAdapterTypedEntityRetainedBytes;
}

bool estimateTableGeometrySourceBytes(
        const DRW_TableGeometry& geometry, std::size_t& bytes) noexcept {
    bytes = sizeof(DRW_TableGeometry);
    if (!addTableEntryRetainedBytes(geometry, bytes)
        || !addTableSourceObjectNodeBytes(geometry, bytes)
        || !addVectorPayloadBytes(geometry.m_cells, bytes)) return false;
    for (const auto& cell : geometry.m_cells)
        if (!addVectorPayloadBytes(cell.m_contents, bytes)) return false;
    return bytes <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addDimensionRetainedBytes(
        const DRW_Dimension& dimension, std::size_t& estimate) noexcept {
    return addAssociativeRetainedBytes(
               dimension.retainedStringPayloadBytes(), estimate)
        && estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addLeaderRetainedBytes(
        const DRW_Leader& leader, std::size_t& estimate) noexcept {
    if (!addStringPayloadBytes(leader.style, estimate)
        || !addVectorPayloadBytes(leader.vertexlist, estimate))
        return false;
    for (const auto& point : leader.vertexlist) {
        if (point != nullptr
            && !addAssociativeRetainedBytes(sizeof(DRW_Coord), estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool addMLeaderRetainedBytes(
        const DRW_MLeader& mleader, std::size_t& estimate) noexcept {
    const DRW_MLeaderAnnotContext& context = mleader.context;
    if (!addVectorPayloadBytes(mleader.arrowHeads, estimate)
        || !addVectorPayloadBytes(mleader.blockLabels, estimate)
        // DXF parsing keeps one retained-string accounting slot per label;
        // charge the bounded cardinality even for caller-built MLeaders.
        || !addAssociativeSlotBytes(mleader.blockLabels.size(),
                sizeof(std::size_t), estimate)
        || !addStringPayloadBytes(context.textLabel, estimate)
        || !addVectorPayloadBytes(context.columnSizes, estimate)
        || !addVectorPayloadBytes(context.roots, estimate))
        return false;
    for (const DRW_MLeader::BlockLabelEntry& label : mleader.blockLabels) {
        if (!addStringPayloadBytes(label.labelText, estimate))
            return false;
    }
    for (const DRW_MLeaderRoot& root : context.roots) {
        if (!addVectorPayloadBytes(root.breaks, estimate)
            || !addVectorPayloadBytes(root.leaderLines, estimate))
            return false;
        for (const DRW_MLeaderLeaderLine& line : root.leaderLines) {
            if (!addVectorPayloadBytes(line.points, estimate)
                || !addVectorPayloadBytes(line.breaks, estimate))
                return false;
        }
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool estimateTypedEntityRetainedBytes(
        const DRW_Entity& entity, std::size_t inlineBytes,
        std::size_t& estimate) noexcept {
    estimate = inlineBytes;
    if (!addEntityCommonRetainedBytes(entity, estimate))
        return false;
    if (const auto* proxy = dynamic_cast<const DRW_ProxyEntity*>(&entity)) {
        if (!addStringPayloadBytes(proxy->m_proxySubclass, estimate)
            || !addVectorPayloadBytes(proxy->m_entityData, estimate)
            || !addVectorPayloadBytes(proxy->m_unknownData, estimate)
            || !addVectorPayloadBytes(proxy->m_objectIdRefs, estimate))
            return false;
    }
    if (const auto* modeler =
            dynamic_cast<const DRW_ModelerGeometry*>(&entity)) {
        if (!addModelerGeometryRetainedBytes(*modeler, estimate))
            return false;
    }
    if (const auto* surface = dynamic_cast<const DRW_Surface*>(&entity)) {
        if (!addSurfaceRetainedBytes(*surface, estimate))
            return false;
    }
    if (const auto* mesh = dynamic_cast<const DRW_Mesh*>(&entity)) {
        if (!addMeshRetainedBytes(*mesh, estimate))
            return false;
    }
    if (const auto* image = dynamic_cast<const DRW_Image*>(&entity)) {
        if (!addImageRetainedBytes(*image, estimate))
            return false;
    }
    if (const auto* cloud =
            dynamic_cast<const DRW_PointCloudEx*>(&entity)) {
        if (cloud->croppings.size() > DRW_PointCloudEx::kMaxItems
            || !addStringPayloadBytes(cloud->name, estimate)
            || !addStringPayloadBytes(cloud->intensityColorScheme, estimate)
            || !addStringPayloadBytes(cloud->currentColorScheme, estimate)
            || !addStringPayloadBytes(cloud->classificationColorScheme,
                                      estimate)
            || !addAssociativeSlotBytes(cloud->croppings.size(),
                    sizeof(DRW_PointCloudExCropping), estimate))
            return false;
        for (const DRW_PointCloudExCropping& cropping : cloud->croppings) {
            if (cropping.points.size() > DRW_PointCloudEx::kMaxItems
                || !addAssociativeSlotBytes(cropping.points.size(),
                        sizeof(DRW_Coord), estimate))
                return false;
        }
    }
    if (const auto* viewport =
            dynamic_cast<const DRW_Viewport*>(&entity)) {
        if (!addViewportRetainedBytes(*viewport, estimate))
            return false;
    }
    if (const auto* spline = dynamic_cast<const DRW_Spline*>(&entity)) {
        if (!addSplineRetainedBytes(*spline, estimate))
            return false;
    }
    if (const auto* lwPolyline =
            dynamic_cast<const DRW_LWPolyline*>(&entity)) {
        if (!addLWPolylineRetainedBytes(*lwPolyline, estimate))
            return false;
    }
    if (const auto* polyline = dynamic_cast<const DRW_Polyline*>(&entity)) {
        if (!addPolylineRetainedBytes(*polyline, estimate))
            return false;
    }
    if (const auto* mline = dynamic_cast<const DRW_MLine*>(&entity)) {
        if (!addMLineRetainedBytes(*mline, estimate))
            return false;
    }
    if (const auto* hatch = dynamic_cast<const DRW_Hatch*>(&entity)) {
        if (!addHatchRetainedBytes(*hatch, estimate))
            return false;
    }
    if (const auto* polygon = dynamic_cast<const DRW_MPolygon*>(&entity)) {
        if (!addMPolygonRetainedBytes(*polygon, estimate))
            return false;
    }
    if (const auto* text = dynamic_cast<const DRW_Text*>(&entity)) {
        if (!addTextRetainedBytes(*text, estimate))
            return false;
    }
    if (const auto* tolerance =
            dynamic_cast<const DRW_Tolerance*>(&entity)) {
        if (!addToleranceRetainedBytes(*tolerance, estimate))
            return false;
    }
    if (const auto* marker =
            dynamic_cast<const DRW_GeoPositionMarker*>(&entity)) {
        if (!addGeoPositionMarkerRetainedBytes(*marker, estimate))
            return false;
    }
    if (const auto* section =
            dynamic_cast<const DRW_SectionObject*>(&entity)) {
        if (!addSectionObjectRetainedBytes(*section, estimate))
            return false;
    }
    if (const auto* shape = dynamic_cast<const DRW_Shape*>(&entity)) {
        if (!addShapeRetainedBytes(*shape, estimate))
            return false;
    }
    if (const auto* ole2 = dynamic_cast<const DRW_Ole2Frame*>(&entity)) {
        if (!addOle2FrameRetainedBytes(*ole2, estimate))
            return false;
    }
    if (const auto* ole = dynamic_cast<const DRW_OleFrame*>(&entity)) {
        if (!addOleFrameRetainedBytes(*ole, estimate))
            return false;
    }
    if (const auto* attribute = dynamic_cast<const DRW_Attrib*>(&entity)) {
        if (!addAttributeRetainedBytes(*attribute, estimate))
            return false;
    }
    if (const auto* attdef = dynamic_cast<const DRW_Attdef*>(&entity)) {
        if (!addStringPayloadBytes(attdef->prompt, estimate))
            return false;
    }
    if (const auto* insert = dynamic_cast<const DRW_Insert*>(&entity)) {
        if (!addInsertRetainedBytes(*insert, estimate))
            return false;
    }
    if (const auto* table = dynamic_cast<const DRW_Table*>(&entity)) {
        if (!addTableRetainedBytes(*table, estimate))
            return false;
    }
    if (const auto* dimension =
            dynamic_cast<const DRW_Dimension*>(&entity)) {
        if (!addDimensionRetainedBytes(*dimension, estimate))
            return false;
    }
    if (const auto* leader = dynamic_cast<const DRW_Leader*>(&entity)) {
        if (!addLeaderRetainedBytes(*leader, estimate))
            return false;
    }
    if (const auto* mleader = dynamic_cast<const DRW_MLeader*>(&entity)) {
        if (!addMLeaderRetainedBytes(*mleader, estimate))
            return false;
    }
    return estimate <= kMaxAdapterTypedEntityRetainedBytes;
}

bool estimateTypedBlockRetainedBytes(
        const DRW_Block& block, bool includeContainerStorage,
        std::size_t& estimate) noexcept {
    estimate = includeContainerStorage
        ? sizeof(dx_ifaceBlock) + dx_iface::TypedBlockListNodeBytes : 0u;
    return addEntityCommonRetainedBytes(block, estimate)
        && addStringPayloadBytes(block.name, estimate)
        && addStringPayloadBytes(block.xrefPath, estimate)
        && addStringPayloadBytes(block.description, estimate)
        && addVectorPayloadBytes(block.previewData, estimate)
        && estimate <= kMaxAdapterTypedBlockRetainedBytes;
}

bool estimateAppIdTypedBytes(
        const DRW_AppId& appId, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_AppId);
    itemCount = 0u;
    return addTableEntryRetainedBytes(appId, estimate)
        && addAssociativeRetainedBytes(appId.dwgNameSourceRetainedBytes(), estimate)
        && estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateLayerTypedBytes(
        const DRW_Layer& layer, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_Layer);
    itemCount = 0u;
    return addTableEntryRetainedBytes(layer, estimate)
        && addAssociativeRetainedBytes(layer.dwgNameSourceRetainedBytes(), estimate)
        && addStringPayloadBytes(layer.lineType, estimate)
        && addStringPayloadBytes(layer.colorName, estimate)
        && addStringPayloadBytes(layer.colorDwgName(), estimate)
        && addStringPayloadBytes(layer.colorDwgBookName(), estimate)
        && addStringPayloadBytes(layer.handlePlotS, estimate)
        && addStringPayloadBytes(layer.handleMaterialS, estimate)
        && estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateLTypeTypedBytes(
        const DRW_LType& lineType, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_LType);
    itemCount = 0u;
    const auto addItems = [&itemCount](std::size_t count) {
        if (itemCount > kMaxAdapterBasicTableItems
            || count > kMaxAdapterBasicTableItems - itemCount)
            return false;
        itemCount += count;
        return true;
    };
    if (!addTableEntryRetainedBytes(lineType, estimate)
        || !addStringPayloadBytes(lineType.desc, estimate)
        || !addVectorPayloadBytes(lineType.path, estimate)
        || !addItems(lineType.path.size())
        || !addVectorPayloadBytes(lineType.segments, estimate)
        || !addItems(lineType.segments.size())
        || !addVectorPayloadBytes(lineType.shapeHandles, estimate)
        || !addItems(lineType.shapeHandles.size())
        || !addAssociativeSlotBytes(lineType.synchronizedLengthCount(),
                sizeof(double), estimate)
        || !addItems(lineType.synchronizedLengthCount())
        || !addAssociativeSlotBytes(lineType.retainedSegmentTextCount(),
                sizeof(std::size_t), estimate)
        || !addItems(lineType.retainedSegmentTextCount()))
        return false;
    for (const DRW_LTypeSegment& segment : lineType.segments) {
        if (!addStringPayloadBytes(segment.text, estimate))
            return false;
    }
    return estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateViewTypedBytes(
        const DRW_View& view, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_View);
    itemCount = 0u;
    return addTableEntryRetainedBytes(view, estimate)
        && addStringPayloadBytes(view.m_ambientColorName, estimate)
        && addStringPayloadBytes(view.ambientColorDwgCmc().colorName,
                                 estimate)
        && addStringPayloadBytes(view.ambientColorDwgCmc().bookName,
                                 estimate)
        && estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateVportTypedBytes(
        const DRW_Vport& vport, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_Vport);
    itemCount = 0u;
    return addTableEntryRetainedBytes(vport, estimate)
        && addStringPayloadBytes(vport.ambientColorName, estimate)
        && addStringPayloadBytes(vport.ambientColorDwgCmc().colorName,
                                 estimate)
        && addStringPayloadBytes(vport.ambientColorDwgCmc().bookName,
                                 estimate)
        && estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateTextStyleTypedBytes(
        const DRW_Textstyle& textStyle, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_Textstyle);
    itemCount = 0u;
    return addTableEntryRetainedBytes(textStyle, estimate)
        && addStringPayloadBytes(textStyle.font, estimate)
        && addStringPayloadBytes(textStyle.bigFont, estimate)
        && estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimateLayoutTypedBytes(
        const DRW_Layout& layout, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_Layout);
    itemCount = layout.viewportHandles.size();
    if (itemCount > DRW_Layout::kMaxViewportCount
        || !addTableEntryRetainedBytes(layout, estimate)
        || !addStringPayloadBytes(layout.pageSetupName, estimate)
        || !addStringPayloadBytes(layout.printerConfig, estimate)
        || !addStringPayloadBytes(layout.paperSize, estimate)
        || !addStringPayloadBytes(layout.plotViewName, estimate)
        || !addStringPayloadBytes(layout.currentStyleSheet, estimate)
        || !addVectorPayloadBytes(layout.viewportHandles, estimate))
        return false;
    return estimate <= kMaxAdapterBasicTableRetainedBytes;
}

bool estimatePlotSettingsTypedBytes(
        const DRW_PlotSettings& settings,
        std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_PlotSettings);
    return addTableEntryRetainedBytes(settings, estimate)
        && addStringPayloadBytes(settings.pageSetupName, estimate)
        && addStringPayloadBytes(settings.printerConfig, estimate)
        && addStringPayloadBytes(settings.paperSize, estimate)
        && addStringPayloadBytes(settings.plotViewName, estimate)
        && addStringPayloadBytes(settings.currentStyleSheet, estimate)
        && addVectorPayloadBytes(settings.dwgEedAppIdReferences, estimate)
        && addVectorPayloadBytes(settings.dwgEedLayerReferences, estimate)
        && addAssociativeSlotBytes(1u, 2u * sizeof(void*), estimate)
        && estimate <= dx_iface::PlotSettingsCaptureMaxRetainedBytes;
}

bool estimateGeoDataTypedBytes(
        const DRW_GeoData& data, std::size_t& estimate) noexcept {
    using GeoDataMapValue =
        std::pair<const dx_data::GeoDataKey, DRW_GeoData>;
    using GeoDataSourceRoleValue = std::pair<const dx_data::GeoDataKey,
        std::pair<std::int32_t, std::uint32_t>>;
    estimate = sizeof(GeoDataMapValue) + sizeof(GeoDataSourceRoleValue)
        + 8u * sizeof(void*);
    if (data.m_points.size() > DRW_GeoData::kMaxMeshItems
        || data.m_faces.size() > DRW_GeoData::kMaxMeshItems
        || !addTableEntryRetainedBytes(data, estimate)
        || !addVectorPayloadBytes(data.m_points, estimate)
        || !addVectorPayloadBytes(data.m_faces, estimate)
        || !addStringPayloadBytes(data.m_coordinateSystemDefinition, estimate)
        || !addStringPayloadBytes(data.m_geoRssTag, estimate)
        || !addStringPayloadBytes(data.m_observationFromTag, estimate)
        || !addStringPayloadBytes(data.m_observationToTag, estimate)
        || !addStringPayloadBytes(data.m_observationCoverageTag, estimate)
        || !addStringPayloadBytes(
               data.m_legacy.m_coordinateSystemDescription, estimate)
        || !addStringPayloadBytes(data.m_legacy.m_coordinateSystemDatum,
                                  estimate))
        return false;
    return estimate <= kMaxAdapterGeoDataRetainedBytes;
}

bool estimateRasterVariablesTypedBytes(
        const DRW_RasterVariables& data, std::size_t& estimate) noexcept {
    using RasterVariablesMapValue = std::pair<
        const dx_data::RasterVariablesKey, DRW_RasterVariables>;
    estimate = sizeof(RasterVariablesMapValue) + 4u * sizeof(void*);
    return addTableEntryRetainedBytes(data, estimate)
        && estimate <= kMaxAdapterRasterVariablesRetainedBytes;
}

bool estimateWipeoutVariablesTypedBytes(
        const DRW_WipeoutVariables& data, std::size_t& estimate) noexcept {
    using WipeoutVariablesMapValue = std::pair<
        const dx_data::WipeoutVariablesKey, DRW_WipeoutVariables>;
    estimate = sizeof(WipeoutVariablesMapValue) + 4u * sizeof(void*);
    return addTableEntryRetainedBytes(data, estimate)
        && estimate <= kMaxAdapterWipeoutVariablesRetainedBytes;
}

bool estimateDimensionAssociationTypedBytes(
        const DRW_DimensionAssociation& data,
        std::size_t& estimate) noexcept {
    using DimensionAssociationMapValue = std::pair<
        const dx_data::DimensionAssociationKey,
        DRW_DimensionAssociation>;
    estimate = sizeof(DimensionAssociationMapValue) + 4u * sizeof(void*);
    if (!addTableEntryRetainedBytes(data, estimate)
        || !addVectorPayloadBytes(data.m_osnapRefs, estimate))
        return false;
    for (const DRW_DimensionAssociationOsnapRef& ref : data.m_osnapRefs) {
        if (!addStringPayloadBytes(ref.m_className, estimate)
            || !addVectorPayloadBytes(ref.m_objectHandles, estimate)
            || !addStringPayloadBytes(ref.m_xrefObjectHandleString, estimate)
            || !addStringPayloadBytes(
                   ref.m_intersectionXrefObjectHandleString, estimate))
            return false;
    }
    return estimate <= kMaxAdapterDimensionAssociationRetainedBytes;
}

bool estimateDbColorTypedBytes(
        const DRW_DbColor& data, std::size_t& estimate) noexcept {
    using DbColorMapValue = std::pair<
        const dx_data::DwgDbColorKey, DRW_DbColor>;
    estimate = sizeof(DbColorMapValue) + 4u * sizeof(void*);
    return addTableEntryRetainedBytes(data, estimate)
        && addStringPayloadBytes(data.bookName, estimate)
        && estimate <= dx_iface::DwgDbColorCaptureMaxRetainedBytes;
}

bool samePlotSettingsPendingReference(
        const DRW_TableEntry::PendingHandleRef& left,
        const DRW_TableEntry::PendingHandleRef& right) noexcept {
    return left.indexInExtData == right.indexInExtData
        && left.handleRef == right.handleRef
        && left.rawHandleRef == right.rawHandleRef
        && left.useRawHandleRef == right.useRawHandleRef;
}

bool samePlotSettingsSourceModel(const DRW_PlotSettings& left,
                                 const DRW_PlotSettings& right) noexcept {
    if (left.tType != right.tType || left.handle != right.handle
        || left.parentHandle != right.parentHandle || left.name != right.name
        || left.flags != right.flags || left.reactorHandles != right.reactorHandles
        || left.xDictHandle != right.xDictHandle
        || left.extensionDictionaryFlag() != right.extensionDictionaryFlag()
        || left.reactorCount() != right.reactorCount()
        || left.hasDwgCommonLinkTail() != right.hasDwgCommonLinkTail()
        || left.hasDataStorageBinaryData() != right.hasDataStorageBinaryData()
        || left.extData.size() != right.extData.size()
        || left.appData.size() != right.appData.size()
        || left.dwgEedAppIdReferences.size()
            != right.dwgEedAppIdReferences.size()
        || left.dwgEedLayerReferences.size()
            != right.dwgEedLayerReferences.size())
        return false;

    for (std::size_t index = 0; index < left.extData.size(); ++index) {
        const DRW_Variant* a = left.extData[index];
        const DRW_Variant* b = right.extData[index];
        if (a == nullptr || b == nullptr || !retainedVariantEqual(*a, *b)
            || a->rawDwgLayerReference() != b->rawDwgLayerReference())
            return false;
    }
    auto leftApp = left.appData.begin();
    auto rightApp = right.appData.begin();
    for (; leftApp != left.appData.end(); ++leftApp, ++rightApp) {
        if (leftApp->size() != rightApp->size())
            return false;
        auto a = leftApp->begin();
        auto b = rightApp->begin();
        for (; a != leftApp->end(); ++a, ++b)
            if (!retainedVariantEqual(*a, *b)
                || a->rawDwgLayerReference()
                    != b->rawDwgLayerReference())
                return false;
    }
    for (std::size_t index = 0;
         index < left.dwgEedAppIdReferences.size(); ++index)
        if (!samePlotSettingsPendingReference(
                left.dwgEedAppIdReferences[index],
                right.dwgEedAppIdReferences[index]))
            return false;
    for (std::size_t index = 0;
         index < left.dwgEedLayerReferences.size(); ++index)
        if (!samePlotSettingsPendingReference(
                left.dwgEedLayerReferences[index],
                right.dwgEedLayerReferences[index]))
            return false;

    const std::array<double, 17> leftDoubles{{
        left.marginLeft, left.marginBottom, left.marginRight, left.marginTop,
        left.paperWidth, left.paperHeight, left.plotOriginX, left.plotOriginY,
        left.windowMinX, left.windowMinY, left.windowMaxX, left.windowMaxY,
        left.realWorldUnits, left.drawingUnits, left.scaleFactor,
        left.paperImageOriginX, left.paperImageOriginY}};
    const std::array<double, 17> rightDoubles{{
        right.marginLeft, right.marginBottom, right.marginRight, right.marginTop,
        right.paperWidth, right.paperHeight, right.plotOriginX, right.plotOriginY,
        right.windowMinX, right.windowMinY, right.windowMaxX, right.windowMaxY,
        right.realWorldUnits, right.drawingUnits, right.scaleFactor,
        right.paperImageOriginX, right.paperImageOriginY}};
    for (std::size_t index = 0; index < leftDoubles.size(); ++index)
        if (!retainedDoubleEqual(leftDoubles[index], rightDoubles[index]))
            return false;
    return left.plotLayoutFlags == right.plotLayoutFlags
        && left.paperUnits == right.paperUnits
        && left.plotRotation == right.plotRotation
        && left.pageSetupName == right.pageSetupName
        && left.printerConfig == right.printerConfig
        && left.paperSize == right.paperSize
        && left.plotViewName == right.plotViewName
        && left.currentStyleSheet == right.currentStyleSheet
        && left.plotType == right.plotType
        && left.scaleType == right.scaleType
        && left.shadePlotMode == right.shadePlotMode
        && left.shadePlotResLevel == right.shadePlotResLevel
        && left.shadePlotCustomDPI == right.shadePlotCustomDPI
        && left.plotViewHandle.ref == right.plotViewHandle.ref
        && left.shadePlotHandle.ref == right.shadePlotHandle.ref;
}

bool samePlotSettingsFields(const DRW_PlotSettings& source,
                            const DRW_PlotSettings& actual) noexcept {
    const std::array<double, 17> sourceDoubles{{
        source.marginLeft, source.marginBottom, source.marginRight,
        source.marginTop, source.paperWidth, source.paperHeight,
        source.plotOriginX, source.plotOriginY, source.windowMinX,
        source.windowMinY, source.windowMaxX, source.windowMaxY,
        source.realWorldUnits, source.drawingUnits, source.scaleFactor,
        source.paperImageOriginX, source.paperImageOriginY}};
    const std::array<double, 17> actualDoubles{{
        actual.marginLeft, actual.marginBottom, actual.marginRight,
        actual.marginTop, actual.paperWidth, actual.paperHeight,
        actual.plotOriginX, actual.plotOriginY, actual.windowMinX,
        actual.windowMinY, actual.windowMaxX, actual.windowMaxY,
        actual.realWorldUnits, actual.drawingUnits, actual.scaleFactor,
        actual.paperImageOriginX, actual.paperImageOriginY}};
    for (std::size_t index = 0; index < sourceDoubles.size(); ++index)
        if (!retainedDoubleEqual(sourceDoubles[index], actualDoubles[index]))
            return false;
    return source.pageSetupName == actual.pageSetupName
        && source.printerConfig == actual.printerConfig
        && source.paperSize == actual.paperSize
        && source.plotViewName == actual.plotViewName
        && source.currentStyleSheet == actual.currentStyleSheet
        && source.plotLayoutFlags == actual.plotLayoutFlags
        && source.paperUnits == actual.paperUnits
        && source.plotRotation == actual.plotRotation
        && source.plotType == actual.plotType
        && source.scaleType == actual.scaleType
        && source.shadePlotMode == actual.shadePlotMode
        && source.shadePlotResLevel == actual.shadePlotResLevel
        && source.shadePlotCustomDPI == actual.shadePlotCustomDPI
        && source.plotViewHandle.ref == actual.plotViewHandle.ref
        && source.shadePlotHandle.ref == actual.shadePlotHandle.ref;
}

bool isAsciiPlotSettingsText(const std::string& value) noexcept {
    return std::all_of(value.begin(), value.end(), [](unsigned char ch) {
        return ch < 0x80u;
    });
}

bool isSupportedDwgPlotSettingsSourceProfile(
        const DRW_PlotSettings& source, DRW::Version version) noexcept {
    const std::array<double, 17> values{{
        source.marginLeft, source.marginBottom, source.marginRight,
        source.marginTop, source.paperWidth, source.paperHeight,
        source.plotOriginX, source.plotOriginY, source.windowMinX,
        source.windowMinY, source.windowMaxX, source.windowMaxY,
        source.realWorldUnits, source.drawingUnits, source.scaleFactor,
        source.paperImageOriginX, source.paperImageOriginY}};
    return version >= DRW::AC1015 && version <= DRW::AC1027
        && source.tType == DRW::PLOTSETTINGS
        && source.handle != 0u && source.handle != DRW::NoHandle
        && source.parentHandle != 0u
        && source.parentHandle != DRW::NoHandle
        && source.pageSetupName.size()
            <= dx_iface::PlotSettingsCaptureMaxRetainedBytes
        && !source.pageSetupName.empty()
        && isAsciiPlotSettingsText(source.pageSetupName)
        && isAsciiPlotSettingsText(source.printerConfig)
        && isAsciiPlotSettingsText(source.paperSize)
        && isAsciiPlotSettingsText(source.plotViewName)
        && isAsciiPlotSettingsText(source.currentStyleSheet)
        && source.name.empty() && source.flags == 0
        && source.shadePlotMode >= 0 && source.shadePlotMode <= 3
        && source.shadePlotHandle.ref == 0u
        && source.plotViewHandle.ref == 0u
        && !source.hasDataStorageBinaryData()
        && std::all_of(values.begin(), values.end(), [](double value) {
            return std::isfinite(value);
        });
}

bool isPlotSettingsFieldCode(int code, DRW::Version version) noexcept {
    switch (code) {
    case 1: case 2: case 4: case 6: case 7:
    case 40: case 41: case 42: case 43: case 44: case 45: case 46:
    case 47: case 48: case 49: case 70: case 72: case 73: case 74:
    case 75: case 140: case 141: case 142: case 143: case 147: case 148:
    case 149:
        return true;
    case 76: case 77: case 78:
        return version > DRW::AC1015;
    default:
        return false;
    }
}

bool isSupportedPlotSettingsXdataCode(int code) noexcept {
    return (code >= 1000 && code <= 1005)
        || (code >= 1010 && code <= 1013)
        || (code >= 1020 && code <= 1023)
        || (code >= 1030 && code <= 1033)
        || (code >= 1040 && code <= 1042)
        || code == 1070 || code == 1071;
}

bool parsePlotSettingsHexHandle(std::string_view text,
                                std::uint32_t& handle) noexcept {
    handle = 0u;
    if (text.empty())
        return false;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(),
                                        handle, 16);
    return parsed.ec == std::errc{}
        && parsed.ptr == text.data() + text.size()
        && handle != 0u && handle != DRW::NoHandle;
}

// Independently inspect physical DXF group boundaries before trusting the
// production parseCode result. Every writer-owned AcDbPlotSettings field must
// occur once; appdata and XDATA are admitted only as separately compared
// common metadata.
}
