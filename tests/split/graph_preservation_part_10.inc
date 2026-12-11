namespace {
void testAcisWireframeDecodeInputControls(TestContext& t, const std::vector<std::uint8_t>& bytes,
        const DRW_SabParseLimits& exactLimits,
        const DRW_SabParseOutcome& graphBaseline,
        const DRW_SabParseLimits& decodeDefaults,
        DRW_SabParseLimits& decodeLimits, DRW_AcisBrep& decoded) {
    DRW_SabParseOutcome decodedOutcome;
    DRW_AcisBrep decodeBaselineBrep;
    DRW_SabParseOutcome decodeBaseline;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(bytes.begin(), bytes.end()),
                 decodeBaselineBrep, decodeBaseline, decodeDefaults)
                 && decodeBaselineBrep.vertices.size() == 1u
                 && decodeBaseline.extractionWorkUnitsProcessed > 0u
                 && decodeBaseline.outputItemsAccounted > 0u,
             "SAB decoder reports bounded extraction and output counters");

    decodeLimits = exactLimits;
    decodeLimits.maxStringBytes = 1024u * 1024u;
    decodeLimits.maxCumulativeStringBytes = decodeBaseline.stringBytesAccounted;
    decodeLimits.maxGraphWorkUnits = graphBaseline.graphWorkUnitsProcessed;
    decodeLimits.maxGraphItems = graphBaseline.graphItemsAccounted;
    decodeLimits.maxExtractionWorkUnits =
        decodeBaseline.extractionWorkUnitsProcessed;
    decodeLimits.maxOutputItems = decodeBaseline.outputItemsAccounted;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(bytes.begin(), bytes.end()),
                 decoded, decodedOutcome, decodeLimits)
                 && decodedOutcome.complete
                 && decodedOutcome.graphWorkUnitsProcessed
                        == graphBaseline.graphWorkUnitsProcessed
                 && decodedOutcome.graphItemsAccounted
                        == graphBaseline.graphItemsAccounted
                 && decodedOutcome.stringBytesAccounted
                        == decodeLimits.maxCumulativeStringBytes
                 && decodedOutcome.extractionWorkUnitsProcessed
                        == decodeLimits.maxExtractionWorkUnits
                 && decodedOutcome.outputItemsAccounted
                        == decodeLimits.maxOutputItems
                 && decoded.vertices.size() == 1u,
             "SAB convenience decoder shares exact parser, graph, and projection budgets");

    std::vector<unsigned char> prefixed {0xAAu, 0xBBu, 0xCCu};
    prefixed.insert(prefixed.end(), bytes.begin(), bytes.end());
    DRW_SabParseLimits prefixedLimits = decodeLimits;
    prefixedLimits.maxInputBytes = prefixed.size();
    DRW_SabParseOutcome prefixedOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 prefixed, decoded, prefixedOutcome, prefixedLimits)
                 && prefixedOutcome.complete
                 && prefixedOutcome.sourceByteCount == bytes.size()
                 && prefixedOutcome.graphWorkUnitsProcessed
                        == graphBaseline.graphWorkUnitsProcessed
                 && prefixedOutcome.outputItemsAccounted
                        == decodeBaseline.outputItemsAccounted
                 && decoded.vertices.size() == 1u,
             "SAB signature prefix is excluded from candidate parse accounting");

    const std::vector<std::uint8_t> shiftedBytes = shiftSabBits(bytes, 3u);
    DRW_AcisBrep shiftedDecoded;
    DRW_SabParseOutcome shiftedOutcome;
    DRW_SabParseLimits shiftedLimits = decodeDefaults;
    shiftedLimits.maxInputBytes = shiftedBytes.size();
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(shiftedBytes.begin(),
                                            shiftedBytes.end()),
                 shiftedDecoded, shiftedOutcome, shiftedLimits)
                 && shiftedOutcome.complete
                 && shiftedOutcome.sourceByteCount == bytes.size()
                 && shiftedOutcome.consumedByteCount == bytes.size()
                 && shiftedOutcome.trailingByteCount == 0u
                 && shiftedDecoded.vertices.size() == 1u
                 && shiftedDecoded.vertices[0].valid
                 && shiftedDecoded.vertices[0].point.x == 1.0
                 && shiftedDecoded.vertices[0].point.y == 2.0
                 && shiftedDecoded.vertices[0].point.z == 3.0,
             "SAB bit-shifted stream parses without a realigned candidate copy");
}

void testAcisWireframeLoopCycleProjection(TestContext& t, const DRW_SabParseLimits& decodeDefaults,
        std::vector<std::uint8_t>& loopCycleBytes,
        DRW_SabParseOutcome& loopCycleOutcome) {
    loopCycleBytes = repeatedLoopCycleSab(4u, 4u, 4u);
    DRW_AcisBrep loopCycleBrep;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(loopCycleBytes.begin(),
                                            loopCycleBytes.end()),
                 loopCycleBrep, loopCycleOutcome, decodeDefaults)
                 && loopCycleBrep.faces.size() == 4u
                 && loopCycleBrep.faces[0].loops.size() == 4u
                 && loopCycleBrep.faces[1].loops.size() == 4u
                 && loopCycleBrep.faces[2].loops.size() == 4u
                 && loopCycleBrep.faces[3].loops.size() == 4u
                 && loopCycleBrep.faces[0].loops[0].nodeIndex
                        == loopCycleBrep.faces[3].loops[0].nodeIndex
                 && loopCycleBrep.faces[0].loops[0].coedgeCount == 4
                 && loopCycleBrep.faces[0].loops[0].coedgeNodeIndices
                        == std::vector<int>{8, 9, 10, 11}
                 && loopCycleBrep.faces[0].loops[0].coedgeEdgeNodeIndices
                        == std::vector<int>{-1, -1, -1, -1}
                 && loopCycleBrep.faces[0].loops[3].coedgeCount == 4
                 && loopCycleOutcome.extractionWorkUnitsProcessed > 0u,
             "SAB extraction preserves shared 4x4 cyclic output across faces");
    bool sharedLoopOutputPreserved = loopCycleBrep.faces.size() == 4u;
    for (const DRW_AcisFace& face : loopCycleBrep.faces) {
        sharedLoopOutputPreserved = sharedLoopOutputPreserved
            && face.loops.size() == 4u;
        for (std::size_t i = 0; i < face.loops.size(); ++i) {
            sharedLoopOutputPreserved = sharedLoopOutputPreserved
                && face.loops[i].nodeIndex
                    == loopCycleBrep.faces.front().loops[i].nodeIndex
                && face.loops[i].coedgeCount == 4
                && face.loops[i].coedgeNodeIndices
                    == loopCycleBrep.faces.front().loops[i]
                           .coedgeNodeIndices
                && face.loops[i].coedgeEdgeNodeIndices
                    == loopCycleBrep.faces.front().loops[i]
                           .coedgeEdgeNodeIndices;
        }
    }
    t.expect(sharedLoopOutputPreserved,
             "SAB shared-loop memoization preserves each face's ordered loop projection");

    const std::vector<std::uint8_t> oneLoopCycleBytes =
        repeatedLoopCycleSab(1u, 4u, 4u);
    DRW_AcisBrep oneLoopCycleBrep;
    DRW_SabParseOutcome oneLoopCycleOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(oneLoopCycleBytes.begin(),
                                            oneLoopCycleBytes.end()),
                 oneLoopCycleBrep, oneLoopCycleOutcome, decodeDefaults)
                 && oneLoopCycleBrep.faces.size() == 1u
                 && loopCycleOutcome.extractionWorkUnitsProcessed
                        > oneLoopCycleOutcome.extractionWorkUnitsProcessed,
             "SAB shared-cycle work counter includes per-face loop-chain visits");
    t.expect(loopCycleOutcome.extractionWorkUnitsProcessed
                 < oneLoopCycleOutcome.extractionWorkUnitsProcessed * 4u,
             "SAB shared-loop ring and next-link scans are cached without deduplicating face output");
}

void testAcisWireframeSharedVertexAndSurfaceControls(TestContext& t, const DRW_SabParseLimits& decodeDefaults) {
    const std::vector<std::uint8_t> oneSharedVertexEdgeBytes =
        sharedVertexEdgesSab(1u);
    DRW_AcisBrep oneSharedVertexEdgeBrep;
    DRW_SabParseOutcome oneSharedVertexEdgeOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(oneSharedVertexEdgeBytes.begin(),
                                            oneSharedVertexEdgeBytes.end()),
                 oneSharedVertexEdgeBrep, oneSharedVertexEdgeOutcome,
                 decodeDefaults)
                 && oneSharedVertexEdgeBrep.vertices.size() == 1u
                 && oneSharedVertexEdgeBrep.edges.size() == 1u
                 && oneSharedVertexEdgeBrep.edges[0].hasStart
                 && oneSharedVertexEdgeBrep.edges[0].hasEnd
                 && acisCoordNear(oneSharedVertexEdgeBrep.edges[0].start,
                                  1.0, 2.0, 3.0)
                 && acisCoordNear(oneSharedVertexEdgeBrep.edges[0].end,
                                  1.0, 2.0, 3.0),
             "SAB shared-vertex baseline resolves both edge endpoints");

    const std::vector<std::uint8_t> sharedVertexEdges =
        sharedVertexEdgesSab(8u);
    DRW_AcisBrep sharedVertexEdgesBrep;
    DRW_SabParseOutcome sharedVertexEdgesOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedVertexEdges.begin(),
                                            sharedVertexEdges.end()),
                 sharedVertexEdgesBrep, sharedVertexEdgesOutcome,
                 decodeDefaults)
                 && sharedVertexEdgesBrep.vertices.size() == 1u
                 && sharedVertexEdgesBrep.edges.size() == 8u
                 && std::all_of(
                     sharedVertexEdgesBrep.edges.begin(),
                     sharedVertexEdgesBrep.edges.end(),
                     [](const DRW_AcisEdge& edge) {
                         return edge.hasStart && edge.hasEnd
                             && acisCoordNear(edge.start, 1.0, 2.0, 3.0)
                             && acisCoordNear(edge.end, 1.0, 2.0, 3.0);
                     })
                 && sharedVertexEdgesOutcome.extractionWorkUnitsProcessed
                        > oneSharedVertexEdgeOutcome
                              .extractionWorkUnitsProcessed
                 && sharedVertexEdgesOutcome.extractionWorkUnitsProcessed
                        < oneSharedVertexEdgeOutcome
                                  .extractionWorkUnitsProcessed * 8u,
             "SAB shared-vertex projection retains eight edges without rescanning point tokens per endpoint");

    DRW_SabParseLimits sharedVertexExact;
    sharedVertexExact.maxExtractionWorkUnits =
        sharedVertexEdgesOutcome.extractionWorkUnitsProcessed;
    sharedVertexExact.maxOutputItems =
        sharedVertexEdgesOutcome.outputItemsAccounted;
    DRW_AcisBrep sharedVertexExactBrep;
    DRW_SabParseOutcome sharedVertexExactOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedVertexEdges.begin(),
                                            sharedVertexEdges.end()),
                 sharedVertexExactBrep, sharedVertexExactOutcome,
                 sharedVertexExact)
                 && sharedVertexExactOutcome.extractionWorkUnitsProcessed
                        == sharedVertexExact.maxExtractionWorkUnits
                 && sharedVertexExactOutcome.outputItemsAccounted
                        == sharedVertexExact.maxOutputItems,
             "SAB shared-vertex cache admits exact extraction and cache-item budgets");

    DRW_SabParseLimits sharedVertexOver = sharedVertexExact;
    --sharedVertexOver.maxExtractionWorkUnits;
    DRW_AcisBrep rejectedSharedVertexBrep;
    DRW_SabParseOutcome rejectedSharedVertexOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedVertexEdges.begin(),
                                            sharedVertexEdges.end()),
                 rejectedSharedVertexBrep, rejectedSharedVertexOutcome,
                 sharedVertexOver)
                 && rejectedSharedVertexBrep.empty()
                 && rejectedSharedVertexOutcome.resourceLimitExceeded,
             "SAB shared-vertex projection refuses one work unit below its measured bound");

    const std::vector<std::uint8_t> oneSharedSurfaceFaceBytes =
        sharedSurfaceFacesSab(1u);
    DRW_AcisBrep oneSharedSurfaceFaceBrep;
    DRW_SabParseOutcome oneSharedSurfaceFaceOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(oneSharedSurfaceFaceBytes.begin(),
                                            oneSharedSurfaceFaceBytes.end()),
                 oneSharedSurfaceFaceBrep, oneSharedSurfaceFaceOutcome,
                 decodeDefaults)
                 && oneSharedSurfaceFaceBrep.faces.size() == 1u
                 && oneSharedSurfaceFaceBrep.faces[0].surfaceType
                        == DRW_AcisSurface::Plane
                 && oneSharedSurfaceFaceBrep.faces[0].hasSurface
                 && oneSharedSurfaceFaceBrep.faces[0].hasUDir
                 && acisCoordNear(oneSharedSurfaceFaceBrep.faces[0].p0,
                                  1.0, 2.0, 3.0)
                 && acisCoordNear(oneSharedSurfaceFaceBrep.faces[0].p1,
                                  0.0, 0.0, 1.0)
                 && acisCoordNear(oneSharedSurfaceFaceBrep.faces[0].p2,
                                  1.0, 0.0, 0.0),
             "SAB shared-surface baseline projects complete plane parameters");

    const std::vector<std::uint8_t> sharedSurfaceFaces =
        sharedSurfaceFacesSab(8u);
    DRW_AcisBrep sharedSurfaceFacesBrep;
    DRW_SabParseOutcome sharedSurfaceFacesOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedSurfaceFaces.begin(),
                                            sharedSurfaceFaces.end()),
                 sharedSurfaceFacesBrep, sharedSurfaceFacesOutcome,
                 decodeDefaults)
                 && sharedSurfaceFacesBrep.faces.size() == 8u
                 && std::all_of(
                     sharedSurfaceFacesBrep.faces.begin(),
                     sharedSurfaceFacesBrep.faces.end(),
                     [](const DRW_AcisFace& face) {
                         return face.surfaceType == DRW_AcisSurface::Plane
                             && face.hasSurface && face.hasUDir
                             && acisCoordNear(face.p0, 1.0, 2.0, 3.0)
                             && acisCoordNear(face.p1, 0.0, 0.0, 1.0)
                             && acisCoordNear(face.p2, 1.0, 0.0, 0.0);
                     })
                 && sharedSurfaceFacesOutcome.extractionWorkUnitsProcessed
                        > oneSharedSurfaceFaceOutcome
                              .extractionWorkUnitsProcessed
                 && sharedSurfaceFacesOutcome.extractionWorkUnitsProcessed
                        < oneSharedSurfaceFaceOutcome
                                  .extractionWorkUnitsProcessed * 8u,
             "SAB shared-surface memoization preserves each face projection without rescanning surface tokens");

    DRW_SabParseLimits sharedSurfaceExact;
    sharedSurfaceExact.maxExtractionWorkUnits =
        sharedSurfaceFacesOutcome.extractionWorkUnitsProcessed;
    sharedSurfaceExact.maxOutputItems =
        sharedSurfaceFacesOutcome.outputItemsAccounted;
    DRW_AcisBrep sharedSurfaceExactBrep;
    DRW_SabParseOutcome sharedSurfaceExactOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedSurfaceFaces.begin(),
                                            sharedSurfaceFaces.end()),
                 sharedSurfaceExactBrep, sharedSurfaceExactOutcome,
                 sharedSurfaceExact)
                 && sharedSurfaceExactOutcome.extractionWorkUnitsProcessed
                        == sharedSurfaceExact.maxExtractionWorkUnits
                 && sharedSurfaceExactOutcome.outputItemsAccounted
                        == sharedSurfaceExact.maxOutputItems,
             "SAB shared-surface cache admits exact extraction and cache-item budgets");

    DRW_SabParseLimits sharedSurfaceOver = sharedSurfaceExact;
    --sharedSurfaceOver.maxExtractionWorkUnits;
    DRW_AcisBrep rejectedSharedSurfaceBrep;
    DRW_SabParseOutcome rejectedSharedSurfaceOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedSurfaceFaces.begin(),
                                            sharedSurfaceFaces.end()),
                 rejectedSharedSurfaceBrep, rejectedSharedSurfaceOutcome,
                 sharedSurfaceOver)
                 && rejectedSharedSurfaceBrep.empty()
                 && rejectedSharedSurfaceOutcome.resourceLimitExceeded,
             "SAB shared-surface projection refuses one work unit below its measured bound");
}

