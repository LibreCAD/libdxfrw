#line 3527 "tests/semantic_differential_adapter.cpp"
namespace {
void emitResult(std::ostream& out, const Options& options, const InputInfo& input,
                const SemanticSink& sink, bool succeeded, int error,
                const std::string& stage, const std::string& inputReadObservations,
                const std::string& outputReadbackObservations) {
    const std::string optionsCanonical =
        std::string("{\"applyExtrusion\":") +
        (options.applyExtrusion ? "true" : "false") +
        ",\"compatibilityProfile\":" + jsonString(options.compatibilityProfile) + "}";
    std::string firstDiagnostic;
    std::string firstStage = stage;
    std::string firstPath = "/input";
    int firstCode = error;
    if (!succeeded) {
        for (const DiagnosticRow& diagnostic : sink.diagnostics) {
            if (diagnostic.severity == "error") {
                firstDiagnostic = diagnostic.id;
                firstStage = diagnostic.stage;
                firstPath = diagnostic.path;
                const std::string::size_type separator = diagnostic.code.rfind('-');
                if (separator != std::string::npos && separator + 1 < diagnostic.code.size()) {
                    const char* number = diagnostic.code.c_str() + separator + 1;
                    char* end = nullptr;
                    errno = 0;
                    const long parsed = std::strtol(number, &end, 10);
                    if (errno == 0 && end != number && *end == '\0' &&
                        parsed >= std::numeric_limits<int>::min() &&
                        parsed <= std::numeric_limits<int>::max())
                        firstCode = static_cast<int>(parsed);
                }
                break;
            }
        }
    }
    out.imbue(std::locale::classic());
    out << "{\"schema\":3,\"kind\":\"libdxfrw-semantic-adapter-result\"";
    out << ",\"input\":{\"id\":" << jsonString(options.inputId)
        << ",\"pathHint\":" << jsonString(options.inputPathHint)
        << ",\"originKind\":" << jsonString(options.originKind)
        << ",\"repository\":" << jsonNullable(options.repository)
        << ",\"commit\":" << jsonNullable(options.inputCommit)
        << ",\"sourcePath\":" << jsonNullable(options.sourcePath)
        << ",\"sourceBlob\":" << jsonNullable(options.sourceBlob)
        << ",\"registryDigest\":" << jsonNullable(options.registryDigest)
        << ",\"generatorDigest\":" << jsonNullable(options.generatorDigest)
        << ",\"sha256\":" << jsonString(input.digest)
        << ",\"byteSize\":" << input.size
        << ",\"detectedFormat\":" << jsonString(input.format)
        << ",\"detectedVersion\":" << jsonString(input.version) << '}';
    out << ",\"adapter\":{\"name\":" << jsonString(options.adapterName)
        << ",\"side\":" << jsonString(options.adapterSide)
        << ",\"package\":" << jsonString(options.package)
        << ",\"commit\":" << jsonString(options.adapterCommit)
        << ",\"sourceDigest\":" << jsonString(options.sourceDigest)
        << ",\"configDigest\":" << jsonString(options.configDigest)
        << ",\"staticLibraryDigest\":" << jsonString(options.staticLibraryDigest)
        << ",\"binaryDigest\":" << jsonString(options.binaryDigest)
        << ",\"linkedClosureDigest\":" << jsonString(options.linkedClosureDigest) << '}';
    out << ",\"invocation\":{\"facade\":" << jsonString(options.facade)
        << ",\"direction\":" << jsonString(options.direction)
        << ",\"options\":{\"applyExtrusion\":" << (options.applyExtrusion ? "true" : "false")
        << ",\"compatibilityProfile\":" << jsonString(options.compatibilityProfile) << '}'
        << ",\"optionsDigest\":" << jsonString(sha256(optionsCanonical)) << '}';
    out << ",\"status\":{\"outcome\":" << jsonString(succeeded ? "success" : "failure")
        << ",\"operationSucceeded\":" << (succeeded ? "true" : "false")
        << ",\"exitCode\":" << (succeeded ? 0 : 1)
        << ",\"firstFailure\":{\"stage\":" << (succeeded ? "null" : jsonString(firstStage))
        << ",\"code\":" << (succeeded ? "null" : std::to_string(firstCode))
        << ",\"path\":" << (succeeded ? "null" : jsonString(firstPath))
        << ",\"diagnosticId\":" << jsonNullable(firstDiagnostic) << "}}";

    out << ",\"callbacks\":";
    writeArray(out, sink.callbacks, [](std::ostream& stream, const CallbackRow& row) {
        stream << "{\"id\":" << jsonString(row.id) << ",\"ordinal\":" << row.ordinal
               << ",\"kind\":" << jsonString(row.kind)
               << ",\"recordId\":" << jsonNullable(row.recordId)
               << ",\"blockContextId\":" << jsonNullable(row.blockContextId)
               << ",\"carrierIds\":";
        writeArray(stream, row.carrierIds, [](std::ostream& s, const std::string& id) { s << jsonString(id); });
        stream << '}';
    });
    out << ",\"records\":";
    writeArray(out, sink.records, [](std::ostream& stream, const RecordRow& row) {
        stream << "{\"id\":" << jsonString(row.id)
               << ",\"callbackOrdinal\":" << row.callbackOrdinal
               << ",\"kind\":" << jsonString(row.kind)
               << ",\"recordClass\":" << jsonString(row.recordClass)
               << ",\"entity\":" << jsonString(row.entity)
               << ",\"sourceHandle\":" << jsonNullable(row.sourceHandle)
               << ",\"ownerHandle\":" << jsonNullable(row.ownerHandle)
               << ",\"blockId\":" << jsonNullable(row.blockId)
               << ",\"fields\":";
        writeFields(stream, row.fields);
        stream << '}';
    });
    out << ",\"graphNodes\":";
    writeArray(out, sink.nodes, [](std::ostream& stream, const NodeRow& row) {
        stream << "{\"id\":" << jsonString(row.id)
               << ",\"kind\":" << jsonString(row.kind)
               << ",\"recordId\":" << jsonNullable(row.recordId)
               << ",\"handle\":" << jsonNullable(row.handle) << '}';
    });
    out << ",\"graphEdges\":";
    writeArray(out, sink.edges, [&sink](std::ostream& stream, const EdgeRow& row) {
        stream << "{\"id\":" << jsonString(row.id)
               << ",\"kind\":" << jsonString(row.kind)
               << ",\"from\":" << jsonString(row.from)
               << ",\"to\":" << jsonString(row.to)
               << ",\"disposition\":"
               << jsonString(graphEdgeDisposition(sink, row)) << '}';
    });
    out << ",\"opaqueCarriers\":";
    writeArray(out, sink.carriers, [](std::ostream& stream, const CarrierRow& row) {
        stream << "{\"id\":" << jsonString(row.id)
               << ",\"source\":" << jsonString(row.source)
               << ",\"byteSize\":" << row.size
               << ",\"sha256\":" << jsonString(row.digest)
               << ",\"disposition\":" << jsonString(row.disposition)
               << ",\"recordId\":" << jsonNullable(row.recordId)
               << ",\"sourceHandle\":" << jsonNullable(row.sourceHandle) << '}';
    });
    out << ",\"unsupportedContent\":";
    writeArray(out, sink.unsupported, [](std::ostream& stream, const UnsupportedRow& row) {
        stream << "{\"id\":" << jsonString(row.id)
               << ",\"kind\":" << jsonString(row.kind)
               << ",\"source\":" << jsonString(row.source)
               << ",\"recordId\":" << jsonNullable(row.recordId)
               << ",\"carrierId\":" << jsonNullable(row.carrierId)
               << ",\"diagnosticId\":" << jsonNullable(row.diagnosticId)
               << ",\"disposition\":" << jsonString(row.disposition)
               << ",\"reason\":" << jsonString(row.reason) << '}';
    });
    out << ",\"diagnostics\":";
    writeArray(out, sink.diagnostics, [](std::ostream& stream, const DiagnosticRow& row) {
        stream << "{\"id\":" << jsonString(row.id)
               << ",\"ordinal\":" << row.index
               << ",\"severity\":" << jsonString(row.severity)
               << ",\"stage\":" << jsonString(row.stage)
               << ",\"code\":" << jsonString(row.code)
               << ",\"path\":" << jsonString(row.path)
               << ",\"messageDigest\":" << jsonString(row.messageDigest) << '}';
    });
    out << ",\"cardinality\":{\"callbackCount\":" << sink.callbacks.size()
        << ",\"recordCount\":" << sink.records.size()
        << ",\"fieldCount\":" << sink.fieldCount()
        << ",\"graphNodeCount\":" << sink.nodes.size()
        << ",\"graphEdgeCount\":" << sink.edges.size()
        << ",\"opaqueCarrierCount\":" << sink.carriers.size()
        << ",\"unsupportedContentCount\":" << sink.unsupported.size()
        << ",\"diagnosticCount\":" << sink.diagnostics.size() << '}';
    out << ",\"observations\":{\"inputRead\":"
        << inputReadObservations
        << ",\"outputReadback\":" << outputReadbackObservations << "}}\n";
}

const Field* findEntityField(const SemanticSink& sink, const std::string& entity,
                             const std::string& name) {
    for (const RecordRow& record : sink.records) {
        if (record.entity != entity)
            continue;
        for (const Field& field : record.fields) {
            if (field.name == name)
                return &field;
        }
    }
    return nullptr;
}

bool fieldEquals(const SemanticSink& sink, const std::string& entity,
                 const std::string& name, const std::string& expected) {
    const Field* field = findEntityField(sink, entity, name);
    return field != nullptr && field->value == expected;
}

bool hasExcludedField(const SemanticSink& sink, const std::string& source) {
    return std::any_of(sink.unsupported.begin(), sink.unsupported.end(),
        [&source](const UnsupportedRow& row) {
            return row.disposition == "excluded"
                && row.reason == "adapterFieldCoverageExcluded"
                && row.source.find(source) != std::string::npos;
        });
}

#ifdef LIBDXFRW_SEMANTIC_3D_CONSUMER_PROBE
const RecordRow* findEntityRecordByLayer(const SemanticSink& sink,
                                         const std::string& entity,
                                         const std::string& layer) {
    for (const RecordRow& record : sink.records) {
        if (record.entity != entity)
            continue;
        for (const Field& field : record.fields) {
            if (field.name == "layer" && field.value == jsonString(layer))
                return &record;
        }
    }
    return nullptr;
}

const Field* findRecordField(const RecordRow* record, const std::string& name) {
    if (record == nullptr)
        return nullptr;
    for (const Field& field : record->fields) {
        if (field.name == name)
            return &field;
    }
    return nullptr;
}

bool fieldEqualsForLayer(const SemanticSink& sink, const std::string& entity,
                         const std::string& layer, const std::string& name,
                         const std::string& expected) {
    const Field* field = findRecordField(
        findEntityRecordByLayer(sink, entity, layer), name);
    return field != nullptr && field->value == expected;
}

bool doubleFieldEqualsForLayer(const SemanticSink& sink,
                               const std::string& entity,
                               const std::string& layer,
                               const std::string& name, double expected) {
    const Field* field = findRecordField(
        findEntityRecordByLayer(sink, entity, layer), name);
    if (field == nullptr)
        return false;
    try {
        const double actual = std::stod(field->value);
        return std::isfinite(actual)
            && std::fabs(actual - expected) <= 1.0e-12;
    } catch (const std::exception&) {
        return false;
    }
}

template <typename ExpectEntityField, typename ExpectEntityDouble>
bool verify3DConsumerCoordinateProfiles(
    const SemanticSink& consumer, const SemanticSink& legacyConsumer,
    ExpectEntityField& expectEntityField,
    ExpectEntityDouble& expectEntityDouble) {
    // ARC/CIRCLE store planar centers in OCS. The default normal remains a
    // no-op; an oblique normal uses the DXF arbitrary-axis basis; the legacy
    // negative-Z ARC path also mirrors/swaps angles while retaining its normal.
    const std::string defaultCircleLayer = "probe_circle_default";
    const std::string obliqueCircleLayer = "probe_circle_oblique";
    const std::string negativeArcLayer = "probe_arc_negative_normal";
    const double rawArcStart = 10.0 / ARAD;
    const double rawArcEnd = 70.0 / ARAD;
    if (!expectEntityField(consumer, "CIRCLE", defaultCircleLayer, "center",
                           "{\"x\":6,\"y\":-3,\"z\":1.5}")
        || !expectEntityField(consumer, "CIRCLE", defaultCircleLayer, "extrusion",
                              "{\"x\":0,\"y\":0,\"z\":1}")
        || !expectEntityDouble(consumer, "CIRCLE", defaultCircleLayer, "radius", 2.5)
        || !expectEntityDouble(consumer, "CIRCLE", defaultCircleLayer, "thickness", 0.75)
        || !expectEntityField(consumer, "CIRCLE", obliqueCircleLayer, "center",
                              "{\"x\":2,\"y\":3,\"z\":5}")
        || !expectEntityField(consumer, "CIRCLE", obliqueCircleLayer, "extrusion",
                              "{\"x\":0,\"y\":1,\"z\":0}")
        || !expectEntityDouble(consumer, "CIRCLE", obliqueCircleLayer, "radius", 4.0)
        || !expectEntityDouble(consumer, "CIRCLE", obliqueCircleLayer, "thickness", 0.5)
        || !expectEntityField(consumer, "ARC", negativeArcLayer, "center",
                              "{\"x\":2,\"y\":3,\"z\":4}")
        || !expectEntityField(consumer, "ARC", negativeArcLayer, "extrusion",
                              "{\"x\":0,\"y\":0,\"z\":-1}")
        || !expectEntityDouble(consumer, "ARC", negativeArcLayer, "radius", 7.0)
        || !expectEntityDouble(consumer, "ARC", negativeArcLayer, "thickness", 0.125)
        || !expectEntityDouble(consumer, "ARC", negativeArcLayer,
                               "startAngleRadians", rawArcStart)
        || !expectEntityDouble(consumer, "ARC", negativeArcLayer,
                               "endAngleRadians", rawArcEnd))
        return false;

    const auto expectObliqueQuad = [&](const SemanticSink& sink,
                                       const std::string& entity,
                                       const std::string& layer,
                                       const std::array<DRW_Coord, 4>& corners,
                                       double thickness) {
        for (std::size_t i = 0; i < corners.size(); ++i) {
            if (!expectEntityField(sink, entity, layer,
                                   "corner." + std::to_string(i),
                                   pointJson(corners[i])))
                return false;
        }
        return expectEntityField(sink, entity, layer, "extrusion",
                                 pointJson(DRW_Coord{0.0, 1.0, 0.0}))
            && expectEntityDouble(sink, entity, layer, "thickness", thickness);
    };
    if (!expectObliqueQuad(consumer, "SOLID", "probe_solid_oblique_ocs", {{
            DRW_Coord{1.0, 1.0, 2.0}, DRW_Coord{5.0, 1.0, 2.0},
            DRW_Coord{5.0, 4.0, 2.0}, DRW_Coord{1.0, 4.0, 2.0}}}, 0.25)
        || !expectObliqueQuad(consumer, "TRACE", "probe_trace_oblique_ocs", {{
            DRW_Coord{2.0, 1.0, 3.0}, DRW_Coord{6.0, 1.0, 3.0},
            DRW_Coord{6.0, 4.0, 3.0}, DRW_Coord{2.0, 4.0, 3.0}}}, 0.5))
        return false;
    const auto expectRayAndXline = [&](const SemanticSink& sink) {
        return expectEntityField(sink, "RAY", "probe_ray_wcs", "start",
                                 pointJson(DRW_Coord{3.5, -2.0, 9.0}))
            && expectEntityField(sink, "RAY", "probe_ray_wcs", "direction",
                                 pointJson(DRW_Coord{0.0, 0.0, 1.0}))
            && expectEntityField(sink, "XLINE", "probe_xline_wcs", "start",
                                 pointJson(DRW_Coord{-4.0, 6.5, -8.0}))
            && expectEntityField(sink, "XLINE", "probe_xline_wcs", "direction",
                                 pointJson(DRW_Coord{0.0, 1.0, 0.0}));
    };
    if (!expectRayAndXline(consumer))
        return false;
    const auto expectPoint = [&](const SemanticSink& sink) {
        return expectEntityField(sink, "POINT", "probe_point_wcs", "basePoint",
                                 pointJson(DRW_Coord{8.0, -6.0, 14.0}))
            && expectEntityField(sink, "POINT", "probe_point_wcs", "extrusion",
                                 pointJson(DRW_Coord{0.0, 1.0, 0.0}))
            && expectEntityDouble(sink, "POINT", "probe_point_wcs", "thickness", 0.75)
            && expectEntityDouble(sink, "POINT", "probe_point_wcs", "xAxisAngle", 0.25);
    };
    if (!expectPoint(consumer))
        return false;
    const auto expect3DLine = [&](const SemanticSink& sink) {
        return expectEntityField(sink, "3DLINE", "probe_3dline_wcs", "start",
                                 pointJson(DRW_Coord{-3.0, 5.0, 11.0}))
            && expectEntityField(sink, "3DLINE", "probe_3dline_wcs", "end",
                                 pointJson(DRW_Coord{7.0, -13.0, 17.0}))
            && expectEntityField(sink, "3DLINE", "probe_3dline_wcs", "extrusion",
                                 pointJson(DRW_Coord{1.0, 0.0, 0.0}))
            && expectEntityDouble(sink, "3DLINE", "probe_3dline_wcs",
                                  "thickness", 0.625);
    };
    if (!expect3DLine(consumer))
        return false;
    const auto expect3DFace = [&](const SemanticSink& sink) {
        return expectEntityField(sink, "3DFACE", "probe_3dface_wcs", "corner.0",
                                 pointJson(DRW_Coord{1.0, 2.0, 3.0}))
            && expectEntityField(sink, "3DFACE", "probe_3dface_wcs", "corner.1",
                                 pointJson(DRW_Coord{4.0, 5.0, 6.0}))
            && expectEntityField(sink, "3DFACE", "probe_3dface_wcs", "corner.2",
                                 pointJson(DRW_Coord{7.0, 8.0, 9.0}))
            && expectEntityField(sink, "3DFACE", "probe_3dface_wcs", "corner.3",
                                 pointJson(DRW_Coord{10.0, 11.0, 12.0}))
            && expectEntityField(sink, "3DFACE", "probe_3dface_wcs",
                                 "invisibleEdgeFlags", "5")
            && expectEntityField(sink, "3DFACE", "probe_3dface_wcs",
                                 "lineType", jsonString("DASHED"))
            && expectEntityField(sink, "3DFACE", "probe_3dface_wcs",
                                 "color", "5")
            && expectEntityField(sink, "3DFACE", "probe_3dface_wcs",
                                 "color24", "2386092")
            && expectEntityField(sink, "3DFACE", "probe_3dface_wcs",
                                 "visible", "false")
            && expectEntityField(sink, "3DFACE", "probe_3dface_wcs",
                                 "space", "1");
    };
    if (!expect3DFace(consumer) || !expect3DFace(legacyConsumer))
        return false;

    if (!expectEntityField(legacyConsumer, "CIRCLE", defaultCircleLayer, "center",
                           "{\"x\":6,\"y\":-3,\"z\":1.5}")
        || !expectEntityField(legacyConsumer, "CIRCLE", defaultCircleLayer, "extrusion",
                              "{\"x\":0,\"y\":0,\"z\":1}")
        || !expectEntityDouble(legacyConsumer, "CIRCLE", defaultCircleLayer,
                               "radius", 2.5)
        || !expectEntityDouble(legacyConsumer, "CIRCLE", defaultCircleLayer,
                               "thickness", 0.75)
        || !expectEntityField(legacyConsumer, "CIRCLE", obliqueCircleLayer, "center",
                              "{\"x\":-2,\"y\":5,\"z\":3}")
        || !expectEntityField(legacyConsumer, "CIRCLE", obliqueCircleLayer, "extrusion",
                              "{\"x\":0,\"y\":1,\"z\":0}")
        || !expectEntityDouble(legacyConsumer, "CIRCLE", obliqueCircleLayer,
                               "radius", 4.0)
        || !expectEntityDouble(legacyConsumer, "CIRCLE", obliqueCircleLayer,
                               "thickness", 0.5)
        || !expectEntityField(legacyConsumer, "ARC", negativeArcLayer, "center",
                              "{\"x\":-2,\"y\":3,\"z\":-4}")
        || !expectEntityField(legacyConsumer, "ARC", negativeArcLayer, "extrusion",
                              "{\"x\":0,\"y\":0,\"z\":-1}")
        || !expectEntityDouble(legacyConsumer, "ARC", negativeArcLayer,
                               "radius", 7.0)
        || !expectEntityDouble(legacyConsumer, "ARC", negativeArcLayer,
                               "thickness", 0.125)
        || !expectEntityDouble(legacyConsumer, "ARC", negativeArcLayer,
                               "startAngleRadians", M_PI - rawArcEnd)
        || !expectEntityDouble(legacyConsumer, "ARC", negativeArcLayer,
                               "endAngleRadians", M_PI - rawArcStart))
        return false;

    if (!expectObliqueQuad(legacyConsumer, "SOLID", "probe_solid_oblique_ocs", {{
            DRW_Coord{-1.0, 2.0, 1.0}, DRW_Coord{-5.0, 2.0, 1.0},
            DRW_Coord{-5.0, 2.0, 4.0}, DRW_Coord{-1.0, 2.0, 4.0}}}, 0.25)
        || !expectObliqueQuad(legacyConsumer, "TRACE", "probe_trace_oblique_ocs", {{
            DRW_Coord{-2.0, 3.0, 1.0}, DRW_Coord{-6.0, 3.0, 1.0},
            DRW_Coord{-6.0, 3.0, 4.0}, DRW_Coord{-2.0, 3.0, 4.0}}}, 0.5))
        return false;
    if (!expectRayAndXline(legacyConsumer))
        return false;
    if (!expectPoint(legacyConsumer))
        return false;
    if (!expect3DLine(legacyConsumer))
        return false;
    if (!expect3DFace(legacyConsumer))
        return false;

    return true;
}

template <typename ExpectEntityField, typename ExpectEntityDouble>
bool verify3DConsumerSurfaceProfiles(
    const SemanticSink& consumer, const SemanticSink& legacyConsumer,
    ExpectEntityField& expectEntityField,
    ExpectEntityDouble& expectEntityDouble) {
    const auto expectNurbsSurface = [&](const SemanticSink& sink) {
        const std::string layer = "probe_nurbs_surface";
        return expectEntityField(sink, "NURBSURFACE", layer,
                                 "modelerFormatVersion", "2")
            && expectEntityField(sink, "NURBSURFACE", layer, "short170", "7")
            && expectEntityField(sink, "NURBSURFACE", layer,
                                 "cvHullDisplay", "true")
            && expectEntityField(sink, "NURBSURFACE", layer, "uvec1",
                                 "{\"x\":70,\"y\":71,\"z\":72}")
            && expectEntityField(sink, "NURBSURFACE", layer, "vvec1",
                                 "{\"x\":73,\"y\":74,\"z\":75}")
            && expectEntityField(sink, "NURBSURFACE", layer, "uvec2",
                                 "{\"x\":76,\"y\":77,\"z\":78}")
            && expectEntityField(sink, "NURBSURFACE", layer, "vvec2",
                                 "{\"x\":79,\"y\":80,\"z\":81}");
    };
    if (!expectNurbsSurface(consumer) || !expectNurbsSurface(legacyConsumer))
        return false;

    const auto expectPlaneSurface = [&](const SemanticSink& sink) {
        const std::string layer = "probe_plane_surface";
        return expectEntityField(sink, "PLANESURFACE", layer,
                                 "modelerFormatVersion", "3")
            && expectEntityField(sink, "PLANESURFACE", layer,
                                 "uIsolines", "5")
            && expectEntityField(sink, "PLANESURFACE", layer,
                                 "vIsolines", "7")
            && expectEntityField(sink, "PLANESURFACE", layer,
                                 "hasRawAcisData", "false")
            && expectEntityField(sink, "PLANESURFACE", layer,
                                 "rawAcisByteCount", "0");
    };
    if (!expectPlaneSurface(consumer) || !expectPlaneSurface(legacyConsumer))
        return false;

    const auto expectExtrudedSurface = [&](const SemanticSink& sink) {
        const std::string layer = "probe_extruded_surface";
        return expectEntityField(sink, "EXTRUDEDSURFACE", layer,
                                 "modelerFormatVersion", "2")
            && expectEntityField(sink, "EXTRUDEDSURFACE", layer,
                                 "uIsolines", "13")
            && expectEntityField(sink, "EXTRUDEDSURFACE", layer,
                                 "vIsolines", "17")
            && expectEntityField(sink, "EXTRUDEDSURFACE", layer,
                                 "classId", "23")
            && expectEntityField(sink, "EXTRUDEDSURFACE", layer,
                                 "sweepVector",
                                 "{\"x\":0.5,\"y\":1.5,\"z\":2.5}")
            && expectEntityDouble(sink, "EXTRUDEDSURFACE", layer,
                                  "extrudedTransform.3", 10.0)
            && expectEntityDouble(sink, "EXTRUDEDSURFACE", layer,
                                  "sweepEntityTransform.7", 20.0)
            && expectEntityDouble(sink, "EXTRUDEDSURFACE", layer,
                                  "pathEntityTransform.11", 30.0)
            && expectEntityDouble(sink, "EXTRUDEDSURFACE", layer,
                                  "draftAngle", 0.125)
            && expectEntityDouble(sink, "EXTRUDEDSURFACE", layer,
                                  "scaleFactor", 1.5)
            && expectEntityField(sink, "EXTRUDEDSURFACE", layer,
                                 "sweepAlignmentFlags", "2")
            && expectEntityField(sink, "EXTRUDEDSURFACE", layer,
                                 "pathFlags", "8")
            && expectEntityField(sink, "EXTRUDEDSURFACE", layer,
                                 "solid", "true")
            && expectEntityField(sink, "EXTRUDEDSURFACE", layer,
                                 "bank", "true")
            && expectEntityField(sink, "EXTRUDEDSURFACE", layer,
                                 "pathEntityTransformComputed", "false")
            && expectEntityField(sink, "EXTRUDEDSURFACE", layer,
                                 "referenceVector",
                                 "{\"x\":3.5,\"y\":4.5,\"z\":5.5}");
    };
    if (!expectExtrudedSurface(consumer)
        || !expectExtrudedSurface(legacyConsumer))
        return false;

    const auto expectRevolvedSurface = [&](const SemanticSink& sink) {
        const std::string layer = "probe_revolved_surface";
        return expectEntityField(sink, "REVOLVEDSURFACE", layer,
                                 "modelerFormatVersion", "2")
            && expectEntityField(sink, "REVOLVEDSURFACE", layer,
                                 "uIsolines", "19")
            && expectEntityField(sink, "REVOLVEDSURFACE", layer,
                                 "vIsolines", "23")
            && expectEntityField(sink, "REVOLVEDSURFACE", layer, "id", "29")
            && expectEntityField(sink, "REVOLVEDSURFACE", layer, "axisPoint",
                                 "{\"x\":31,\"y\":32,\"z\":33}")
            && expectEntityField(sink, "REVOLVEDSURFACE", layer, "axisVector",
                                 "{\"x\":0,\"y\":1,\"z\":0}")
            && expectEntityDouble(sink, "REVOLVEDSURFACE", layer,
                                  "revolveAngle", 1.25)
            && expectEntityDouble(sink, "REVOLVEDSURFACE", layer,
                                  "startAngle", 0.375)
            && expectEntityDouble(sink, "REVOLVEDSURFACE", layer,
                                  "transform.5", 12.0)
            && expectEntityDouble(sink, "REVOLVEDSURFACE", layer,
                                  "draftAngle", 0.125)
            && expectEntityDouble(sink, "REVOLVEDSURFACE", layer,
                                  "draftStartDistance", 1.5)
            && expectEntityDouble(sink, "REVOLVEDSURFACE", layer,
                                  "draftEndDistance", 2.75)
            && expectEntityDouble(sink, "REVOLVEDSURFACE", layer,
                                  "twistAngle", 0.625)
            && expectEntityField(sink, "REVOLVEDSURFACE", layer,
                                 "solid", "true")
            && expectEntityField(sink, "REVOLVEDSURFACE", layer,
                                 "closeToAxis", "true");
    };
    if (!expectRevolvedSurface(consumer)
        || !expectRevolvedSurface(legacyConsumer))
        return false;

    const auto expectSweptSurface = [&](const SemanticSink& sink) {
        const std::string layer = "probe_swept_surface";
        return expectEntityField(sink, "SWEPTSURFACE", layer,
                                 "modelerFormatVersion", "2")
            && expectEntityField(sink, "SWEPTSURFACE", layer,
                                 "uIsolines", "29")
            && expectEntityField(sink, "SWEPTSURFACE", layer,
                                 "vIsolines", "31")
            && expectEntityField(sink, "SWEPTSURFACE", layer,
                                 "sweepEntityId", "37")
            && expectEntityField(sink, "SWEPTSURFACE", layer,
                                 "sweepDataByteCount", "2")
            && expectEntityField(sink, "SWEPTSURFACE", layer,
                                 "pathEntityId", "43")
            && expectEntityField(sink, "SWEPTSURFACE", layer,
                                 "pathDataByteCount", "3")
            && expectEntityDouble(sink, "SWEPTSURFACE", layer,
                                  "sweepEntityTransformed.2", 14.0)
            && expectEntityDouble(sink, "SWEPTSURFACE", layer,
                                  "pathEntityTransformed.4", 15.0)
            && expectEntityDouble(sink, "SWEPTSURFACE", layer,
                                  "sweepEntityTransform.6", 16.0)
            && expectEntityDouble(sink, "SWEPTSURFACE", layer,
                                  "pathEntityTransform.8", 17.0)
            && expectEntityDouble(sink, "SWEPTSURFACE", layer,
                                  "draftAngle", 0.25)
            && expectEntityDouble(sink, "SWEPTSURFACE", layer,
                                  "scaleFactor", 1.25)
            && expectEntityDouble(sink, "SWEPTSURFACE", layer,
                                  "alignAngle", 0.875)
            && expectEntityField(sink, "SWEPTSURFACE", layer,
                                 "sweepAlignmentFlags", "1")
            && expectEntityField(sink, "SWEPTSURFACE", layer,
                                 "solid", "true")
            && expectEntityField(sink, "SWEPTSURFACE", layer,
                                 "pathEntityTransformComputed", "true")
            && expectEntityField(sink, "SWEPTSURFACE", layer,
                                 "referenceVector",
                                 "{\"x\":2.5,\"y\":3.5,\"z\":4.5}");
    };
    const std::vector<std::uint8_t> expectedSweepData{0x41u, 0x42u};
    const std::vector<std::uint8_t> expectedPathData{0x51u, 0x52u, 0x53u};
    const auto expectSweptCarriers = [&](const SemanticSink& sink) {
        bool foundSweepData = false;
        bool foundPathData = false;
        for (const CarrierRow& carrier : sink.carriers) {
            if (carrier.source.find("surfaceSweepData") != std::string::npos
                && carrier.size == expectedSweepData.size()
                && carrier.digest == sha256(expectedSweepData.data(),
                                            expectedSweepData.size())
                && carrier.disposition == "preserved")
                foundSweepData = true;
            if (carrier.source.find("surfacePathData") != std::string::npos
                && carrier.size == expectedPathData.size()
                && carrier.digest == sha256(expectedPathData.data(),
                                            expectedPathData.size())
                && carrier.disposition == "preserved")
                foundPathData = true;
        }
        return foundSweepData && foundPathData;
    };
    if (!expectSweptSurface(consumer) || !expectSweptSurface(legacyConsumer)
        || !expectSweptCarriers(consumer)
        || !expectSweptCarriers(legacyConsumer))
        return false;

    return true;
}

template <typename ExpectEntityField, typename ExpectEntityDouble>
bool verify3DConsumerAdvancedProfiles(
    const SemanticSink& consumer, const SemanticSink& legacyConsumer,
    ExpectEntityField& expectEntityField,
    ExpectEntityDouble& expectEntityDouble) {
    // DXF ELLIPSE stores its center and major-axis vector in WCS. Unlike ARC
    // and CIRCLE, the oblique-normal vector must not rotate those coordinates
    // when the legacy 2D extrusion option is enabled.
    const auto expectEllipses = [&](const SemanticSink& sink) {
        const std::string defaultEllipseLayer = "probe_ellipse_default";
        const std::string tiltedEllipseLayer = "probe_ellipse_tilted_partial";
        return expectEntityField(
                   sink, "ELLIPSE", defaultEllipseLayer, "center",
                   pointJson(DRW_Coord{1.0, 2.0, 3.0}))
            && expectEntityField(
                   sink, "ELLIPSE", defaultEllipseLayer, "majorAxis",
                   pointJson(DRW_Coord{5.0, 0.0, 0.0}))
            && expectEntityField(
                   sink, "ELLIPSE", defaultEllipseLayer, "extrusion",
                   pointJson(DRW_Coord{0.0, 0.0, 1.0}))
            && expectEntityDouble(
                   sink, "ELLIPSE", defaultEllipseLayer, "ratio", 0.5)
            && expectEntityDouble(
                   sink, "ELLIPSE", defaultEllipseLayer,
                   "startParameter", 0.0)
            && expectEntityDouble(
                   sink, "ELLIPSE", defaultEllipseLayer,
                   "endParameter", 2.0 * M_PI)
            && expectEntityField(
                   sink, "ELLIPSE", tiltedEllipseLayer, "center",
                   pointJson(DRW_Coord{-2.0, 4.0, 6.0}))
            && expectEntityField(
                   sink, "ELLIPSE", tiltedEllipseLayer, "majorAxis",
                   pointJson(DRW_Coord{2.0, -1.0, 0.0}))
            && expectEntityField(
                   sink, "ELLIPSE", tiltedEllipseLayer, "extrusion",
                   pointJson(DRW_Coord{1.0 / 3.0, 2.0 / 3.0, 2.0 / 3.0}))
            && expectEntityDouble(
                   sink, "ELLIPSE", tiltedEllipseLayer, "ratio", 0.4)
            && expectEntityDouble(
                   sink, "ELLIPSE", tiltedEllipseLayer,
                   "startParameter", 0.25)
            && expectEntityDouble(
                   sink, "ELLIPSE", tiltedEllipseLayer,
                   "endParameter", 1.75);
    };
    if (!expectEllipses(consumer) || !expectEllipses(legacyConsumer))
        return false;

    const auto expectHelix = [&](const SemanticSink& sink) {
        const std::string layer = "probe_helix";
        return expectEntityField(sink, "HELIX", layer, "degree", "2")
            && expectEntityField(sink, "HELIX", layer, "flags", "4")
            && expectEntityField(sink, "HELIX", layer, "knotCount", "6")
            && expectEntityDouble(sink, "HELIX", layer, "knot.3", 1.0)
            && expectEntityField(sink, "HELIX", layer, "weightCount", "3")
            && expectEntityDouble(sink, "HELIX", layer, "weight.1", 0.75)
            && expectEntityField(sink, "HELIX", layer,
                                 "controlPoint.2.position",
                                 "{\"x\":56,\"y\":57,\"z\":58}")
            && expectEntityField(sink, "HELIX", layer,
                                 "helixMajorVersion", "1")
            && expectEntityField(sink, "HELIX", layer,
                                 "helixMaintenanceVersion", "2")
            && expectEntityField(sink, "HELIX", layer, "axisBasePoint",
                                 "{\"x\":60,\"y\":61,\"z\":62}")
            && expectEntityField(sink, "HELIX", layer, "startPoint",
                                 "{\"x\":63,\"y\":64,\"z\":65}")
            && expectEntityField(sink, "HELIX", layer, "axisVector",
                                 "{\"x\":0,\"y\":0,\"z\":1}")
            && expectEntityDouble(sink, "HELIX", layer, "radius", 2.5)
            && expectEntityDouble(sink, "HELIX", layer, "turns", 3.25)
            && expectEntityDouble(sink, "HELIX", layer, "turnHeight", 4.5)
            && expectEntityField(sink, "HELIX", layer, "handedness", "true")
            && expectEntityField(sink, "HELIX", layer, "constraintType", "2");
    };
    if (!expectHelix(consumer) || !expectHelix(legacyConsumer))
        return false;

    if (!verify3DConsumerSurfaceProfiles(
            consumer, legacyConsumer, expectEntityField, expectEntityDouble))
        return false;

    const auto expectNestedInsertFields = [&](const SemanticSink& sink,
                                              bool legacy) {
        const std::string innerLayer = "probe_nested_inner_insert";
        const std::string outerLayer = "probe_nested_outer_insert";
        return expectEntityField(sink, "INSERT", innerLayer, "blockName",
                                 "\"PROBE_NESTED_CHILD\"")
            && expectEntityField(sink, "INSERT", innerLayer, "insertionPoint",
                                 "{\"x\":4,\"y\":5,\"z\":6}")
            && expectEntityField(sink, "INSERT", innerLayer, "extrusion",
                                 "{\"x\":0,\"y\":0,\"z\":1}")
            && expectEntityDouble(sink, "INSERT", innerLayer, "xScale", 1.5)
            && expectEntityDouble(sink, "INSERT", innerLayer, "yScale", 0.5)
            && expectEntityDouble(sink, "INSERT", innerLayer, "zScale", 2.0)
            && expectEntityDouble(sink, "INSERT", innerLayer,
                                  "rotationAngle", 0.3)
            && expectEntityField(sink, "INSERT", innerLayer, "columnCount", "2")
            && expectEntityField(sink, "INSERT", innerLayer, "rowCount", "2")
            && expectEntityDouble(sink, "INSERT", innerLayer,
                                  "columnSpacing", 7.0)
            && expectEntityDouble(sink, "INSERT", innerLayer, "rowSpacing", 11.0)
            && expectEntityField(sink, "INSERT", outerLayer, "blockName",
                                 "\"PROBE_NESTED_PARENT\"")
            && expectEntityField(sink, "INSERT", outerLayer, "insertionPoint",
                                 legacy ? "{\"x\":-20,\"y\":3,\"z\":-5}"
                                        : "{\"x\":20,\"y\":-5,\"z\":3}")
            && expectEntityField(sink, "INSERT", outerLayer, "extrusion",
                                 "{\"x\":0,\"y\":1,\"z\":0}")
            && expectEntityDouble(sink, "INSERT", outerLayer, "xScale", 2.0)
            && expectEntityDouble(sink, "INSERT", outerLayer, "yScale", -1.0)
            && expectEntityDouble(sink, "INSERT", outerLayer, "zScale", 0.75)
            && expectEntityDouble(sink, "INSERT", outerLayer,
                                  "rotationAngle", -0.4)
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attributeCount", "2")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "hasSequenceEnd", "true")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.0.tag", "\"NESTED_ID\"")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.0.text", "\"ATTRIBUTE 3D\"")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.0.insertionPoint",
                                 "{\"x\":12,\"y\":-4,\"z\":9}")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.0.extrusion",
                                 "{\"x\":0,\"y\":0,\"z\":1}")
            && expectEntityDouble(sink, "INSERT", outerLayer,
                                  "attribute.0.height", 2.5)
            && expectEntityDouble(sink, "INSERT", outerLayer,
                                  "attribute.0.rotationAngle", 0.6)
            && expectEntityDouble(sink, "INSERT", outerLayer,
                                  "attribute.0.widthScale", 0.8)
            && expectEntityDouble(sink, "INSERT", outerLayer,
                                  "attribute.0.oblique", 0.1)
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.0.flags", "0")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.0.fieldLength", "12")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.0.lockPosition", "true")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.0.style", "\"Standard\"")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.1.tag", "\"NESTED_NOTE\"")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.1.text", "\"ARRAY PARENT\"")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.1.insertionPoint",
                                 "{\"x\":-3,\"y\":15,\"z\":22}")
            && expectEntityDouble(sink, "INSERT", outerLayer,
                                  "attribute.1.height", 1.25)
            && expectEntityDouble(sink, "INSERT", outerLayer,
                                  "attribute.1.rotationAngle", -0.2)
            && expectEntityDouble(sink, "INSERT", outerLayer,
                                  "attribute.1.widthScale", 1.1)
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.1.flags", "1")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.1.fieldLength", "5")
            && expectEntityField(sink, "INSERT", outerLayer,
                                 "attribute.1.style", "\"Standard\"");
    };
    if (!expectNestedInsertFields(consumer, false)
        || !expectNestedInsertFields(legacyConsumer, true)
        || !expectEntityField(consumer, "LINE", "probe_nested_geometry", "start",
                              "{\"x\":1,\"y\":2,\"z\":3}")
        || !expectEntityField(consumer, "LINE", "probe_nested_geometry", "end",
                              "{\"x\":4,\"y\":-1,\"z\":2}"))
        return false;

    // Independent homogeneous-matrix oracle for the nested INSERT path:
    // child-local point -> MINSERT in the parent block -> oblique INSERT in
    // model space. This deliberately does not call libdxfrw's OCS helpers.
    using Matrix4 = std::array<double, 16>;
    const auto identityMatrix = [] {
        Matrix4 matrix{};
        for (std::size_t i = 0; i < 4; ++i)
            matrix[i * 4 + i] = 1.0;
        return matrix;
    };
    const auto multiplyMatrix = [](const Matrix4& lhs, const Matrix4& rhs) {
        Matrix4 result{};
        for (std::size_t row = 0; row < 4; ++row) {
            for (std::size_t column = 0; column < 4; ++column) {
                for (std::size_t k = 0; k < 4; ++k)
                    result[row * 4 + column] +=
                        lhs[row * 4 + k] * rhs[k * 4 + column];
            }
        }
        return result;
    };
    const auto translationMatrix = [&](const DRW_Coord& point) {
        Matrix4 matrix = identityMatrix();
        matrix[3] = point.x;
        matrix[7] = point.y;
        matrix[11] = point.z;
        return matrix;
    };
    const auto scaleMatrix = [&](double x, double y, double z) {
        Matrix4 matrix = identityMatrix();
        matrix[0] = x;
        matrix[5] = y;
        matrix[10] = z;
        return matrix;
    };
    const auto rotationZMatrix = [&](double angle) {
        Matrix4 matrix = identityMatrix();
        matrix[0] = std::cos(angle);
        matrix[1] = -std::sin(angle);
        matrix[4] = std::sin(angle);
        matrix[5] = std::cos(angle);
        return matrix;
    };
    const auto ocsMatrix = [&](DRW_Coord normal) {
        const double normalLength = std::sqrt(normal.x * normal.x
            + normal.y * normal.y + normal.z * normal.z);
        normal.x /= normalLength;
        normal.y /= normalLength;
        normal.z /= normalLength;
        DRW_Coord axisX;
        if (std::fabs(normal.x) < 0.015625
            && std::fabs(normal.y) < 0.015625) {
            axisX = DRW_Coord{normal.z, 0.0, -normal.x};
        } else {
            axisX = DRW_Coord{-normal.y, normal.x, 0.0};
        }
        const double axisLength = std::sqrt(axisX.x * axisX.x
            + axisX.y * axisX.y + axisX.z * axisX.z);
        axisX.x /= axisLength;
        axisX.y /= axisLength;
        axisX.z /= axisLength;
        const DRW_Coord axisY{
            normal.y * axisX.z - axisX.y * normal.z,
            normal.z * axisX.x - axisX.z * normal.x,
            normal.x * axisX.y - axisX.x * normal.y};
        Matrix4 matrix = identityMatrix();
        matrix[0] = axisX.x; matrix[1] = axisY.x; matrix[2] = normal.x;
        matrix[4] = axisX.y; matrix[5] = axisY.y; matrix[6] = normal.y;
        matrix[8] = axisX.z; matrix[9] = axisY.z; matrix[10] = normal.z;
        return matrix;
    };
    const auto makeInsertMatrix = [&](const DRW_Coord& insertion,
                                      const DRW_Coord& normal,
                                      double xScale, double yScale,
                                      double zScale, double rotation,
                                      const DRW_Coord& blockBase,
                                      bool insertionIsWcs) {
        const Matrix4 ocs = ocsMatrix(normal);
        Matrix4 result = insertionIsWcs
            ? translationMatrix(insertion)
            : multiplyMatrix(ocs, translationMatrix(insertion));
        if (insertionIsWcs)
            result = multiplyMatrix(result, ocs);
        result = multiplyMatrix(result, rotationZMatrix(rotation));
        result = multiplyMatrix(result,
                                scaleMatrix(xScale, yScale, zScale));
        result = multiplyMatrix(result, translationMatrix(
            DRW_Coord{-blockBase.x, -blockBase.y, -blockBase.z}));
        return result;
    };
    const auto transformPoint = [](const Matrix4& matrix,
                                   const DRW_Coord& point) {
        const double input[] = {point.x, point.y, point.z, 1.0};
        DRW_Coord output;
        double values[] = {0.0, 0.0, 0.0};
        for (std::size_t row = 0; row < 3; ++row) {
            for (std::size_t column = 0; column < 4; ++column)
                values[row] += matrix[row * 4 + column] * input[column];
        }
        output.x = values[0];
        output.y = values[1];
        output.z = values[2];
        return output;
    };
    const Matrix4 innerNative = makeInsertMatrix(
        DRW_Coord{4.0, 5.0, 6.0}, DRW_Coord{0.0, 0.0, 1.0},
        1.5, 0.5, 2.0, 0.3, DRW_Coord{1.0, -2.0, 0.5}, false);
    // MINSERT spacing is rotated into OCS but is not multiplied by the
    // referenced block's scale. This mirrors ezdxf's virtual-cell expansion.
    const DRW_Coord rotatedArrayOffset = transformPoint(
        rotationZMatrix(0.3), DRW_Coord{7.0, 11.0, 0.0});
    const Matrix4 innerArrayCellNative = makeInsertMatrix(
        DRW_Coord{4.0 + rotatedArrayOffset.x,
                  5.0 + rotatedArrayOffset.y, 6.0},
        DRW_Coord{0.0, 0.0, 1.0}, 1.5, 0.5, 2.0, 0.3,
        DRW_Coord{1.0, -2.0, 0.5}, false);
    const Matrix4 outerNative = makeInsertMatrix(
        DRW_Coord{20.0, -5.0, 3.0}, DRW_Coord{0.0, 1.0, 0.0},
        2.0, -1.0, 0.75, -0.4, DRW_Coord{-3.0, 2.0, 1.0}, false);
    const Matrix4 outerLegacy = makeInsertMatrix(
        DRW_Coord{-20.0, 3.0, -5.0}, DRW_Coord{0.0, 1.0, 0.0},
        2.0, -1.0, 0.75, -0.4, DRW_Coord{-3.0, 2.0, 1.0}, true);
    const DRW_Coord expectedNativeStart = transformPoint(
        multiplyMatrix(outerNative, innerNative), DRW_Coord{1.0, 2.0, 3.0});
    const DRW_Coord expectedNativeEnd = transformPoint(
        multiplyMatrix(outerNative, innerNative), DRW_Coord{4.0, -1.0, 2.0});
    const DRW_Coord expectedArrayCellNativeStart = transformPoint(
        multiplyMatrix(outerNative, innerArrayCellNative),
        DRW_Coord{1.0, 2.0, 3.0});
    const DRW_Coord expectedArrayCellNativeEnd = transformPoint(
        multiplyMatrix(outerNative, innerArrayCellNative),
        DRW_Coord{4.0, -1.0, 2.0});
    const DRW_Coord expectedLegacyStart = transformPoint(
        multiplyMatrix(outerLegacy, innerNative), DRW_Coord{1.0, 2.0, 3.0});
    const DRW_Coord expectedLegacyEnd = transformPoint(
        multiplyMatrix(outerLegacy, innerNative), DRW_Coord{4.0, -1.0, 2.0});
    const DRW_Coord expectedArrayCellLegacyStart = transformPoint(
        multiplyMatrix(outerLegacy, innerArrayCellNative),
        DRW_Coord{1.0, 2.0, 3.0});
    const DRW_Coord expectedArrayCellLegacyEnd = transformPoint(
        multiplyMatrix(outerLegacy, innerArrayCellNative),
        DRW_Coord{4.0, -1.0, 2.0});
    const auto closePoint = [](const DRW_Coord& actual,
                               const DRW_Coord& expected) {
        return std::fabs(actual.x - expected.x) < 1.0e-11
            && std::fabs(actual.y - expected.y) < 1.0e-11
            && std::fabs(actual.z - expected.z) < 1.0e-11;
    };
    if (!closePoint(expectedNativeStart, DRW_Coord{-29.8937792440482,
                                                   10.5, -14.5145621709052})
        || !closePoint(expectedNativeEnd, DRW_Coord{-38.6698381138937,
                                                    9.0, -18.1130149497834})
        || !closePoint(expectedArrayCellNativeStart,
                       DRW_Coord{-31.3266287411441, 10.5,
                                 -28.7756380263298})
        || !closePoint(expectedArrayCellNativeEnd,
                       DRW_Coord{-40.1026876109896, 9.0,
                                 -32.3740908052080})
        || !closePoint(expectedLegacyStart, expectedNativeStart)
        || !closePoint(expectedLegacyEnd, expectedNativeEnd)
        || !closePoint(expectedArrayCellLegacyStart,
                       expectedArrayCellNativeStart)
        || !closePoint(expectedArrayCellLegacyEnd,
                       expectedArrayCellNativeEnd)) {
        std::cerr << "nested INSERT matrix oracle mismatch: nativeStart={"
                  << number(expectedNativeStart.x) << ','
                  << number(expectedNativeStart.y) << ','
                  << number(expectedNativeStart.z) << "}, nativeEnd={"
                  << number(expectedNativeEnd.x) << ','
                  << number(expectedNativeEnd.y) << ','
                  << number(expectedNativeEnd.z) << "}, legacyStart={"
                  << number(expectedLegacyStart.x) << ','
                  << number(expectedLegacyStart.y) << ','
                  << number(expectedLegacyStart.z) << "}, arrayCellStart={"
                  << number(expectedArrayCellNativeStart.x) << ','
                  << number(expectedArrayCellNativeStart.y) << ','
                  << number(expectedArrayCellNativeStart.z) << "}, arrayCellEnd={"
                  << number(expectedArrayCellNativeEnd.x) << ','
                  << number(expectedArrayCellNativeEnd.y) << ','
                  << number(expectedArrayCellNativeEnd.z) << "}\n";
        return false;
    }

    return true;
}

