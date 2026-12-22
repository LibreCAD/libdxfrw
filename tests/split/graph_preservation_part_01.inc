namespace {
void testParserFedAcisCoedge(TestContext& t) {
    AcisGraphFixture parserFedCoedgeFixture;
    const SyntheticAcisBody parserFedCoedgeBody =
        addSyntheticAcisBody(parserFedCoedgeFixture, 3.0);
    parserFedCoedgeFixture.data.records[
        static_cast<std::size_t>(parserFedCoedgeBody.point1)]
        .tokens[2u].vec = DRW_Coord(7.0, 2.0, 3.0);
    const int parserFedStraightCurve = parserFedCoedgeFixture.addNode(
        "straight-curve", 1u,
        {acisLocation(3.0, 2.0, 3.0), acisDirection(4.0, 0.0, 0.0)});
    parserFedCoedgeFixture.link(parserFedCoedgeBody.edge, 4u,
                                parserFedStraightCurve);
    parserFedCoedgeFixture.setBooleanFieldsAfterPointerCount(
        parserFedCoedgeBody.coedge, 5u, {true});
    const std::vector<std::uint8_t> parserFedCoedgeBytes =
        sab21800FromGraph(parserFedCoedgeFixture.data);
    DRW_SabData parserFedCoedgeData;
    const bool parserFedCoedgeParsed = !parserFedCoedgeBytes.empty()
        && drw_parseSab(parserFedCoedgeBytes.data(),
                        parserFedCoedgeBytes.size(), parserFedCoedgeData);
    const DRW_AcisModel parserFedCoedgeModel =
        drw_buildAcisModel(parserFedCoedgeData);
    std::vector<DRW_AcisBodyProjection> parserFedCoedgeProjections;
    DRW_AcisRootedProjectionReport parserFedCoedgeReport;
    const bool parserFedCoedgeProjected = parserFedCoedgeParsed
        && drw_extractAcisBodyWireframes(
            parserFedCoedgeModel, parserFedCoedgeProjections,
            parserFedCoedgeReport);
    const DRW_AcisEdge* parserFedCoedgeEdge = nullptr;
    const DRW_AcisFaceLoop* parserFedCoedgeLoop = nullptr;
    if (parserFedCoedgeProjections.size() == 1u) {
        for (const DRW_AcisEdge& edge : parserFedCoedgeProjections.front()
                                             .wireframe.edges) {
            if (edge.nodeIndex == parserFedCoedgeBody.edge) {
                parserFedCoedgeEdge = &edge;
                break;
            }
        }
        if (!parserFedCoedgeProjections.front().wireframe.faces.empty()
            && !parserFedCoedgeProjections.front().wireframe.faces.front()
                    .loops.empty())
            parserFedCoedgeLoop =
                &parserFedCoedgeProjections.front().wireframe.faces.front()
                     .loops.front();
    }
    DRW_Coord parserFedCoedgeStart;
    DRW_Coord parserFedCoedgeEnd;
    const bool parserFedCoedgeStartOk = parserFedCoedgeEdge
        && parserFedCoedgeLoop
        && parserFedCoedgeLoop->coedgeSenseFlags
                == std::vector<std::int8_t>{1}
        && drw_evaluateAcisStraightCoedge(
            *parserFedCoedgeEdge,
            parserFedCoedgeLoop->coedgeSenseFlags.front(), 0.0, 0.0,
            parserFedCoedgeStart);
    const bool parserFedCoedgeEndOk = parserFedCoedgeEdge
        && parserFedCoedgeLoop
        && drw_evaluateAcisStraightCoedge(
            *parserFedCoedgeEdge,
            parserFedCoedgeLoop->coedgeSenseFlags.front(), 1.0, 0.0,
            parserFedCoedgeEnd);
    double parserFedCoedgeFraction = -41.0;
    DRW_Coord parserFedCoedgeProjectedPoint;
    const DRW_Coord parserFedCoedgeQuery(4.0, 2.25, 3.0);
    const bool parserFedCoedgeProjectionOk = parserFedCoedgeEdge
        && parserFedCoedgeLoop
        && drw_projectPointToAcisStraightCoedge(
            *parserFedCoedgeEdge,
            parserFedCoedgeLoop->coedgeSenseFlags.front(),
            parserFedCoedgeQuery, 0.0, parserFedCoedgeFraction,
            parserFedCoedgeProjectedPoint);
    double parserFedCoedgeDistanceFraction = -42.0;
    const bool parserFedCoedgeDistanceOk = parserFedCoedgeEdge
        && parserFedCoedgeLoop
        && drw_pointWithinToleranceOfAcisStraightCoedge(
            *parserFedCoedgeEdge,
            parserFedCoedgeLoop->coedgeSenseFlags.front(),
            parserFedCoedgeQuery, 0.0, 0.25,
            parserFedCoedgeDistanceFraction);
    double unchangedParserFedCoedgeFraction = -43.0;
    const bool parserFedCoedgeOutsideToleranceRefused =
        parserFedCoedgeEdge && parserFedCoedgeLoop
        && !drw_pointWithinToleranceOfAcisStraightCoedge(
            *parserFedCoedgeEdge,
            parserFedCoedgeLoop->coedgeSenseFlags.front(),
            parserFedCoedgeQuery, 0.0, std::nextafter(0.25, 0.0),
            unchangedParserFedCoedgeFraction)
        && unchangedParserFedCoedgeFraction == -43.0;
    t.expect(parserFedCoedgeParsed && parserFedCoedgeProjected
                 && parserFedCoedgeEdge && parserFedCoedgeLoop
                 && parserFedCoedgeStartOk && parserFedCoedgeEndOk
                 && acisCoordNear(parserFedCoedgeStart, 7.0, 2.0, 3.0)
                 && acisCoordNear(parserFedCoedgeEnd, 3.0, 2.0, 3.0),
             "parser-fed SAB 21800 coedge sense drives straight-edge traversal endpoints");
    t.expect(parserFedCoedgeProjectionOk
                 && parserFedCoedgeFraction == 0.75
                 && acisCoordNear(parserFedCoedgeProjectedPoint,
                                  4.0, 2.0, 3.0),
             "parser-fed SAB 21800 reversed coedge projection returns traversal fraction and projected point");
    t.expect(parserFedCoedgeDistanceOk
                 && parserFedCoedgeDistanceFraction == 0.75
                 && parserFedCoedgeOutsideToleranceRefused,
             "parser-fed SAB 21800 reversed coedge proximity accepts exact tolerance and refuses just-outside");

}

void testAcisFiniteStraightEdge(TestContext& t) {
    DRW_AcisEdge finiteStraight;
    finiteStraight.hasCurve = true;
    finiteStraight.curveType = DRW_AcisCurve::Straight;
    finiteStraight.p0 = DRW_Coord(1.0, 2.0, 3.0);
    finiteStraight.p1 = DRW_Coord(2.0, 0.0, 0.0);
    finiteStraight.hasStart = true;
    finiteStraight.start = DRW_Coord(1.0, 2.0, 3.0);
    finiteStraight.hasEnd = true;
    finiteStraight.end = DRW_Coord(5.0, 2.0, 3.0);
    DRW_Coord evaluatedFiniteEdge(96.0, 97.0, 98.0);
    const bool finiteEdgeStartOk = drw_evaluateAcisStraightEdge(
        finiteStraight, 0.0, 0.0, evaluatedFiniteEdge);
    const bool finiteEdgeMidpointOk = drw_evaluateAcisStraightEdge(
        finiteStraight, 0.5, 0.0, evaluatedFiniteEdge);
    t.expect(finiteEdgeStartOk && finiteEdgeMidpointOk
                 && acisCoordNear(evaluatedFiniteEdge, 3.0, 2.0, 3.0),
             "ACIS straight-edge evaluation maps its normalized fraction to the raw endpoint parameter interval");
    const bool finiteEdgeEndOk = drw_evaluateAcisStraightEdge(
        finiteStraight, 1.0, 0.0, evaluatedFiniteEdge);
    t.expect(finiteEdgeEndOk
                 && acisCoordNear(evaluatedFiniteEdge, 5.0, 2.0, 3.0),
             "ACIS straight-edge evaluation reaches its second topological endpoint");

    DRW_Coord forwardCoedgeStart;
    DRW_Coord forwardCoedgeQuarter;
    const bool forwardCoedgeStartOk = drw_evaluateAcisStraightCoedge(
        finiteStraight, 0, 0.0, 0.0, forwardCoedgeStart);
    const bool forwardCoedgeQuarterOk = drw_evaluateAcisStraightCoedge(
        finiteStraight, 0, 0.25, 0.0, forwardCoedgeQuarter);
    t.expect(forwardCoedgeStartOk && forwardCoedgeQuarterOk
                 && acisCoordNear(forwardCoedgeStart, 1.0, 2.0, 3.0)
                 && acisCoordNear(forwardCoedgeQuarter, 2.0, 2.0, 3.0),
             "ACIS forward coedge evaluation follows raw edge endpoint order");
    DRW_Coord reverseCoedgeStart;
    DRW_Coord reverseCoedgeQuarter;
    DRW_Coord reverseCoedgeEnd;
    const bool reverseCoedgeStartOk = drw_evaluateAcisStraightCoedge(
        finiteStraight, 1, 0.0, 0.0, reverseCoedgeStart);
    const bool reverseCoedgeQuarterOk = drw_evaluateAcisStraightCoedge(
        finiteStraight, 1, 0.25, 0.0, reverseCoedgeQuarter);
    const bool reverseCoedgeEndOk = drw_evaluateAcisStraightCoedge(
        finiteStraight, 1, 1.0, 0.0, reverseCoedgeEnd);
    t.expect(reverseCoedgeStartOk && reverseCoedgeQuarterOk
                 && reverseCoedgeEndOk
                 && acisCoordNear(reverseCoedgeStart, 5.0, 2.0, 3.0)
                 && acisCoordNear(reverseCoedgeQuarter, 4.0, 2.0, 3.0)
                 && acisCoordNear(reverseCoedgeEnd, 1.0, 2.0, 3.0),
             "ACIS reversed coedge evaluation starts at the raw edge end and traverses backward");
    const DRW_Coord unchangedCoedgeEvaluation(101.0, 102.0, 103.0);
    evaluatedFiniteEdge = unchangedCoedgeEvaluation;
    const bool invalidCoedgeSenseRefused = !drw_evaluateAcisStraightCoedge(
        finiteStraight, -1, 0.5, 0.0, evaluatedFiniteEdge);
    const bool invalidCoedgeSenseAtomic =
        acisCoordNear(evaluatedFiniteEdge, unchangedCoedgeEvaluation.x,
                      unchangedCoedgeEvaluation.y,
                      unchangedCoedgeEvaluation.z);
    const bool invalidCoedgeFractionRefused = !drw_evaluateAcisStraightCoedge(
        finiteStraight, 1, 1.01, 0.0, evaluatedFiniteEdge);
    const bool invalidCoedgeFractionAtomic =
        acisCoordNear(evaluatedFiniteEdge, unchangedCoedgeEvaluation.x,
                      unchangedCoedgeEvaluation.y,
                      unchangedCoedgeEvaluation.z);
    t.expect(invalidCoedgeSenseRefused && invalidCoedgeSenseAtomic
                 && invalidCoedgeFractionRefused
                 && invalidCoedgeFractionAtomic,
             "ACIS coedge evaluation rejects unknown sense and out-of-range traversal atomically");
    const bool invalidCoedgeToleranceRefused =
        !drw_evaluateAcisStraightCoedge(
            finiteStraight, 0, 0.5, -1.0, evaluatedFiniteEdge);
    t.expect(invalidCoedgeToleranceRefused
                 && acisCoordNear(evaluatedFiniteEdge,
                                  unchangedCoedgeEvaluation.x,
                                  unchangedCoedgeEvaluation.y,
                                  unchangedCoedgeEvaluation.z),
             "ACIS coedge evaluation rejects invalid endpoint tolerance atomically");

    double finiteParameter = -91.0;
    DRW_Coord finiteProjection(92.0, 93.0, 94.0);
    const bool interiorFiniteProjection = drw_projectPointToAcisStraightEdge(
        finiteStraight, DRW_Coord(3.0, 4.0, 3.0), 0.0,
        finiteParameter, finiteProjection);
    t.expect(interiorFiniteProjection && finiteParameter == 1.0
                 && acisCoordNear(finiteProjection, 3.0, 2.0, 3.0),
             "ACIS straight-edge projection keeps an interior point on its finite parameter interval");
    const bool beforeFiniteProjection = drw_projectPointToAcisStraightEdge(
        finiteStraight, DRW_Coord(-5.0, 2.0, 3.0), 0.0,
        finiteParameter, finiteProjection);
    t.expect(beforeFiniteProjection && finiteParameter == 0.0
                 && acisCoordNear(finiteProjection, 1.0, 2.0, 3.0),
             "ACIS straight-edge projection clamps before the first topological endpoint");
    const bool afterFiniteProjection = drw_projectPointToAcisStraightEdge(
        finiteStraight, DRW_Coord(10.0, 2.0, 3.0), 0.0,
        finiteParameter, finiteProjection);
    t.expect(afterFiniteProjection && finiteParameter == 2.0
                 && acisCoordNear(finiteProjection, 5.0, 2.0, 3.0),
             "ACIS straight-edge projection clamps after the last topological endpoint");
    DRW_AcisEdge reversedFiniteStraight = finiteStraight;
    std::swap(reversedFiniteStraight.start, reversedFiniteStraight.end);
    const bool reversedFiniteProjection = drw_projectPointToAcisStraightEdge(
        reversedFiniteStraight, DRW_Coord(-5.0, 2.0, 3.0), 0.0,
        finiteParameter, finiteProjection);
    t.expect(reversedFiniteProjection && finiteParameter == 0.0
                 && acisCoordNear(finiteProjection, 1.0, 2.0, 3.0),
             "ACIS straight-edge interval is independent of raw endpoint ordering");
    const bool reversedFiniteEdgeStartOk = drw_evaluateAcisStraightEdge(
        reversedFiniteStraight, 0.0, 0.0, evaluatedFiniteEdge);
    t.expect(reversedFiniteEdgeStartOk
                 && acisCoordNear(evaluatedFiniteEdge, 5.0, 2.0, 3.0),
             "ACIS straight-edge evaluation follows reversed topological endpoint order");
    const DRW_Coord unchangedFiniteEvaluation(96.0, 97.0, 98.0);
    evaluatedFiniteEdge = unchangedFiniteEvaluation;
    t.expect(!drw_evaluateAcisStraightEdge(
                  finiteStraight, 1.0001, 0.0, evaluatedFiniteEdge)
                 && acisCoordNear(evaluatedFiniteEdge,
                                  unchangedFiniteEvaluation.x,
                                  unchangedFiniteEvaluation.y,
                                  unchangedFiniteEvaluation.z)
                 && !drw_evaluateAcisStraightEdge(
                        finiteStraight,
                        std::numeric_limits<double>::quiet_NaN(), 0.0,
                        evaluatedFiniteEdge)
                 && acisCoordNear(evaluatedFiniteEdge,
                                  unchangedFiniteEvaluation.x,
                                  unchangedFiniteEvaluation.y,
                                  unchangedFiniteEvaluation.z),
             "ACIS straight-edge evaluation rejects out-of-range/non-finite fractions atomically");
    DRW_AcisEdge wideParameterEdge;
    wideParameterEdge.hasCurve = true;
    wideParameterEdge.curveType = DRW_AcisCurve::Straight;
    wideParameterEdge.p0 = DRW_Coord(0.0, 0.0, 0.0);
    wideParameterEdge.p1 = DRW_Coord(1.0, 0.0, 0.0);
    wideParameterEdge.hasStart = true;
    wideParameterEdge.start = DRW_Coord(
        -std::numeric_limits<double>::max(), 0.0, 0.0);
    wideParameterEdge.hasEnd = true;
    wideParameterEdge.end = DRW_Coord(
        std::numeric_limits<double>::max(), 0.0, 0.0);
    const bool wideParameterMidpointOk = drw_evaluateAcisStraightEdge(
        wideParameterEdge, 0.5, 0.0, evaluatedFiniteEdge);
    t.expect(wideParameterMidpointOk
                 && acisCoordNear(evaluatedFiniteEdge, 0.0, 0.0, 0.0),
             "ACIS straight-edge evaluation interpolates opposite extreme endpoint parameters without overflowing their difference");

    double finiteToleranceParameter = -95.0;
    const bool finiteEdgeToleranceBoundary =
        drw_pointWithinToleranceOfAcisStraightEdge(
            finiteStraight, DRW_Coord(3.0, 2.25, 3.0), 0.0, 0.25,
            finiteToleranceParameter);
    t.expect(finiteEdgeToleranceBoundary && finiteToleranceParameter == 1.0,
             "ACIS straight-edge proximity accepts the exact Euclidean tolerance boundary");
    const double unchangedFiniteToleranceParameter = -95.0;
    finiteToleranceParameter = unchangedFiniteToleranceParameter;
    t.expect(!drw_pointWithinToleranceOfAcisStraightEdge(
                  finiteStraight, DRW_Coord(3.0, 2.25, 3.0), 0.0, 0.249,
                  finiteToleranceParameter)
                 && finiteToleranceParameter == unchangedFiniteToleranceParameter,
             "ACIS straight-edge proximity rejects a point just outside tolerance atomically");
    const bool nearFiniteEnd = drw_pointWithinToleranceOfAcisStraightEdge(
        finiteStraight, DRW_Coord(5.25, 2.0, 3.0), 0.0, 0.25,
        finiteToleranceParameter);
    t.expect(nearFiniteEnd && finiteToleranceParameter == 2.0,
             "ACIS straight-edge proximity measures to a clamped endpoint");
    finiteToleranceParameter = unchangedFiniteToleranceParameter;
    t.expect(!drw_pointWithinToleranceOfAcisStraightEdge(
                  finiteStraight, DRW_Coord(6.0, 2.0, 3.0), 0.0, 0.999,
                  finiteToleranceParameter)
                 && finiteToleranceParameter == unchangedFiniteToleranceParameter,
             "ACIS straight-edge proximity does not accept a point beyond the endpoint by supporting-line distance alone");
    t.expect(!drw_pointWithinToleranceOfAcisStraightEdge(
                  finiteStraight, DRW_Coord(3.0, 2.0, 3.0), 0.0,
                  std::numeric_limits<double>::infinity(),
                  finiteToleranceParameter)
                 && finiteToleranceParameter == unchangedFiniteToleranceParameter,
             "ACIS straight-edge proximity rejects non-finite query tolerance atomically");

    double coedgeTraversalFraction = -31.0;
    DRW_Coord coedgeProjectedPoint(32.0, 33.0, 34.0);
    const bool forwardCoedgeProjection =
        drw_projectPointToAcisStraightCoedge(
            finiteStraight, 0, DRW_Coord(2.0, 3.0, 3.0), 0.0,
            coedgeTraversalFraction, coedgeProjectedPoint);
    t.expect(forwardCoedgeProjection
                 && coedgeTraversalFraction == 0.25
                 && acisCoordNear(coedgeProjectedPoint, 2.0, 2.0, 3.0),
             "ACIS forward coedge projection returns its oriented traversal fraction");
    const bool reverseCoedgeProjection =
        drw_projectPointToAcisStraightCoedge(
            finiteStraight, 1, DRW_Coord(2.0, 3.0, 3.0), 0.0,
            coedgeTraversalFraction, coedgeProjectedPoint);
    t.expect(reverseCoedgeProjection
                 && coedgeTraversalFraction == 0.75
                 && acisCoordNear(coedgeProjectedPoint, 2.0, 2.0, 3.0),
             "ACIS reversed coedge projection maps the same point to reverse traversal order");
    const bool reverseClampedProjection =
        drw_projectPointToAcisStraightCoedge(
            finiteStraight, 1, DRW_Coord(-5.0, 2.0, 3.0), 0.0,
            coedgeTraversalFraction, coedgeProjectedPoint);
    t.expect(reverseClampedProjection
                 && coedgeTraversalFraction == 1.0
                 && acisCoordNear(coedgeProjectedPoint, 1.0, 2.0, 3.0),
             "ACIS reversed coedge projection clamps to traversal end before the raw edge start");
    double forwardCoedgeDistanceFraction = -32.0;
    double reverseCoedgeDistanceFraction = -33.0;
    const bool forwardCoedgeDistance =
        drw_pointWithinToleranceOfAcisStraightCoedge(
            finiteStraight, 0, DRW_Coord(2.0, 2.25, 3.0), 0.0, 0.25,
            forwardCoedgeDistanceFraction);
    const bool reverseCoedgeDistance =
        drw_pointWithinToleranceOfAcisStraightCoedge(
            finiteStraight, 1, DRW_Coord(2.0, 2.25, 3.0), 0.0, 0.25,
            reverseCoedgeDistanceFraction);
    t.expect(forwardCoedgeDistance && forwardCoedgeDistanceFraction == 0.25
                 && reverseCoedgeDistance
                 && reverseCoedgeDistanceFraction == 0.75,
             "ACIS coedge proximity accepts the exact distance boundary and returns oriented fractions");
    const double unchangedCoedgeFraction = -31.0;
    const DRW_Coord unchangedCoedgePoint(32.0, 33.0, 34.0);
    coedgeTraversalFraction = unchangedCoedgeFraction;
    coedgeProjectedPoint = unchangedCoedgePoint;
    const bool coedgeOutsideToleranceRefused =
        !drw_pointWithinToleranceOfAcisStraightCoedge(
            finiteStraight, 0, DRW_Coord(2.0, 2.25, 3.0), 0.0,
            std::nextafter(0.25, 0.0), coedgeTraversalFraction)
        && coedgeTraversalFraction == unchangedCoedgeFraction;
    const bool coedgeUnknownSenseRefused =
        !drw_projectPointToAcisStraightCoedge(
            finiteStraight, -1, DRW_Coord(2.0, 2.0, 3.0), 0.0,
            coedgeTraversalFraction, coedgeProjectedPoint)
        && coedgeTraversalFraction == unchangedCoedgeFraction
        && acisCoordNear(coedgeProjectedPoint, unchangedCoedgePoint.x,
                         unchangedCoedgePoint.y, unchangedCoedgePoint.z);
    t.expect(coedgeOutsideToleranceRefused && coedgeUnknownSenseRefused,
             "ACIS coedge projection and proximity preserve outputs on refused queries");
    DRW_AcisEdge degenerateStraight = finiteStraight;
    degenerateStraight.end = degenerateStraight.start;
    coedgeTraversalFraction = unchangedCoedgeFraction;
    t.expect(!drw_projectPointToAcisStraightCoedge(
                  degenerateStraight, 0, degenerateStraight.start, 0.0,
                  coedgeTraversalFraction, coedgeProjectedPoint)
                 && coedgeTraversalFraction == unchangedCoedgeFraction,
             "ACIS coedge projection refuses an undefined zero-length traversal fraction");
    const bool wideParameterCoedgeProjection =
        drw_projectPointToAcisStraightCoedge(
            wideParameterEdge, 0, DRW_Coord(0.0, 1.0, 0.0), 0.0,
            coedgeTraversalFraction, coedgeProjectedPoint);
    t.expect(wideParameterCoedgeProjection
                 && coedgeTraversalFraction == 0.5
                 && acisCoordNear(coedgeProjectedPoint, 0.0, 0.0, 0.0),
             "ACIS coedge projection computes a midpoint fraction when endpoint parameter subtraction overflows");

    testParserFedAcisCoedge(t);

    const double unchangedFiniteParameter = -91.0;
    const DRW_Coord unchangedFiniteProjection(92.0, 93.0, 94.0);
    finiteParameter = unchangedFiniteParameter;
    finiteProjection = unchangedFiniteProjection;
    DRW_AcisEdge offCurveStraight = finiteStraight;
    offCurveStraight.end.y += 0.125;
    t.expect(!drw_projectPointToAcisStraightEdge(
                  offCurveStraight, DRW_Coord(3.0, 4.0, 3.0), 0.124,
                  finiteParameter, finiteProjection)
                 && finiteParameter == unchangedFiniteParameter
                 && acisCoordNear(finiteProjection,
                                  unchangedFiniteProjection.x,
                                  unchangedFiniteProjection.y,
                                  unchangedFiniteProjection.z),
             "ACIS straight-edge projection rejects endpoints outside the declared curve tolerance atomically");
    offCurveStraight.end.y = finiteStraight.end.y + 0.125;
    const bool endpointToleranceBoundary = drw_projectPointToAcisStraightEdge(
        offCurveStraight, DRW_Coord(10.0, 2.0, 3.0), 0.125,
        finiteParameter, finiteProjection);
    t.expect(endpointToleranceBoundary && finiteParameter == 2.0
                 && acisCoordNear(finiteProjection, 5.0, 2.0, 3.0),
             "ACIS straight-edge projection accepts an endpoint exactly on its declared curve-tolerance boundary");
    finiteParameter = unchangedFiniteParameter;
    finiteProjection = unchangedFiniteProjection;
    t.expect(!drw_projectPointToAcisStraightEdge(
                  finiteStraight, DRW_Coord(3.0, 4.0, 3.0), -1.0,
                  finiteParameter, finiteProjection)
                 && finiteParameter == unchangedFiniteParameter
                 && acisCoordNear(finiteProjection,
                                  unchangedFiniteProjection.x,
                                  unchangedFiniteProjection.y,
                                  unchangedFiniteProjection.z),
             "ACIS straight-edge projection rejects an invalid endpoint tolerance atomically");
    DRW_AcisEdge noFiniteEndpoint = finiteStraight;
    noFiniteEndpoint.hasEnd = false;
    finiteParameter = unchangedFiniteParameter;
    finiteProjection = unchangedFiniteProjection;
    t.expect(!drw_projectPointToAcisStraightEdge(
                  noFiniteEndpoint, DRW_Coord(3.0, 4.0, 3.0), 0.0,
                  finiteParameter, finiteProjection)
                 && finiteParameter == unchangedFiniteParameter
                 && acisCoordNear(finiteProjection,
                                  unchangedFiniteProjection.x,
                                  unchangedFiniteProjection.y,
                                  unchangedFiniteProjection.z),
             "ACIS straight-edge projection refuses a missing topological endpoint atomically");

}

void testAcisWireframeGraph(TestContext& t) {
    const DRW_AcisModel model = drw_buildAcisModel(syntheticAcisGeometry());
    DRW_AcisBrep wireframe;
    t.expect(drw_extractAcisWireframe(model, wireframe),
             "ACIS synthetic graph extracts without error");
    t.expect(wireframe.vertices.size() == 6 && wireframe.edges.size() == 3
                 && wireframe.faces.size() == 4,
             "ACIS extractor retains vertex/edge/face cardinalities");
    t.expect(wireframe.hasBBox && acisCoordNear(wireframe.bboxMin, 0, 0, 0)
                 && acisCoordNear(wireframe.bboxMax, 4, 5, 6),
             "ACIS extractor computes finite bounds");

    DRW_SabData diagnosticOrderData;
    diagnosticOrderData.header.version = 21200;
    diagnosticOrderData.records = {
        acisRecord("face", {acisPointer(-1), acisPointer(-1),
                              acisPointer(-1), acisPointer(-1),
                              acisPointer(-1)}),
        acisRecord("point", {acisLocation(1, 2, 3)}),
        acisRecord("vertex", {acisPointer(1)}),
        acisRecord("vertex", {acisPointer(99)}),
        acisRecord("edge", {acisPointer(2), acisPointer(2)}),
        acisRecord("End-of-ACIS-data", {})
    };
    const DRW_AcisModel diagnosticOrderModel =
        drw_buildAcisModel(diagnosticOrderData);
    DRW_AcisBrep diagnosticOrderBrep;
    t.expect(drw_extractAcisWireframe(diagnosticOrderModel,
                                       diagnosticOrderBrep)
                 && diagnosticOrderBrep.diagnostics
                        == std::vector<std::string> {
                            "vertex#3: no resolvable point",
                            "edge#4: degenerate (coincident endpoints)",
                            "face#0: no surface"},
             "ACIS single-pass projection preserves category-ordered diagnostics");

    DRW_AcisBrep reportedWireframe;
    DRW_AcisProjectionReport projectionReport;
    t.expect(drw_extractAcisWireframeWithReport(
                 model, reportedWireframe, projectionReport)
                 && projectionReport.coordinateSpace
                        == DRW_AcisCoordinateSpace::RawRecordValues
                 && projectionReport.modelNodeCount == model.nodes.size()
                 && projectionReport.vertexCount == 6u
                 && projectionReport.edgeCount == 3u
                 && projectionReport.faceCount == 4u
                 && projectionReport.verticesWithoutResolvedPoint == 0u
                 && projectionReport.edgesWithoutResolvedEndpointPair == 0u
                 && projectionReport.edgesWithoutCurveFlag == 0u
                 && projectionReport.facesWithoutSurfaceFlag == 1u
                 && !projectionReport.bodyRootSelected
                 && !projectionReport.bodyTransformsApplied
                 && !projectionReport.sourceUnitScaleApplied
                 && !projectionReport.brepValidityChecked,
             "ACIS projection report labels raw values and unresolved surface data");

    DRW_AcisModel wrongPointReference = model;
    wrongPointReference.nodes[3].refs[1] = 0;
    DRW_AcisBrep partialWireframe;
    DRW_AcisProjectionReport partialReport;
    t.expect(drw_extractAcisWireframeWithReport(
                 wrongPointReference, partialWireframe, partialReport)
                 && partialReport.verticesWithoutResolvedPoint == 1u
                 && partialReport.edgesWithoutResolvedEndpointPair == 1u
                 && partialReport.faceCount == 4u
                 && !partialReport.bodyRootSelected
                 && !partialReport.bodyTransformsApplied,
             "ACIS projection report exposes a wrong-type point reference");

    DRW_AcisModel nonFinitePoint = model;
    nonFinitePoint.nodes[1].record.tokens[1].vec.x =
        std::numeric_limits<double>::quiet_NaN();
    DRW_AcisBrep rejectedReportedWireframe;
    DRW_AcisProjectionReport rejectedProjectionReport;
    rejectedProjectionReport.modelNodeCount = 999u;
    rejectedProjectionReport.bodyRootSelected = true;
    t.expect(!drw_extractAcisWireframeWithReport(
                  nonFinitePoint, rejectedReportedWireframe,
                  rejectedProjectionReport)
                 && rejectedReportedWireframe.empty()
                 && rejectedProjectionReport.modelNodeCount == 0u
                 && !rejectedProjectionReport.bodyRootSelected,
             "ACIS projection report and output reset on non-finite geometry");

    const DRW_AcisEdge* straight = nullptr;
    const DRW_AcisEdge* ellipse = nullptr;
    const DRW_AcisEdge* intcurve = nullptr;
    for (const DRW_AcisEdge& edge : wireframe.edges) {
        if (edge.curveType == DRW_AcisCurve::Straight) straight = &edge;
        if (edge.curveType == DRW_AcisCurve::Ellipse) ellipse = &edge;
        if (edge.curveType == DRW_AcisCurve::Intcurve) intcurve = &edge;
    }
    const DRW_AcisNode* straightSource = straight && straight->nodeIndex >= 0
        && static_cast<std::size_t>(straight->nodeIndex) < model.nodes.size()
        ? &model.nodes[static_cast<std::size_t>(straight->nodeIndex)] : nullptr;
    t.expect(straight != nullptr && straight->hasStart && straight->hasEnd
                 && straightSource && straightSource->refs.size() >= 2u
                 && straight->startVertexNodeIndex == straightSource->refs[0]
                 && straight->endVertexNodeIndex == straightSource->refs[1]
                 && acisCoordNear(straight->start, 1, 2, 3)
                 && acisCoordNear(straight->end, 4, 5, 6)
                 && acisCoordNear(straight->p0, 10, 20, 30)
                 && acisCoordNear(straight->p1, 2, 0, 0),
             "ACIS straight curve skips leading pointer and resolves endpoints");
    DRW_Coord evaluatedStraight(90.0, 91.0, 92.0);
    const bool evaluatedStraightOk = straight
        && drw_evaluateAcisStraightCurve(*straight, 2.0, evaluatedStraight);
    t.expect(evaluatedStraightOk
                 && acisCoordNear(evaluatedStraight, 14.0, 20.0, 30.0),
             "ACIS straight-curve evaluation uses the raw unnormalized direction and parameter");
    double projectedParameter = 71.0;
    DRW_Coord projectedPoint(72.0, 73.0, 74.0);
    const bool projectedPointOk = straight
        && drw_projectPointToAcisStraightCurve(
            *straight, DRW_Coord(14.0, 25.0, 30.0), projectedParameter,
            projectedPoint);
    t.expect(projectedPointOk && std::fabs(projectedParameter - 2.0) < 1e-12
                 && acisCoordNear(projectedPoint, 14.0, 20.0, 30.0),
             "ACIS straight-curve projection returns the raw parameter and orthogonal point");
    double withinToleranceParameter = -81.0;
    const bool exactLinePoint = straight
        && drw_pointWithinToleranceOfAcisStraightCurve(
            *straight, DRW_Coord(14.0, 20.0, 30.0), 0.0,
            withinToleranceParameter);
    t.expect(exactLinePoint && withinToleranceParameter == 2.0,
             "ACIS straight-curve point check accepts an exact infinite-line point at zero tolerance");
    withinToleranceParameter = -82.0;
    const bool toleranceBoundaryPoint = straight
        && drw_pointWithinToleranceOfAcisStraightCurve(
            *straight, DRW_Coord(14.0, 20.25, 30.0), 0.25,
            withinToleranceParameter);
    t.expect(toleranceBoundaryPoint && withinToleranceParameter == 2.0,
             "ACIS straight-curve point check accepts the caller's exact tolerance boundary");
    withinToleranceParameter = -84.0;
    const bool multiAxisWithinTolerance = straight
        && drw_pointWithinToleranceOfAcisStraightCurve(
            *straight, DRW_Coord(14.0, 20.1, 30.2), 0.23,
            withinToleranceParameter);
    t.expect(multiAxisWithinTolerance && withinToleranceParameter == 2.0,
             "ACIS straight-curve point check compares the full Euclidean residual");

    testAcisFiniteStraightEdge(t);

    const double unchangedToleranceParameter = -83.0;
    withinToleranceParameter = unchangedToleranceParameter;
    t.expect(straight && !drw_pointWithinToleranceOfAcisStraightCurve(
                  *straight, DRW_Coord(14.0, 20.25, 30.0), 0.249,
                  withinToleranceParameter)
                 && withinToleranceParameter == unchangedToleranceParameter,
             "ACIS straight-curve point check rejects an outside point atomically");
    withinToleranceParameter = unchangedToleranceParameter;
    t.expect(straight && !drw_pointWithinToleranceOfAcisStraightCurve(
                  *straight, DRW_Coord(14.0, 20.2, 30.2), 0.25,
                  withinToleranceParameter)
                 && withinToleranceParameter == unchangedToleranceParameter,
             "ACIS straight-curve point check rejects a multi-axis residual above Euclidean tolerance");
    t.expect(straight && !drw_pointWithinToleranceOfAcisStraightCurve(
                  *straight, DRW_Coord(14.0, 20.0, 30.0), -1.0,
                  withinToleranceParameter)
                 && withinToleranceParameter == unchangedToleranceParameter
                 && !drw_pointWithinToleranceOfAcisStraightCurve(
                        *straight, DRW_Coord(14.0, 20.0, 30.0),
                        std::numeric_limits<double>::quiet_NaN(),
                        withinToleranceParameter)
                 && withinToleranceParameter == unchangedToleranceParameter
                 && !drw_pointWithinToleranceOfAcisStraightCurve(
                        *straight, DRW_Coord(14.0, 20.0, 30.0),
                        std::numeric_limits<double>::infinity(),
                        withinToleranceParameter)
                 && withinToleranceParameter == unchangedToleranceParameter,
             "ACIS straight-curve point check rejects invalid caller tolerances atomically");
    DRW_AcisEdge scaledStraight;
    scaledStraight.hasCurve = true;
    scaledStraight.curveType = DRW_AcisCurve::Straight;
    scaledStraight.p1 = DRW_Coord(1.0, 1e-300, 0.0);
    double scaledParameter = -1.0;
    DRW_Coord scaledProjection;
    const bool scaledProjectionOk = drw_projectPointToAcisStraightCurve(
        scaledStraight, DRW_Coord(1e200, 1.0, 0.0), scaledParameter,
        scaledProjection);
    t.expect(scaledProjectionOk && scaledParameter == 1e200
                 && scaledProjection.x == 1e200
                 && scaledProjection.y > 0.0
                 && scaledProjection.y < 1e-90,
             "ACIS straight-curve projection preserves a representable component across extreme scales");
    const DRW_Coord unchangedEvaluation = evaluatedStraight;
    const DRW_Coord unchangedProjectedPoint = projectedPoint;
    const double unchangedProjectedParameter = projectedParameter;
    t.expect(ellipse && !drw_evaluateAcisStraightCurve(
                             *ellipse, 2.0, evaluatedStraight)
                 && acisCoordNear(evaluatedStraight,
                                  unchangedEvaluation.x,
                                  unchangedEvaluation.y,
                                  unchangedEvaluation.z),
             "ACIS straight-curve evaluator rejects other curve kinds without changing output");
    t.expect(ellipse && !drw_projectPointToAcisStraightCurve(
                             *ellipse, DRW_Coord(1.0, 2.0, 3.0),
                             projectedParameter, projectedPoint)
                 && projectedParameter == unchangedProjectedParameter
                 && acisCoordNear(projectedPoint,
                                  unchangedProjectedPoint.x,
                                  unchangedProjectedPoint.y,
                                  unchangedProjectedPoint.z),
             "ACIS straight-curve projection rejects other curve kinds atomically");
    DRW_AcisEdge zeroDirectionStraight;
    if (straight)
        zeroDirectionStraight = *straight;
    zeroDirectionStraight.hasCurve = true;
    zeroDirectionStraight.curveType = DRW_AcisCurve::Straight;
    zeroDirectionStraight.p1 = DRW_Coord(0.0, 0.0, 0.0);
    t.expect(!drw_evaluateAcisStraightCurve(
                  zeroDirectionStraight, 1.0, evaluatedStraight)
                 && acisCoordNear(evaluatedStraight,
                                  unchangedEvaluation.x,
                                  unchangedEvaluation.y,
                                  unchangedEvaluation.z),
             "ACIS straight-curve evaluator refuses a zero direction atomically");
    t.expect(!drw_projectPointToAcisStraightCurve(
                  zeroDirectionStraight, DRW_Coord(1.0, 2.0, 3.0),
                  projectedParameter, projectedPoint)
                 && projectedParameter == unchangedProjectedParameter
                 && acisCoordNear(projectedPoint,
                                  unchangedProjectedPoint.x,
                                  unchangedProjectedPoint.y,
                                  unchangedProjectedPoint.z),
             "ACIS straight-curve projection refuses a zero direction atomically");
    withinToleranceParameter = unchangedToleranceParameter;
    t.expect(!drw_pointWithinToleranceOfAcisStraightCurve(
                  zeroDirectionStraight, DRW_Coord(1.0, 2.0, 3.0), 1.0,
                  withinToleranceParameter)
                 && withinToleranceParameter == unchangedToleranceParameter,
             "ACIS straight-curve point check refuses a zero direction atomically");
    t.expect(straight && !drw_projectPointToAcisStraightCurve(
                  *straight,
                  DRW_Coord(std::numeric_limits<double>::quiet_NaN(),
                            2.0, 3.0),
                  projectedParameter, projectedPoint)
                 && projectedParameter == unchangedProjectedParameter
                 && acisCoordNear(projectedPoint,
                                  unchangedProjectedPoint.x,
                                  unchangedProjectedPoint.y,
                                  unchangedProjectedPoint.z),
             "ACIS straight-curve projection refuses non-finite input atomically");
    DRW_AcisEdge overflowingProjection;
    if (straight)
        overflowingProjection = *straight;
    overflowingProjection.hasCurve = true;
    overflowingProjection.curveType = DRW_AcisCurve::Straight;
    overflowingProjection.p0 = DRW_Coord(
        -std::numeric_limits<double>::max(), 0.0, 0.0);
    overflowingProjection.p1 = DRW_Coord(1.0, 0.0, 0.0);
    t.expect(!drw_projectPointToAcisStraightCurve(
                  overflowingProjection,
                  DRW_Coord(std::numeric_limits<double>::max(), 0.0, 0.0),
                  projectedParameter, projectedPoint)
                 && projectedParameter == unchangedProjectedParameter
                 && acisCoordNear(projectedPoint,
                                  unchangedProjectedPoint.x,
                                  unchangedProjectedPoint.y,
                                  unchangedProjectedPoint.z),
             "ACIS straight-curve projection refuses an unrepresentable offset atomically");
    t.expect(straight && !drw_evaluateAcisStraightCurve(
                  *straight, std::numeric_limits<double>::quiet_NaN(),
                  evaluatedStraight)
                 && acisCoordNear(evaluatedStraight,
                                  unchangedEvaluation.x,
                                  unchangedEvaluation.y,
                                  unchangedEvaluation.z),
             "ACIS straight-curve evaluator refuses a non-finite parameter atomically");
    DRW_AcisEdge overflowingStraight;
    if (straight)
        overflowingStraight = *straight;
    overflowingStraight.hasCurve = true;
    overflowingStraight.curveType = DRW_AcisCurve::Straight;
    overflowingStraight.p0 = DRW_Coord(
        std::numeric_limits<double>::max(), 0.0, 0.0);
    overflowingStraight.p1 = DRW_Coord(
        std::numeric_limits<double>::max(), 0.0, 0.0);
    t.expect(!drw_evaluateAcisStraightCurve(
                  overflowingStraight, 2.0, evaluatedStraight)
                 && acisCoordNear(evaluatedStraight,
                                  unchangedEvaluation.x,
                                  unchangedEvaluation.y,
                                  unchangedEvaluation.z),
             "ACIS straight-curve evaluator refuses non-finite results atomically");
    t.expect(ellipse != nullptr && ellipse->hasCurve
                 && acisCoordNear(ellipse->p0, 0, 0, 5)
                 && acisCoordNear(ellipse->p1, 0, 0, 1)
                 && acisCoordNear(ellipse->p2, 3, 0, 0)
                 && std::fabs(ellipse->ratio - 0.5) < 1e-9,
             "ACIS ellipse curve retains analytic parameters");
    t.expect(intcurve != nullptr && intcurve->controlPoints.size() == 2
                 && acisCoordNear(intcurve->controlPoints[0], 7, 8, 9)
                 && acisCoordNear(intcurve->controlPoints[1], 10, 11, 12),
             "ACIS intcurve recovers its control polygon");

    int plane = 0;
    int cone = 0;
    int torus = 0;
    int unknown = 0;
    int loops = 0;
    for (const DRW_AcisFace& face : wireframe.faces) {
        if (face.surfaceType == DRW_AcisSurface::Plane) ++plane;
        if (face.surfaceType == DRW_AcisSurface::Cone) ++cone;
        if (face.surfaceType == DRW_AcisSurface::Torus) ++torus;
        if (face.surfaceType == DRW_AcisSurface::Unknown) ++unknown;
        loops += static_cast<int>(face.loops.size());
    }
    t.expect(plane == 1 && cone == 1 && torus == 1 && unknown == 1
                 && loops == 1,
             "ACIS faces retain analytic surfaces and loop structure");
    t.expect(drw_extractAcisWireframe(DRW_AcisModel{}, wireframe)
                 && wireframe.empty(),
             "ACIS empty graph fails closed without stale output");

    const auto rejectsNonFiniteVector = [&t, &wireframe](
        std::size_t nodeIndex, std::size_t vectorIndex, double x,
        const char* label) {
        DRW_AcisModel invalid =
            drw_buildAcisModel(syntheticAcisGeometry());
        if (nodeIndex >= invalid.nodes.size()) {
            t.expect(false, label);
            return;
        }
        std::size_t seenVectors = 0;
        bool changed = false;
        for (DRW_SabToken& token : invalid.nodes[nodeIndex].record.tokens) {
            if (token.tag != DRW_SabTag::LocationVec
                && token.tag != DRW_SabTag::DirectionVec)
                continue;
            if (seenVectors++ == vectorIndex) {
                token.vec.x = x;
                changed = true;
                break;
            }
        }
        DRW_AcisBrep rejected = wireframe;
        t.expect(changed && !drw_extractAcisWireframe(invalid, rejected)
                     && rejected.empty() && !rejected.hasBBox,
                 label);
    };
    const auto rejectsNonFiniteScalar = [&t, &wireframe](
        std::size_t nodeIndex, std::size_t scalarIndex, double value,
        const char* label) {
        DRW_AcisModel invalid =
            drw_buildAcisModel(syntheticAcisGeometry());
        if (nodeIndex >= invalid.nodes.size()) {
            t.expect(false, label);
            return;
        }
        std::size_t seenScalars = 0;
        bool changed = false;
        for (DRW_SabToken& token : invalid.nodes[nodeIndex].record.tokens) {
            if (token.tag != DRW_SabTag::Double)
                continue;
            if (seenScalars++ == scalarIndex) {
                token.dval = value;
                changed = true;
                break;
            }
        }
        DRW_AcisBrep rejected = wireframe;
        t.expect(changed && !drw_extractAcisWireframe(invalid, rejected)
                     && rejected.empty() && !rejected.hasBBox,
                 label);
    };
    rejectsNonFiniteVector(1u, 0u,
                           std::numeric_limits<double>::quiet_NaN(),
                           "ACIS projection rejects NaN vertex and clears output");
    rejectsNonFiniteVector(5u, 1u,
                           std::numeric_limits<double>::infinity(),
                           "ACIS projection rejects infinite curve parameters");
    rejectsNonFiniteVector(7u, 1u,
                           -std::numeric_limits<double>::infinity(),
                           "ACIS projection rejects infinite surface parameters");
    rejectsNonFiniteScalar(13u, 0u,
                           std::numeric_limits<double>::quiet_NaN(),
                           "ACIS projection rejects NaN ellipse ratio");
    rejectsNonFiniteScalar(17u, 1u,
                           -std::numeric_limits<double>::infinity(),
                           "ACIS projection rejects infinite cone parameter");
    rejectsNonFiniteScalar(19u, 0u,
                           std::numeric_limits<double>::infinity(),
                           "ACIS projection rejects infinite torus radius");
}

struct AcisRootedBodyProjectionContext {
    const AcisGraphFixture& fixture;
    SyntheticAcisBody root;
    int secondLump, secondShell, thirdShell, secondLoop, secondCoedge;
    int thirdCoedge, fourthCoedge, secondEdge, pattern, wire, subshell;
    int pcurve, unsupportedCurve, unsupportedSurface, outsideFace;
    AcisGraphFixture matchingPartnerEdgeFixture{21800};
    std::vector<std::uint8_t> complexSabBytes;
    DRW_AcisModel parsedComplexModel;
    bool parsedComplexProjected = false;
    DRW_SabParseLimits wireProjectionWorkLimit;
    DRW_AcisModel loopCoedgeSourceOrderModel;
    DRW_AcisModel matchingPartnerEdgeModel;
    AcisGraphFixture orderedUnsupportedCurveFixture{21800};
    int orderedUnsupportedCurve = -1;
    DRW_AcisModel orderedUnsupportedCurveModel;
    AcisGraphFixture sharedUnsupportedAcrossBodiesFixture{21800};
    int sharedUnsupportedCurve = -1;
    DRW_AcisModel sharedUnsupportedAcrossBodiesModel;
};

bool parseAndProjectAcis21800(
    const AcisGraphFixture& input, DRW_AcisModel& model,
    std::vector<DRW_AcisBodyProjection>& projections,
    DRW_AcisRootedProjectionReport& report) {
        const std::vector<std::uint8_t> bytes =
            sab21800FromGraph(input.data);
        DRW_SabData parsed;
        DRW_SabParseOutcome outcome;
        return !bytes.empty()
            && drw_parseSab(bytes.data(), bytes.size(), parsed)
            && drw_buildAcisModelWithLimits(
                parsed, model, outcome, DRW_SabParseLimits())
            && drw_extractAcisBodyWireframes(model, projections, report);

}

const DRW_AcisEdge* findProjectedEdge(
    const std::vector<DRW_AcisBodyProjection>& projections, int edgeIndex) {
        if (projections.size() != 1u)
            return nullptr;
        const auto& edges = projections.front().wireframe.edges;
        const auto found = std::find_if(
            edges.begin(), edges.end(), [edgeIndex](const DRW_AcisEdge& edge) {
                return edge.nodeIndex == edgeIndex;
            });
        return found == edges.end() ? nullptr : &*found;
}

const DRW_AcisFace* findProjectedFace(
    const std::vector<DRW_AcisBodyProjection>& projections, int faceIndex) {
        if (projections.size() != 1u)
            return nullptr;
        const auto& faces = projections.front().wireframe.faces;
        const auto found = std::find_if(
            faces.begin(), faces.end(), [faceIndex](const DRW_AcisFace& face) {
                return face.nodeIndex == faceIndex;
            });
        return found == faces.end() ? nullptr : &*found;
}

const DRW_AcisFaceLoop* findProjectedLoop(
    const std::vector<DRW_AcisBodyProjection>& projections, int loopIndex) {
        if (projections.size() != 1u)
            return nullptr;
        for (const DRW_AcisFace& face : projections.front().wireframe.faces) {
            const auto found = std::find_if(
                face.loops.begin(), face.loops.end(),
                [loopIndex](const DRW_AcisFaceLoop& loop) {
                    return loop.nodeIndex == loopIndex;
                });
            if (found != face.loops.end())
                return &*found;
        }
        return nullptr;
}

const DRW_AcisShell* findProjectedShell(
    const std::vector<DRW_AcisBodyProjection>& projections, int shellIndex) {
        if (projections.size() != 1u)
            return nullptr;
        const auto& shells = projections.front().wireframe.shells;
        const auto found = std::find_if(
            shells.begin(), shells.end(), [shellIndex](const DRW_AcisShell& shell) {
                return shell.nodeIndex == shellIndex;
            });
        return found == shells.end() ? nullptr : &*found;
}

const DRW_AcisLump* findProjectedLump(
    const std::vector<DRW_AcisBodyProjection>& projections, int lumpIndex) {
        if (projections.size() != 1u)
            return nullptr;
        const auto& lumps = projections.front().wireframe.lumps;
        const auto found = std::find_if(
            lumps.begin(), lumps.end(), [lumpIndex](const DRW_AcisLump& lump) {
                return lump.nodeIndex == lumpIndex;
            });
        return found == lumps.end() ? nullptr : &*found;
}

void testAcisRootedSphereSurfaceProfiles(TestContext& t, const AcisGraphFixture& complexFixture, int unsupportedSurface, AcisGraphFixture& sphereSurfaceFixture) {
    sphereSurfaceFixture = complexFixture;
    DRW_SabRecord& sphereSurfaceRecord =
        sphereSurfaceFixture.data.records[
            static_cast<std::size_t>(unsupportedSurface)];
    sphereSurfaceRecord.type = "sphere-surface";
    sphereSurfaceRecord.tokens = acisRecord(
        "sphere-surface",
        {acisPointer(-1), acisLocation(4.0, 5.0, 6.0),
         acisDouble(-7.5), acisDirection(0.0, 1.0, 0.0),
         acisDirection(0.0, 0.0, 1.0)}).tokens;
    const std::vector<std::uint8_t> sphereSurfaceBytes =
        sab21800FromGraph(sphereSurfaceFixture.data);
    DRW_SabData parsedSphereSurface;
    const bool sphereSurfaceParsed = !sphereSurfaceBytes.empty()
        && drw_parseSab(sphereSurfaceBytes.data(), sphereSurfaceBytes.size(),
                        parsedSphereSurface);
    const DRW_AcisModel sphereSurfaceModel =
        drw_buildAcisModel(parsedSphereSurface);
    std::vector<DRW_AcisBodyProjection> sphereSurfaceProjections;
    DRW_AcisRootedProjectionReport sphereSurfaceReport;
    const bool sphereSurfaceProjected = drw_extractAcisBodyWireframes(
        sphereSurfaceModel, sphereSurfaceProjections, sphereSurfaceReport);
    const bool sphereSurfaceReachable = sphereSurfaceProjections.size() == 1u
        && std::find(
               sphereSurfaceProjections.front().reachableNodeIndices.begin(),
               sphereSurfaceProjections.front().reachableNodeIndices.end(),
               unsupportedSurface)
               != sphereSurfaceProjections.front().reachableNodeIndices.end();
    const bool sphereSurfaceParametersMatch =
        sphereSurfaceProjections.size() == 1u
        && !sphereSurfaceProjections.front().wireframe.faces.empty()
        && sphereSurfaceProjections.front().wireframe.faces.front()
                   .surfaceType == DRW_AcisSurface::Sphere
        && sphereSurfaceProjections.front().wireframe.faces.front()
                   .hasSurface
        && acisCoordNear(
            sphereSurfaceProjections.front().wireframe.faces.front().p0,
            4.0, 5.0, 6.0)
        && acisCoordNear(
            sphereSurfaceProjections.front().wireframe.faces.front().p1,
            0.0, 0.0, 1.0)
        && acisCoordNear(
            sphereSurfaceProjections.front().wireframe.faces.front().p2,
            0.0, 1.0, 0.0)
        && sphereSurfaceProjections.front().wireframe.faces.front().hasUDir
        && sphereSurfaceProjections.front().wireframe.faces.front().majorRadius
            == -7.5;
    t.expect(sphereSurfaceParsed && sphereSurfaceProjected
                 && sphereSurfaceReport.bodyCount == 1u
                 && sphereSurfaceReport.failure
                        == DRW_AcisProjectionFailure::NoFailure,
             "SAB 21800 sphere-surface parsed and rooted projection succeeds");
    t.expect(sphereSurfaceProjections.size() == 1u
                 && sphereSurfaceReachable
                 && sphereSurfaceProjections.front()
                        .report.unsupportedSurfaceNodeCount == 0u
                 && !sphereSurfaceProjections.front()
                        .report.brepValidityChecked,
             "SAB 21800 sphere-surface is reachable, recognized, and remains outside B-rep validity claims");
    t.expect(sphereSurfaceParametersMatch,
             "SAB 21800 sphere surface projects its signed radius and oriented analytic frame without claiming B-rep validity");
    const DRW_AcisFace* projectedSphereFace = nullptr;
    if (sphereSurfaceProjections.size() == 1u
        && !sphereSurfaceProjections.front().wireframe.faces.empty())
        projectedSphereFace =
            &sphereSurfaceProjections.front().wireframe.faces.front();
    if (projectedSphereFace) {
        DRW_Coord sphereProjection(91.0, 92.0, 93.0);
        DRW_Coord evaluatedSpherePoint(91.0, 92.0, 93.0);
        const bool signedSphereUPoint = drw_evaluateAcisSphereSurface(
            *projectedSphereFace, 0.0, 0.0, 1e-14,
            evaluatedSpherePoint)
            && acisCoordNear(evaluatedSpherePoint, 4.0, -2.5, 6.0);
        const bool signedSphereVPoint = drw_evaluateAcisSphereSurface(
            *projectedSphereFace, 1.57079632679489661923, 0.0, 1e-14,
            evaluatedSpherePoint)
            && acisCoordNear(evaluatedSpherePoint, 11.5, 5.0, 6.0);
        const bool signedSpherePolePoint = drw_evaluateAcisSphereSurface(
            *projectedSphereFace, 0.0, 1.57079632679489661923, 1e-14,
            evaluatedSpherePoint)
            && acisCoordNear(evaluatedSpherePoint, 4.0, 5.0, -1.5);
        DRW_AcisFace obliqueSphere = *projectedSphereFace;
        obliqueSphere.p1 = DRW_Coord(0.0, 3.0, 4.0);
        obliqueSphere.p2 = DRW_Coord(5.0, 0.0, 0.0);
        obliqueSphere.majorRadius = 3.0;
        const bool obliqueSpherePoint = drw_evaluateAcisSphereSurface(
            obliqueSphere, 1.57079632679489661923, 0.0, 1e-14,
            evaluatedSpherePoint)
            && std::fabs(evaluatedSpherePoint.x - 4.0) < 1e-12
            && std::fabs(evaluatedSpherePoint.y - 7.4) < 1e-12
            && std::fabs(evaluatedSpherePoint.z - 4.2) < 1e-12;
        DRW_AcisFace cancellationSphere = *projectedSphereFace;
        const double maxSphereEvaluation =
            std::numeric_limits<double>::max();
        cancellationSphere.p0 = DRW_Coord(1.25, 0.0, 0.0);
        cancellationSphere.p1 = DRW_Coord(0.0, 0.0, 1.0);
        const double cancellationParameter =
            1.57079632679489661923;
        const double cancellationCosine =
            std::cos(cancellationParameter);
        cancellationSphere.p2 = DRW_Coord(
            1.0, cancellationCosine, 0.0);
        cancellationSphere.majorRadius = maxSphereEvaluation / 4.0;
        DRW_Coord cancellationSpherePoint;
        const bool sphereFrameCancellation = drw_evaluateAcisSphereSurface(
            cancellationSphere, cancellationParameter, 0.0, 0.0,
            cancellationSpherePoint)
            && cancellationSpherePoint.x == 1.25
            && std::isfinite(cancellationSpherePoint.y)
            && cancellationSpherePoint.z == 0.0;
        DRW_AcisFace missingSphereU = *projectedSphereFace;
        missingSphereU.hasUDir = false;
        DRW_AcisFace nonorthogonalSphereU = *projectedSphereFace;
        nonorthogonalSphereU.p2 = DRW_Coord(0.0, 1.0, 1.0);
        DRW_AcisFace overflowingSphereEvaluation = *projectedSphereFace;
        overflowingSphereEvaluation.p0 = DRW_Coord(
            0.0, std::numeric_limits<double>::max(), 0.0);
        overflowingSphereEvaluation.majorRadius =
            std::numeric_limits<double>::max();
        const bool invalidSphereEvaluationRefused =
            !drw_evaluateAcisSphereSurface(
                missingSphereU, 0.2, 0.4, 1e-14,
                evaluatedSpherePoint)
            && acisCoordNear(evaluatedSpherePoint, 4.0, 7.4, 4.2)
            && !drw_evaluateAcisSphereSurface(
                nonorthogonalSphereU, 0.2, 0.4, 1e-14,
                evaluatedSpherePoint)
            && acisCoordNear(evaluatedSpherePoint, 4.0, 7.4, 4.2)
            && !drw_evaluateAcisSphereSurface(
                *projectedSphereFace, 0.0, 0.0, -1.0,
                evaluatedSpherePoint)
            && acisCoordNear(evaluatedSpherePoint, 4.0, 7.4, 4.2)
            && !drw_evaluateAcisSphereSurface(
                overflowingSphereEvaluation, 0.0, 0.0, 1e-14,
                evaluatedSpherePoint)
            && acisCoordNear(evaluatedSpherePoint, 4.0, 7.4, 4.2);
        t.expect(signedSphereUPoint,
                 "parser-fed sphere evaluator covers its signed-radius U point");
        t.expect(signedSphereVPoint,
                 "parser-fed sphere evaluator covers its signed-radius V point");
        t.expect(signedSpherePolePoint,
                 "parser-fed sphere evaluator covers its signed-radius pole point");
        t.expect(obliqueSpherePoint,
                 "sphere evaluator normalizes an oblique non-unit frame");
        t.expect(sphereFrameCancellation,
                 "sphere evaluator preserves small center through symmetric large tangent cancellation");
        t.expect(invalidSphereEvaluationRefused,
                 "sphere evaluator refuses invalid frames, tolerance, and overflow atomically");

        const bool parserFedSphereProjection =
            drw_projectPointToAcisSphereSurface(
                *projectedSphereFace, DRW_Coord(7.0, 9.0, 6.0),
                sphereProjection)
            && acisCoordNear(sphereProjection, 8.5, 11.0, 6.0);
        DRW_AcisFace positiveSphere = *projectedSphereFace;
        positiveSphere.majorRadius = 7.5;
        const bool signedRadiusSameLocus =
            drw_projectPointToAcisSphereSurface(
                positiveSphere, DRW_Coord(7.0, 9.0, 6.0), sphereProjection)
            && acisCoordNear(sphereProjection, 8.5, 11.0, 6.0);

        DRW_Coord unchangedSphereProjection(4.0, 5.0, 6.0);
        const bool centerRefusal =
            !drw_projectPointToAcisSphereSurface(
                *projectedSphereFace, projectedSphereFace->p0,
                unchangedSphereProjection)
            && acisCoordNear(unchangedSphereProjection, 4.0, 5.0, 6.0);
        DRW_AcisFace zeroRadiusSphere = *projectedSphereFace;
        zeroRadiusSphere.majorRadius = 0.0;
        const bool zeroRadiusProjection =
            drw_projectPointToAcisSphereSurface(
                zeroRadiusSphere, DRW_Coord(7.0, 9.0, 6.0),
                unchangedSphereProjection)
            && acisCoordNear(unchangedSphereProjection, 4.0, 5.0, 6.0);

        const double maxSphereCoordinate =
            std::numeric_limits<double>::max();
        DRW_AcisFace overflowSphere = *projectedSphereFace;
        overflowSphere.p0 = DRW_Coord(0.75 * maxSphereCoordinate, 0.0, 0.0);
        overflowSphere.majorRadius = maxSphereCoordinate;
        const bool overflowRefusal =
            !drw_projectPointToAcisSphereSurface(
                overflowSphere,
                DRW_Coord(maxSphereCoordinate, 0.0, 0.0),
                unchangedSphereProjection)
            && acisCoordNear(unchangedSphereProjection, 4.0, 5.0, 6.0);

        DRW_AcisFace scaledDeltaSphere = *projectedSphereFace;
        scaledDeltaSphere.p0 = DRW_Coord(-0.5 * maxSphereCoordinate,
                                         0.5 * maxSphereCoordinate, 0.0);
        scaledDeltaSphere.majorRadius = -0.25 * maxSphereCoordinate;
        const bool scaledDeltaProjection =
            drw_projectPointToAcisSphereSurface(
                scaledDeltaSphere,
                DRW_Coord(maxSphereCoordinate,
                          -maxSphereCoordinate, 0.0), sphereProjection)
            && std::fabs(sphereProjection.x / maxSphereCoordinate
                         - (-0.5 + 0.25 * std::sqrt(0.5))) < 1e-15
            && std::fabs(sphereProjection.y / maxSphereCoordinate
                         - (0.5 - 0.25 * std::sqrt(0.5))) < 1e-15;

        t.expect(parserFedSphereProjection && signedRadiusSameLocus,
                 "parser-fed sphere projection uses the signed-radius magnitude for the geometric locus");
        t.expect(centerRefusal && zeroRadiusProjection && overflowRefusal,
                 "sphere projection refuses ambiguous/unrepresentable cases and maps a degenerate locus to its center");
        t.expect(scaledDeltaProjection,
                 "sphere projection derives direction safely when coordinate subtraction overflows");

        double sphereSignedDistance = 55.0;
        const bool insideSphereBoundary =
            drw_pointWithinToleranceOfAcisSphereSurface(
                *projectedSphereFace, DRW_Coord(7.0, 9.0, 6.0), 2.5,
                sphereSignedDistance)
            && std::fabs(sphereSignedDistance + 2.5) < 1e-12;
        const bool outsideSphereBoundary =
            drw_pointWithinToleranceOfAcisSphereSurface(
                *projectedSphereFace, DRW_Coord(12.0, 5.0, 6.0), 0.5,
                sphereSignedDistance)
            && sphereSignedDistance == 0.5;
        const bool centerSphereDistance =
            drw_pointWithinToleranceOfAcisSphereSurface(
                *projectedSphereFace, projectedSphereFace->p0, 7.5,
                sphereSignedDistance)
            && sphereSignedDistance == -7.5;
        double zeroRadiusSignedDistance = 71.0;
        const bool zeroRadiusDistance =
            drw_pointWithinToleranceOfAcisSphereSurface(
                zeroRadiusSphere, DRW_Coord(7.0, 9.0, 6.0), 5.0,
                zeroRadiusSignedDistance)
            && zeroRadiusSignedDistance == 5.0;
        double unchangedZeroRadiusDistance = 72.0;
        const bool zeroRadiusOutsideTolerance =
            !drw_pointWithinToleranceOfAcisSphereSurface(
                zeroRadiusSphere, DRW_Coord(7.0, 9.0, 6.0),
                std::nextafter(5.0, 0.0), unchangedZeroRadiusDistance)
            && unchangedZeroRadiusDistance == 72.0;
        double unchangedSphereDistance = 67.0;
        const bool outsideToleranceRefusal =
            !drw_pointWithinToleranceOfAcisSphereSurface(
                *projectedSphereFace, DRW_Coord(12.0, 5.0, 6.0),
                std::nextafter(0.5, 0.0), unchangedSphereDistance)
            && unchangedSphereDistance == 67.0;
        DRW_AcisFace wrongSphereType = *projectedSphereFace;
        wrongSphereType.surfaceType = DRW_AcisSurface::Plane;
        const bool invalidSphereRefusal =
            !drw_pointWithinToleranceOfAcisSphereSurface(
                wrongSphereType, DRW_Coord(12.0, 5.0, 6.0), 1.0,
                unchangedSphereDistance)
            && unchangedSphereDistance == 67.0
            && !drw_pointWithinToleranceOfAcisSphereSurface(
                *projectedSphereFace,
                DRW_Coord(std::numeric_limits<double>::infinity(), 5.0, 6.0),
                1.0, unchangedSphereDistance)
            && unchangedSphereDistance == 67.0;
        DRW_AcisFace scaledDistanceSphere = *projectedSphereFace;
        scaledDistanceSphere.p0 = DRW_Coord(
            -0.1 * maxSphereCoordinate, 0.0, 0.0);
        scaledDistanceSphere.majorRadius = maxSphereCoordinate;
        const bool scaledSphereDistance =
            drw_pointWithinToleranceOfAcisSphereSurface(
                scaledDistanceSphere,
                DRW_Coord(maxSphereCoordinate, 0.0, 0.0),
                0.11 * maxSphereCoordinate, sphereSignedDistance)
            && std::fabs(sphereSignedDistance / maxSphereCoordinate - 0.1)
                < 1e-14;
        t.expect(insideSphereBoundary && outsideSphereBoundary
                     && centerSphereDistance && zeroRadiusDistance,
                 "sphere signed distance handles inside/outside/boundary/center points and the zero-radius point locus");
        t.expect(outsideToleranceRefusal && zeroRadiusOutsideTolerance
                     && invalidSphereRefusal,
                 "sphere tolerance predicate refuses invalid/outside cases atomically");
        t.expect(scaledSphereDistance,
                 "sphere signed distance remains representable when point-center subtraction overflows");

        DRW_Coord reversedSphereFaceNormal(4.0, 5.0, 6.0);
        const bool reversedSphereFaceNormalOk =
            drw_evaluateAcisSphereFaceNormal(
                *projectedSphereFace, DRW_Coord(11.5, 5.0, 6.0), 0.0,
                reversedSphereFaceNormal);
        DRW_AcisFace forwardSphereFace = *projectedSphereFace;
        forwardSphereFace.senseReversed = false;
        DRW_AcisFace unknownSphereFaceSense = forwardSphereFace;
        unknownSphereFaceSense.hasSense = false;
        DRW_Coord forwardSphereFaceNormal(4.0, 5.0, 6.0);
        const bool forwardSphereFaceNormalOk =
            drw_evaluateAcisSphereFaceNormal(
                forwardSphereFace, DRW_Coord(11.5, 5.0, 6.0), 0.0,
                forwardSphereFaceNormal);
        DRW_Coord toleratedSphereFaceNormal(4.0, 5.0, 6.0);
        const bool toleratedSphereFaceNormalOk =
            drw_evaluateAcisSphereFaceNormal(
                *projectedSphereFace, DRW_Coord(12.0, 5.0, 6.0), 0.5,
                toleratedSphereFaceNormal);
        DRW_Coord unchangedSphereFaceNormal(4.0, 5.0, 6.0);
        const bool invalidSphereFaceNormalRefused =
            !drw_evaluateAcisSphereFaceNormal(
                *projectedSphereFace, DRW_Coord(12.0, 5.0, 6.0),
                std::nextafter(0.5, 0.0), unchangedSphereFaceNormal)
            && !drw_evaluateAcisSphereFaceNormal(
                *projectedSphereFace, projectedSphereFace->p0, 7.5,
                unchangedSphereFaceNormal)
            && !drw_evaluateAcisSphereFaceNormal(
                zeroRadiusSphere, DRW_Coord(7.0, 9.0, 6.0), 5.0,
                unchangedSphereFaceNormal)
            && !drw_evaluateAcisSphereFaceNormal(
                unknownSphereFaceSense, DRW_Coord(11.5, 5.0, 6.0), 0.0,
                unchangedSphereFaceNormal)
            && unchangedSphereFaceNormal.x == 4.0
            && unchangedSphereFaceNormal.y == 5.0
            && unchangedSphereFaceNormal.z == 6.0;
        DRW_Coord scaledSphereFaceNormal(4.0, 5.0, 6.0);
        const bool scaledSphereFaceNormalOk =
            drw_evaluateAcisSphereFaceNormal(
                scaledDistanceSphere,
                DRW_Coord(maxSphereCoordinate, 0.0, 0.0),
                0.11 * maxSphereCoordinate, scaledSphereFaceNormal)
            && scaledSphereFaceNormal.x == -1.0
            && scaledSphereFaceNormal.y == 0.0
            && scaledSphereFaceNormal.z == 0.0;
        t.expect(reversedSphereFaceNormalOk
                     && reversedSphereFaceNormal.x == -1.0
                     && reversedSphereFaceNormal.y == 0.0
                     && reversedSphereFaceNormal.z == 0.0
                     && forwardSphereFaceNormalOk
                     && forwardSphereFaceNormal.x == 1.0
                     && forwardSphereFaceNormal.y == 0.0
                     && forwardSphereFaceNormal.z == 0.0
                     && toleratedSphereFaceNormalOk
                     && toleratedSphereFaceNormal.x == -1.0
                     && toleratedSphereFaceNormal.y == 0.0
                     && toleratedSphereFaceNormal.z == 0.0,
                 "parser-fed sphere face normal follows radial direction, caller tolerance, and face sense");
        t.expect(invalidSphereFaceNormalRefused
                     && scaledSphereFaceNormalOk,
                 "sphere face normal rejects ambiguity, zero radius, missing sense, and outside tolerance while scaling overflowing deltas");
    }

}

void testAcisRootedPlaneSurfaceProfiles(TestContext& t, const AcisGraphFixture& complexFixture, int unsupportedSurface) {
    AcisGraphFixture planeSurfaceFixture = complexFixture;
    DRW_SabRecord& planeSurfaceRecord =
        planeSurfaceFixture.data.records[
            static_cast<std::size_t>(unsupportedSurface)];
    planeSurfaceRecord.type = "plane-surface";
    planeSurfaceRecord.tokens = acisRecord(
        "plane-surface",
        {acisPointer(-1), acisLocation(5.0, 6.0, 7.0),
         acisDirection(0.0, 0.0, 1.0), acisDirection(1.0, 0.0, 0.0)}).tokens;
    const std::vector<std::uint8_t> planeSurfaceBytes =
        sab21800FromGraph(planeSurfaceFixture.data);
    DRW_SabData parsedPlaneSurface;
    const bool planeSurfaceParsed = !planeSurfaceBytes.empty()
        && drw_parseSab(planeSurfaceBytes.data(), planeSurfaceBytes.size(),
                        parsedPlaneSurface);
    const DRW_AcisModel planeSurfaceModel =
        drw_buildAcisModel(parsedPlaneSurface);
    std::vector<DRW_AcisBodyProjection> planeSurfaceProjections;
    DRW_AcisRootedProjectionReport planeSurfaceReport;
    const bool planeSurfaceProjected = drw_extractAcisBodyWireframes(
        planeSurfaceModel, planeSurfaceProjections, planeSurfaceReport);
    const DRW_AcisFace* projectedPlaneFace = nullptr;
    if (planeSurfaceProjections.size() == 1u
        && !planeSurfaceProjections.front().wireframe.faces.empty())
        projectedPlaneFace =
            &planeSurfaceProjections.front().wireframe.faces.front();
    t.expect(planeSurfaceParsed && planeSurfaceProjected
                 && planeSurfaceReport.failure
                        == DRW_AcisProjectionFailure::NoFailure
                 && projectedPlaneFace
                 && projectedPlaneFace->surfaceType
                        == DRW_AcisSurface::Plane
                 && projectedPlaneFace->hasSurface
                 && acisCoordNear(projectedPlaneFace->p0, 5.0, 6.0, 7.0)
                 && acisCoordNear(projectedPlaneFace->p1, 0.0, 0.0, 1.0)
                 && acisCoordNear(projectedPlaneFace->p2, 1.0, 0.0, 0.0)
                 && projectedPlaneFace->hasUDir,
             "SAB 21800 plane surface projects ordered origin, normal, and optional U direction");
    if (projectedPlaneFace) {
        double signedDistance = 101.0;
        const bool exactPlanePoint = drw_pointWithinToleranceOfAcisPlaneSurface(
            *projectedPlaneFace, DRW_Coord(8.0, 10.0, 7.0), 0.0,
            signedDistance) && signedDistance == 0.0;
        const bool abovePlane = drw_pointWithinToleranceOfAcisPlaneSurface(
            *projectedPlaneFace, DRW_Coord(8.5, 10.5, 7.25), 0.25,
            signedDistance) && signedDistance == 0.25;
        const bool belowPlane = drw_pointWithinToleranceOfAcisPlaneSurface(
            *projectedPlaneFace, DRW_Coord(8.5, 10.5, 6.75), 0.25,
            signedDistance) && signedDistance == -0.25;
        DRW_AcisFace nonUnitPlane = *projectedPlaneFace;
        nonUnitPlane.p1 = DRW_Coord(0.0, 0.0, 2.0);
        const bool nonUnitNormal = drw_pointWithinToleranceOfAcisPlaneSurface(
            nonUnitPlane, DRW_Coord(8.0, 10.0, 7.25), 0.25,
            signedDistance) && signedDistance == 0.25;
        DRW_Coord reversedPlaneFaceNormal(4.0, 5.0, 6.0);
        const bool reversedPlaneFaceNormalOk =
            drw_evaluateAcisPlaneFaceNormal(
                *projectedPlaneFace, reversedPlaneFaceNormal);
        DRW_AcisFace forwardPlaneFace = *projectedPlaneFace;
        forwardPlaneFace.senseReversed = false;
        DRW_Coord forwardPlaneFaceNormal(4.0, 5.0, 6.0);
        const bool forwardPlaneFaceNormalOk =
            drw_evaluateAcisPlaneFaceNormal(
                forwardPlaneFace, forwardPlaneFaceNormal);
        DRW_Coord nonUnitPlaneFaceNormal(4.0, 5.0, 6.0);
        const bool nonUnitPlaneFaceNormalOk =
            drw_evaluateAcisPlaneFaceNormal(
                nonUnitPlane, nonUnitPlaneFaceNormal);
        DRW_AcisFace unknownPlaneSense = forwardPlaneFace;
        unknownPlaneSense.hasSense = false;
        DRW_AcisFace zeroPlaneNormal = forwardPlaneFace;
        zeroPlaneNormal.p1 = DRW_Coord(0.0, 0.0, 0.0);
        DRW_AcisFace nonFinitePlaneNormal = forwardPlaneFace;
        nonFinitePlaneNormal.p1.x =
            std::numeric_limits<double>::quiet_NaN();
        DRW_AcisFace wrongPlaneSurfaceType = forwardPlaneFace;
        wrongPlaneSurfaceType.surfaceType = DRW_AcisSurface::Sphere;
        DRW_Coord unchangedPlaneFaceNormal(4.0, 5.0, 6.0);
        const bool invalidPlaneFaceNormalRefused =
            !drw_evaluateAcisPlaneFaceNormal(
                unknownPlaneSense, unchangedPlaneFaceNormal)
            && !drw_evaluateAcisPlaneFaceNormal(
                zeroPlaneNormal, unchangedPlaneFaceNormal)
            && !drw_evaluateAcisPlaneFaceNormal(
                nonFinitePlaneNormal, unchangedPlaneFaceNormal)
            && !drw_evaluateAcisPlaneFaceNormal(
                wrongPlaneSurfaceType, unchangedPlaneFaceNormal)
            && unchangedPlaneFaceNormal.x == 4.0
            && unchangedPlaneFaceNormal.y == 5.0
            && unchangedPlaneFaceNormal.z == 6.0;
        t.expect(reversedPlaneFaceNormalOk
                     && reversedPlaneFaceNormal.x == 0.0
                     && reversedPlaneFaceNormal.y == 0.0
                     && reversedPlaneFaceNormal.z == -1.0
                     && forwardPlaneFaceNormalOk
                     && forwardPlaneFaceNormal.x == 0.0
                     && forwardPlaneFaceNormal.y == 0.0
                     && forwardPlaneFaceNormal.z == 1.0
                     && nonUnitPlaneFaceNormalOk
                     && nonUnitPlaneFaceNormal.x == 0.0
                     && nonUnitPlaneFaceNormal.y == 0.0
                     && nonUnitPlaneFaceNormal.z == -1.0
                     && invalidPlaneFaceNormalRefused,
                 "parser-fed plane face normal normalizes and applies retained face sense, refusing unknown or degenerate normals atomically");

        const auto refusesAtomically = [](const DRW_AcisFace& face,
                                          const DRW_Coord& point,
                                          double tolerance) {
            double output = 73.0;
            return !drw_pointWithinToleranceOfAcisPlaneSurface(
                       face, point, tolerance, output)
                && output == 73.0;
        };
        DRW_AcisFace wrongSurface = *projectedPlaneFace;
        wrongSurface.surfaceType = DRW_AcisSurface::Sphere;
        DRW_AcisFace missingSurface = *projectedPlaneFace;
        missingSurface.hasSurface = false;
        DRW_AcisFace zeroNormal = *projectedPlaneFace;
        zeroNormal.p1 = DRW_Coord(0.0, 0.0, 0.0);
        DRW_AcisFace nonFiniteNormal = *projectedPlaneFace;
        nonFiniteNormal.p1 = DRW_Coord(
            0.0, std::numeric_limits<double>::quiet_NaN(), 1.0);
        const bool invalidRefusals =
            refusesAtomically(*projectedPlaneFace,
                              DRW_Coord(8.0, 10.0,
                                        std::nextafter(7.25, 8.0)), 0.25)
            && refusesAtomically(*projectedPlaneFace,
                                 DRW_Coord(8.0, 10.0, 7.0), -1.0)
            && refusesAtomically(*projectedPlaneFace,
                                 DRW_Coord(8.0, 10.0, 7.0),
                                 std::numeric_limits<double>::quiet_NaN())
            && refusesAtomically(*projectedPlaneFace,
                                 DRW_Coord(8.0, 10.0, 7.0),
                                 std::numeric_limits<double>::infinity())
            && refusesAtomically(wrongSurface,
                                 DRW_Coord(8.0, 10.0, 7.0), 0.0)
            && refusesAtomically(missingSurface,
                                 DRW_Coord(8.0, 10.0, 7.0), 0.0)
            && refusesAtomically(zeroNormal,
                                 DRW_Coord(8.0, 10.0, 7.0), 0.0)
            && refusesAtomically(nonFiniteNormal,
                                 DRW_Coord(8.0, 10.0, 7.0), 0.0)
            && refusesAtomically(*projectedPlaneFace,
                                 DRW_Coord(
                                     std::numeric_limits<double>::infinity(),
                                     10.0, 7.0), 0.0);

        DRW_AcisFace diagonalPlane = *projectedPlaneFace;
        diagonalPlane.p0 = DRW_Coord(-std::numeric_limits<double>::max(),
                                      std::numeric_limits<double>::max(), 0.0);
        diagonalPlane.p1 = DRW_Coord(1.0, 1.0, 0.0);
        double extremeSignedDistance = 19.0;
        const bool extremeCancellation =
            drw_pointWithinToleranceOfAcisPlaneSurface(
                diagonalPlane,
                DRW_Coord(std::numeric_limits<double>::max(),
                          -std::numeric_limits<double>::max(), 0.0),
                0.0, extremeSignedDistance)
            && extremeSignedDistance == 0.0;

        t.expect(exactPlanePoint && abovePlane && belowPlane && nonUnitNormal,
                 "parser-fed SAB plane supports exact and signed explicit-tolerance distance with raw normal scaling");
        t.expect(invalidRefusals,
                 "plane distance rejects invalid, unsupported, and out-of-tolerance inputs without changing output");
        t.expect(extremeCancellation,
                 "plane distance handles overflow-sized coordinate differences when signed distance remains representable");

        DRW_Coord projectedPoint(91.0, 92.0, 93.0);
        const bool parserFedProjection =
            drw_projectPointToAcisPlaneSurface(
                *projectedPlaneFace, DRW_Coord(8.0, 10.0, 7.25),
                projectedPoint)
            && acisCoordNear(projectedPoint, 8.0, 10.0, 7.0);
        DRW_AcisFace obliquePlane = *projectedPlaneFace;
        obliquePlane.p0 = DRW_Coord(0.0, 0.0, 0.0);
        obliquePlane.p1 = DRW_Coord(1.0, 1.0, 0.0);
        const bool obliqueProjection = drw_projectPointToAcisPlaneSurface(
            obliquePlane, DRW_Coord(3.0, 1.0, 5.0), projectedPoint)
            && acisCoordNear(projectedPoint, 1.0, -1.0, 5.0);

        DRW_AcisFace overflowCorrectionPlane = *projectedPlaneFace;
        overflowCorrectionPlane.p0 = DRW_Coord(
            -std::numeric_limits<double>::max(),
            -std::numeric_limits<double>::max(), 0.0);
        overflowCorrectionPlane.p1 = DRW_Coord(1.0, 1.0, 0.0);
        const double maxFinite = std::numeric_limits<double>::max();
        const bool overflowCorrectionProjection =
            drw_projectPointToAcisPlaneSurface(
                overflowCorrectionPlane,
                DRW_Coord(maxFinite, maxFinite, 0.0), projectedPoint)
            && std::fabs(projectedPoint.x / maxFinite + 1.0) < 1e-15
            && std::fabs(projectedPoint.y / maxFinite + 1.0) < 1e-15
            && projectedPoint.z == 0.0;

        DRW_AcisFace unrepresentableProjectionPlane = *projectedPlaneFace;
        unrepresentableProjectionPlane.p0 = DRW_Coord(0.0, 0.0, 0.0);
        unrepresentableProjectionPlane.p1 = DRW_Coord(1.0, -1.0, 1.0);
        DRW_Coord unchangedProjection(6.0, 7.0, 8.0);
        const bool unrepresentableProjectionRefused =
            !drw_projectPointToAcisPlaneSurface(
                unrepresentableProjectionPlane,
                DRW_Coord(maxFinite, maxFinite, -maxFinite),
                unchangedProjection)
            && acisCoordNear(unchangedProjection, 6.0, 7.0, 8.0);
        t.expect(parserFedProjection && obliqueProjection,
                 "plane projection handles parser-fed and oblique analytic planes");
        t.expect(overflowCorrectionProjection,
                 "plane projection preserves representable results despite overflowing correction intermediates");
        t.expect(unrepresentableProjectionRefused,
                 "plane projection refuses an unrepresentable coordinate atomically");
        DRW_Coord unchangedInvalidProjection(4.0, 5.0, 6.0);
        const bool invalidProjectionRefused =
            !drw_projectPointToAcisPlaneSurface(
                wrongSurface, DRW_Coord(8.0, 10.0, 7.0),
                unchangedInvalidProjection)
            && acisCoordNear(unchangedInvalidProjection, 4.0, 5.0, 6.0);
        DRW_Coord unchangedNonFiniteProjection(7.0, 8.0, 9.0);
        const bool nonFiniteProjectionRefused =
            !drw_projectPointToAcisPlaneSurface(
                *projectedPlaneFace,
                DRW_Coord(std::numeric_limits<double>::quiet_NaN(),
                          10.0, 7.0), unchangedNonFiniteProjection)
            && acisCoordNear(unchangedNonFiniteProjection, 7.0, 8.0, 9.0);
        t.expect(invalidProjectionRefused && nonFiniteProjectionRefused,
                 "plane projection rejects wrong-surface/non-finite inputs without changing output");

        DRW_Coord evaluatedPlanePoint(91.0, 92.0, 93.0);
        const bool parserFedPlaneEvaluation =
            drw_evaluateAcisPlaneSurface(
                *projectedPlaneFace, 3.0, 4.0, 0.0,
                evaluatedPlanePoint)
            && acisCoordNear(evaluatedPlanePoint, 8.0, 10.0, 7.0);
        DRW_AcisFace obliqueEvaluationPlane = *projectedPlaneFace;
        obliqueEvaluationPlane.p0 = DRW_Coord(0.0, 0.0, 0.0);
        obliqueEvaluationPlane.p1 = DRW_Coord(0.0, 3.0, 4.0);
        obliqueEvaluationPlane.p2 = DRW_Coord(5.0, 0.0, 0.0);
        const bool obliquePlaneEvaluation = drw_evaluateAcisPlaneSurface(
            obliqueEvaluationPlane, 2.0, 3.0, 0.0,
            evaluatedPlanePoint)
            && acisCoordNear(evaluatedPlanePoint, 2.0, 2.4, -1.8);
        DRW_AcisFace toleratedResidualPlane = *projectedPlaneFace;
        toleratedResidualPlane.p2 = DRW_Coord(1.0, 0.0, 1e-8);
        const bool toleratedResidualEvaluation =
            drw_evaluateAcisPlaneSurface(
                toleratedResidualPlane, 3.0, 4.0, 1e-7,
                evaluatedPlanePoint)
            && acisCoordNear(evaluatedPlanePoint, 8.0, 10.0, 7.0);

        const auto refusesPlaneEvaluationAtomically = [](
            const DRW_AcisFace& face, double u, double v,
            double frameTolerance) {
            DRW_Coord output(73.0, 74.0, 75.0);
            return !drw_evaluateAcisPlaneSurface(
                       face, u, v, frameTolerance, output)
                && acisCoordNear(output, 73.0, 74.0, 75.0);
        };
        DRW_AcisFace missingUPlane = *projectedPlaneFace;
        missingUPlane.hasUDir = false;
        DRW_AcisFace wrongSurfaceEvaluationPlane = *projectedPlaneFace;
        wrongSurfaceEvaluationPlane.surfaceType = DRW_AcisSurface::Sphere;
        DRW_AcisFace missingSurfaceEvaluationPlane = *projectedPlaneFace;
        missingSurfaceEvaluationPlane.hasSurface = false;
        DRW_AcisFace nonOrthogonalEvaluationPlane = *projectedPlaneFace;
        nonOrthogonalEvaluationPlane.p2 = DRW_Coord(1.0, 0.0, 0.01);
        DRW_AcisFace overflowEvaluationPlane = *projectedPlaneFace;
        overflowEvaluationPlane.p0 = DRW_Coord(
            std::numeric_limits<double>::max(), 0.0, 0.0);
        DRW_AcisFace cancellationEvaluationPlane = *projectedPlaneFace;
        cancellationEvaluationPlane.p0 = DRW_Coord(
            1.25, -std::numeric_limits<double>::max(), 0.0);
        cancellationEvaluationPlane.p1 = DRW_Coord(0.0, 0.0, 1.0);
        cancellationEvaluationPlane.p2 = DRW_Coord(1.0, 1.0, 0.0);
        const bool representableCancellationEvaluated =
            drw_evaluateAcisPlaneSurface(
                cancellationEvaluationPlane,
                std::numeric_limits<double>::max(),
                std::numeric_limits<double>::max(), 0.0,
                evaluatedPlanePoint);
        const bool representableCancellationCoordinates =
            evaluatedPlanePoint.x == 1.25
            && std::isfinite(evaluatedPlanePoint.y)
            && evaluatedPlanePoint.y > 0.0
            && std::fabs(evaluatedPlanePoint.y
                             / std::numeric_limits<double>::max()
                         - (std::sqrt(2.0) - 1.0)) < 1e-14;
        const bool invalidPlaneEvaluationRefused =
            refusesPlaneEvaluationAtomically(missingUPlane, 1.0, 2.0, 0.0)
            && refusesPlaneEvaluationAtomically(
                wrongSurfaceEvaluationPlane, 1.0, 2.0, 0.0)
            && refusesPlaneEvaluationAtomically(
                missingSurfaceEvaluationPlane, 1.0, 2.0, 0.0)
            && refusesPlaneEvaluationAtomically(
                nonOrthogonalEvaluationPlane, 1.0, 2.0, 0.0)
            && refusesPlaneEvaluationAtomically(
                *projectedPlaneFace,
                std::numeric_limits<double>::infinity(), 2.0, 0.0)
            && refusesPlaneEvaluationAtomically(
                *projectedPlaneFace, 1.0,
                std::numeric_limits<double>::quiet_NaN(), 0.0)
            && refusesPlaneEvaluationAtomically(
                *projectedPlaneFace, 1.0, 2.0, -1.0)
            && refusesPlaneEvaluationAtomically(
                *projectedPlaneFace, 1.0, 2.0,
                std::numeric_limits<double>::quiet_NaN())
            && refusesPlaneEvaluationAtomically(
                *projectedPlaneFace, 1.0, 2.0,
                std::numeric_limits<double>::infinity())
            && refusesPlaneEvaluationAtomically(
                overflowEvaluationPlane,
                std::numeric_limits<double>::max(), 0.0, 0.0);
        t.expect(parserFedPlaneEvaluation && obliquePlaneEvaluation
                     && toleratedResidualEvaluation,
                 "plane evaluation covers parsed fields, oblique frame, and bounded residual");
        t.expect(invalidPlaneEvaluationRefused,
                 "plane evaluation rejects invalid frames, parameters, and overflow atomically");
        t.expect(representableCancellationEvaluated,
                 "plane evaluation accepts representable cancellation after overflowing intermediate sums");
        t.expect(representableCancellationCoordinates,
                 "plane evaluation returns expected finite cancelled coordinates");
    }

}
}