void testAcisWireframeOrderedFaceControls(TestContext& t, const DRW_SabParseLimits& decodeDefaults) {
    const std::vector<std::uint8_t> oneOrderedFaceBytes =
        orderedFaceLinksSab(1u);
    DRW_AcisBrep oneOrderedFaceBrep;
    DRW_SabParseOutcome oneOrderedFaceOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(oneOrderedFaceBytes.begin(),
                                            oneOrderedFaceBytes.end()),
                 oneOrderedFaceBrep, oneOrderedFaceOutcome, decodeDefaults)
                 && oneOrderedFaceBrep.faces.size() == 1u
                 && oneOrderedFaceBrep.faces[0].surfaceType
                        == DRW_AcisSurface::Plane
                 && oneOrderedFaceBrep.faces[0].hasSurface
                 && oneOrderedFaceBrep.faces[0].hasUDir
                 && acisCoordNear(oneOrderedFaceBrep.faces[0].p0,
                                  1.0, 2.0, 3.0)
                 && acisCoordNear(oneOrderedFaceBrep.faces[0].p1,
                                  0.0, 0.0, 1.0)
                 && acisCoordNear(oneOrderedFaceBrep.faces[0].p2,
                                  1.0, 0.0, 0.0)
                 && oneOrderedFaceBrep.faces[0].loops.size() == 1u
                 && oneOrderedFaceBrep.faces[0].loops[0].nodeIndex == 2
                 && oneOrderedFaceBrep.faces[0].loops[0].coedgeCount == 0u,
             "SAB ordered face-link baseline preserves first matching surface and loop");

    const std::vector<std::uint8_t> orderedFaces = orderedFaceLinksSab(8u);
    DRW_AcisBrep orderedFacesBrep;
    DRW_SabParseOutcome orderedFacesOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(orderedFaces.begin(),
                                            orderedFaces.end()),
                 orderedFacesBrep, orderedFacesOutcome, decodeDefaults)
                 && orderedFacesBrep.faces.size() == 8u
                 && std::all_of(
                     orderedFacesBrep.faces.begin(),
                     orderedFacesBrep.faces.end(),
                     [](const DRW_AcisFace& face) {
                         return face.surfaceType == DRW_AcisSurface::Plane
                             && face.hasSurface && face.hasUDir
                             && acisCoordNear(face.p0, 1.0, 2.0, 3.0)
                             && acisCoordNear(face.p1, 0.0, 0.0, 1.0)
                             && acisCoordNear(face.p2, 1.0, 0.0, 0.0)
                             && face.loops.size() == 1u
                             && face.loops[0].nodeIndex == 2
                             && face.loops[0].coedgeCount == 0u;
                     })
                 && orderedFacesOutcome.extractionWorkUnitsProcessed
                        == oneOrderedFaceOutcome.extractionWorkUnitsProcessed
                               + 49u,
             "SAB combined face-reference scan preserves first matches at exactly seven work units per added face");

    DRW_SabParseLimits orderedFacesExact;
    orderedFacesExact.maxExtractionWorkUnits =
        orderedFacesOutcome.extractionWorkUnitsProcessed;
    orderedFacesExact.maxOutputItems = orderedFacesOutcome.outputItemsAccounted;
    DRW_AcisBrep orderedFacesExactBrep;
    DRW_SabParseOutcome orderedFacesExactOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(orderedFaces.begin(),
                                            orderedFaces.end()),
                 orderedFacesExactBrep, orderedFacesExactOutcome,
                 orderedFacesExact)
                 && orderedFacesExactOutcome.extractionWorkUnitsProcessed
                        == orderedFacesExact.maxExtractionWorkUnits
                 && orderedFacesExactOutcome.outputItemsAccounted
                        == orderedFacesExact.maxOutputItems,
             "SAB combined face-reference scan admits exact work and output-item limits");

    DRW_SabParseLimits orderedFacesUnder = orderedFacesExact;
    --orderedFacesUnder.maxExtractionWorkUnits;
    DRW_AcisBrep rejectedOrderedFacesBrep;
    DRW_SabParseOutcome rejectedOrderedFacesOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(orderedFaces.begin(),
                                            orderedFaces.end()),
                 rejectedOrderedFacesBrep, rejectedOrderedFacesOutcome,
                 orderedFacesUnder)
                 && rejectedOrderedFacesBrep.empty()
                 && rejectedOrderedFacesOutcome.resourceLimitExceeded,
             "SAB combined face-reference scan refuses one work unit below its measured bound");
}