template <typename ExpectEntityField, typename ExpectEntityDouble>
bool verify3DConsumerMeshAndMpolygonProfiles(
    const SemanticSink& consumer, const SemanticSink& legacyConsumer,
    ExpectEntityField& expectEntityField,
    ExpectEntityDouble& expectEntityDouble) {
    const auto expectPolyface = [&](const SemanticSink& sink) {
        const std::string entity = "POLYLINE";
        const std::string layer = "probe_pface";
        return expectEntityField(sink, entity, layer, "flags", "64")
            && expectEntityField(sink, entity, layer, "declaredVertexCount", "4")
            && expectEntityField(sink, entity, layer, "declaredFaceCount", "1")
            && expectEntityField(sink, entity, layer, "vertexCount", "5")
            && expectEntityField(sink, entity, layer, "vertex.0.position",
                                 "{\"x\":1,\"y\":2,\"z\":3}")
            && expectEntityField(sink, entity, layer, "vertex.1.position",
                                 "{\"x\":4,\"y\":5,\"z\":6}")
            && expectEntityField(sink, entity, layer, "vertex.2.position",
                                 "{\"x\":7,\"y\":8,\"z\":9}")
            && expectEntityField(sink, entity, layer, "vertex.3.position",
                                 "{\"x\":10,\"y\":11,\"z\":12}")
            && expectEntityField(sink, entity, layer, "vertex.4.flags", "128")
            && expectEntityField(sink, entity, layer, "vertex.4.faceIndex1", "1")
            && expectEntityField(sink, entity, layer, "vertex.4.faceIndex2", "-2")
            && expectEntityField(sink, entity, layer, "vertex.4.faceIndex3", "3")
            && expectEntityField(sink, entity, layer, "vertex.4.faceIndex4", "-4");
    };
    if (!expectPolyface(consumer) || !expectPolyface(legacyConsumer))
        return false;

    const auto expectLegacyField = [&](const std::string& name,
                                       const std::string& expected) {
        const Field* field = findEntityField(legacyConsumer, "LWPOLYLINE", name);
        if (field != nullptr && field->value == expected)
            return true;
        std::cerr << "2D extrusion probe mismatch for " << name << ": expected "
                  << expected << ", got "
                  << (field == nullptr ? "<missing>" : field->value) << '\n';
        return false;
    };
    if (!expectLegacyField("vertex.0.x", "-2")
        || !expectLegacyField("vertex.0.y", "5")
        || !expectLegacyField("vertex.1.x", "-4")
        || !expectLegacyField("vertex.1.y", "5")
        || !expectLegacyField("elevation", "5")
        || !expectLegacyField("extrusion", "{\"x\":0,\"y\":1,\"z\":0}")
        || !fieldEquals(legacyConsumer, "3DFACE", "corner.3",
                        "{\"x\":10,\"y\":11,\"z\":12}"))
        return false;

    const auto expectMesh = [&](const SemanticSink& sink) {
        return expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "version", "7")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "blendCrease", "true")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "subdivisionLevel", "5")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "vertexCount", "3")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "vertex.0", "{\"x\":20,\"y\":21,\"z\":22}")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "vertex.1", "{\"x\":23,\"y\":24,\"z\":25}")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "vertex.2", "{\"x\":26,\"y\":27,\"z\":28}")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "faceCount", "1")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "face.0.vertexCount", "3")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "face.0.vertex.2", "2")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "edgeCount", "2")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "edge.1.start", "1")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "edge.1.end", "2")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "creaseCount", "2")
            && expectEntityDouble(sink, "MESH", "probe_mesh_geometry",
                                  "crease.0", 0.25)
            && expectEntityDouble(sink, "MESH", "probe_mesh_geometry",
                                  "crease.1", 0.75)
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "propertyOverrideCount", "2")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "propertyOverride.0.subEntityMarker", "17")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "propertyOverride.0.propertyTypeCount", "2")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "propertyOverride.0.propertyType.0", "0")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "propertyOverride.0.propertyType.1", "2")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "propertyOverride.1.subEntityMarker", "29")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "propertyOverride.1.propertyTypeCount", "2")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "propertyOverride.1.propertyType.0", "1")
            && expectEntityField(sink, "MESH", "probe_mesh_geometry",
                                 "propertyOverride.1.propertyType.1", "3");
    };
    if (!expectMesh(consumer) || !expectMesh(legacyConsumer))
        return false;

    if (!fieldEquals(consumer, "3DFACE", "corner.3",
                     "{\"x\":10,\"y\":11,\"z\":12}")
        || !fieldEquals(consumer, "3DFACE", "invisibleEdgeFlags", "5")
        || !fieldEquals(consumer, "POLYLINE", "vertex.1.position",
                        "{\"x\":16,\"y\":17,\"z\":18}")
        || !expectEntityField(consumer, "INSERT", "probe_insert_grid",
                              "insertionPoint", "{\"x\":30,\"y\":31,\"z\":32}")
        || !expectEntityField(consumer, "INSERT", "probe_insert_grid",
                              "extrusion", "{\"x\":0,\"y\":1,\"z\":0}")
        || !expectEntityField(consumer, "INSERT", "probe_insert_grid",
                              "xScale", "-2")
        || !expectEntityField(consumer, "INSERT", "probe_insert_grid",
                              "zScale", "4")
        || !expectEntityField(consumer, "INSERT", "probe_insert_grid",
                              "columnCount", "2")
        || !expectEntityField(consumer, "INSERT", "probe_insert_grid",
                              "rowCount", "3")
        || !fieldEquals(consumer, "SPLINE", "controlPoint.2.position",
                        "{\"x\":46,\"y\":47,\"z\":48}")
        || !fieldEquals(consumer, "SPLINE", "knotCount", "6")
        || !fieldEquals(consumer, "LWPOLYLINE", "elevation", "5")
        || !fieldEquals(consumer, "LWPOLYLINE", "extrusion",
                        "{\"x\":0,\"y\":1,\"z\":0}")
        || !fieldEquals(consumer, "LWPOLYLINE", "vertex.0.x", "2")
        || !fieldEquals(consumer, "LWPOLYLINE", "vertex.0.y", "3")
        || !fieldEquals(consumer, "LWPOLYLINE", "vertex.0.bulge", "0.25")
        || !fieldEquals(consumer, "LOFTEDSURFACE", "uIsolines", "10")
        || !fieldEquals(consumer, "LOFTEDSURFACE",
                        "dxfReferenceData.1.byteCount", "3"))
        return false;

    for (const SemanticSink* sink : {&consumer, &legacyConsumer}) {
        if (!expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                               "solid", "1")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "associative", "0")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "elevation", "4")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "extrusion", "{\"x\":1,\"y\":0,\"z\":0}")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "loopCount", "1")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "loop.0.type", "2")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "loop.0.objectCount", "1")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "loop.0.closed", "true")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "loop.0.vertexCount", "3")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "loop.0.vertex.0.ocs",
                                  "{\"x\":2,\"y\":3,\"z\":0}")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "loop.0.vertex.0.wcs",
                                  "{\"x\":4,\"y\":2,\"z\":3}")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "loop.0.vertex.1.ocs",
                                  "{\"x\":5,\"y\":3,\"z\":0}")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "loop.0.vertex.1.wcs",
                                  "{\"x\":4,\"y\":5,\"z\":3}")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "loop.0.vertex.2.ocs",
                                  "{\"x\":5,\"y\":7,\"z\":0}")
            || !expectEntityField(*sink, "HATCH", "probe_hatch_ocs_boundary",
                                  "loop.0.vertex.2.wcs",
                                  "{\"x\":4,\"y\":5,\"z\":7}"))
            return false;
    }

    for (const SemanticSink* sink : {&consumer, &legacyConsumer}) {
        if (!expectEntityField(*sink, "MPOLYGON",
                               "probe_mpolygon_ocs_boundary", "solid", "true")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "associative", "false")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "fillColorAci", "5")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "fillColorRgb", "3430008")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "elevation", "6")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "extrusion", "{\"x\":0,\"y\":1,\"z\":0}")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "loopCount", "1")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "loop.0.type", "2")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "loop.0.objectCount", "1")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "loop.0.closed", "true")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "loop.0.vertexCount", "3")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "loop.0.vertex.0.ocs",
                                  "{\"x\":2,\"y\":3,\"z\":0}")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "loop.0.vertex.0.wcs",
                                  "{\"x\":-2,\"y\":6,\"z\":3}")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "loop.0.vertex.1.ocs",
                                  "{\"x\":5,\"y\":3,\"z\":0}")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "loop.0.vertex.1.wcs",
                                  "{\"x\":-5,\"y\":6,\"z\":3}")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "loop.0.vertex.2.ocs",
                                  "{\"x\":5,\"y\":7,\"z\":0}")
            || !expectEntityField(*sink, "MPOLYGON",
                                  "probe_mpolygon_ocs_boundary",
                                  "loop.0.vertex.2.wcs",
                                  "{\"x\":-5,\"y\":6,\"z\":7}"))
            return false;
    }

    // A pre-MPOLYGON consumer implements only addHatch. Exercise the actual
    // DRW_Interface default bridge and confirm the derived polygon reaches
    // that callback with its boundary model intact.
    SemanticSink legacyMpolygonConsumer("legacy-2d-consumer", "read");
    legacyMpolygonConsumer.enable3DConsumerProbe();
    DRW_MPolygon legacyMpolygon;
    legacyMpolygon.layer = "probe_mpolygon_legacy_hatch_fallback";
    legacyMpolygon.basePoint = DRW_Coord{0.0, 0.0, 6.0};
    legacyMpolygon.extPoint = DRW_Coord{0.0, 1.0, 0.0};
    auto legacyLoop = std::make_shared<DRW_HatchLoop>(2);
    auto legacyBoundary = std::make_shared<DRW_LWPolyline>();
    legacyBoundary->flags = 1;
    legacyBoundary->addVertex(DRW_Vertex2D{2.0, 3.0, 0.0});
    legacyBoundary->addVertex(DRW_Vertex2D{5.0, 3.0, 0.0});
    legacyBoundary->addVertex(DRW_Vertex2D{5.0, 7.0, 0.0});
    legacyLoop->objlist.push_back(legacyBoundary);
    legacyLoop->update();
    legacyMpolygon.appendLoop(legacyLoop);
    legacyMpolygonConsumer.exerciseDefaultMPolygonFallback(legacyMpolygon);
    if (findEntityRecordByLayer(legacyMpolygonConsumer, "HATCH",
                                "probe_mpolygon_legacy_hatch_fallback") == nullptr
        || std::any_of(legacyMpolygonConsumer.records.begin(),
                       legacyMpolygonConsumer.records.end(),
                       [](const RecordRow& row) {
                           return row.entity == "MPOLYGON";
                       })
        || !fieldEqualsForLayer(legacyMpolygonConsumer, "HATCH",
                                "probe_mpolygon_legacy_hatch_fallback",
                                "loopCount", "1")
        || !fieldEqualsForLayer(legacyMpolygonConsumer, "HATCH",
                                "probe_mpolygon_legacy_hatch_fallback",
                                "loop.0.closed", "true")
        || !fieldEqualsForLayer(legacyMpolygonConsumer, "HATCH",
                                "probe_mpolygon_legacy_hatch_fallback",
                                "loop.0.vertex.2.ocs",
                                "{\"x\":5,\"y\":7,\"z\":0}"))
        return false;

    bool foundBinaryReference = false;
    const std::vector<std::uint8_t> expectedBytes{0x12u, 0x34u, 0x56u};
    for (const CarrierRow& carrier : consumer.carriers) {
        if (carrier.source.find("loftDxfReference.1.group310")
                != std::string::npos
            && carrier.size == expectedBytes.size()
            && carrier.digest == sha256(expectedBytes.data(), expectedBytes.size()))
            foundBinaryReference = true;
    }
    return foundBinaryReference;
}