void testAcisWireframeCurveAndEdgeReferenceControls(TestContext& t, const DRW_SabParseLimits& decodeDefaults) {
    const std::vector<std::uint8_t> oneSharedCurveEdgeBytes =
        sharedCurveEdgesSab(1u);
    DRW_AcisBrep oneSharedCurveEdgeBrep;
    DRW_SabParseOutcome oneSharedCurveEdgeOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(oneSharedCurveEdgeBytes.begin(),
                                            oneSharedCurveEdgeBytes.end()),
                 oneSharedCurveEdgeBrep, oneSharedCurveEdgeOutcome,
                 decodeDefaults)
                 && oneSharedCurveEdgeBrep.edges.size() == 1u
                 && oneSharedCurveEdgeBrep.edges[0].curveType
                        == DRW_AcisCurve::Straight
                 && oneSharedCurveEdgeBrep.edges[0].hasCurve
                 && acisCoordNear(oneSharedCurveEdgeBrep.edges[0].p0,
                                  10.0, 20.0, 30.0)
                 && acisCoordNear(oneSharedCurveEdgeBrep.edges[0].p1,
                                  1.0, 0.0, 0.0),
             "SAB shared-curve baseline projects scalar straight-curve parameters");

    const std::vector<std::uint8_t> sharedCurveEdges =
        sharedCurveEdgesSab(8u);
    DRW_AcisBrep sharedCurveEdgesBrep;
    DRW_SabParseOutcome sharedCurveEdgesOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedCurveEdges.begin(),
                                            sharedCurveEdges.end()),
                 sharedCurveEdgesBrep, sharedCurveEdgesOutcome,
                 decodeDefaults)
                 && sharedCurveEdgesBrep.edges.size() == 8u
                 && std::all_of(
                     sharedCurveEdgesBrep.edges.begin(),
                     sharedCurveEdgesBrep.edges.end(),
                     [](const DRW_AcisEdge& edge) {
                         return edge.curveType == DRW_AcisCurve::Straight
                             && edge.hasCurve
                             && acisCoordNear(edge.p0, 10.0, 20.0, 30.0)
                             && acisCoordNear(edge.p1, 1.0, 0.0, 0.0);
                     })
                 && sharedCurveEdgesOutcome.extractionWorkUnitsProcessed
                        > oneSharedCurveEdgeOutcome
                              .extractionWorkUnitsProcessed
                 && sharedCurveEdgesOutcome.extractionWorkUnitsProcessed
                        < oneSharedCurveEdgeOutcome
                                  .extractionWorkUnitsProcessed * 8u,
             "SAB shared scalar curve memoization preserves each edge without rescanning curve tokens");

    DRW_SabParseLimits sharedCurveExact;
    sharedCurveExact.maxExtractionWorkUnits =
        sharedCurveEdgesOutcome.extractionWorkUnitsProcessed;
    sharedCurveExact.maxOutputItems =
        sharedCurveEdgesOutcome.outputItemsAccounted;
    DRW_AcisBrep sharedCurveExactBrep;
    DRW_SabParseOutcome sharedCurveExactOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedCurveEdges.begin(),
                                            sharedCurveEdges.end()),
                 sharedCurveExactBrep, sharedCurveExactOutcome,
                 sharedCurveExact)
                 && sharedCurveExactOutcome.extractionWorkUnitsProcessed
                        == sharedCurveExact.maxExtractionWorkUnits
                 && sharedCurveExactOutcome.outputItemsAccounted
                        == sharedCurveExact.maxOutputItems,
             "SAB shared scalar curve cache admits exact extraction and cache-item budgets");

    DRW_SabParseLimits sharedCurveOver = sharedCurveExact;
    --sharedCurveOver.maxExtractionWorkUnits;
    DRW_AcisBrep rejectedSharedCurveBrep;
    DRW_SabParseOutcome rejectedSharedCurveOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedCurveEdges.begin(),
                                            sharedCurveEdges.end()),
                 rejectedSharedCurveBrep, rejectedSharedCurveOutcome,
                 sharedCurveOver)
                 && rejectedSharedCurveBrep.empty()
                 && rejectedSharedCurveOutcome.resourceLimitExceeded,
             "SAB shared scalar curve projection refuses one work unit below its measured bound");

    const std::vector<std::uint8_t> oneSharedEdgeReferenceBytes =
        sharedEndpointCurveEdgesSab(1u);
    DRW_AcisBrep oneSharedEdgeReferenceBrep;
    DRW_SabParseOutcome oneSharedEdgeReferenceOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(oneSharedEdgeReferenceBytes.begin(),
                                            oneSharedEdgeReferenceBytes.end()),
                 oneSharedEdgeReferenceBrep, oneSharedEdgeReferenceOutcome,
                 decodeDefaults)
                 && oneSharedEdgeReferenceBrep.edges.size() == 1u
                 && oneSharedEdgeReferenceBrep.edges[0].hasStart
                 && oneSharedEdgeReferenceBrep.edges[0].hasEnd
                 && acisCoordNear(oneSharedEdgeReferenceBrep.edges[0].start,
                                  1.0, 2.0, 3.0)
                 && acisCoordNear(oneSharedEdgeReferenceBrep.edges[0].end,
                                  4.0, 5.0, 6.0)
                 && oneSharedEdgeReferenceBrep.edges[0].curveType
                        == DRW_AcisCurve::Straight
                 && oneSharedEdgeReferenceBrep.edges[0].hasCurve
                 && acisCoordNear(oneSharedEdgeReferenceBrep.edges[0].p0,
                                  10.0, 20.0, 30.0)
                 && acisCoordNear(oneSharedEdgeReferenceBrep.edges[0].p1,
                                  1.0, 0.0, 0.0),
             "SAB edge-reference baseline preserves endpoint and curve selection");

    const std::vector<std::uint8_t> sharedEdgeReferenceBytes =
        sharedEndpointCurveEdgesSab(8u);
    DRW_AcisBrep sharedEdgeReferenceBrep;
    DRW_SabParseOutcome sharedEdgeReferenceOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedEdgeReferenceBytes.begin(),
                                            sharedEdgeReferenceBytes.end()),
                 sharedEdgeReferenceBrep, sharedEdgeReferenceOutcome,
                 decodeDefaults)
                 && sharedEdgeReferenceBrep.edges.size() == 8u
                 && std::all_of(
                     sharedEdgeReferenceBrep.edges.begin(),
                     sharedEdgeReferenceBrep.edges.end(),
                     [](const DRW_AcisEdge& edge) {
                         return edge.hasStart && edge.hasEnd
                             && acisCoordNear(edge.start, 1.0, 2.0, 3.0)
                             && acisCoordNear(edge.end, 4.0, 5.0, 6.0)
                             && edge.curveType == DRW_AcisCurve::Straight
                             && edge.hasCurve
                             && acisCoordNear(edge.p0, 10.0, 20.0, 30.0)
                             && acisCoordNear(edge.p1, 1.0, 0.0, 0.0);
                     })
                 && sharedEdgeReferenceOutcome.extractionWorkUnitsProcessed
                        - oneSharedEdgeReferenceOutcome
                              .extractionWorkUnitsProcessed
                        == 7u * 6u,
             "SAB edge endpoint/curve projection selects first references in one pass");

    DRW_SabParseLimits sharedEdgeReferenceExact;
    sharedEdgeReferenceExact.maxExtractionWorkUnits =
        sharedEdgeReferenceOutcome.extractionWorkUnitsProcessed;
    sharedEdgeReferenceExact.maxOutputItems =
        sharedEdgeReferenceOutcome.outputItemsAccounted;
    DRW_AcisBrep exactSharedEdgeReferenceBrep;
    DRW_SabParseOutcome exactSharedEdgeReferenceOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedEdgeReferenceBytes.begin(),
                                            sharedEdgeReferenceBytes.end()),
                 exactSharedEdgeReferenceBrep,
                 exactSharedEdgeReferenceOutcome, sharedEdgeReferenceExact)
                 && exactSharedEdgeReferenceOutcome.extractionWorkUnitsProcessed
                        == sharedEdgeReferenceExact.maxExtractionWorkUnits
                 && exactSharedEdgeReferenceOutcome.outputItemsAccounted
                        == sharedEdgeReferenceExact.maxOutputItems,
             "SAB combined edge-reference scan admits exact work/output limits");

    DRW_SabParseLimits sharedEdgeReferenceOver = sharedEdgeReferenceExact;
    --sharedEdgeReferenceOver.maxExtractionWorkUnits;
    DRW_AcisBrep rejectedSharedEdgeReferenceBrep;
    DRW_SabParseOutcome rejectedSharedEdgeReferenceOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedEdgeReferenceBytes.begin(),
                                            sharedEdgeReferenceBytes.end()),
                 rejectedSharedEdgeReferenceBrep,
                 rejectedSharedEdgeReferenceOutcome, sharedEdgeReferenceOver)
                 && rejectedSharedEdgeReferenceBrep.empty()
                 && rejectedSharedEdgeReferenceOutcome.resourceLimitExceeded,
             "SAB combined edge-reference scan refuses one unit below measured work");

    const std::vector<std::uint8_t> oneSharedIntcurveEdgeBytes =
        sharedIntcurveEdgesSab(1u);
    DRW_AcisBrep oneSharedIntcurveEdgeBrep;
    DRW_SabParseOutcome oneSharedIntcurveEdgeOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(oneSharedIntcurveEdgeBytes.begin(),
                                            oneSharedIntcurveEdgeBytes.end()),
                 oneSharedIntcurveEdgeBrep, oneSharedIntcurveEdgeOutcome,
                 decodeDefaults)
                 && oneSharedIntcurveEdgeBrep.edges.size() == 1u
                 && oneSharedIntcurveEdgeBrep.edges[0].curveType
                        == DRW_AcisCurve::Intcurve
                 && oneSharedIntcurveEdgeBrep.edges[0].hasCurve
                 && oneSharedIntcurveEdgeBrep.edges[0].controlPoints.size() == 2u
                 && acisCoordNear(
                     oneSharedIntcurveEdgeBrep.edges[0].controlPoints[0],
                     7.0, 8.0, 9.0)
                 && acisCoordNear(
                     oneSharedIntcurveEdgeBrep.edges[0].controlPoints[1],
                     10.0, 11.0, 12.0),
             "SAB shared-intcurve baseline recovers its control polygon");

    const std::vector<std::uint8_t> sharedIntcurveEdges =
        sharedIntcurveEdgesSab(8u);
    DRW_AcisBrep sharedIntcurveEdgesBrep;
    DRW_SabParseOutcome sharedIntcurveEdgesOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedIntcurveEdges.begin(),
                                            sharedIntcurveEdges.end()),
                 sharedIntcurveEdgesBrep, sharedIntcurveEdgesOutcome,
                 decodeDefaults)
                 && sharedIntcurveEdgesBrep.edges.size() == 8u
                 && std::all_of(
                     sharedIntcurveEdgesBrep.edges.begin(),
                     sharedIntcurveEdgesBrep.edges.end(),
                     [](const DRW_AcisEdge& edge) {
                         return edge.curveType == DRW_AcisCurve::Intcurve
                             && edge.hasCurve
                             && edge.controlPoints.size() == 2u
                             && acisCoordNear(edge.controlPoints[0],
                                              7.0, 8.0, 9.0)
                             && acisCoordNear(edge.controlPoints[1],
                                              10.0, 11.0, 12.0);
                     })
                 && sharedIntcurveEdgesBrep.edges[0].controlPoints.data()
                        != sharedIntcurveEdgesBrep.edges[1].controlPoints.data()
                 && sharedIntcurveEdgesOutcome.extractionWorkUnitsProcessed
                        > oneSharedIntcurveEdgeOutcome
                              .extractionWorkUnitsProcessed
                 && sharedIntcurveEdgesOutcome.extractionWorkUnitsProcessed
                        < oneSharedIntcurveEdgeOutcome
                                  .extractionWorkUnitsProcessed * 8u,
             "SAB shared intcurve memoization preserves separate edge vectors without rescanning subtype knots");

    DRW_SabParseLimits sharedIntcurveExact;
    sharedIntcurveExact.maxExtractionWorkUnits =
        sharedIntcurveEdgesOutcome.extractionWorkUnitsProcessed;
    sharedIntcurveExact.maxOutputItems =
        sharedIntcurveEdgesOutcome.outputItemsAccounted;
    DRW_AcisBrep sharedIntcurveExactBrep;
    DRW_SabParseOutcome sharedIntcurveExactOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedIntcurveEdges.begin(),
                                            sharedIntcurveEdges.end()),
                 sharedIntcurveExactBrep, sharedIntcurveExactOutcome,
                 sharedIntcurveExact)
                 && sharedIntcurveExactOutcome.extractionWorkUnitsProcessed
                        == sharedIntcurveExact.maxExtractionWorkUnits
                 && sharedIntcurveExactOutcome.outputItemsAccounted
                        == sharedIntcurveExact.maxOutputItems,
             "SAB shared intcurve cache admits exact extraction and output-item budgets");

    DRW_SabParseLimits sharedIntcurveOver = sharedIntcurveExact;
    --sharedIntcurveOver.maxExtractionWorkUnits;
    DRW_AcisBrep rejectedSharedIntcurveBrep;
    DRW_SabParseOutcome rejectedSharedIntcurveOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(sharedIntcurveEdges.begin(),
                                            sharedIntcurveEdges.end()),
                 rejectedSharedIntcurveBrep, rejectedSharedIntcurveOutcome,
                 sharedIntcurveOver)
                 && rejectedSharedIntcurveBrep.empty()
                 && rejectedSharedIntcurveOutcome.resourceLimitExceeded,
             "SAB shared intcurve projection refuses one work unit below its measured bound");
}

void testAcisWireframeUnprojectedRecordControls(TestContext& t, const DRW_SabParseLimits& decodeDefaults) {
    const std::vector<std::uint8_t> oneUnprojectedRecord =
        unprojectedRecordsSab(1u);
    DRW_AcisBrep oneUnprojectedBrep;
    DRW_SabParseOutcome oneUnprojectedOutcome;
    const std::vector<std::uint8_t> eightUnprojectedRecords =
        unprojectedRecordsSab(8u);
    DRW_AcisBrep eightUnprojectedBrep;
    DRW_SabParseOutcome eightUnprojectedOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(oneUnprojectedRecord.begin(),
                                            oneUnprojectedRecord.end()),
                 oneUnprojectedBrep, oneUnprojectedOutcome, decodeDefaults)
                 && drw_decodeAcisWireframeWithLimits(
                     std::vector<unsigned char>(eightUnprojectedRecords.begin(),
                                                eightUnprojectedRecords.end()),
                     eightUnprojectedBrep, eightUnprojectedOutcome,
                     decodeDefaults)
                 && oneUnprojectedBrep.empty()
                 && eightUnprojectedBrep.empty()
                 && eightUnprojectedOutcome.extractionWorkUnitsProcessed
                        - oneUnprojectedOutcome.extractionWorkUnitsProcessed
                        == 7u,
             "SAB unprojected nodes incur one candidate scan each");

    DRW_SabParseLimits unprojectedExact;
    unprojectedExact.maxExtractionWorkUnits =
        eightUnprojectedOutcome.extractionWorkUnitsProcessed;
    unprojectedExact.maxOutputItems =
        eightUnprojectedOutcome.outputItemsAccounted;
    DRW_AcisBrep unprojectedExactBrep;
    DRW_SabParseOutcome unprojectedExactOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(eightUnprojectedRecords.begin(),
                                            eightUnprojectedRecords.end()),
                 unprojectedExactBrep, unprojectedExactOutcome,
                 unprojectedExact)
                 && unprojectedExactOutcome.extractionWorkUnitsProcessed
                        == unprojectedExact.maxExtractionWorkUnits
                 && unprojectedExactOutcome.outputItemsAccounted
                        == unprojectedExact.maxOutputItems,
             "SAB single-pass candidate scan admits exact work/output budgets");

    DRW_SabParseLimits unprojectedOver = unprojectedExact;
    --unprojectedOver.maxExtractionWorkUnits;
    DRW_AcisBrep rejectedUnprojectedBrep;
    DRW_SabParseOutcome rejectedUnprojectedOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(eightUnprojectedRecords.begin(),
                                            eightUnprojectedRecords.end()),
                 rejectedUnprojectedBrep, rejectedUnprojectedOutcome,
                 unprojectedOver)
                 && rejectedUnprojectedBrep.empty()
                 && rejectedUnprojectedOutcome.resourceLimitExceeded,
             "SAB single-pass candidate scan refuses one work unit below its bound");
}