bool run3DConsumerProbe(bool binary) {
    std::error_code error;
    const std::filesystem::path temporaryRoot =
        std::filesystem::temp_directory_path(error);
    if (error)
        return false;
    std::filesystem::path directory;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (unsigned attempt = 0; attempt < 32; ++attempt) {
        directory = temporaryRoot / ("libdxfrw-semantic-3d-consumer-"
            + std::to_string(stamp) + "-" + std::to_string(attempt));
        error.clear();
        if (std::filesystem::create_directory(directory, error))
            break;
        if (error && error != std::errc::file_exists)
            return false;
        directory.clear();
    }
    if (directory.empty())
        return false;

    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code cleanupError;
            std::filesystem::remove_all(path, cleanupError);
        }
    } cleanup{directory};

    const std::filesystem::path output = directory
        / (binary ? "consumer-probe-binary.dxf" : "consumer-probe-ascii.dxf");
    const std::string outputName = output.string();
    SemanticSink producer("dxfRW", "write");
    producer.enable3DConsumerProbe();
    dxfRW writer(outputName.c_str());
    producer.configureWrite(&writer);
    const bool writeSucceeded = writer.write(&producer, DRW::AC1027, binary);
    if (!writeSucceeded || !producer.writeRecipeSucceeded()) {
        std::cerr << "3D consumer probe write failed: binary=" << binary
                  << ", writer=" << writeSucceeded
                  << ", recipe=" << producer.writeRecipeSucceeded()
                  << ", error=" << static_cast<int>(writer.getError()) << '\n';
        return false;
    }

    SemanticSink consumer("dxfRW", "read");
    consumer.enable3DConsumerProbe();
    dxfRW reader(outputName.c_str());
    const bool readSucceeded = reader.read(&consumer, false);
    if (!readSucceeded || !consumer.diagnostics.empty()) {
        std::cerr << "3D consumer probe read failed: binary=" << binary
                  << ", reader=" << readSucceeded
                  << ", error=" << static_cast<int>(reader.getError())
                  << ", diagnostics=" << consumer.diagnostics.size() << '\n';
        return false;
    }

    // Preserve the established 2D extrusion option independently of the
    // unprojected callback values checked below. For this LWPOLYLINE,
    // extrusion (0,1,0) gives arbitrary-axis Ax=(-1,0,0), Ay=(0,0,1);
    // local (x,y,elevation) therefore maps to (-x,elevation,y):
    // (2,3,5) -> (-2,5,3) and (4,5,5) -> (-4,5,5).
    SemanticSink legacyConsumer("dxfRW", "read");
    legacyConsumer.enable3DConsumerProbe();
    dxfRW legacyReader(outputName.c_str());
    const bool legacyReadSucceeded = legacyReader.read(&legacyConsumer, true);
    if (!legacyReadSucceeded || !legacyConsumer.diagnostics.empty()) {
        std::cerr << "3D consumer legacy read failed: binary=" << binary
                  << ", reader=" << legacyReadSucceeded
                  << ", error=" << static_cast<int>(legacyReader.getError())
                  << ", diagnostics=" << legacyConsumer.diagnostics.size() << '\n';
        return false;
    }
    const auto expectEntityField = [&](const SemanticSink& sink,
                                       const std::string& entity,
                                       const std::string& layer,
                                       const std::string& name,
                                       const std::string& expected) {
        if (fieldEqualsForLayer(sink, entity, layer, name, expected))
            return true;
        const Field* field = findRecordField(
            findEntityRecordByLayer(sink, entity, layer), name);
        std::cerr << "3D consumer probe mismatch for " << entity
                  << " layer " << layer << " field " << name << ": expected "
                  << expected << ", got "
                  << (field == nullptr ? "<missing>" : field->value) << '\n';
        return false;
    };
    const auto expectEntityDouble = [&](const SemanticSink& sink,
                                        const std::string& entity,
                                        const std::string& layer,
                                        const std::string& name,
                                        double expected) {
        if (doubleFieldEqualsForLayer(sink, entity, layer, name, expected))
            return true;
        const Field* field = findRecordField(
            findEntityRecordByLayer(sink, entity, layer), name);
        std::cerr << "3D consumer probe mismatch for " << entity
                  << " layer " << layer << " field " << name << ": expected "
                  << number(expected) << ", got "
                  << (field == nullptr ? "<missing>" : field->value) << '\n';
        return false;
    };

    if (!verify3DConsumerCoordinateProfiles(
            consumer, legacyConsumer, expectEntityField,
            expectEntityDouble))
        return false;
    if (!verify3DConsumerAdvancedProfiles(
            consumer, legacyConsumer, expectEntityField,
            expectEntityDouble))
        return false;
    return verify3DConsumerMeshAndMpolygonProfiles(
        consumer, legacyConsumer, expectEntityField,
        expectEntityDouble);
}

bool runNestedMTextAttributeProbe(bool binary) {
    std::error_code error;
    const auto root = std::filesystem::temp_directory_path(error);
    if (error)
        return false;
    const auto stamp = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = root / ("libdxfrw-nested-mtext-attribute-"
        + std::to_string(stamp) + (binary ? "-bin" : "-ascii"));
    if (!std::filesystem::create_directory(directory, error) || error)
        return false;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};

    const auto output = directory / "nested-mtext-attribute.dxf";
    const std::string outputName = output.string();
    SemanticSink producer("dxfRW", "write");
    producer.enableNestedMTextAttributeProbe();
    dxfRW writer(outputName.c_str());
    producer.configureWrite(&writer);
    if (!writer.write(&producer, DRW::AC1032, binary)
        || !producer.writeRecipeSucceeded()) {
        std::cerr << "nested MTEXT ATTRIB write failed: binary=" << binary
                  << ", error=" << static_cast<int>(writer.getError()) << '\n';
        return false;
    }

    SemanticSink consumer("dxfRW", "read");
    dxfRW reader(outputName.c_str());
    if (!reader.read(&consumer, false) || !consumer.diagnostics.empty()) {
        std::cerr << "nested MTEXT ATTRIB read failed: binary=" << binary
                  << ", error=" << static_cast<int>(reader.getError())
                  << ", diagnostics=" << consumer.diagnostics.size() << '\n';
        return false;
    }
    const std::string layer = "probe_nested_mtext_attribute";
    if (!fieldEqualsForLayer(consumer, "INSERT", layer, "attributeCount", "1")
        || !fieldEqualsForLayer(consumer, "INSERT", layer, "hasSequenceEnd", "true")
        || !fieldEqualsForLayer(consumer, "INSERT", layer, "attribute.0.tag",
                                "\"MTEXT_TAG\"")
        || !fieldEqualsForLayer(consumer, "INSERT", layer,
                                "attribute.0.text",
                                "\"single-line fallback\"")
        || !fieldEqualsForLayer(consumer, "INSERT", layer,
                                "attribute.0.insertionPoint",
                                "{\"x\":13,\"y\":17,\"z\":19}")
        || !fieldEqualsForLayer(consumer, "INSERT", layer,
                                "attribute.0.attributeVersion", "1")
        || !fieldEqualsForLayer(consumer, "INSERT", layer,
                                "attribute.0.attributeType", "2")
        || !fieldEqualsForLayer(consumer, "INSERT", layer,
                                "attribute.0.hasMText", "true")
        || !fieldEqualsForLayer(consumer, "INSERT", layer,
                                "attribute.0.mtext.text",
                                "\"first line\\\\Psecond line\"")
        || !doubleFieldEqualsForLayer(consumer, "INSERT", layer,
                                      "attribute.0.mtext.height", 1.75)
        || !fieldEqualsForLayer(consumer, "INSERT", layer,
                                "attribute.0.mtext.insertionPoint",
                                "{\"x\":37,\"y\":41,\"z\":43}")
        || !doubleFieldEqualsForLayer(consumer, "INSERT", layer,
                                      "attribute.0.mtext.rotationAngle", 0.625))
        return false;

    SemanticSink legacyConsumer("dxfRW", "read");
    dxfRW legacyReader(outputName.c_str());
    if (!legacyReader.read(&legacyConsumer, true)
        || !legacyConsumer.diagnostics.empty()
        || !fieldEqualsForLayer(legacyConsumer, "INSERT", layer,
                                "attribute.0.mtext.text",
                                "\"first line\\\\Psecond line\"")
        || !fieldEqualsForLayer(legacyConsumer, "INSERT", layer,
                                "attribute.0.mtext.insertionPoint",
                                "{\"x\":37,\"y\":41,\"z\":43}"))
        return false;
    return true;
}