void testAcisWireframeLoopCycleBudgetControls(TestContext& t, const DRW_SabParseLimits& decodeDefaults,
        const std::vector<std::uint8_t>& loopCycleBytes,
        const DRW_SabParseOutcome& loopCycleOutcome) {
    const std::vector<std::uint8_t> largerLoopCycleBytes =
        repeatedLoopCycleSab(8u, 8u, 8u);
    DRW_AcisBrep largerLoopCycleBrep;
    DRW_SabParseOutcome largerLoopCycleOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(largerLoopCycleBytes.begin(),
                                            largerLoopCycleBytes.end()),
                 largerLoopCycleBrep, largerLoopCycleOutcome, decodeDefaults)
                 && largerLoopCycleBrep.faces.size() == 8u
                 && largerLoopCycleBrep.faces[0].loops.size() == 8u
                 && largerLoopCycleBrep.faces[7].loops.size() == 8u
                 && largerLoopCycleBrep.faces[0].loops[7].coedgeCount == 8
                 && largerLoopCycleOutcome.extractionWorkUnitsProcessed
                        > loopCycleOutcome.extractionWorkUnitsProcessed,
             "SAB extraction bounds the generated shared 8x8 cycle workload");

    DRW_SabParseLimits loopCycleExact = decodeDefaults;
    loopCycleExact.maxInputBytes = loopCycleBytes.size();
    loopCycleExact.maxRecords = loopCycleOutcome.recordsProcessed;
    loopCycleExact.maxTags = loopCycleOutcome.tagsProcessed;
    loopCycleExact.maxCumulativeStringBytes =
        loopCycleOutcome.stringBytesAccounted;
    loopCycleExact.maxGraphWorkUnits =
        loopCycleOutcome.graphWorkUnitsProcessed;
    loopCycleExact.maxGraphItems = loopCycleOutcome.graphItemsAccounted;
    loopCycleExact.maxExtractionWorkUnits =
        loopCycleOutcome.extractionWorkUnitsProcessed;
    loopCycleExact.maxOutputItems = loopCycleOutcome.outputItemsAccounted;
    loopCycleExact.maxTokenCapacityItems =
        loopCycleOutcome.tokenCapacityItemsAccounted;
    loopCycleExact.maxTypePartCapacityItems =
        loopCycleOutcome.typePartCapacityPeakItems;
    DRW_AcisBrep exactLoopCycleBrep;
    DRW_SabParseOutcome exactLoopCycleOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(loopCycleBytes.begin(),
                                            loopCycleBytes.end()),
                 exactLoopCycleBrep, exactLoopCycleOutcome, loopCycleExact)
                 && exactLoopCycleBrep.faces.size() == 4u
                 && exactLoopCycleOutcome.extractionWorkUnitsProcessed
                        == loopCycleExact.maxExtractionWorkUnits,
             "SAB cyclic shared-reference extraction admits exact work budget");

    DRW_SabParseLimits loopCycleOver = loopCycleExact;
    --loopCycleOver.maxExtractionWorkUnits;
    DRW_AcisBrep rejectedLoopCycleBrep;
    DRW_SabParseOutcome rejectedLoopCycleOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(loopCycleBytes.begin(),
                                            loopCycleBytes.end()),
                 rejectedLoopCycleBrep, rejectedLoopCycleOutcome,
                 loopCycleOver)
                 && rejectedLoopCycleBrep.empty()
                 && rejectedLoopCycleOutcome.resourceLimitExceeded
                 && rejectedLoopCycleOutcome.complete,
             "SAB cyclic revisits stop at one under the shared work budget");
}

void testAcisWireframeDecodeFailureBudgetControls(TestContext& t, const std::vector<std::uint8_t>& bytes,
        const DRW_SabParseLimits& decodeLimits, DRW_AcisBrep& decoded) {
    DRW_SabParseLimits graphDecodeOver = decodeLimits;
    graphDecodeOver.maxGraphItems = 0u;
    DRW_SabParseOutcome graphDecodeOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(bytes.begin(), bytes.end()),
                 decoded, graphDecodeOutcome, graphDecodeOver)
                 && decoded.empty()
                 && graphDecodeOutcome.resourceLimitExceeded
                 && graphDecodeOutcome.complete,
             "SAB convenience decoder reports graph-cap failure after valid framing");

    DRW_SabParseLimits extractionDecodeOver = decodeLimits;
    --extractionDecodeOver.maxExtractionWorkUnits;
    DRW_SabParseOutcome extractionDecodeOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(bytes.begin(), bytes.end()),
                 decoded, extractionDecodeOutcome, extractionDecodeOver)
                 && decoded.empty()
                 && extractionDecodeOutcome.resourceLimitExceeded
                 && extractionDecodeOutcome.complete,
             "SAB decoder rejects extraction revisits beyond their cap");

    DRW_SabParseLimits outputDecodeOver = decodeLimits;
    --outputDecodeOver.maxOutputItems;
    DRW_SabParseOutcome outputDecodeOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(bytes.begin(), bytes.end()),
                 decoded, outputDecodeOutcome, outputDecodeOver)
                 && decoded.empty()
                 && outputDecodeOutcome.resourceLimitExceeded
                 && outputDecodeOutcome.complete,
             "SAB decoder rejects projected output beyond its cap");
}

void testAcisWireframeDiagnosticBudgetControls(TestContext& t, DRW_AcisBrep& decoded) {
    const std::vector<std::uint8_t> unresolvedVertexSab =
        vertexSab(21800u, 3u, 99u);
    DRW_AcisBrep unresolvedVertex;
    DRW_SabParseOutcome unresolvedOutcome;
    DRW_SabParseLimits unresolvedLimits;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(unresolvedVertexSab.begin(),
                                            unresolvedVertexSab.end()),
                 unresolvedVertex, unresolvedOutcome, unresolvedLimits)
                 && unresolvedVertex.vertices.size() == 1u
                 && unresolvedVertex.diagnostics.size() == 1u,
             "SAB projection keeps the bounded missing-point diagnostic");

    const std::vector<std::uint8_t> resolvedVertexSab =
        vertexSab(21800u, 3u, 0u);
    DRW_AcisBrep resolvedVertex;
    DRW_SabParseOutcome resolvedOutcome;
    t.expect(drw_decodeAcisWireframeWithOutcome(
                 std::vector<unsigned char>(resolvedVertexSab.begin(),
                                            resolvedVertexSab.end()),
                 resolvedVertex, resolvedOutcome)
                 && resolvedVertex.diagnostics.empty()
                 && unresolvedOutcome.outputItemsAccounted
                        >= resolvedOutcome.outputItemsAccounted
                 && unresolvedOutcome.outputItemsAccounted
                            - resolvedOutcome.outputItemsAccounted
                        == 2u,
             "SAB diagnostic budget counts staging and published result slots");

    DRW_SabParseLimits diagnosticExactLimits = unresolvedLimits;
    diagnosticExactLimits.maxInputBytes = unresolvedVertexSab.size();
    diagnosticExactLimits.maxRecords = unresolvedOutcome.recordsProcessed;
    diagnosticExactLimits.maxTags = unresolvedOutcome.tagsProcessed;
    diagnosticExactLimits.maxStringBytes = 29u;
    diagnosticExactLimits.maxCumulativeStringBytes =
        unresolvedOutcome.stringBytesAccounted;
    diagnosticExactLimits.maxGraphWorkUnits =
        unresolvedOutcome.graphWorkUnitsProcessed;
    diagnosticExactLimits.maxGraphItems = unresolvedOutcome.graphItemsAccounted;
    diagnosticExactLimits.maxExtractionWorkUnits =
        unresolvedOutcome.extractionWorkUnitsProcessed;
    diagnosticExactLimits.maxOutputItems = unresolvedOutcome.outputItemsAccounted;
    DRW_AcisBrep diagnosticExactOutput;
    DRW_SabParseOutcome diagnosticExactOutcome;
    t.expect(drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(unresolvedVertexSab.begin(),
                                            unresolvedVertexSab.end()),
                 diagnosticExactOutput, diagnosticExactOutcome,
                 diagnosticExactLimits)
                 && diagnosticExactOutput.diagnostics.size() == 1u
                 && diagnosticExactOutcome.stringBytesAccounted
                        == diagnosticExactLimits.maxCumulativeStringBytes
                 && diagnosticExactOutcome.outputItemsAccounted
                        == diagnosticExactLimits.maxOutputItems,
             "SAB diagnostic construction admits exact work and string caps");

    DRW_SabParseLimits diagnosticStringOver;
    diagnosticStringOver.maxStringBytes = 28u;
    DRW_SabParseOutcome diagnosticStringOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(unresolvedVertexSab.begin(),
                                            unresolvedVertexSab.end()),
                 decoded, diagnosticStringOutcome, diagnosticStringOver)
                 && decoded.empty()
                 && diagnosticStringOutcome.resourceLimitExceeded
                 && diagnosticStringOutcome.complete,
             "SAB decoder pre-admits generated diagnostic string limits");

    DRW_SabParseLimits diagnosticOutputOver = unresolvedLimits;
    diagnosticOutputOver.maxOutputItems =
        unresolvedOutcome.outputItemsAccounted - 1u;
    DRW_SabParseOutcome diagnosticOutputOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(unresolvedVertexSab.begin(),
                                            unresolvedVertexSab.end()),
                 decoded, diagnosticOutputOutcome, diagnosticOutputOver)
                 && decoded.empty()
                 && diagnosticOutputOutcome.resourceLimitExceeded
                 && diagnosticOutputOutcome.complete,
             "SAB decoder pre-admits diagnostic and geometry vector growth");
}

void testAcisWireframeInputByteBudgetControls(TestContext& t, const std::vector<std::uint8_t>& bytes,
        const DRW_SabParseLimits& exactLimits, DRW_AcisBrep& decoded) {
    DRW_SabParseLimits decodeOver = exactLimits;
    --decodeOver.maxInputBytes;
    DRW_SabParseOutcome decodeOutcome;
    t.expect(!drw_decodeAcisWireframeWithLimits(
                 std::vector<unsigned char>(bytes.begin(), bytes.end()),
                 decoded, decodeOutcome, decodeOver)
                 && decoded.empty()
                 && decodeOutcome.resourceLimitExceeded,
             "SAB convenience decoder refuses an over-budget raw carrier");
}

void testAcisWireframeDecodeBudgets(
    TestContext& t, const std::vector<std::uint8_t>& bytes,
    const DRW_SabParseLimits& exactLimits,
    const DRW_SabParseOutcome& graphBaseline) {
    DRW_SabParseLimits decodeDefaults;
    DRW_SabParseLimits decodeLimits;
    DRW_AcisBrep decoded;
    std::vector<std::uint8_t> loopCycleBytes;
    DRW_SabParseOutcome loopCycleOutcome;
    testAcisWireframeDecodeInputControls(t, bytes, exactLimits, graphBaseline,
        decodeDefaults, decodeLimits, decoded);
    testAcisWireframeLoopCycleProjection(t, decodeDefaults, loopCycleBytes,
                                         loopCycleOutcome);
    testAcisWireframeSharedVertexAndSurfaceControls(t, decodeDefaults);
    testAcisWireframeOrderedFaceControls(t, decodeDefaults);
    testAcisWireframeCurveAndEdgeReferenceControls(t, decodeDefaults);
    testAcisWireframeUnprojectedRecordControls(t, decodeDefaults);
    testAcisWireframeLoopCycleBudgetControls(t, decodeDefaults,
        loopCycleBytes, loopCycleOutcome);
    testAcisWireframeDecodeFailureBudgetControls(t, bytes, decodeLimits,
                                                  decoded);
    testAcisWireframeDiagnosticBudgetControls(t, decoded);
    testAcisWireframeInputByteBudgetControls(t, bytes, exactLimits, decoded);
}