bool runPlaneSurfaceInlinePayloadRefusal(bool binary) {
    std::error_code error;
    const auto root = std::filesystem::temp_directory_path(error);
    if (error)
        return false;
    const auto stamp = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = root / ("libdxfrw-plane-inline-refusal-"
        + std::to_string(stamp) + (binary ? "-bin" : "-ascii"));
    if (!std::filesystem::create_directory(directory, error) || error)
        return false;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};

    const auto output = directory / "plane-inline-refusal.dxf";
    const std::string sentinel = "preserve AC1027 plane payload destination";
    {
        std::ofstream seed(output, std::ios::binary | std::ios::trunc);
        seed << sentinel;
        if (!seed)
            return false;
    }
    const auto destinationMatches = [&](const std::string& expected) {
        std::ifstream stream(output, std::ios::binary);
        const std::string contents(std::istreambuf_iterator<char>{stream},
                                   std::istreambuf_iterator<char>{});
        return contents == expected;
    };

    const std::string outputName = output.string();
    dxfRW writer(outputName.c_str());
    SemanticSink invalid("dxfRW", "write");
    invalid.enablePlaneSurfaceInlinePayloadProbe();
    invalid.configureWrite(&writer);
    if (writer.write(&invalid, DRW::AC1027, binary)
        || invalid.writeRecipeSucceeded() || !destinationMatches(sentinel)) {
        std::cerr << "AC1027 inline plane surface was not refused atomically"
                  << ": binary=" << binary
                  << ", recipe=" << invalid.writeRecipeSucceeded()
                  << ", destinationPreserved="
                  << destinationMatches(sentinel) << '\n';
        return false;
    }

    SemanticSink corrected("dxfRW", "write");
    corrected.configureWrite(&writer);
    if (!writer.write(&corrected, DRW::AC1027, binary)
        || !corrected.writeRecipeSucceeded()) {
        std::cerr << "same-writer corrected plane payload retry failed"
                  << ": binary=" << binary << '\n';
        return false;
    }
    SemanticSink readback("dxfRW", "read");
    dxfRW reader(outputName.c_str());
    if (!reader.read(&readback, false) || !readback.diagnostics.empty()
        || !fieldEquals(readback, "LINE", "start", "{\"x\":1,\"y\":2,\"z\":3}")) {
        std::cerr << "same-writer corrected content failed readback"
                  << ": binary=" << binary << '\n';
        return false;
    }
    return true;
}