void testAcisParseBudgets(TestContext& t) {
    const std::vector<std::uint8_t> bytes = vertexSab(21800u, 3u);
    DRW_SabData baselineData;
    DRW_SabParseOutcome baseline;
    t.expect(drw_parseSabWithOutcome(bytes.data(), bytes.size(),
                                     baselineData, baseline)
                 && baseline.complete
                 && baseline.recordsProcessed == 3u
                 && baseline.tagsProcessed > 0u
                 && baseline.stringBytesAccounted > 0u
                 && baseline.tokenCapacityItemsAccounted > 0u,
             "SAB default parse reports deterministic budget counters");

    DRW_AcisModel graphBaselineModel;
    DRW_SabParseOutcome graphBaseline;
    DRW_SabParseLimits graphDefaults;
    t.expect(drw_buildAcisModelWithLimits(
                 baselineData, graphBaselineModel, graphBaseline,
                 graphDefaults)
                 && graphBaselineModel.nodes.size()
                        == baselineData.records.size()
                 && graphBaseline.graphWorkUnitsProcessed > 0u
                 && graphBaseline.graphItemsAccounted > 0u
                 && graphBaseline.stringBytesAccounted > 0u,
             "SAB graph builder reports deterministic copy and reference budgets");

    std::size_t expectedGraphItems = baselineData.records.size() * 2u;
    for (const DRW_SabRecord& record : baselineData.records) {
        expectedGraphItems += record.tokens.size();
        for (const DRW_SabToken& token : record.tokens) {
            if (token.tag == DRW_SabTag::Pointer)
                ++expectedGraphItems;
        }
    }
    t.expect(graphBaseline.graphItemsAccounted == expectedGraphItems,
             "SAB graph budget includes reference-count planner slots");

    DRW_SabParseLimits exactGraphLimits;
    exactGraphLimits.maxGraphWorkUnits =
        graphBaseline.graphWorkUnitsProcessed;
    exactGraphLimits.maxGraphItems = graphBaseline.graphItemsAccounted;
    exactGraphLimits.maxCumulativeStringBytes =
        graphBaseline.stringBytesAccounted;
    DRW_AcisModel exactGraphModel;
    DRW_SabParseOutcome exactGraphOutcome;
    t.expect(drw_buildAcisModelWithLimits(
                 baselineData, exactGraphModel, exactGraphOutcome,
                 exactGraphLimits)
                 && exactGraphOutcome.graphWorkUnitsProcessed
                        == exactGraphLimits.maxGraphWorkUnits
                 && exactGraphOutcome.graphItemsAccounted
                        == exactGraphLimits.maxGraphItems
                 && exactGraphOutcome.stringBytesAccounted
                        == exactGraphLimits.maxCumulativeStringBytes,
             "SAB graph builder admits exact work, item, and string budgets");

    DRW_SabParseLimits graphWorkOver = exactGraphLimits;
    --graphWorkOver.maxGraphWorkUnits;
    DRW_AcisModel rejectedGraph;
    DRW_SabParseOutcome graphWorkOutcome;
    t.expect(!drw_buildAcisModelWithLimits(
                 baselineData, rejectedGraph, graphWorkOutcome,
                 graphWorkOver)
                 && rejectedGraph.nodes.empty()
                 && graphWorkOutcome.resourceLimitExceeded,
             "SAB graph builder rejects work beyond its configured cap");

    DRW_SabParseLimits graphItemsOver = exactGraphLimits;
    --graphItemsOver.maxGraphItems;
    DRW_SabParseOutcome graphItemsOutcome;
    t.expect(!drw_buildAcisModelWithLimits(
                 baselineData, rejectedGraph, graphItemsOutcome,
                 graphItemsOver)
                 && rejectedGraph.nodes.empty()
                 && graphItemsOutcome.resourceLimitExceeded,
             "SAB graph builder rejects nodes, tokens, or refs beyond its cap");

    DRW_SabParseLimits graphStringOver = exactGraphLimits;
    --graphStringOver.maxCumulativeStringBytes;
    DRW_SabParseOutcome graphStringOutcome;
    t.expect(!drw_buildAcisModelWithLimits(
                 baselineData, rejectedGraph, graphStringOutcome,
                 graphStringOver)
                 && rejectedGraph.nodes.empty()
                 && graphStringOutcome.resourceLimitExceeded,
             "SAB graph builder rejects copied strings beyond their aggregate cap");

    DRW_SabParseLimits exactLimits;
    exactLimits.maxInputBytes = bytes.size();
    exactLimits.maxRecords = baseline.recordsProcessed;
    exactLimits.maxTags = baseline.tagsProcessed;
    exactLimits.maxStringBytes = 16u;
    exactLimits.maxCumulativeStringBytes = baseline.stringBytesAccounted;
    exactLimits.maxTokenCapacityItems =
        baseline.tokenCapacityItemsAccounted;
    DRW_SabData exactData;
    DRW_SabParseOutcome exactOutcome;
    t.expect(drw_parseSabWithLimits(bytes.data(), bytes.size(), exactData,
                                    exactOutcome, exactLimits)
                 && exactOutcome.complete
                 && exactOutcome.recordsProcessed == exactLimits.maxRecords
                 && exactOutcome.tagsProcessed == exactLimits.maxTags
                 && exactOutcome.stringBytesAccounted
                        == exactLimits.maxCumulativeStringBytes
                 && exactOutcome.tokenCapacityItemsAccounted
                        == exactLimits.maxTokenCapacityItems,
             "SAB parser admits exact input, record, tag, string, and token-capacity budgets");

    DRW_SabParseLimits tokenCapacityOver = exactLimits;
    --tokenCapacityOver.maxTokenCapacityItems;
    DRW_SabData tokenCapacityRejected;
    DRW_SabParseOutcome tokenCapacityOutcome;
    t.expect(!drw_parseSabWithLimits(bytes.data(), bytes.size(),
                                    tokenCapacityRejected,
                                    tokenCapacityOutcome,
                                    tokenCapacityOver)
                 && tokenCapacityRejected.records.empty()
                 && tokenCapacityOutcome.resourceLimitExceeded
                 && tokenCapacityOutcome.tokenCapacityItemsAccounted
                        <= tokenCapacityOver.maxTokenCapacityItems,
             "SAB parser refuses token-vector reserve beyond its aggregate cap");

    const std::vector<std::uint8_t> extendedTypeBytes =
        extendedEntityTypeSab();
    DRW_SabData extendedTypeData;
    DRW_SabParseOutcome extendedTypeOutcome;
    t.expect(!extendedTypeBytes.empty()
                 && drw_parseSabWithOutcome(
                        extendedTypeBytes.data(), extendedTypeBytes.size(),
                        extendedTypeData, extendedTypeOutcome)
                 && extendedTypeData.records[0].type == "poi-nt"
                 && extendedTypeOutcome.typePartCapacityPeakItems == 2u,
             "SAB extended entity names report bounded temporary part capacity");

    DRW_SabParseLimits extendedTypeExact = exactLimits;
    extendedTypeExact.maxInputBytes = extendedTypeBytes.size();
    extendedTypeExact.maxRecords = extendedTypeOutcome.recordsProcessed;
    extendedTypeExact.maxTags = extendedTypeOutcome.tagsProcessed;
    extendedTypeExact.maxCumulativeStringBytes =
        extendedTypeOutcome.stringBytesAccounted;
    extendedTypeExact.maxTokenCapacityItems =
        extendedTypeOutcome.tokenCapacityItemsAccounted;
    extendedTypeExact.maxTypePartCapacityItems =
        extendedTypeOutcome.typePartCapacityPeakItems;
    DRW_SabData extendedExactData;
    DRW_SabParseOutcome extendedExactOutcome;
    t.expect(drw_parseSabWithLimits(
                 extendedTypeBytes.data(), extendedTypeBytes.size(),
                 extendedExactData, extendedExactOutcome,
                 extendedTypeExact)
                 && extendedExactOutcome.typePartCapacityPeakItems
                        == extendedTypeExact.maxTypePartCapacityItems,
             "SAB parser admits exact extended-type temporary capacity");

    DRW_SabParseLimits extendedTypeOver = extendedTypeExact;
    --extendedTypeOver.maxTypePartCapacityItems;
    DRW_SabData extendedRejected;
    DRW_SabParseOutcome extendedRejectedOutcome;
    t.expect(!drw_parseSabWithLimits(
                 extendedTypeBytes.data(), extendedTypeBytes.size(),
                 extendedRejected, extendedRejectedOutcome,
                 extendedTypeOver)
                 && extendedRejected.records.empty()
                 && extendedRejectedOutcome.resourceLimitExceeded,
             "SAB parser refuses extended-type temporary capacity beyond cap");

    DRW_SabParseLimits inputOver = exactLimits;
    --inputOver.maxInputBytes;
    DRW_SabData rejected;
    DRW_SabParseOutcome inputOutcome;
    t.expect(!drw_parseSabWithLimits(bytes.data(), bytes.size(), rejected,
                                     inputOutcome, inputOver)
                 && rejected.records.empty()
                 && inputOutcome.resourceLimitExceeded
                 && inputOutcome.recordsProcessed == 0u,
             "SAB parser rejects input one byte over its cap before allocation");

    DRW_SabParseLimits recordOver = exactLimits;
    --recordOver.maxRecords;
    DRW_SabParseOutcome recordOutcome;
    t.expect(!drw_parseSabWithLimits(bytes.data(), bytes.size(), rejected,
                                     recordOutcome, recordOver)
                 && rejected.records.empty()
                 && recordOutcome.resourceLimitExceeded
                 && recordOutcome.recordsProcessed
                        == recordOver.maxRecords,
             "SAB parser rejects a record beyond the configured record cap");

    DRW_SabParseLimits tagOver = exactLimits;
    --tagOver.maxTags;
    DRW_SabParseOutcome tagOutcome;
    t.expect(!drw_parseSabWithLimits(bytes.data(), bytes.size(), rejected,
                                     tagOutcome, tagOver)
                 && rejected.records.empty()
                 && tagOutcome.resourceLimitExceeded
                 && tagOutcome.tagsProcessed == tagOver.maxTags,
             "SAB parser rejects a tag beyond the configured work cap");

    DRW_SabParseLimits stringOver = exactLimits;
    stringOver.maxStringBytes = 15u;
    DRW_SabParseOutcome stringOutcome;
    t.expect(!drw_parseSabWithLimits(bytes.data(), bytes.size(), rejected,
                                     stringOutcome, stringOver)
                 && rejected.records.empty()
                 && stringOutcome.resourceLimitExceeded,
             "SAB parser rejects one wire string beyond its per-string cap");

    DRW_SabParseLimits aggregateStringOver = exactLimits;
    --aggregateStringOver.maxCumulativeStringBytes;
    DRW_SabParseOutcome aggregateStringOutcome;
    t.expect(!drw_parseSabWithLimits(bytes.data(), bytes.size(), rejected,
                                     aggregateStringOutcome,
                                     aggregateStringOver)
                 && rejected.records.empty()
                 && aggregateStringOutcome.resourceLimitExceeded,
             "SAB parser rejects aggregate retained strings beyond their cap");

    std::vector<std::uint8_t> nested = bytes;
    const std::array<std::uint8_t, 7> pointType {{
        static_cast<std::uint8_t>(DRW_SabTag::EntityType), 5u,
        'p', 'o', 'i', 'n', 't'
    }};
    const auto typeAt = std::search(nested.begin(), nested.end(),
                                    pointType.begin(), pointType.end());
    t.expect(typeAt != nested.end(), "SAB subtype vector locates point record");
    if (typeAt != nested.end()) {
        const auto endAt = std::find(typeAt + pointType.size(), nested.end(),
                                     static_cast<std::uint8_t>(
                                         DRW_SabTag::RecordEnd));
        t.expect(endAt != nested.end(),
                 "SAB subtype vector locates point record boundary");
        if (endAt != nested.end()) {
            const auto endIndex = static_cast<std::size_t>(
                std::distance(nested.begin(), endAt));
            nested.insert(nested.begin() + endIndex,
                          {static_cast<std::uint8_t>(
                               DRW_SabTag::SubtypeStart),
                           static_cast<std::uint8_t>(
                               DRW_SabTag::SubtypeEnd)});
            DRW_SabParseLimits oneLevel;
            oneLevel.maxSubtypeDepth = 1u;
            DRW_SabData nestedData;
            DRW_SabParseOutcome nestedOutcome;
            t.expect(drw_parseSabWithLimits(
                         nested.data(), nested.size(), nestedData,
                         nestedOutcome, oneLevel)
                         && nestedOutcome.complete,
                     "SAB parser accepts a subtype at its exact depth cap");

            oneLevel.maxSubtypeDepth = 0u;
            DRW_SabParseOutcome depthOutcome;
            t.expect(!drw_parseSabWithLimits(
                         nested.data(), nested.size(), rejected,
                         depthOutcome, oneLevel)
                         && rejected.records.empty()
                         && depthOutcome.resourceLimitExceeded,
                     "SAB parser rejects subtype nesting beyond its depth cap");
        }
    }

    testAcisWireframeDecodeBudgets(t, bytes, exactLimits, graphBaseline);

}

void writeU32(std::string& bytes, std::size_t offset, std::uint32_t value) {
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

void appendProxyChunk(std::vector<std::uint8_t>& stream,
                      std::uint32_t opcode,
                      const std::vector<std::uint8_t>& payload);

void testProxyBounds(TestContext& t) {
    const DRW_ProxyGraphicDecodeResult empty =
        DRW_ProxyGraphicDecoder::inspect("");
    t.expect(empty.completed() && empty.consumedByteCount == 0,
             "proxy inspector accepts empty stream");

    const DRW_ProxyGraphicDecodeResult shortHeader =
        DRW_ProxyGraphicDecoder::inspect(std::string(7, '\0'));
    t.expect(shortHeader.stopReason == DRW_ProxyGraphicStopReason::ShortHeader,
             "proxy inspector rejects short stream header");

    std::string invalidSize(16, '\0');
    writeU32(invalidSize, 8, 4);
    t.expect(DRW_ProxyGraphicDecoder::inspect(invalidSize).stopReason
                 == DRW_ProxyGraphicStopReason::InvalidChunkSize,
             "proxy inspector rejects undersized chunk");

    std::string truncated(16, '\0');
    writeU32(truncated, 8, 16);
    t.expect(DRW_ProxyGraphicDecoder::inspect(truncated).stopReason
                 == DRW_ProxyGraphicStopReason::TruncatedChunk,
             "proxy inspector rejects truncated chunk");

    std::string unknown(16, '\0');
    writeU32(unknown, 8, 8);
    writeU32(unknown, 12, 0xdeadbeefu);
    const DRW_ProxyGraphicDecodeResult skipped =
        DRW_ProxyGraphicDecoder::inspect(unknown);
    t.expect(skipped.completed() && skipped.skippedUnsupportedChunkCount == 1
                 && skipped.consumedByteCount == unknown.size(),
             "proxy inspector accounts unsupported chunks without emitting");

    DRW_ProxyGraphicLimits limits;
    limits.maxChunkCount = 0;
    t.expect(DRW_ProxyGraphicDecoder::inspect(unknown, limits).stopReason
                 == DRW_ProxyGraphicStopReason::ChunkLimit,
             "proxy inspector enforces chunk resource limit");
}

class UnhandledProxyMarkerCapture final : public ProxyGraphicCapture {
public:
    bool setSubentityMarker(std::uint32_t) override { return false; }
};

void testProxySubentityMarkers(TestContext& t) {
    std::vector<std::uint8_t> stream(8u, 0u);
    const auto appendMarker = [&stream](std::uint32_t marker) {
        std::vector<std::uint8_t> payload;
        appendU32(payload, marker);
        appendProxyChunk(stream, 19u, payload);
    };
    const auto appendCircle = [&stream](double x) {
        std::vector<std::uint8_t> payload;
        appendDouble(payload, x); appendDouble(payload, 0.0);
        appendDouble(payload, 0.0); // center
        appendDouble(payload, 1.0); // radius
        appendDouble(payload, 0.0); appendDouble(payload, 0.0);
        appendDouble(payload, 1.0); // normal
        appendProxyChunk(stream, 2u, payload);
    };
    appendMarker(0x1234u);
    appendCircle(1.0);
    appendMarker(0x5678u);
    appendCircle(2.0);

    const std::string encoded(reinterpret_cast<const char*>(stream.data()),
                              stream.size());
    const DRW_ProxyGraphicDecodeResult inspected =
        DRW_ProxyGraphicDecoder::inspect(encoded);
    t.expect(inspected.completed()
                 && inspected.recognizedPrimitiveChunkCount == 2u
                 && inspected.recognizedControlChunkCount == 2u
                 && inspected.subentityMarkerCount == 2u
                 && inspected.skippedUnsupportedChunkCount == 0u,
             "proxy inspector recognizes SUBENT_MARKER control chunks");

    DRW_Point parent;
    parent.handle = 0x77u;
    ProxyGraphicCapture capture;
    const DRW_ProxyGraphicDecodeResult decoded =
        DRW_ProxyGraphicDecoder::decode(encoded, DRW::AC1021, capture, parent);
    t.expect(decoded.completed() && decoded.subentityMarkerCount == 2u
                 && decoded.recognizedControlChunkCount == 2u
                 && decoded.unhandledSubentityMarkerCount == 0u
                 && capture.markers == std::vector<std::uint32_t>{0x1234u,
                                                                   0x5678u}
                 && capture.circleMarkers
                        == std::vector<std::uint32_t>{0x1234u, 0x5678u},
             "proxy marker changes bind in order to subsequent emitted primitives");

    UnhandledProxyMarkerCapture unhandled;
    const DRW_ProxyGraphicDecodeResult partial =
        DRW_ProxyGraphicDecoder::decode(encoded, DRW::AC1021, unhandled,
                                        parent);
    t.expect(partial.completed() && partial.subentityMarkerCount == 2u
                 && partial.unhandledSubentityMarkerCount == 2u
                 && partial.emittedPrimitiveCount == 2u,
             "proxy decode reports each marker the sink does not retain");

    std::vector<std::uint8_t> malformed(8u, 0u);
    appendProxyChunk(malformed, 19u, {0x01u, 0x02u, 0x03u});
    const std::string malformedBytes(
        reinterpret_cast<const char*>(malformed.data()), malformed.size());
    t.expect(DRW_ProxyGraphicDecoder::decode(
                 malformedBytes, DRW::AC1021, capture, parent).stopReason
                 == DRW_ProxyGraphicStopReason::InvalidChunkSize,
             "proxy SUBENT_MARKER rejects a non-RL payload length");
}

void appendProxyChunk(std::vector<std::uint8_t>& stream,
                      std::uint32_t opcode,
                      const std::vector<std::uint8_t>& payload) {
    appendU32(stream, static_cast<std::uint32_t>(payload.size() + 8u));
    appendU32(stream, opcode);
    stream.insert(stream.end(), payload.begin(), payload.end());
}

void testProxyLinetypeSentinels(TestContext& t) {
    const std::pair<std::uint32_t, const char*> profiles[] = {
        {0xFFFFFFFEu, "BYBLOCK"}, {0xFFFFFFFFu, "BYLAYER"},
        {32766u, "BYBLOCK"}, {32767u, "BYLAYER"}};
    for (const auto& profile : profiles) {
        std::vector<std::uint8_t> stream(8u, 0u);
        std::vector<std::uint8_t> lineType;
        appendU32(lineType, profile.first);
        appendProxyChunk(stream, 18u, lineType);
        std::vector<std::uint8_t> circle;
        appendDouble(circle, 0.0); appendDouble(circle, 0.0);
        appendDouble(circle, 0.0); // center
        appendDouble(circle, 1.0); // radius
        appendDouble(circle, 0.0); appendDouble(circle, 0.0);
        appendDouble(circle, 1.0); // normal
        appendProxyChunk(stream, 2u, circle);

        const std::string encoded(
            reinterpret_cast<const char*>(stream.data()), stream.size());
        DRW_Point parent;
        ProxyGraphicCapture capture;
        const DRW_ProxyGraphicDecodeResult decoded =
            DRW_ProxyGraphicDecoder::decode(
                encoded, DRW::AC1021, capture, parent);
        t.expect(decoded.completed() && capture.circles.size() == 1u
                     && capture.circles[0].lineType == profile.second,
                 std::string("proxy linetype sentinel ")
                     + std::to_string(profile.first) + " maps to "
                     + profile.second);
    }
}

void testProxyResourceIndexResolution(TestContext& t) {
    const auto makeResourceStream = [](std::uint32_t opcode,
                                       std::uint32_t index) {
        std::vector<std::uint8_t> stream(8u, 0u);
        std::vector<std::uint8_t> payload;
        appendU32(payload, index);
        appendProxyChunk(stream, opcode, payload);
        std::vector<std::uint8_t> circle;
        appendDouble(circle, 0.0); appendDouble(circle, 0.0);
        appendDouble(circle, 0.0); // center
        appendDouble(circle, 1.0); // radius
        appendDouble(circle, 0.0); appendDouble(circle, 0.0);
        appendDouble(circle, 1.0); // normal
        appendProxyChunk(stream, 2u, circle);
        return std::string(reinterpret_cast<const char*>(stream.data()),
                           stream.size());
    };

    DRW_Point parent;
    parent.layer = "ADAPTER_LAYER_ORDER";
    parent.lineType = "ADAPTER_LTYPE_ORDER";
    const std::vector<std::string> sourceLayers = {"SOURCE_LAYER_0",
                                                  "SOURCE_LAYER_1"};
    const std::vector<std::string> sourceLinetypes = {"SOURCE_LTYPE_0",
                                                      "SOURCE_LTYPE_1"};

    ProxyGraphicCapture mappedLayerCapture;
    const DRW_ProxyGraphicDecodeResult mappedLayer =
        DRW_ProxyGraphicDecoder::decode(
            makeResourceStream(16u, 1u), DRW::AC1021, mappedLayerCapture,
            parent, sourceLayers);
    t.expect(mappedLayer.completed() && mappedLayerCapture.circles.size() == 1u
                 && mappedLayerCapture.circles.front().layer == "SOURCE_LAYER_1"
                 && mappedLayerCapture.circles.front().lineType
                        == "ADAPTER_LTYPE_ORDER",
             "proxy layer index resolves by source order while omitted linetype map inherits");

    ProxyGraphicCapture mappedLinetypeCapture;
    const DRW_ProxyGraphicDecodeResult mappedLinetype =
        DRW_ProxyGraphicDecoder::decode(
            makeResourceStream(18u, 1u), DRW::AC1021,
            mappedLinetypeCapture, parent, sourceLayers, sourceLinetypes);
    t.expect(mappedLinetype.completed()
                 && mappedLinetypeCapture.circles.size() == 1u
                 && mappedLinetypeCapture.circles.front().layer
                        == "ADAPTER_LAYER_ORDER"
                 && mappedLinetypeCapture.circles.front().lineType
                        == "SOURCE_LTYPE_1",
             "proxy linetype index resolves by source order without using adapter table order");

    ProxyGraphicCapture inheritedCapture;
    const DRW_ProxyGraphicDecodeResult inherited =
        DRW_ProxyGraphicDecoder::decode(
            makeResourceStream(18u, 99u), DRW::AC1021, inheritedCapture,
            parent);
    t.expect(inherited.completed() && inheritedCapture.circles.size() == 1u
                 && inheritedCapture.circles.front().lineType
                        == "ADAPTER_LTYPE_ORDER",
             "proxy attribute inherits parent when its source lookup table is omitted");

    const std::vector<std::string> incompleteLinetypes = {"SOURCE_LTYPE_0"};
    ProxyGraphicCapture rejectedLinetypeCapture;
    const DRW_ProxyGraphicDecodeResult rejectedLinetype =
        DRW_ProxyGraphicDecoder::decode(
            makeResourceStream(18u, 1u), DRW::AC1021,
            rejectedLinetypeCapture, parent, {}, incompleteLinetypes);
    t.expect(rejectedLinetype.completed()
                 && rejectedLinetype.unresolvedResourceReferenceCount == 1u
                 && rejectedLinetypeCapture.circles.size() == 1u
                 && rejectedLinetypeCapture.circles.front().lineType == "BYLAYER",
             "proxy linetype index with an incomplete source table is counted and keeps the rendering fallback");

    const std::vector<std::string> incompleteLayers = {"SOURCE_LAYER_0", ""};
    ProxyGraphicCapture rejectedLayerCapture;
    const DRW_ProxyGraphicDecodeResult rejectedLayer =
        DRW_ProxyGraphicDecoder::decode(
            makeResourceStream(16u, 1u), DRW::AC1021,
            rejectedLayerCapture, parent, incompleteLayers);
    t.expect(rejectedLayer.completed()
                 && rejectedLayer.unresolvedResourceReferenceCount == 1u
                 && rejectedLayerCapture.circles.size() == 1u
                 && rejectedLayerCapture.circles.front().layer
                        == "ADAPTER_LAYER_ORDER",
             "proxy layer index pointing to a missing source record is counted and keeps the parent fallback");

    std::vector<std::uint8_t> remapBytes(8u, 0u);
    std::vector<std::uint8_t> layerOne;
    appendU32(layerOne, 1u);
    appendProxyChunk(remapBytes, 16u, layerOne);
    std::vector<std::uint8_t> linetypeOne;
    appendU32(linetypeOne, 1u);
    appendProxyChunk(remapBytes, 18u, linetypeOne);
    std::vector<std::uint8_t> circle;
    appendDouble(circle, 0.0); appendDouble(circle, 0.0);
    appendDouble(circle, 0.0); appendDouble(circle, 1.0);
    appendDouble(circle, 0.0); appendDouble(circle, 0.0);
    appendDouble(circle, 1.0);
    appendProxyChunk(remapBytes, 2u, circle);
    const std::string sourceCache(
        reinterpret_cast<const char*>(remapBytes.data()), remapBytes.size());
    const std::vector<std::string> targetLayers = {"SOURCE_LAYER_1",
                                                   "SOURCE_LAYER_0"};
    const std::vector<std::string> targetLinetypes = {"SOURCE_LTYPE_1",
                                                      "SOURCE_LTYPE_0"};
    std::string remappedCache = "prior cache";
    std::size_t remappedLayers = 0u;
    std::size_t remappedLinetypes = 0u;
    const bool remapped = DRW_ProxyGraphicDecoder::remapResourceIndices(
        sourceCache, sourceLayers, targetLayers, sourceLinetypes,
        targetLinetypes, remappedCache, remappedLayers,
        remappedLinetypes);
    ProxyGraphicCapture remappedCapture;
    const DRW_ProxyGraphicDecodeResult remappedReadback =
        DRW_ProxyGraphicDecoder::decode(
            remappedCache, DRW::AC1021, remappedCapture, parent,
            targetLayers, targetLinetypes);
    t.expect(remapped && remappedLayers == 1u && remappedLinetypes == 1u
                 && remappedReadback.completed()
                 && remappedCapture.circles.size() == 1u
                 && remappedCapture.circles.front().layer == "SOURCE_LAYER_1"
                 && remappedCapture.circles.front().lineType
                        == "SOURCE_LTYPE_1",
             "proxy resource remapper translates source layer and linetype slots into target table order");

    std::string preservedCache = "prior cache";
    const std::vector<std::string> missingTargetLayers = {"OTHER_LAYER"};
    t.expect(!DRW_ProxyGraphicDecoder::remapResourceIndices(
                 sourceCache, sourceLayers, missingTargetLayers,
                 sourceLinetypes, targetLinetypes, preservedCache,
                 remappedLayers, remappedLinetypes)
                 && preservedCache == "prior cache"
                 && remappedLayers == 0u && remappedLinetypes == 0u,
             "proxy resource remapper leaves output unchanged when a source name has no target row");
}

void testProxyShellMultiFaceFraming(TestContext& t) {
    // A proxy stream has an eight-byte header followed by independently sized
    // chunks. The shell face-entry count is a count of longs, not faces.
    std::vector<std::uint8_t> stream(8u, 0u);
    std::vector<std::uint8_t> shell;
    appendU32(shell, 4u); // vertices
    appendDouble(shell, 0.0); appendDouble(shell, 0.0); appendDouble(shell, 0.0);
    appendDouble(shell, 1.0); appendDouble(shell, 0.0); appendDouble(shell, 0.0);
    appendDouble(shell, 1.0); appendDouble(shell, 1.0); appendDouble(shell, 0.0);
    appendDouble(shell, 0.0); appendDouble(shell, 1.0); appendDouble(shell, 0.0);
    appendU32(shell, 8u); // two faces, four longs each
    const std::uint32_t faceEntries[] = {3u, 0u, 1u, 2u, 3u, 0u, 2u, 3u};
    for (const std::uint32_t value : faceEntries)
        appendU32(shell, value);
    appendProxyChunk(stream, 9u, shell); // SHELL

    std::vector<std::uint8_t> circle;
    appendDouble(circle, 123.5); appendDouble(circle, -67.25);
    appendDouble(circle, 9.0); // center: unique next-chunk sentinel
    appendDouble(circle, 2.25); // radius
    appendDouble(circle, 0.0); appendDouble(circle, 0.0);
    appendDouble(circle, 1.0); // normal
    appendProxyChunk(stream, 2u, circle); // CIRCLE after the shell

    const std::string encoded(
        reinterpret_cast<const char*>(stream.data()), stream.size());
    DRW_Point parent;
    ProxyGraphicCapture capture;
    const DRW_ProxyGraphicDecodeResult decoded = DRW_ProxyGraphicDecoder::decode(
        encoded, DRW::AC1027, capture, parent);

    t.expect(decoded.completed()
                 && decoded.consumedByteCount == encoded.size()
                 && decoded.recognizedPrimitiveChunkCount == 2u
                 && decoded.emittedPrimitiveCount == 2u,
             "multi-face proxy shell consumes exactly its chunk and next primitive");
    t.expect(capture.meshes.size() == 1u
                 && capture.meshes[0].vertices.size() == 4u
                 && capture.meshes[0].faces.size() == 2u
                 && capture.meshes[0].faces[0]
                        == std::vector<std::int32_t>({0, 1, 2})
                 && capture.meshes[0].faces[1]
                        == std::vector<std::int32_t>({0, 2, 3}),
             "multi-face proxy shell preserves both counted face lists");
    t.expect(capture.circles.size() == 1u
                 && capture.circles[0].basePoint.x == 123.5
                 && capture.circles[0].basePoint.y == -67.25
                 && capture.circles[0].basePoint.z == 9.0
                 && capture.circles[0].radious == 2.25,
             "following proxy circle sentinel retains its identity and payload");
}

void testDataStorageCapabilities(TestContext& t) {
    std::vector<DwgDataStorageWriterCapability> capabilities;
    t.expect(getDwgDataStorageWriterCapabilities(capabilities)
                 && capabilities.size() == 38,
             "DataStorage writer inventory exposes all 38 bindings");
    for (const DwgDataStorageWriterCapability& capability : capabilities) {
        t.expect(capability.binding != DwgDataStorageWriterBinding::None
                     && capability.operation
                            != DwgDataStorageWriterOperation::None
                     && capability.family != nullptr
                     && capability.recordName != nullptr
                     && capability.acceptsPresenceBit,
                 "DataStorage capability has executable presence-bit metadata");
        DwgDataStorageWriterCapability roundTrip;
        t.expect(getDwgDataStorageWriterCapability(capability.binding,
                                                   roundTrip)
                     && roundTrip.operation == capability.operation,
                 "DataStorage capability lookup is binding-stable");
    }
    t.expect(findDwgDataStorageWriterBinding(
                 "MATERIAL", "AcDbMaterial", "MATERIAL")
                 == DwgDataStorageWriterBinding::Material,
             "DataStorage capability resolves MATERIAL identity");
    t.expect(findDwgDataStorageWriterBinding(nullptr, "", "")
                 == DwgDataStorageWriterBinding::None,
             "DataStorage capability rejects null identity");
}

void testLibreCadThreeDimensionalAggregatePrefixes(TestContext& t) {
    const DRW_AcisVertex vertex{7, DRW_Coord(1, 2, 3), true};
    const DRW_AcisEdge edge{8, DRW_Coord(1, 2, 3), DRW_Coord(4, 5, 6), true, true};
    const DRW_AcisFace face{9, DRW_AcisSurface::Plane, true};
    const DRW_AcisBrep body{{vertex}, {edge}, {face}, true, DRW_Coord(0, 0, 0),
                            DRW_Coord(4, 5, 6), {"note"}};
    // The first 29 fields precede extLightingModel in LibreCAD's public prefix.
    const DRW_VisualStyleBody visual{{}, {}, {}, {}, {}, {}, {}, {}, {}, {},
        {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, 7, true};
    // The first 36 fields precede orphanRecordCount in the public prefix.
    const DRW_DataStorageSection section{{}, {}, {}, {}, {}, {}, {}, {}, {}, {},
        {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {},
        {}, {}, {}, {}, {}, {}, 5u, {}, true, false, false};
    t.expect(vertex.valid && vertex.point.z == 3. && vertex.pointNodeIndex == -1 &&
                 edge.hasStart && edge.hasEnd && edge.end.z == 6. && edge.curveNodeIndex == -1 &&
                 face.hasSurface && face.surfaceType == DRW_AcisSurface::Plane &&
                 face.shellNodeIndex == -1 && body.hasBBox && body.bboxMax.z == 6. &&
                 body.diagnostics.size() == 1u && body.lumps.empty() && body.shells.empty(),
             "LibreCAD ACIS aggregate prefixes preserve 3D geometry and defaults");
    t.expect(visual.extLightingModel == 7 && visual.internalOnly && !visual.hasLegacyReserved &&
                 section.orphanRecordCount == 5u && section.parseFailed &&
                 !section.structurallyValid && !section.replayAllowed && section.unboundRecordCount == 0u,
             "LibreCAD visual style and data storage prefixes preserve values and defaults");
}

void testLibreCadAggregatePrefixConstruction(TestContext& t) {
    const DRW_TableCell cell{1, 2, 3, true, false, 6, 7, 8.0, "tip", 10, 11, 12u,
        13u, 14u, 15u, 16u, 17., 18., 19., 20u, 21u, 22u, {}, {}, 25., 26., 27.,
        28., {}, {}, 31, 32u, 33, 34u, true, 36, 37., {}};
    const DRW_SectionGeometrySettings geometry{1, 2, 3, 4, 5, true, "layer", "line",
        9., "plot", 11, 12u, 13u, 14u, "hatch", 16., 17., 18.};
    const DRW_SectionTypeSettings section{1, 2, 3, {4u, 5u}, 6u, "out", 7, {geometry}};
    const DRW_TableStyleContentFormat format{1u, 2u, 3, 4, "fmt", 6., 7., 8, 9, 10u, 11.};
    const DRW_TableStyleCellStyle style{1, true, 3u, 4u, 5, 6u, format, 8,
        9., 10., 11., 12., 13., 14., 15, 16, "name", {}};
    const DRW_TableStyleRowStyle row{1u, 2., 3, 4, 5, true, 7, 8, "fmt", {}};
    std::vector<DRW_TableCell> cells;
    cells.push_back({1, 2, 3});
    t.expect(cell.m_toolTip == "tip" && cell.m_styleId == 10 && cell.m_blockHandle == 16u &&
                 cell.m_blockScale == 17. && cell.m_backgroundEnabled && cell.m_textHeight == 37. &&
                 cell.m_textStyleName.empty() && cell.m_overrideStyleType == 1 &&
                 cells.front().m_edgeFlags == 3 && cells.front().m_blockScale == 1.,
             "LibreCAD table-cell aggregate prefix preserves values and defaults");
    t.expect(geometry.m_layer == "layer" && geometry.m_hatchPattern == "hatch" &&
                 geometry.m_hatchScale == 18. && section.m_sourceHandles.size() == 2u &&
                 section.m_geometry.size() == 1u && section.m_destinationFile == "out",
             "LibreCAD section aggregate prefixes preserve nested values");
    t.expect(format.m_textStyleHandle == 10u && format.m_textHeight == 11. &&
                 style.m_contentLayout == 6u && style.m_contentFormat.m_textStyleHandle == 10u &&
                 style.m_name == "name" && row.m_textStyleHandle == 1u &&
                 row.m_valueUnitType == 8 && row.m_valueFormatString == "fmt",
             "LibreCAD table-style aggregate prefixes preserve nested values");
}

void testLibreCadStyleConstruction(TestContext& t) {
    std::vector<DRW_MLineElement> elements;
    elements.push_back({});
    elements.push_back({2.0, 6});
    elements.push_back({1.5, 7, 0x123456, 3, 0x33u, "DASH"});
    const DRW_ModelDocViewStyle style{2u, "description", true, "name", 4u};
    const DRW_ModelDocViewStyle partial{2u};
    t.expect(elements[0].color == 256 && elements[1].offset == 2.0 &&
                 elements[1].color == 6 && elements[1].linetypeIndex == -1 &&
                 elements[2].color24 == 0x123456 && elements[2].linetypeIndex == 3 &&
                 elements[2].linetypeHandle == 0x33u && elements[2].linetype == "DASH" &&
                 elements[2].colorMethod == 0 && elements[2].colorName.empty(),
             "LibreCAD MLINE element initialization preserves fields and defaults");
    t.expect(style.m_modelDocClassVersion == 2u && style.m_description == "description" &&
                 style.m_modifiedForRecompute && style.m_displayName == "name" &&
                 style.m_viewStyleFlags == 4u && partial.m_description.empty() &&
                 !partial.m_modifiedForRecompute && partial.m_viewStyleFlags == 0u,
             "LibreCAD model document style initialization preserves fields and defaults");
}

void testLibreCadRangeConstruction(TestContext& t) {
    const DRW_DwgSubrecordRange span{"span", 7u, 9u, DRW::AC1032, 1u, false};
    const DRW_DwgSubrecordRange extendedSpan{"span", 7u, 9u, DRW::AC1032, 1u, false, 4u};
    const DRW_ModelerPayloadRange payload{DRW_ModelerPayloadRange::Kind::Sat,
        DRW_ModelerPayloadRange::Section::Body, 17u, 23u};
    const DRW_ModelerPayloadRange extendedPayload{DRW_ModelerPayloadRange::Kind::Sab,
        DRW_ModelerPayloadRange::Section::Body, 17u, 23u, 29u,
        DRW_ModelerPayloadRange::Consistency::Exact,
        DRW_ModelerPayloadRange::Confidence::Marker, "SAB", 3u};
    t.expect(span.m_name == "span" && span.m_startBit == 7u && span.m_bitSize == 9u &&
                 span.m_version == DRW::AC1032 && span.m_count == 1u &&
                 !span.m_parseComplete && span.m_rawHandleCode == 0u &&
                 !extendedSpan.m_parseComplete && extendedSpan.m_rawHandleCode == 4u,
             "LibreCAD subrecord aggregate initialization preserves values");
    t.expect(payload.m_offset == 17u && payload.m_length == 23u &&
                 payload.m_bitOffset == 0u && extendedPayload.m_length == 23u &&
                 extendedPayload.m_declaredByteSize == 29u &&
                 extendedPayload.m_markerText == "SAB" && extendedPayload.m_bitOffset == 3u,
             "LibreCAD modeler range aggregate initialization preserves values");
}

void testLibreCadTableContentConstruction(TestContext& t) {
    DRW_CadValue value;
    value.m_dataType = 2;
    value.m_valueString = "stored value";
    value.m_rawData = {1, 2, 3};
    std::vector<DRW_TableCellContent> contents;
    contents.push_back({});
    contents.push_back({1});
    contents.push_back({1, "text"});
    contents.push_back({1, "text", value});
    contents.push_back({1, "text", value, 0x123u});
    t.expect(contents.size() == 5 && contents[0].m_type == 0 &&
                 contents[0].m_text.empty() && contents[0].m_handle == 0 &&
                 contents[1].m_type == 1 && contents[1].m_text.empty() &&
                 contents[2].m_text == "text" && contents[2].m_handle == 0 &&
                 contents[3].m_value.m_dataType == 2 &&
                 contents[3].m_value.m_valueString == "stored value" &&
                 contents[4].m_value.m_rawData == std::vector<std::uint8_t>({1, 2, 3}) &&
                 contents[4].m_handle == 0x123u,
             "LibreCAD table content initialization preserves all fields");
    DRW_TableCellContent copied = contents[4];
    DRW_TableCellContent moved = std::move(copied);
    t.expect(moved.m_handle == 0x123u && moved.m_value.m_valueString == "stored value" &&
                 moved.m_value.m_rawData == std::vector<std::uint8_t>({1, 2, 3}),
             "LibreCAD table content copy and move preserve values");
}

void testLibreCadTableAttributeConstruction(TestContext& t) {
    std::vector<DRW_TableCellAttribute> attributes;
    attributes.push_back({});
    attributes.push_back({0x104u});
    attributes.push_back({0x105u, 2});
    attributes.push_back({0x106u, 3, "A1"});
    attributes.push_back({0x107u, 4, "A2", 5u});
    t.expect(attributes.size() == 5 && attributes[0].m_attdefHandle == 0 &&
                 attributes[0].m_text.empty() && attributes[0].m_contentIndex == 0 &&
                 attributes[1].m_attdefHandle == 0x104u && attributes[1].m_index == 0 &&
                 attributes[2].m_attdefHandle == 0x105u && attributes[2].m_index == 2 &&
                 attributes[3].m_attdefHandle == 0x106u && attributes[3].m_index == 3 &&
                 attributes[3].m_text == "A1" && attributes[3].m_contentIndex == 0 &&
                 attributes[4].m_attdefHandle == 0x107u && attributes[4].m_index == 4 &&
                 attributes[4].m_text == "A2" && attributes[4].m_contentIndex == 5,
             "LibreCAD table attribute initialization preserves all fields");
    DRW_TableCellAttribute copied = attributes[3];
    DRW_TableCellAttribute moved = std::move(copied);
    t.expect(moved.m_attdefHandle == 0x106u && moved.m_text == "A1" &&
                 moved.m_contentIndex == 0,
             "LibreCAD table attribute copy and move preserve values");
}

void testPlanarTrimLoops(TestContext& t) {
    DRW_AcisBrep brep;
    DRW_AcisFace face;
    face.hasSurface = true;
    face.surfaceType = DRW_AcisSurface::Plane;
    face.p0 = DRW_Coord(0, 0, 0);
    face.p1 = DRW_Coord(0, 0, 1);
    face.hasDoubleSided = true;
    face.doubleSided = false;
    face.hasLoopChainObservation = true;
    face.loopChainNullTerminated = true;
    face.hasLoopUseIndexObservation = true;
    face.loopUseIndexCoversParsedLoops = true;
    face.faceLoopChainMatchesUseIndex = true;
    const auto addRing = [&](const std::vector<DRW_Coord>& points, int base) {
        if (face.loops.empty()) {
            face.loopNextNodeIndices.clear();
            face.loopUseNodeIndices.clear();
        } else {
            face.loopNextNodeIndices.back() = base;
        }
        face.loopNextNodeIndices.push_back(-1);
        face.loopUseNodeIndices.push_back(base);
        DRW_AcisFaceLoop loop;
        loop.nodeIndex = base;
        loop.hasCoedgeRingClosure = true;
        loop.coedgeRingClosed = true;
        loop.coedgeLinksReciprocal = true;
        loop.hasCoedgeEndpointChainObservation = true;
        loop.coedgeEndpointChainContinuous = true;
        loop.hasCoedgeUseIndexObservation = true;
        loop.coedgeUseIndexCoversParsedCoedges = true;
        loop.coedgeChainMatchesUseIndex = true;
        const int n = static_cast<int>(points.size());
        loop.coedgeCount = n;
        for (int i = 0; i < n; ++i) {
            DRW_AcisVertex vertex;
            vertex.nodeIndex = base + 100 + i;
            vertex.point = points[i];
            vertex.valid = true;
            brep.vertices.push_back(vertex);
            DRW_AcisEdge edge;
            edge.nodeIndex = base + 200 + i;
            edge.startVertexNodeIndex = base + 100 + i;
            edge.endVertexNodeIndex = base + 100 + (i + 1) % n;
            edge.hasCurve = true;
            edge.curveType = DRW_AcisCurve::Straight;
            edge.hasStart = true;
            edge.hasEnd = true;
            edge.start = points[i];
            edge.end = points[(i + 1) % n];
            edge.p0 = edge.start;
            edge.p1 = DRW_Coord(edge.end.x - edge.start.x, edge.end.y - edge.start.y,
                                edge.end.z - edge.start.z);
            brep.edges.push_back(edge);
            loop.coedgeNodeIndices.push_back(base + 300 + i);
            loop.coedgeUseNodeIndices.push_back(base + 300 + i);
            loop.coedgeNextNodeIndices.push_back(base + 300 + (i + 1) % n);
            loop.coedgePreviousNodeIndices.push_back(base + 300 + (i + n - 1) % n);
            loop.coedgeLoopNodeIndices.push_back(base);
            loop.coedgeEdgeNodeIndices.push_back(edge.nodeIndex);
            loop.coedgeSenseFlags.push_back(0);
            loop.coedgePCurveNodeIndices.push_back(-1);
            loop.coedgeOrientedStartVertexNodeIndices.push_back(
                edge.startVertexNodeIndex);
            loop.coedgeOrientedEndVertexNodeIndices.push_back(edge.endVertexNodeIndex);
        }
        face.loops.push_back(loop);
    };
    addRing({{0, 0, 0}, {10, 0, 0}, {0, 10, 0}}, 1000);
    addRing({{1, 1, 0}, {1, 2, 0}, {2, 1, 0}}, 2000);
    const double tol = 1e-8;
    DRW_AcisPlanarLoopLocation result = DRW_AcisPlanarLoopLocation::Outside;
    const auto check = [&](const DRW_Coord& p, DRW_AcisPlanarLoopLocation expected,
                           const char* label) {
        result = DRW_AcisPlanarLoopLocation::Outside;
        t.expect(drw_classifyAcisPlanarLoops(face, brep, p, tol, result) &&
                     result == expected,
                 label);
    };
    check({3, 3, 0}, DRW_AcisPlanarLoopLocation::Inside, "planar trim material");
    check({1.2, 1.2, 0}, DRW_AcisPlanarLoopLocation::Outside, "planar trim hole");
    check({8, 8, 0}, DRW_AcisPlanarLoopLocation::Outside, "planar trim outside");
    check({1, 1.5, 0}, DRW_AcisPlanarLoopLocation::Boundary, "planar trim hole boundary");
    check({5, 0, 0}, DRW_AcisPlanarLoopLocation::Boundary, "planar trim outer boundary");
    check({5, -tol / 2, 0}, DRW_AcisPlanarLoopLocation::Boundary,
          "planar trim boundary tolerance");
    check({5, -2 * tol, 0}, DRW_AcisPlanarLoopLocation::Outside,
          "planar trim outside boundary tolerance");
    std::swap(face.loops[0], face.loops[1]);
    face.loopNextNodeIndices[0] = face.loops[1].nodeIndex;
    check({3, 3, 0}, DRW_AcisPlanarLoopLocation::Inside,
          "planar trim accepts hole before outer ring");
    check({1.2, 1.2, 0}, DRW_AcisPlanarLoopLocation::Outside,
          "planar trim identifies reordered hole");
    std::swap(face.loops[0], face.loops[1]);
    face.loopNextNodeIndices[0] = face.loops[1].nodeIndex;
    result = DRW_AcisPlanarLoopLocation::Inside;
    const DRW_AcisFaceLoop retainedHole = face.loops.back();
    face.loops.pop_back();
    t.expect(!drw_classifyAcisPlanarLoops(face, brep, {3, 3, 0}, tol, result) &&
                 result == DRW_AcisPlanarLoopLocation::Inside,
             "missing hole refuses and preserves result");
    face.loops.push_back(retainedHole);
    t.expect(!drw_classifyAcisPlanarLoops(face, brep, {3, 3, 1}, tol, result) &&
                 result == DRW_AcisPlanarLoopLocation::Inside,
             "off-plane refusal preserves result");
    face.loops[0].coedgePCurveNodeIndices[0] = 42;
    t.expect(!drw_classifyAcisPlanarLoops(face, brep, {3, 3, 0}, tol, result) &&
                 result == DRW_AcisPlanarLoopLocation::Inside,
             "pcurve refusal preserves result");
    face.loops[0].coedgePCurveNodeIndices[0] = -1;
    face.loops[0].coedgeNextNodeIndices[0] = -1;
    t.expect(!drw_classifyAcisPlanarLoops(face, brep, {3, 3, 0}, tol, result),
             "broken loop refuses");
    face.loops[0].coedgeNextNodeIndices[0] = face.loops[0].coedgeNodeIndices[1];
    brep.vertices[0].point.x = 0.1;
    t.expect(!drw_classifyAcisPlanarLoops(face, brep, {3, 3, 0}, tol, result),
             "vertex mismatch refuses");
    brep.vertices[0].point.x = 0;
    check({3, 3, 0}, DRW_AcisPlanarLoopLocation::Inside, "same-object corrected retry");
    brep.edges[0].curveType = DRW_AcisCurve::Ellipse;
    t.expect(!drw_classifyAcisPlanarLoops(face, brep, {3, 3, 0}, tol, result),
             "curved edge refuses");
    brep.edges[0].curveType = DRW_AcisCurve::Straight;
    face.doubleSided = true;
    t.expect(!drw_classifyAcisPlanarLoops(face, brep, {3, 3, 0}, tol, result),
             "double-sided face refuses");
    face.doubleSided = false;
    t.expect(!drw_classifyAcisPlanarLoops(
                 face, brep, {3, 3, 0}, std::numeric_limits<double>::infinity(), result),
             "nonfinite tolerance refuses");
    face.loops.clear();
    brep.edges.clear();
    brep.vertices.clear();
    addRing({{0, 0, 0}, {5, 5, 0}, {0, 5, 0}, {5, 0, 0}}, 3000);
    t.expect(!drw_classifyAcisPlanarLoops(face, brep, {1, 1, 0}, tol, result),
             "self-intersecting ring refuses");
    face.loops.clear();
    brep.edges.clear();
    brep.vertices.clear();
    addRing({{0, 0, 0}, {5, 0, 0}, {0, 5, 0}}, 4000);
    addRing({{10, 10, 0}, {12, 10, 0}, {10, 12, 0}}, 5000);
    t.expect(!drw_classifyAcisPlanarLoops(face, brep, {1, 1, 0}, tol, result),
             "disjoint rings refuse");
    face.loops.clear();
    brep.edges.clear();
    brep.vertices.clear();
    addRing({{0, 0, 0}, {5, 0, 0}, {0, 5, 0}}, 6000);
    addRing({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}, 7000);
    t.expect(!drw_classifyAcisPlanarLoops(face, brep, {1, 1, 0}, tol, result),
             "touching rings refuse");
    face.loops.clear();
    brep.edges.clear();
    brep.vertices.clear();
    std::vector<DRW_Coord> budgetRing;
    for (int i = 0; i < 129; ++i) {
        const double angle = 2.0 * std::acos(-1.0) * i / 129.0;
        budgetRing.emplace_back(100 * std::cos(angle), 100 * std::sin(angle), 0);
    }
    addRing(budgetRing, 8000);
    result = DRW_AcisPlanarLoopLocation::Boundary;
    t.expect(!drw_classifyAcisPlanarLoops(face, brep, {0, 0, 0}, tol, result) &&
                 result == DRW_AcisPlanarLoopLocation::Boundary,
             "129-edge valid ring exceeds budget and preserves result");
    face.loops.clear();
    brep.edges.clear();
    brep.vertices.clear();
    budgetRing.pop_back();
    addRing(budgetRing, 9000);
    t.expect(drw_classifyAcisPlanarLoops(face, brep, {0, 0, 0}, tol, result) &&
                 result == DRW_AcisPlanarLoopLocation::Inside,
             "128-edge valid ring succeeds after budget refusal");
}

}  // namespace

int main(int argc, char** argv) {
    TestContext context;
    if (argc == 2 && std::string(argv[1]) == "--datastorage-bounds") {
        testDataStorageBounds(context);
        if (context.failures != 0) {
            std::cerr << context.failures
                      << " graph/preservation assertion(s) failed\n";
            return 1;
        }
        std::cout << "DataStorage bounds tests: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--datastorage-schema-profiles") {
        testDataStorageBlobPages(context);
        if (context.failures != 0) {
            std::cerr << context.failures
                      << " DataStorage schema/profile assertion(s) failed\n";
            return 1;
        }
        std::cout << "DataStorage schema/profile tests: PASS\n";
        return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--proxy-subentity-markers") {
        testProxyBounds(context);
        testProxySubentityMarkers(context);
        if (context.failures != 0) {
            std::cerr << context.failures
                      << " proxy-graphics assertion(s) failed\n";
            return 1;
        }
        std::cout << "Proxy subentity marker tests: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--security-acis-face-loop-cycle") {
        testAcisRootedBodyProjection(context);
        if (context.failures != 0) {
            std::cerr << context.failures
                      << " ACIS rooted projection assertion(s) failed\n";
            return 1;
        }
        std::cout << "ACIS SAB 21800 face-loop cycle controls: PASS\n";
        return 0;
    }
    if (argc != 1) {
        std::cerr << "Usage: libdxfrw_graph_preservation_tests"
                     " [--datastorage-bounds|--datastorage-schema-profiles"
                     "|--proxy-subentity-markers"
                     "|--security-acis-face-loop-cycle]\n";
        return 2;
    }
    testFramePublicationContract(context);
    testDataStorageBounds(context);
    testDataStorageBlobPages(context);
    testDataStorageRecordCountAlignmentAnchors(context);
    testDataStorageDefaultSchemaOnlySection(context);
    testLibreCadThreeDimensionalAggregatePrefixes(context);
    testLibreCadAggregatePrefixConstruction(context);
    testLibreCadStyleConstruction(context);
    testLibreCadRangeConstruction(context);
    testLibreCadTableContentConstruction(context);
    testLibreCadTableAttributeConstruction(context);
    testPlanarTrimLoops(context);
    testAcisBoundaries(context);
    testAcisWireframeHeaderProjection(context);
    testAcis21800ProfileFraming(context);
    testSab21800RecordHeaderAlignment(context);
    testAcisWireframeGraph(context);
    testAcisRootedBodyProjection(context);
    testAcisOrientationFlagsRequireExactPointerPrefix(context);
    testAcisRootedBodyProjectionFailures(context);
    testModelerLazyDecode(context);
    testProxyBounds(context);
    testProxySubentityMarkers(context);
    testProxyLinetypeSentinels(context);
    testProxyResourceIndexResolution(context);
    testProxyShellMultiFaceFraming(context);
    testDataStorageCapabilities(context);
    if (context.failures != 0) {
        std::cerr << context.failures
                  << " graph/preservation assertion(s) failed\n";
        return 1;
    }
    std::cout << "Graph/preservation tests: PASS\n";
    return 0;
}