bool runModelerCarrierProbe(bool binary) {
    std::error_code error;
    const std::filesystem::path temporaryRoot =
        std::filesystem::temp_directory_path(error);
    if (error)
        return false;
    std::filesystem::path directory;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (unsigned attempt = 0; attempt < 32; ++attempt) {
        directory = temporaryRoot / ("libdxfrw-modeler-carrier-probe-"
            + std::to_string(stamp) + "-" + std::to_string(attempt));
        error.clear();
        if (std::filesystem::create_directory(directory, error))
            break;
        if (error && error != std::errc::file_exists)
            return false;
        directory.clear();
    }
    if (directory.empty())
        return false;

    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code cleanupError;
            std::filesystem::remove_all(path, cleanupError);
        }
    } cleanup{directory};

    const std::filesystem::path output = directory
        / (binary ? "modeler-carriers-binary.dxf"
                  : "modeler-carriers-ascii.dxf");
    const std::string outputName = output.string();
    SemanticSink producer("dxfRW", "write");
    producer.enableModelerCarrierProbe();
    dxfRW writer(outputName.c_str());
    producer.configureWrite(&writer);
    const bool writeSucceeded = writer.write(&producer, DRW::AC1024, binary);
    if (!writeSucceeded || !producer.writeRecipeSucceeded()) {
        std::cerr << "modeler carrier probe write failed: binary=" << binary
                  << ", writer=" << writeSucceeded
                  << ", recipe=" << producer.writeRecipeSucceeded()
                  << ", error=" << static_cast<int>(writer.getError()) << '\n';
        return false;
    }

    const auto validate = [&](bool legacyExt) {
        SemanticSink consumer("dxfRW", "read");
        dxfRW reader(outputName.c_str());
        const bool readSucceeded = reader.read(&consumer, legacyExt);
        if (!readSucceeded || !consumer.diagnostics.empty()) {
            std::cerr << "modeler carrier probe read failed: binary=" << binary
                      << ", ext=" << legacyExt
                      << ", reader=" << readSucceeded
                      << ", error=" << static_cast<int>(reader.getError())
                      << ", diagnostics=" << consumer.diagnostics.size() << '\n';
            return false;
        }

        const struct Expected {
            const char* layer;
            DRW::ETYPE type;
            const char* body;
        } expected[] = {
            {"probe_carrier_3dsolid", DRW::E3DSOLID, "solid-body"},
            {"probe_carrier_region", DRW::REGION, "region-body"},
            {"probe_carrier_body", DRW::BODY, "body-body"}};
        for (const Expected& item : expected) {
            const RecordRow* record = findEntityRecordByLayer(
                consumer, "MODELER_GEOMETRY", item.layer);
            const std::string payload = std::string("ACIS 7.0\n")
                + item.body + '\n';
            const std::size_t bodyLength = std::strlen(item.body);
            if (record == nullptr
                || !fieldEqualsForLayer(consumer, "MODELER_GEOMETRY",
                    item.layer, "entityType",
                    std::to_string(static_cast<int>(item.type)))
                || !fieldEqualsForLayer(consumer, "MODELER_GEOMETRY",
                    item.layer, "rawByteCount",
                    std::to_string(payload.size()))
                || !fieldEqualsForLayer(consumer, "MODELER_GEOMETRY",
                    item.layer, "dxfPayloadChunk.count", "2")
                || !fieldEqualsForLayer(consumer, "MODELER_GEOMETRY",
                    item.layer, "dxfPayloadChunk.0.groupCode", "1")
                || !fieldEqualsForLayer(consumer, "MODELER_GEOMETRY",
                    item.layer, "dxfPayloadChunk.0.length", "8")
                || !fieldEqualsForLayer(consumer, "MODELER_GEOMETRY",
                    item.layer, "dxfPayloadChunk.1.groupCode", "1")
                || !fieldEqualsForLayer(consumer, "MODELER_GEOMETRY",
                    item.layer, "dxfPayloadChunk.1.offset", "9")
                || !fieldEqualsForLayer(consumer, "MODELER_GEOMETRY",
                    item.layer, "dxfPayloadChunk.1.length",
                    std::to_string(bodyLength))
                || !fieldEqualsForLayer(consumer, "MODELER_GEOMETRY",
                    item.layer, "hasDwgInlineAcisPayload", "false")
                || !fieldEqualsForLayer(consumer, "MODELER_GEOMETRY",
                    item.layer, "hasDataStorageRecord", "false"))
            {
                std::cerr << "modeler carrier callback mismatch: layer="
                          << item.layer << ", record=" << (record != nullptr)
                          << ", records=" << consumer.records.size()
                          << ", carriers=" << consumer.carriers.size() << '\n';
                return false;
            }

            std::size_t matchingCarriers = 0;
            for (const CarrierRow& carrier : consumer.carriers) {
                if (carrier.recordId == record->id
                    && carrier.source.find("dxfModelerEntityInlinePayload")
                        != std::string::npos
                    && carrier.size == payload.size()
                    && carrier.digest == sha256(payload.data(), payload.size())
                    && carrier.disposition == "preserved")
                    ++matchingCarriers;
            }
            if (matchingCarriers != 1) {
                std::cerr << "modeler carrier identity mismatch: layer="
                          << item.layer << ", matches=" << matchingCarriers
                          << ", payloadBytes=" << payload.size() << '\n';
                return false;
            }
        }
        const auto modelerCarriers = std::count_if(
            consumer.carriers.begin(), consumer.carriers.end(),
            [](const CarrierRow& carrier) {
                return carrier.source.find(
                    "dxfModelerEntityInlinePayload") != std::string::npos;
            });
        if (modelerCarriers != 3) {
            std::cerr << "modeler carrier probe count mismatch: records="
                      << consumer.records.size() << ", carriers="
                      << consumer.carriers.size() << ", inlineModelerCarriers="
                      << modelerCarriers << '\n';
            return false;
        }
        return true;
    };
    const bool currentModePasses = validate(false);
    if (!currentModePasses)
        std::cerr << "modeler carrier probe failed in ext=false mode\n";
    const bool legacyModePasses = validate(true);
    if (!legacyModePasses)
        std::cerr << "modeler carrier probe failed in ext=true mode\n";
    return currentModePasses && legacyModePasses;
}
#endif
}
