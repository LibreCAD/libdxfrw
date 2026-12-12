namespace {
void testAcisStraightCurveProjectionCases(
        TestContext& t, const AcisGraphFixture& complexFixture,
        int unsupportedCurve, int secondEdge) {
AcisGraphFixture straightCurveFixture = complexFixture;
straightCurveFixture.data.records[
    static_cast<std::size_t>(unsupportedCurve)] = acisRecord(
        "straight-curve",
        {acisPointer(-1), acisLocation(3.0, 2.0, 3.0),
         acisDirection(4.0, 3.0, 3.0)});
const std::vector<std::uint8_t> straightCurveBytes =
    sab21800FromGraph(straightCurveFixture.data);
DRW_SabData parsedStraightCurve;
const bool straightCurveParsed = !straightCurveBytes.empty()
    && drw_parseSab(straightCurveBytes.data(), straightCurveBytes.size(),
                    parsedStraightCurve);
std::vector<DRW_AcisBodyProjection> straightCurveProjections;
DRW_AcisRootedProjectionReport straightCurveReport;
const bool straightCurveProjected = drw_extractAcisBodyWireframes(
    drw_buildAcisModel(parsedStraightCurve), straightCurveProjections,
    straightCurveReport);
const DRW_AcisEdge* projectedStraightCurve = nullptr;
if (straightCurveProjections.size() == 1u) {
    const std::vector<DRW_AcisEdge>& edges =
        straightCurveProjections.front().wireframe.edges;
    const auto found = std::find_if(edges.begin(), edges.end(),
        [secondEdge](const DRW_AcisEdge& edge) {
            return edge.nodeIndex == secondEdge;
        });
    if (found != edges.end())
        projectedStraightCurve = &*found;
}
DRW_Coord evaluatedProjectedStraight;
double projectedStartParameter = -1.0;
double projectedEndParameter = -1.0;
double withinStartParameter = -2.0;
double withinEndParameter = -3.0;
DRW_Coord projectedStartPoint;
DRW_Coord projectedEndPoint;
DRW_Coord evaluatedFiniteEdgeMidpoint;
const bool projectedStartOk = projectedStraightCurve
    && drw_projectPointToAcisStraightCurve(
        *projectedStraightCurve, projectedStraightCurve->start,
        projectedStartParameter, projectedStartPoint);
const bool projectedEndOk = projectedStraightCurve
    && drw_projectPointToAcisStraightCurve(
        *projectedStraightCurve, projectedStraightCurve->end,
        projectedEndParameter, projectedEndPoint);
const bool withinStartOk = projectedStraightCurve
    && drw_pointWithinToleranceOfAcisStraightCurve(
        *projectedStraightCurve, projectedStraightCurve->start, 0.0,
        withinStartParameter);
const bool withinEndOk = projectedStraightCurve
    && drw_pointWithinToleranceOfAcisStraightCurve(
        *projectedStraightCurve, projectedStraightCurve->end, 0.0,
        withinEndParameter);
double finiteStartParameter = -4.0;
double finiteEndParameter = -5.0;
DRW_Coord finiteStartProjection;
DRW_Coord finiteEndProjection;
const bool finiteStartProjectionOk = projectedStraightCurve
    && drw_projectPointToAcisStraightEdge(
        *projectedStraightCurve, DRW_Coord(-1.0, 2.0, 3.0), 0.0,
        finiteStartParameter, finiteStartProjection);
const bool finiteEndProjectionOk = projectedStraightCurve
    && drw_projectPointToAcisStraightEdge(
        *projectedStraightCurve, DRW_Coord(15.0, 11.0, 12.0), 0.0,
        finiteEndParameter, finiteEndProjection);
double finiteEndToleranceParameter = -6.0;
const bool finiteEndToleranceOk = projectedStraightCurve
    && drw_pointWithinToleranceOfAcisStraightEdge(
        *projectedStraightCurve, DRW_Coord(7.0, 5.5, 6.0),
        0.0, 0.5, finiteEndToleranceParameter);
const bool parserFedFiniteEdgeEvaluation = projectedStraightCurve
    && drw_evaluateAcisStraightEdge(
        *projectedStraightCurve, 0.5, 0.0,
        evaluatedFiniteEdgeMidpoint);
t.expect(straightCurveParsed && straightCurveProjected
             && straightCurveReport.failure
                    == DRW_AcisProjectionFailure::NoFailure
             && projectedStraightCurve
             && projectedStraightCurve->curveNodeIndex == unsupportedCurve
             && projectedStraightCurve->hasCurve
             && projectedStraightCurve->curveType
                    == DRW_AcisCurve::Straight
             && acisCoordNear(projectedStraightCurve->p0,
                             3.0, 2.0, 3.0)
             && acisCoordNear(projectedStraightCurve->p1,
                             4.0, 3.0, 3.0)
             && drw_evaluateAcisStraightCurve(
                    *projectedStraightCurve, 1.0,
                    evaluatedProjectedStraight)
             && acisCoordNear(evaluatedProjectedStraight,
                              7.0, 5.0, 6.0)
             && projectedStartOk && projectedStartParameter == 0.0
             && acisCoordNear(projectedStartPoint, 3.0, 2.0, 3.0)
             && projectedEndOk && projectedEndParameter == 1.0
             && acisCoordNear(projectedEndPoint, 7.0, 5.0, 6.0)
             && withinStartOk && withinStartParameter == 0.0
             && withinEndOk && withinEndParameter == 1.0
             && finiteStartProjectionOk && finiteStartParameter == 0.0
             && acisCoordNear(finiteStartProjection, 3.0, 2.0, 3.0)
             && finiteEndProjectionOk && finiteEndParameter == 1.0
             && acisCoordNear(finiteEndProjection, 7.0, 5.0, 6.0)
             && finiteEndToleranceOk
             && finiteEndToleranceParameter == 1.0
             && parserFedFiniteEdgeEvaluation
             && acisCoordNear(evaluatedFiniteEdgeMidpoint,
                              5.0, 3.5, 4.5),
         "SAB 21800 straight edge clamps line projections to its decoded endpoint interval");

}

void testAcisEllipseFrameAndRangeCases(
        TestContext& t, const DRW_AcisEdge* projectedEllipseCurve,
        double ellipseQuarterTurn) {
DRW_AcisEdge nonUnitNormalEllipse;
if (projectedEllipseCurve)
    nonUnitNormalEllipse = *projectedEllipseCurve;
nonUnitNormalEllipse.p1 = DRW_Coord(0.0, 0.0, 17.0);
DRW_Coord evaluatedNonUnitEllipse;
const bool nonUnitNormalEllipseOk = drw_evaluateAcisEllipseCurve(
    nonUnitNormalEllipse, ellipseQuarterTurn, 0.0,
    evaluatedNonUnitEllipse);
DRW_AcisEdge alternateRatioEllipse = nonUnitNormalEllipse;
alternateRatioEllipse.ratio = 0.5;
DRW_Coord evaluatedAlternateRatioEllipse;
const bool alternateRatioEllipseOk = drw_evaluateAcisEllipseCurve(
    alternateRatioEllipse, ellipseQuarterTurn, 0.0,
    evaluatedAlternateRatioEllipse);
DRW_AcisEdge swappedAxisEllipse = nonUnitNormalEllipse;
swappedAxisEllipse.ratio = 2.0;
DRW_Coord projectedSwappedAxisEllipse;
const bool swappedAxisEllipseOk = drw_projectPointToAcisEllipseCurve(
    swappedAxisEllipse, DRW_Coord(14.0, 25.0, 16.0), 0.0,
    projectedSwappedAxisEllipse);
t.expect(nonUnitNormalEllipseOk && alternateRatioEllipseOk
             && swappedAxisEllipseOk
             && acisCoordNear(evaluatedNonUnitEllipse,
                              14.0, 16.0, 16.0)
             && acisCoordNear(evaluatedAlternateRatioEllipse,
                              14.0, 17.0, 16.0)
             && acisCoordNear(projectedSwappedAxisEllipse,
                              14.0, 23.0, 16.0),
         "Ellipse operations normalize the frame, scale the minor radius, and sort axes when the ratio exceeds one");

DRW_AcisEdge obliqueEllipse = nonUnitNormalEllipse;
obliqueEllipse.p1 = DRW_Coord(5.0, 5.0, 5.0);
obliqueEllipse.p2 = DRW_Coord(3.0, -3.0, 0.0);
DRW_Coord evaluatedObliqueEllipse;
const bool obliqueEllipseOk = drw_evaluateAcisEllipseCurve(
    obliqueEllipse, ellipseQuarterTurn, 1e-14,
    evaluatedObliqueEllipse);
const double inverseSqrt2 = 1.0 / std::sqrt(2.0);
const double inverseSqrt3 = 1.0 / std::sqrt(3.0);
DRW_Coord projectedObliqueEllipse;
const bool obliqueEllipseProjectionOk =
    drw_projectPointToAcisEllipseCurve(
        obliqueEllipse,
        DRW_Coord(14.0 + 6.0 * inverseSqrt2
                          + 2.0 * inverseSqrt3,
                  15.0 - 6.0 * inverseSqrt2
                          + 2.0 * inverseSqrt3,
                  16.0 + 2.0 * inverseSqrt3),
        1e-14, projectedObliqueEllipse);
const double obliqueMinorComponent = std::sqrt(3.0) / 4.0;
t.expect(obliqueEllipseOk && obliqueEllipseProjectionOk
             && acisCoordNear(evaluatedObliqueEllipse,
                              14.0 + obliqueMinorComponent,
                              15.0 + obliqueMinorComponent,
                              16.0 - 2.0 * obliqueMinorComponent)
             && acisCoordNear(projectedObliqueEllipse,
                              17.0, 12.0, 16.0),
         "Ellipse evaluation and projection handle an oblique non-unit normal and major axis");

DRW_AcisEdge toleratedEllipseFrame = nonUnitNormalEllipse;
toleratedEllipseFrame.p2 = DRW_Coord(4.0, 0.0, 1e-9);
DRW_Coord evaluatedToleratedEllipseFrame;
const bool toleratedEllipseFrameOk = drw_evaluateAcisEllipseCurve(
    toleratedEllipseFrame, 0.0, 1e-8,
    evaluatedToleratedEllipseFrame);
DRW_Coord unchangedEllipseOutput(31.0, 32.0, 33.0);
const DRW_Coord originalEllipseOutput = unchangedEllipseOutput;
DRW_AcisEdge zeroRatioEllipse = nonUnitNormalEllipse;
zeroRatioEllipse.ratio = 0.0;
DRW_AcisEdge wrongTypeEllipse = nonUnitNormalEllipse;
wrongTypeEllipse.curveType = DRW_AcisCurve::Straight;
DRW_AcisEdge parallelFrameEllipse = nonUnitNormalEllipse;
parallelFrameEllipse.p2 = DRW_Coord(0.0, 0.0, 4.0);
const bool rejectedEllipseFrame = !drw_evaluateAcisEllipseCurve(
    toleratedEllipseFrame, 0.0, 0.0, unchangedEllipseOutput);
const bool rejectedInvalidEllipseInputs =
    !drw_evaluateAcisEllipseCurve(
        nonUnitNormalEllipse, std::numeric_limits<double>::quiet_NaN(),
        0.0, unchangedEllipseOutput)
    && !drw_evaluateAcisEllipseCurve(
        nonUnitNormalEllipse, 0.0,
        std::numeric_limits<double>::infinity(), unchangedEllipseOutput)
    && !drw_evaluateAcisEllipseCurve(
        nonUnitNormalEllipse, 0.0, -1.0, unchangedEllipseOutput)
    && !drw_evaluateAcisEllipseCurve(
        zeroRatioEllipse, 0.0, 0.0, unchangedEllipseOutput)
    && !drw_evaluateAcisEllipseCurve(
        wrongTypeEllipse, 0.0, 0.0, unchangedEllipseOutput)
    && !drw_evaluateAcisEllipseCurve(
        parallelFrameEllipse, 0.0, 1.0, unchangedEllipseOutput)
    && unchangedEllipseOutput.x == originalEllipseOutput.x
    && unchangedEllipseOutput.y == originalEllipseOutput.y
    && unchangedEllipseOutput.z == originalEllipseOutput.z;
DRW_Coord unchangedInvalidEllipseProjection(81.0, 82.0, 83.0);
DRW_AcisEdge overflowDeltaEllipse = nonUnitNormalEllipse;
overflowDeltaEllipse.p0.x = -std::numeric_limits<double>::max();
const bool rejectedInvalidEllipseProjection =
    !drw_projectPointToAcisEllipseCurve(
        zeroRatioEllipse, DRW_Coord(14.0, 15.0, 16.0), 0.0,
        unchangedInvalidEllipseProjection)
    && !drw_projectPointToAcisEllipseCurve(
        wrongTypeEllipse, DRW_Coord(14.0, 15.0, 16.0), 0.0,
        unchangedInvalidEllipseProjection)
    && !drw_projectPointToAcisEllipseCurve(
        nonUnitNormalEllipse,
        DRW_Coord(std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0),
        0.0, unchangedInvalidEllipseProjection)
    && !drw_projectPointToAcisEllipseCurve(
        toleratedEllipseFrame, DRW_Coord(14.0, 15.0, 16.0), 0.0,
        unchangedInvalidEllipseProjection)
    && !drw_projectPointToAcisEllipseCurve(
        nonUnitNormalEllipse, DRW_Coord(14.0, 15.0, 16.0),
        std::numeric_limits<double>::infinity(),
        unchangedInvalidEllipseProjection)
    && !drw_projectPointToAcisEllipseCurve(
        nonUnitNormalEllipse, DRW_Coord(14.0, 15.0, 16.0), -1.0,
        unchangedInvalidEllipseProjection)
    && !drw_projectPointToAcisEllipseCurve(
        overflowDeltaEllipse,
        DRW_Coord(std::numeric_limits<double>::max(), 0.0, 0.0), 0.0,
        unchangedInvalidEllipseProjection)
    && unchangedInvalidEllipseProjection.x == 81.0
    && unchangedInvalidEllipseProjection.y == 82.0
    && unchangedInvalidEllipseProjection.z == 83.0;
t.expect(toleratedEllipseFrameOk && rejectedEllipseFrame
             && rejectedInvalidEllipseInputs
             && rejectedInvalidEllipseProjection
             && acisCoordNear(evaluatedToleratedEllipseFrame,
                              18.0, 15.0, 16.0),
         "Ellipse evaluation and projection apply only the explicit frame tolerance and refuse invalid inputs atomically");

DRW_AcisEdge unrepresentableEllipse;
if (projectedEllipseCurve)
    unrepresentableEllipse = *projectedEllipseCurve;
unrepresentableEllipse.p0.x = std::numeric_limits<double>::max();
unrepresentableEllipse.p2.x = std::numeric_limits<double>::max();
DRW_Coord unchangedOverflowEllipse(41.0, 42.0, 43.0);
const bool rejectedUnrepresentableEllipse =
    !drw_evaluateAcisEllipseCurve(
        unrepresentableEllipse, 0.0, 0.0,
        unchangedOverflowEllipse)
    && unchangedOverflowEllipse.x == 41.0
    && unchangedOverflowEllipse.y == 42.0
    && unchangedOverflowEllipse.z == 43.0;
DRW_AcisEdge cancellingEllipse;
if (projectedEllipseCurve)
    cancellingEllipse = *projectedEllipseCurve;
cancellingEllipse.p0.x = std::numeric_limits<double>::max();
cancellingEllipse.p2.x = -std::numeric_limits<double>::max();
DRW_Coord cancelledEllipsePoint;
const bool largeEllipseCancellation = drw_evaluateAcisEllipseCurve(
    cancellingEllipse, 0.0, 0.0, cancelledEllipsePoint);
DRW_AcisEdge smallCenterEllipseCancellation;
if (projectedEllipseCurve)
    smallCenterEllipseCancellation = *projectedEllipseCurve;
smallCenterEllipseCancellation.p0 = DRW_Coord(1.25, -3.5, 2.75);
smallCenterEllipseCancellation.p1 = DRW_Coord(0.0, 0.0, 1.0);
const double ellipseCancellationRadius = std::ldexp(1.0, 996);
smallCenterEllipseCancellation.p2 = DRW_Coord(
    ellipseCancellationRadius, ellipseCancellationRadius, 0.0);
const double ellipseCancellationParameter = std::acos(-1.0) / 4.0;
const double ellipseCancellationCosine =
    std::cos(ellipseCancellationParameter);
const double ellipseCancellationSine =
    std::sin(ellipseCancellationParameter);
smallCenterEllipseCancellation.ratio = ellipseCancellationCosine
    / ellipseCancellationSine;
DRW_Coord smallCenterEllipsePoint;
const bool smallCenterEllipseCancellationOk = projectedEllipseCurve
    && drw_evaluateAcisEllipseCurve(
        smallCenterEllipseCancellation, ellipseCancellationParameter, 0.0,
        smallCenterEllipsePoint);
t.expect(smallCenterEllipseCancellationOk,
         "Ellipse evaluator accepts parser-fed large-radius cancellation control");
t.expect(std::fabs(smallCenterEllipsePoint.x - 1.25) < 1e-14,
         "Ellipse evaluator retains small x center after opposing offsets cancel");
t.expect(std::fabs(smallCenterEllipsePoint.z - 2.75) < 1e-14,
         "Ellipse evaluator retains small z center after opposing offsets cancel");
const double expectedEllipseCancellationY =
    2.0 * ellipseCancellationRadius * ellipseCancellationCosine;
t.expect(std::fabs(smallCenterEllipsePoint.y
                   / expectedEllipseCancellationY - 1.0) < 1e-15,
         "Ellipse evaluator retains the finite summed large coordinate");
DRW_AcisEdge zeroNormalEllipse = nonUnitNormalEllipse;
zeroNormalEllipse.p1 = DRW_Coord();
t.expect(rejectedUnrepresentableEllipse
             && largeEllipseCancellation
             && cancelledEllipsePoint.x == 0.0
             && !drw_evaluateAcisEllipseCurve(
                 zeroNormalEllipse, 0.0, 0.0,
                 unchangedOverflowEllipse)
             && unchangedOverflowEllipse.x == 41.0
             && unchangedOverflowEllipse.y == 42.0
             && unchangedOverflowEllipse.z == 43.0,
         "Ellipse evaluation preserves small centers across exact large-offset cancellation and refuses degenerate or unrepresentable results atomically");

}

void testAcisMalformedSurfaceAndCurveCases(
        TestContext& t, const AcisGraphFixture& complexFixture,
        const AcisGraphFixture& sphereSurfaceFixture,
        int unsupportedCurve, int unsupportedSurface) {
const auto refusesMalformedScalarCurve = [&](AcisGraphFixture fixture) {
    const std::vector<std::uint8_t> bytes = sab21800FromGraph(fixture.data);
    DRW_SabData parsed;
    const bool parsedOk = !bytes.empty()
        && drw_parseSab(bytes.data(), bytes.size(), parsed);
    const DRW_AcisModel malformedModel = drw_buildAcisModel(parsed);
    std::vector<DRW_AcisBodyProjection> projections(1u);
    DRW_AcisRootedProjectionReport report;
    const bool projected = drw_extractAcisBodyWireframes(
        malformedModel, projections, report);
    return parsedOk && !projected && projections.empty()
        && report.failure == DRW_AcisProjectionFailure::InvalidModel
        && report.failedNodeIndex == unsupportedCurve;
};
AcisGraphFixture malformedStraightCurveFixture = complexFixture;
malformedStraightCurveFixture.data.records[
    static_cast<std::size_t>(unsupportedCurve)] = acisRecord(
        "straight-curve",
        {acisPointer(-1), acisLiteral("unexpected-field"),
         acisLocation(11.0, 12.0, 13.0),
         acisDirection(0.0, 1.0, 0.0)});
t.expect(refusesMalformedScalarCurve(
             malformedStraightCurveFixture),
         "SAB 21800 straight curve refuses a shifted location token transactionally");

AcisGraphFixture malformedEllipseCurveFixture = complexFixture;
malformedEllipseCurveFixture.data.records[
    static_cast<std::size_t>(unsupportedCurve)] = acisRecord(
        "ellipse-curve",
        {acisPointer(-1), acisLocation(14.0, 15.0, 16.0),
         acisLiteral("unexpected-field"),
         acisDirection(0.0, 0.0, 1.0),
         acisDirection(4.0, 0.0, 0.0), acisDouble(0.25)});
t.expect(refusesMalformedScalarCurve(
             malformedEllipseCurveFixture),
         "SAB 21800 ellipse curve refuses a shifted normal token transactionally");

const DRW_AcisModel handBuiltSphereModel =
    drw_buildAcisModel(sphereSurfaceFixture.data);
std::vector<DRW_AcisBodyProjection> handBuiltSphereProjections;
DRW_AcisRootedProjectionReport handBuiltSphereReport;
const bool handBuiltSphereProjected = drw_extractAcisBodyWireframes(
    handBuiltSphereModel, handBuiltSphereProjections,
    handBuiltSphereReport);
t.expect(handBuiltSphereProjected
             && handBuiltSphereProjections.size() == 1u
             && handBuiltSphereProjections.front()
                    .wireframe.faces.front().hasSurface
             && handBuiltSphereProjections.front()
                    .wireframe.faces.front().majorRadius == -7.5,
         "caller-built sphere record without the 21800 shared prefix retains offset-zero projection");

AcisGraphFixture malformedPlaneFixture = complexFixture;
DRW_SabRecord& malformedPlaneRecord =
    malformedPlaneFixture.data.records[
        static_cast<std::size_t>(unsupportedSurface)];
malformedPlaneRecord.type = "plane-surface";
malformedPlaneRecord.tokens = acisRecord(
    "plane-surface",
    {acisPointer(-1), acisLocation(0.0, 0.0, 0.0),
     acisLiteral("unexpected-field"),
     acisDirection(0.0, 0.0, 1.0),
     acisDirection(1.0, 0.0, 0.0)}).tokens;
const std::vector<std::uint8_t> malformedPlaneBytes =
    sab21800FromGraph(malformedPlaneFixture.data);
DRW_SabData parsedMalformedPlane;
const bool malformedPlaneParsed = !malformedPlaneBytes.empty()
    && drw_parseSab(malformedPlaneBytes.data(), malformedPlaneBytes.size(),
                    parsedMalformedPlane);
const DRW_AcisModel malformedPlaneModel =
    drw_buildAcisModel(parsedMalformedPlane);
std::vector<DRW_AcisBodyProjection> malformedPlaneProjections(1u);
DRW_AcisRootedProjectionReport malformedPlaneReport;
const bool malformedPlaneProjected = drw_extractAcisBodyWireframes(
    malformedPlaneModel, malformedPlaneProjections,
    malformedPlaneReport);
t.expect(malformedPlaneParsed && !malformedPlaneProjected
             && malformedPlaneProjections.empty()
             && malformedPlaneReport.failure
                    == DRW_AcisProjectionFailure::InvalidModel
             && malformedPlaneReport.failedNodeIndex == unsupportedSurface,
         "SAB 21800 plane surface refuses a shifted normal field rather than scanning past the malformed token");

AcisGraphFixture malformedTorusFixture = complexFixture;
DRW_SabRecord& malformedTorusRecord =
    malformedTorusFixture.data.records[
        static_cast<std::size_t>(unsupportedSurface)];
malformedTorusRecord.type = "torus-surface";
malformedTorusRecord.tokens = acisRecord(
    "torus-surface",
    {acisPointer(-1), acisLocation(0.0, 0.0, 0.0),
     acisDirection(0.0, 0.0, 1.0), acisDirection(1.0, 0.0, 0.0),
     acisDouble(10.0), acisDouble(2.0)}).tokens;
const std::vector<std::uint8_t> malformedTorusBytes =
    sab21800FromGraph(malformedTorusFixture.data);
DRW_SabData parsedMalformedTorus;
const bool malformedTorusParsed = !malformedTorusBytes.empty()
    && drw_parseSab(malformedTorusBytes.data(),
                    malformedTorusBytes.size(), parsedMalformedTorus);
const DRW_AcisModel malformedTorusModel =
    drw_buildAcisModel(parsedMalformedTorus);
std::vector<DRW_AcisBodyProjection> malformedTorusProjections(1u);
DRW_AcisRootedProjectionReport malformedTorusReport;
const bool malformedTorusProjected = drw_extractAcisBodyWireframes(
    malformedTorusModel, malformedTorusProjections,
    malformedTorusReport);
t.expect(malformedTorusParsed && !malformedTorusProjected
             && malformedTorusProjections.empty()
             && malformedTorusReport.failure
                    == DRW_AcisProjectionFailure::InvalidModel
             && malformedTorusReport.failedNodeIndex == unsupportedSurface,
         "SAB 21800 torus surface refuses a U direction before its radius pair");

AcisGraphFixture shiftedSphereFieldFixture = sphereSurfaceFixture;
DRW_SabRecord& shiftedSphereFieldRecord =
    shiftedSphereFieldFixture.data.records[
        static_cast<std::size_t>(unsupportedSurface)];
shiftedSphereFieldRecord.tokens = acisRecord(
    "sphere-surface",
    {acisPointer(-1), acisLocation(4.0, 5.0, 6.0),
     acisLiteral("unexpected-field"),
     acisDirection(0.0, 1.0, 0.0),
     acisDirection(0.0, 0.0, 1.0), acisDouble(123.0)}).tokens;
const std::vector<std::uint8_t> shiftedSphereFieldBytes =
    sab21800FromGraph(shiftedSphereFieldFixture.data);
DRW_SabData parsedShiftedSphereField;
const bool shiftedSphereFieldParsed =
    !shiftedSphereFieldBytes.empty()
    && drw_parseSab(shiftedSphereFieldBytes.data(),
                    shiftedSphereFieldBytes.size(),
                    parsedShiftedSphereField);
const DRW_AcisModel shiftedSphereFieldModel =
    drw_buildAcisModel(parsedShiftedSphereField);
std::vector<DRW_AcisBodyProjection> shiftedSphereFieldProjections(1u);
DRW_AcisRootedProjectionReport shiftedSphereFieldReport;
const bool shiftedSphereFieldProjected = drw_extractAcisBodyWireframes(
    shiftedSphereFieldModel, shiftedSphereFieldProjections,
    shiftedSphereFieldReport);
t.expect(shiftedSphereFieldParsed && !shiftedSphereFieldProjected
             && shiftedSphereFieldProjections.empty()
             && shiftedSphereFieldReport.failure
                    == DRW_AcisProjectionFailure::InvalidModel,
         "SAB 21800 sphere surface refuses a skipped malformed field instead of binding a later radius token");
t.expect(shiftedSphereFieldReport.failedNodeIndex == unsupportedSurface,
         "SAB 21800 malformed sphere surface reports the exact failing surface node");

AcisGraphFixture truncatedSphereFixture = sphereSurfaceFixture;
DRW_SabRecord& truncatedSphereRecord =
    truncatedSphereFixture.data.records[
        static_cast<std::size_t>(unsupportedSurface)];
truncatedSphereRecord.tokens = acisRecord(
    "sphere-surface",
    {acisPointer(-1), acisLocation(4.0, 5.0, 6.0),
     acisDouble(7.5), acisDirection(0.0, 1.0, 0.0)}).tokens;
const std::vector<std::uint8_t> truncatedSphereBytes =
    sab21800FromGraph(truncatedSphereFixture.data);
DRW_SabData parsedTruncatedSphere;
const bool truncatedSphereParsed = !truncatedSphereBytes.empty()
    && drw_parseSab(truncatedSphereBytes.data(), truncatedSphereBytes.size(),
                    parsedTruncatedSphere);
const DRW_AcisModel truncatedSphereModel =
    drw_buildAcisModel(parsedTruncatedSphere);
std::vector<DRW_AcisBodyProjection> truncatedSphereProjections(1u);
DRW_AcisRootedProjectionReport truncatedSphereReport;
const bool truncatedSphereProjected = drw_extractAcisBodyWireframes(
    truncatedSphereModel, truncatedSphereProjections,
    truncatedSphereReport);
t.expect(truncatedSphereParsed && !truncatedSphereProjected
             && truncatedSphereProjections.empty()
             && truncatedSphereReport.failure
                    == DRW_AcisProjectionFailure::InvalidModel,
         "SAB 21800 sphere surface refuses a missing pole vector transactionally");
t.expect(truncatedSphereReport.failedNodeIndex == unsupportedSurface,
         "SAB 21800 truncated sphere surface reports the exact failing surface node");

struct SphereNonFiniteField {
    const char* name;
    std::size_t tokenIndex;
    int component;
};
const std::array<SphereNonFiniteField, 10> sphereNonFiniteFields {{
    {"center.x", 2u, 0}, {"center.y", 2u, 1}, {"center.z", 2u, 2},
    {"radius", 3u, -1},
    {"u-direction.x", 4u, 0}, {"u-direction.y", 4u, 1},
    {"u-direction.z", 4u, 2},
    {"pole-direction.x", 5u, 0}, {"pole-direction.y", 5u, 1},
    {"pole-direction.z", 5u, 2}
}};
const std::array<std::pair<const char*, double>, 3> nonFiniteValues {{
    {"NaN", std::numeric_limits<double>::quiet_NaN()},
    {"+infinity", std::numeric_limits<double>::infinity()},
    {"-infinity", -std::numeric_limits<double>::infinity()}
}};
for (const SphereNonFiniteField& field : sphereNonFiniteFields) {
    for (const auto& invalidValue : nonFiniteValues) {
        AcisGraphFixture invalidSphereFixture = sphereSurfaceFixture;
        DRW_SabRecord& invalidSphereRecord =
            invalidSphereFixture.data.records[
                static_cast<std::size_t>(unsupportedSurface)];
        bool fieldPresent = field.tokenIndex
            < invalidSphereRecord.tokens.size();
        if (fieldPresent) {
            DRW_SabToken& token =
                invalidSphereRecord.tokens[field.tokenIndex];
            if (field.component < 0) {
                fieldPresent = token.tag == DRW_SabTag::Double;
                if (fieldPresent)
                    token.dval = invalidValue.second;
            } else {
                fieldPresent = token.tag == DRW_SabTag::LocationVec
                    || token.tag == DRW_SabTag::DirectionVec;
                if (fieldPresent) {
                    double* components[] = {
                        &token.vec.x, &token.vec.y, &token.vec.z
                    };
                    *components[field.component] = invalidValue.second;
                }
            }
        }

        const std::vector<std::uint8_t> invalidSphereBytes =
            sab21800FromGraph(invalidSphereFixture.data);
        DRW_SabData parsedInvalidSphere;
        const bool invalidSphereParsed = !invalidSphereBytes.empty()
            && drw_parseSab(invalidSphereBytes.data(),
                            invalidSphereBytes.size(), parsedInvalidSphere);
        const DRW_AcisModel invalidSphereModel =
            drw_buildAcisModel(parsedInvalidSphere);
        std::vector<DRW_AcisBodyProjection> invalidSphereProjections(1u);
        DRW_AcisRootedProjectionReport invalidSphereReport;
        const bool invalidSphereProjected = drw_extractAcisBodyWireframes(
            invalidSphereModel, invalidSphereProjections,
            invalidSphereReport);
        t.expect(fieldPresent && invalidSphereParsed
                     && !invalidSphereProjected
                     && invalidSphereProjections.empty()
                     && invalidSphereReport.failure
                            == DRW_AcisProjectionFailure::InvalidModel
                     && invalidSphereReport.failedNodeIndex
                            == unsupportedSurface,
                 std::string("SAB 21800 sphere ") + field.name + "="
                     + invalidValue.first
                     + " is refused transactionally at its surface node");
    }
}
}

void testAcisRootedBodyProjectionSurfaceAndCurveCases(TestContext& t, const AcisRootedBodyProjectionContext& context) {
    const AcisGraphFixture& complexFixture = context.fixture;
    const int secondEdge = context.secondEdge;
    const int unsupportedCurve = context.unsupportedCurve;
    const int unsupportedSurface = context.unsupportedSurface;
AcisGraphFixture sphereSurfaceFixture;
testAcisRootedSphereSurfaceProfiles(t, complexFixture, unsupportedSurface, sphereSurfaceFixture);
testAcisRootedPlaneSurfaceProfiles(t, complexFixture, unsupportedSurface);
testAcisRootedTorusSurfaceProfiles(t, complexFixture, unsupportedSurface);
testAcisRootedCylinderSurfaceProfiles(t, complexFixture, unsupportedSurface);
testAcisRootedConeSurfaceProfiles(t, complexFixture, unsupportedSurface);
testAcisStraightCurveProjectionCases(
    t, complexFixture, unsupportedCurve, secondEdge);

AcisGraphFixture ellipseCurveFixture = complexFixture;
ellipseCurveFixture.data.records[
    static_cast<std::size_t>(unsupportedCurve)] = acisRecord(
        "ellipse-curve",
        {acisPointer(-1), acisLocation(14.0, 15.0, 16.0),
         acisDirection(0.0, 0.0, 1.0),
         acisDirection(4.0, 0.0, 0.0), acisDouble(0.25)});
const std::vector<std::uint8_t> ellipseCurveBytes =
    sab21800FromGraph(ellipseCurveFixture.data);
DRW_SabData parsedEllipseCurve;
const bool ellipseCurveParsed = !ellipseCurveBytes.empty()
    && drw_parseSab(ellipseCurveBytes.data(), ellipseCurveBytes.size(),
                    parsedEllipseCurve);
std::vector<DRW_AcisBodyProjection> ellipseCurveProjections;
DRW_AcisRootedProjectionReport ellipseCurveReport;
const bool ellipseCurveProjected = drw_extractAcisBodyWireframes(
    drw_buildAcisModel(parsedEllipseCurve), ellipseCurveProjections,
    ellipseCurveReport);
const DRW_AcisEdge* projectedEllipseCurve = nullptr;
if (ellipseCurveProjections.size() == 1u) {
    const std::vector<DRW_AcisEdge>& edges =
        ellipseCurveProjections.front().wireframe.edges;
    const auto found = std::find_if(edges.begin(), edges.end(),
        [secondEdge](const DRW_AcisEdge& edge) {
            return edge.nodeIndex == secondEdge;
        });
    if (found != edges.end())
        projectedEllipseCurve = &*found;
}
t.expect(ellipseCurveParsed && ellipseCurveProjected
             && ellipseCurveReport.failure
                    == DRW_AcisProjectionFailure::NoFailure
             && projectedEllipseCurve
             && projectedEllipseCurve->hasCurve
             && projectedEllipseCurve->curveType
                    == DRW_AcisCurve::Ellipse
             && acisCoordNear(projectedEllipseCurve->p0,
                             14.0, 15.0, 16.0)
             && acisCoordNear(projectedEllipseCurve->p1,
                             0.0, 0.0, 1.0)
             && acisCoordNear(projectedEllipseCurve->p2,
                             4.0, 0.0, 0.0)
             && projectedEllipseCurve->ratio == 0.25,
         "SAB 21800 ellipse curve consumes ordered center, frame, and ratio fields");

const double ellipseQuarterTurn = std::acos(-1.0) / 2.0;
DRW_Coord evaluatedEllipseStart;
DRW_Coord evaluatedEllipseQuarter;
DRW_Coord evaluatedEllipseHalf;
const bool parserFedEllipseStart = projectedEllipseCurve
    && drw_evaluateAcisEllipseCurve(
        *projectedEllipseCurve, 0.0, 0.0, evaluatedEllipseStart);
const bool parserFedEllipseQuarter = projectedEllipseCurve
    && drw_evaluateAcisEllipseCurve(
        *projectedEllipseCurve, ellipseQuarterTurn, 0.0,
        evaluatedEllipseQuarter);
const bool parserFedEllipseHalf = projectedEllipseCurve
    && drw_evaluateAcisEllipseCurve(
        *projectedEllipseCurve, std::acos(-1.0), 0.0,
        evaluatedEllipseHalf);
t.expect(parserFedEllipseStart && parserFedEllipseQuarter
             && parserFedEllipseHalf
             && acisCoordNear(evaluatedEllipseStart, 18.0, 15.0, 16.0)
             && acisCoordNear(evaluatedEllipseQuarter,
                              14.0, 16.0, 16.0)
             && acisCoordNear(evaluatedEllipseHalf,
                              10.0, 15.0, 16.0),
         "Parser-fed ellipse evaluator follows center + major*cos + right-handed minor*sin");

DRW_Coord projectedEllipseMajor;
DRW_Coord projectedEllipseMinor;
DRW_Coord projectedEllipseInterior;
DRW_Coord projectedEllipseCusp;
DRW_Coord projectedEllipseBoundary;
const bool ellipseMajorProjection = projectedEllipseCurve
    && drw_projectPointToAcisEllipseCurve(
        *projectedEllipseCurve, DRW_Coord(20.0, 15.0, 19.0), 0.0,
        projectedEllipseMajor);
const bool ellipseMinorProjection = projectedEllipseCurve
    && drw_projectPointToAcisEllipseCurve(
        *projectedEllipseCurve, DRW_Coord(14.0, 17.0, 16.0), 0.0,
        projectedEllipseMinor);
const bool ellipseInteriorProjection = projectedEllipseCurve
    && drw_projectPointToAcisEllipseCurve(
        *projectedEllipseCurve, DRW_Coord(14.0, 15.5, 16.0), 0.0,
        projectedEllipseInterior);
const bool ellipseCuspProjection = projectedEllipseCurve
    && drw_projectPointToAcisEllipseCurve(
        *projectedEllipseCurve, DRW_Coord(17.75, 15.0, 16.0), 0.0,
        projectedEllipseCusp);
const bool ellipseBoundaryProjection = projectedEllipseCurve
    && drw_projectPointToAcisEllipseCurve(
        *projectedEllipseCurve, evaluatedEllipseQuarter, 0.0,
        projectedEllipseBoundary);
DRW_AcisEdge tinyEllipse;
tinyEllipse.hasCurve = true;
tinyEllipse.curveType = DRW_AcisCurve::Ellipse;
tinyEllipse.p0 = DRW_Coord(0.0, 0.0, 0.0);
tinyEllipse.p1 = DRW_Coord(0.0, 0.0, 1.0);
tinyEllipse.p2 = DRW_Coord(1e-100, 0.0, 0.0);
tinyEllipse.ratio = 1.0;
DRW_Coord projectedTinyEllipse;
const bool tinyEllipseProjection = drw_projectPointToAcisEllipseCurve(
    tinyEllipse, DRW_Coord(1.0, 0.0, 0.0), 0.0,
    projectedTinyEllipse);
DRW_Coord unchangedEllipseProjection(71.0, 72.0, 73.0);
const bool ellipseAmbiguityRefused = projectedEllipseCurve
    && !drw_projectPointToAcisEllipseCurve(
        *projectedEllipseCurve, DRW_Coord(15.0, 15.0, 16.0), 0.0,
        unchangedEllipseProjection)
    && !drw_projectPointToAcisEllipseCurve(
        *projectedEllipseCurve, DRW_Coord(14.0, 15.0, 16.0), 0.0,
        unchangedEllipseProjection)
    && unchangedEllipseProjection.x == 71.0
    && unchangedEllipseProjection.y == 72.0
    && unchangedEllipseProjection.z == 73.0;
t.expect(ellipseMajorProjection && ellipseMinorProjection
             && ellipseInteriorProjection && ellipseCuspProjection
             && ellipseBoundaryProjection && tinyEllipseProjection
             && ellipseAmbiguityRefused
             && acisCoordNear(projectedEllipseMajor, 18.0, 15.0, 16.0)
             && acisCoordNear(projectedEllipseMinor, 14.0, 16.0, 16.0)
             && acisCoordNear(projectedEllipseInterior,
                              14.0, 16.0, 16.0)
             && acisCoordNear(projectedEllipseCusp, 18.0, 15.0, 16.0)
             && acisCoordNear(projectedEllipseBoundary,
                              evaluatedEllipseQuarter.x,
                              evaluatedEllipseQuarter.y,
                              evaluatedEllipseQuarter.z)
             && std::fabs(projectedTinyEllipse.x / 1e-100 - 1.0)
                    < 1e-12
             && projectedTinyEllipse.y == 0.0
             && projectedTinyEllipse.z == 0.0,
         "Parser-fed ellipse projection finds the closest full-locus point and refuses nonunique medial-axis cases atomically");

bool ellipseProjectionGridOk = projectedEllipseCurve != nullptr;
const double ellipseQueryX[] = {
    -6.0, -3.9, -3.75, -3.0, -1.0, 0.0, 1.0, 3.0, 3.75, 3.9, 6.0};
const double ellipseQueryY[] = {-2.0, -0.5, 0.0, 0.5, 2.0};
const double fullTurn = 2.0 * std::acos(-1.0);
for (double queryX : ellipseQueryX) {
    for (double queryY : ellipseQueryY) {
        const DRW_Coord query(14.0 + queryX, 15.0 + queryY, 16.75);
        DRW_Coord candidate(91.0, 92.0, 93.0);
        const bool projected = projectedEllipseCurve
            && drw_projectPointToAcisEllipseCurve(
                *projectedEllipseCurve, query, 0.0, candidate);
        const bool medialAxisAmbiguity = queryY == 0.0
            && std::fabs(queryX) < 3.75;
        if (medialAxisAmbiguity) {
            ellipseProjectionGridOk = ellipseProjectionGridOk
                && !projected && candidate.x == 91.0
                && candidate.y == 92.0 && candidate.z == 93.0;
            continue;
        }
        if (!projected) {
            ellipseProjectionGridOk = false;
            continue;
        }
        const double candidateDx = candidate.x - query.x;
        const double candidateDy = candidate.y - query.y;
        const double candidateDz = candidate.z - query.z;
        const double candidateDistanceSquared = candidateDx * candidateDx
            + candidateDy * candidateDy + candidateDz * candidateDz;
        double sampledDistanceSquared =
            std::numeric_limits<double>::infinity();
        for (unsigned int sample = 0u; sample < 1024u; ++sample) {
            DRW_Coord sampledPoint;
            const double parameter = fullTurn
                * static_cast<double>(sample) / 1024.0;
            if (!drw_evaluateAcisEllipseCurve(
                    *projectedEllipseCurve, parameter, 0.0,
                    sampledPoint)) {
                ellipseProjectionGridOk = false;
                break;
            }
            const double dx = sampledPoint.x - query.x;
            const double dy = sampledPoint.y - query.y;
            const double dz = sampledPoint.z - query.z;
            sampledDistanceSquared = std::min(
                sampledDistanceSquared,
                dx * dx + dy * dy + dz * dz);
        }
        ellipseProjectionGridOk = ellipseProjectionGridOk
            && candidateDistanceSquared
                <= sampledDistanceSquared + 1e-10;
    }
}
t.expect(ellipseProjectionGridOk,
         "Ellipse projection agrees with a dense generated full-locus minimum grid and refuses the medial axis");

DRW_AcisEdge circularEllipse;
if (projectedEllipseCurve)
    circularEllipse = *projectedEllipseCurve;
circularEllipse.ratio = 1.0;
DRW_AcisEdge invalidProximityEllipse = circularEllipse;
invalidProximityEllipse.curveType = DRW_AcisCurve::Straight;
const bool ellipseProximityOk = projectedEllipseCurve
    && drw_pointWithinToleranceOfAcisEllipseCurve(
        *projectedEllipseCurve, evaluatedEllipseQuarter, 0.0, 0.0)
    && drw_pointWithinToleranceOfAcisEllipseCurve(
        *projectedEllipseCurve, DRW_Coord(14.0, 16.0, 19.0), 0.0, 3.0)
    && !drw_pointWithinToleranceOfAcisEllipseCurve(
        *projectedEllipseCurve, DRW_Coord(14.0, 16.0, 19.0), 0.0,
        2.999)
    && drw_pointWithinToleranceOfAcisEllipseCurve(
        *projectedEllipseCurve, DRW_Coord(14.0, 15.0, 16.0), 0.0, 1.0)
    && !drw_pointWithinToleranceOfAcisEllipseCurve(
        *projectedEllipseCurve, DRW_Coord(14.0, 15.0, 16.0), 0.0,
        0.999)
    && drw_pointWithinToleranceOfAcisEllipseCurve(
        circularEllipse, DRW_Coord(14.0, 15.0, 16.0), 0.0, 4.0)
    && !drw_pointWithinToleranceOfAcisEllipseCurve(
        circularEllipse, DRW_Coord(14.0, 15.0, 16.0), 0.0, 3.999)
    && !drw_pointWithinToleranceOfAcisEllipseCurve(
        *projectedEllipseCurve, evaluatedEllipseQuarter, 0.0, -1.0)
    && !drw_pointWithinToleranceOfAcisEllipseCurve(
        *projectedEllipseCurve, evaluatedEllipseQuarter,
        std::numeric_limits<double>::infinity(), 1.0)
    && !drw_pointWithinToleranceOfAcisEllipseCurve(
        invalidProximityEllipse, evaluatedEllipseQuarter, 0.0, 1.0);
t.expect(ellipseProximityOk,
         "Ellipse proximity uses explicit inclusive tolerances and reports distance for tied closest points");

DRW_AcisEdge ellipseEdgeEndpoints;
if (projectedEllipseCurve)
    ellipseEdgeEndpoints = *projectedEllipseCurve;
DRW_Coord ellipseEdgeStart;
DRW_Coord ellipseEdgeEnd;
const bool ellipseEdgeEndpointsEvaluated =
    projectedEllipseCurve
    && drw_evaluateAcisEllipseCurve(
        ellipseEdgeEndpoints, 0.0, 0.0, ellipseEdgeStart)
    && drw_evaluateAcisEllipseCurve(
        ellipseEdgeEndpoints, ellipseQuarterTurn, 0.0,
        ellipseEdgeEnd);
ellipseEdgeEndpoints.start = ellipseEdgeStart;
ellipseEdgeEndpoints.end = ellipseEdgeEnd;
ellipseEdgeEndpoints.hasStart = true;
ellipseEdgeEndpoints.hasEnd = true;
DRW_AcisEdge offCurveEllipseEdgeEndpoint = ellipseEdgeEndpoints;
offCurveEllipseEdgeEndpoint.end.z += 0.25;
DRW_AcisEdge missingEllipseEdgeEndpoint = ellipseEdgeEndpoints;
missingEllipseEdgeEndpoint.hasStart = false;
DRW_AcisEdge wrongTypeEllipseEdge = ellipseEdgeEndpoints;
wrongTypeEllipseEdge.curveType = DRW_AcisCurve::Straight;
t.expect(ellipseEdgeEndpointsEvaluated
             && drw_acisEllipseEdgeEndpointsWithinTolerance(
                 ellipseEdgeEndpoints, 0.0, 0.0),
         "Parser-fed ellipse edge endpoints on the analytic locus pass zero tolerance");
t.expect(drw_acisEllipseEdgeEndpointsWithinTolerance(
             offCurveEllipseEdgeEndpoint, 0.0, 0.25)
             && !drw_acisEllipseEdgeEndpointsWithinTolerance(
                 offCurveEllipseEdgeEndpoint, 0.0, 0.249),
         "Ellipse edge endpoint incidence honors its inclusive explicit distance boundary");
t.expect(!drw_acisEllipseEdgeEndpointsWithinTolerance(
             missingEllipseEdgeEndpoint, 0.0, 0.0)
             && !drw_acisEllipseEdgeEndpointsWithinTolerance(
                 ellipseEdgeEndpoints, -1.0, 0.0)
             && !drw_acisEllipseEdgeEndpointsWithinTolerance(
                 ellipseEdgeEndpoints, 0.0, -1.0)
             && !drw_acisEllipseEdgeEndpointsWithinTolerance(
                 wrongTypeEllipseEdge, 0.0, 0.0),
         "Ellipse edge endpoint incidence rejects absent endpoints, invalid tolerances, and non-ellipse profiles");

testAcisEllipseFrameAndRangeCases(
    t, projectedEllipseCurve, ellipseQuarterTurn);

testAcisMalformedSurfaceAndCurveCases(
    t, complexFixture, sphereSurfaceFixture, unsupportedCurve,
    unsupportedSurface);
}

std::size_t minimumAcisOutputBudget(const DRW_AcisModel& model) {
    const std::size_t invalidBudget =
        std::numeric_limits<std::size_t>::max();
    DRW_SabParseLimits defaults;
    std::size_t low = 0u;
    std::size_t high = defaults.maxOutputItems;
    while (low < high) {
        const std::size_t candidate = low + (high - low) / 2u;
        DRW_SabParseLimits limits;
        limits.maxOutputItems = candidate;
        std::vector<DRW_AcisBodyProjection> projections;
        DRW_AcisRootedProjectionReport report;
        if (drw_extractAcisBodyWireframes(model, projections, report,
                                          limits)) {
            high = candidate;
        } else if (report.failure
                   == DRW_AcisProjectionFailure::ResourceLimit) {
            low = candidate + 1u;
        } else {
            return invalidBudget;
        }
    }
    DRW_SabParseLimits exactLimits;
    exactLimits.maxOutputItems = low;
    std::vector<DRW_AcisBodyProjection> exactProjections;
    DRW_AcisRootedProjectionReport exactReport;
    return drw_extractAcisBodyWireframes(
               model, exactProjections, exactReport, exactLimits)
        ? low : invalidBudget;
}

std::size_t minimumAcisExtractionWorkUnits(const DRW_AcisModel& model) {
    const std::size_t invalidBudget =
        std::numeric_limits<std::size_t>::max();
    DRW_SabParseLimits defaults;
    std::size_t low = 0u;
    std::size_t high = defaults.maxExtractionWorkUnits;
    while (low < high) {
        const std::size_t candidate = low + (high - low) / 2u;
        DRW_SabParseLimits limits;
        limits.maxExtractionWorkUnits = candidate;
        std::vector<DRW_AcisBodyProjection> projections;
        DRW_AcisRootedProjectionReport report;
        if (drw_extractAcisBodyWireframes(model, projections, report,
                                          limits)) {
            high = candidate;
        } else if (report.failure
                   == DRW_AcisProjectionFailure::ResourceLimit) {
            low = candidate + 1u;
        } else {
            return invalidBudget;
        }
    }
    DRW_SabParseLimits exactLimits;
    exactLimits.maxExtractionWorkUnits = low;
    std::vector<DRW_AcisBodyProjection> exactProjections;
    DRW_AcisRootedProjectionReport exactReport;
    return drw_extractAcisBodyWireframes(
               model, exactProjections, exactReport, exactLimits)
        ? low : invalidBudget;
}

void testAcisRootedBodyProjectionUnsupportedSurfaceBudgetCases(TestContext& t, AcisRootedBodyProjectionContext& context) {
    DRW_SabParseLimits& wireProjectionWorkLimit = context.wireProjectionWorkLimit;
    const AcisGraphFixture& orderedUnsupportedCurveFixture = context.orderedUnsupportedCurveFixture;
    const int orderedUnsupportedCurve = context.orderedUnsupportedCurve;
    const DRW_AcisModel& orderedUnsupportedCurveModel = context.orderedUnsupportedCurveModel;
    const AcisGraphFixture& sharedUnsupportedAcrossBodiesFixture = context.sharedUnsupportedAcrossBodiesFixture;
    const int sharedUnsupportedCurve = context.sharedUnsupportedCurve;
    const DRW_AcisModel& sharedUnsupportedAcrossBodiesModel = context.sharedUnsupportedAcrossBodiesModel;
    const AcisGraphFixture& complexFixture = context.fixture;
    const SyntheticAcisBody& root = context.root;
    const int secondCoedge = context.secondCoedge;
    const int thirdCoedge = context.thirdCoedge;
    const int fourthCoedge = context.fourthCoedge;
    const int unsupportedSurface = context.unsupportedSurface;
AcisGraphFixture sharedUnsupportedSurfaceFixture = complexFixture;
const int sharedUnsupportedFace =
    sharedUnsupportedSurfaceFixture.addNode("face", 6u);
const int sharedUnsupportedLoop =
    sharedUnsupportedSurfaceFixture.addNode("loop", 4u);
sharedUnsupportedSurfaceFixture.link(
    root.face, 1u, sharedUnsupportedFace);
sharedUnsupportedSurfaceFixture.link(
    sharedUnsupportedFace, 2u, sharedUnsupportedLoop);
sharedUnsupportedSurfaceFixture.link(
    sharedUnsupportedFace, 3u, root.shell);
sharedUnsupportedSurfaceFixture.link(
    sharedUnsupportedFace, 5u, unsupportedSurface);
sharedUnsupportedSurfaceFixture.link(
    sharedUnsupportedLoop, 3u, sharedUnsupportedFace);
const std::vector<std::uint8_t> sharedUnsupportedSurfaceBytes =
    sab21800FromGraph(sharedUnsupportedSurfaceFixture.data);
DRW_SabData parsedSharedUnsupportedSurface;
const bool sharedUnsupportedSurfaceParsed =
    !sharedUnsupportedSurfaceBytes.empty()
    && drw_parseSab(sharedUnsupportedSurfaceBytes.data(),
                    sharedUnsupportedSurfaceBytes.size(),
                    parsedSharedUnsupportedSurface);
const DRW_AcisModel sharedUnsupportedSurfaceModel =
    drw_buildAcisModel(parsedSharedUnsupportedSurface);
std::vector<DRW_AcisBodyProjection> sharedUnsupportedSurfaceProjections;
DRW_AcisRootedProjectionReport sharedUnsupportedSurfaceReport;
const bool sharedUnsupportedSurfaceProjected =
    drw_extractAcisBodyWireframes(
        sharedUnsupportedSurfaceModel,
        sharedUnsupportedSurfaceProjections,
        sharedUnsupportedSurfaceReport);
std::size_t sharedSurfaceReachableCount = 0u;
std::size_t sharedSurfaceFaceLinkCount = 0u;
bool sharedSurfaceFaceLinksMatch = true;
std::size_t sharedSurfaceOutgoingLinkCount = 0u;
bool sharedSurfaceNullSlotRetained = false;
if (sharedUnsupportedSurfaceProjections.size() == 1u) {
    const DRW_AcisBodyProjection& projected =
        sharedUnsupportedSurfaceProjections.front();
    sharedSurfaceReachableCount = static_cast<std::size_t>(std::count(
        projected.reachableNodeIndices.begin(),
        projected.reachableNodeIndices.end(), unsupportedSurface));
    for (const DRW_AcisBodyGraphLink& link : projected.graphLinks) {
        if (link.pointerOrdinal != 5u
            || link.targetNodeIndex != unsupportedSurface)
            continue;
        ++sharedSurfaceFaceLinkCount;
        sharedSurfaceFaceLinksMatch = sharedSurfaceFaceLinksMatch
            && (link.sourceNodeIndex == root.face
                || link.sourceNodeIndex == sharedUnsupportedFace);
    }
    for (const DRW_AcisBodyGraphLink& link : projected.graphLinks) {
        if (link.sourceNodeIndex != unsupportedSurface)
            continue;
        ++sharedSurfaceOutgoingLinkCount;
        sharedSurfaceNullSlotRetained =
            sharedSurfaceNullSlotRetained
            || (link.pointerOrdinal == 0u
                && link.targetNodeIndex == -1);
    }
}
t.expect(sharedUnsupportedSurfaceParsed
             && sharedUnsupportedSurfaceProjected
             && sharedUnsupportedSurfaceReport.bodyCount == 1u
             && sharedUnsupportedSurfaceReport.failure
                    == DRW_AcisProjectionFailure::NoFailure
             && sharedUnsupportedSurfaceProjections.size() == 1u
             && sharedUnsupportedSurfaceProjections.front()
                    .wireframe.faces.size() == 2u
             && sharedUnsupportedSurfaceProjections.front()
                    .report.unsupportedSurfaceNodeCount == 1u
             && sharedSurfaceReachableCount == 1u
             && sharedSurfaceFaceLinkCount == 2u
             && sharedSurfaceFaceLinksMatch
             && sharedSurfaceOutgoingLinkCount == 1u
             && sharedSurfaceNullSlotRetained
             && std::all_of(
                 sharedUnsupportedSurfaceProjections.front()
                     .wireframe.faces.begin(),
                 sharedUnsupportedSurfaceProjections.front()
                     .wireframe.faces.end(),
                 [](const DRW_AcisFace& face) {
                     return face.surfaceType == DRW_AcisSurface::Spline
                         && !face.hasSurface;
                 })
             && !sharedUnsupportedSurfaceProjections.front()
                    .report.brepValidityChecked,
         "SAB 21800 shared unsupported surface is counted once with incoming links and its raw null pointer row retained");

AcisGraphFixture noUnsupportedSurfaceRowFixture =
    sharedUnsupportedSurfaceFixture;
DRW_SabRecord& noUnsupportedSurfaceRow =
    noUnsupportedSurfaceRowFixture.data.records[
        static_cast<std::size_t>(unsupportedSurface)];
const std::size_t surfacePointerCount = static_cast<std::size_t>(
    std::count_if(noUnsupportedSurfaceRow.tokens.begin(),
                  noUnsupportedSurfaceRow.tokens.end(),
                  [](const DRW_SabToken& token) {
                      return token.tag == DRW_SabTag::Pointer;
                  }));
noUnsupportedSurfaceRow.tokens.erase(
    std::remove_if(noUnsupportedSurfaceRow.tokens.begin(),
                   noUnsupportedSurfaceRow.tokens.end(),
                   [](const DRW_SabToken& token) {
                       return token.tag == DRW_SabTag::Pointer;
                   }),
    noUnsupportedSurfaceRow.tokens.end());
const std::vector<std::uint8_t> noUnsupportedSurfaceRowBytes =
    sab21800FromGraph(noUnsupportedSurfaceRowFixture.data);
DRW_SabData parsedNoUnsupportedSurfaceRow;
const bool noUnsupportedSurfaceRowParsed =
    !noUnsupportedSurfaceRowBytes.empty()
    && drw_parseSab(noUnsupportedSurfaceRowBytes.data(),
                    noUnsupportedSurfaceRowBytes.size(),
                    parsedNoUnsupportedSurfaceRow);
const DRW_AcisModel noUnsupportedSurfaceRowModel =
    drw_buildAcisModel(parsedNoUnsupportedSurfaceRow);
const DRW_AcisModel complexCoedgeIdentityModel =
    drw_buildAcisModel(complexFixture.data);
const std::size_t complexCoedgeIdentityBudget =
    minimumAcisOutputBudget(complexCoedgeIdentityModel);
DRW_SabParseLimits exactComplexCoedgeIdentityBudget;
exactComplexCoedgeIdentityBudget.maxOutputItems =
    complexCoedgeIdentityBudget;
std::vector<DRW_AcisBodyProjection> exactComplexCoedgeIdentityProjections;
DRW_AcisRootedProjectionReport exactComplexCoedgeIdentityReport;
const bool exactComplexCoedgeIdentityProjected =
    complexCoedgeIdentityBudget != std::numeric_limits<std::size_t>::max()
    && drw_extractAcisBodyWireframes(
        complexCoedgeIdentityModel,
        exactComplexCoedgeIdentityProjections,
        exactComplexCoedgeIdentityReport,
        exactComplexCoedgeIdentityBudget);
DRW_SabParseLimits oneUnderComplexCoedgeIdentityBudget;
if (complexCoedgeIdentityBudget
        != std::numeric_limits<std::size_t>::max()
    && complexCoedgeIdentityBudget > 0u) {
    oneUnderComplexCoedgeIdentityBudget.maxOutputItems =
        complexCoedgeIdentityBudget - 1u;
}
std::vector<DRW_AcisBodyProjection>
    rejectedComplexCoedgeIdentityProjections(1u);
DRW_AcisRootedProjectionReport rejectedComplexCoedgeIdentityReport;
const bool oneUnderComplexCoedgeIdentityProjected =
    drw_extractAcisBodyWireframes(
        complexCoedgeIdentityModel,
        rejectedComplexCoedgeIdentityProjections,
        rejectedComplexCoedgeIdentityReport,
        oneUnderComplexCoedgeIdentityBudget);
t.expect(exactComplexCoedgeIdentityProjected
             && exactComplexCoedgeIdentityProjections.size() == 1u
             && !exactComplexCoedgeIdentityProjections.front()
                     .wireframe.faces.empty()
             && exactComplexCoedgeIdentityProjections.front()
                    .wireframe.faces.front().loops[1u]
                    .coedgeNextNodeIndices
                == std::vector<int>{thirdCoedge, fourthCoedge,
                                    root.coedge}
             && exactComplexCoedgeIdentityProjections.front()
                    .wireframe.faces.front().loops[1u]
                    .coedgePreviousNodeIndices
                == std::vector<int>{fourthCoedge, root.coedge,
                                    thirdCoedge}
             && exactComplexCoedgeIdentityProjections.front()
                    .wireframe.faces.front().loops[1u]
                    .coedgePartnerNodeIndices
                == std::vector<int>{secondCoedge, fourthCoedge,
                                    root.coedge}
             && !exactComplexCoedgeIdentityProjections.front()
                    .wireframe.edges.empty()
             && exactComplexCoedgeIdentityProjections.front()
                    .wireframe.edges.front()
                    .coedgePartnerRingNodeIndices
                == std::vector<int>{root.coedge, secondCoedge,
                                    thirdCoedge, fourthCoedge}
             && exactComplexCoedgeIdentityProjections.front()
                    .wireframe.edges.front()
                    .coedgePartnerRingNextNodeIndices
                == std::vector<int>{secondCoedge, thirdCoedge,
                                    fourthCoedge, root.coedge}
             && exactComplexCoedgeIdentityProjections.front()
                    .wireframe.edges.front()
                    .coedgeEdgeUseNodeIndices
                == std::vector<int>{root.coedge, secondCoedge,
                                    fourthCoedge}
             && !exactComplexCoedgeIdentityProjections.front()
                    .wireframe.edges.front()
                    .coedgePartnerRingMatchesEdgeUseIndex
             && !oneUnderComplexCoedgeIdentityProjected
             && rejectedComplexCoedgeIdentityProjections.empty()
             && rejectedComplexCoedgeIdentityReport.failure
                    == DRW_AcisProjectionFailure::ResourceLimit,
         "ACIS coedge next/previous/partner rows fit the exact output budget and refuse one item below it transactionally");
const std::size_t noUnsupportedSurfaceRowBudget =
    minimumAcisOutputBudget(noUnsupportedSurfaceRowModel);
const std::size_t sharedUnsupportedSurfaceBudget =
    minimumAcisOutputBudget(sharedUnsupportedSurfaceModel);
DRW_SabParseLimits oneUnderUnsupportedSurfaceBudget;
if (sharedUnsupportedSurfaceBudget
    != std::numeric_limits<std::size_t>::max()
    && sharedUnsupportedSurfaceBudget > 0u) {
    oneUnderUnsupportedSurfaceBudget.maxOutputItems =
        sharedUnsupportedSurfaceBudget - 1u;
}
std::vector<DRW_AcisBodyProjection>
    rejectedUnsupportedSurfaceBudget(1u);
DRW_AcisRootedProjectionReport rejectedUnsupportedSurfaceBudgetReport;
const bool oneUnderUnsupportedSurfaceBudgetProjected =
    drw_extractAcisBodyWireframes(
        sharedUnsupportedSurfaceModel,
        rejectedUnsupportedSurfaceBudget,
        rejectedUnsupportedSurfaceBudgetReport,
        oneUnderUnsupportedSurfaceBudget);
t.expect(surfacePointerCount == 1u
             && noUnsupportedSurfaceRowParsed
             && noUnsupportedSurfaceRowBudget
                    != std::numeric_limits<std::size_t>::max()
             && sharedUnsupportedSurfaceBudget
                    == noUnsupportedSurfaceRowBudget + 1u
             && !oneUnderUnsupportedSurfaceBudgetProjected
             && rejectedUnsupportedSurfaceBudget.empty()
             && rejectedUnsupportedSurfaceBudgetReport.failure
                    == DRW_AcisProjectionFailure::ResourceLimit,
         "ACIS rooted projection charges the retained unsupported-surface pointer row and refuses one output item below the exact bound");

AcisGraphFixture noSharedUnsupportedCurveRowFixture =
    sharedUnsupportedAcrossBodiesFixture;
DRW_SabRecord& noSharedUnsupportedCurveRow =
    noSharedUnsupportedCurveRowFixture.data.records[
        static_cast<std::size_t>(sharedUnsupportedCurve)];
const std::size_t sharedCurvePointerCount = static_cast<std::size_t>(
    std::count_if(noSharedUnsupportedCurveRow.tokens.begin(),
                  noSharedUnsupportedCurveRow.tokens.end(),
                  [](const DRW_SabToken& token) {
                      return token.tag == DRW_SabTag::Pointer;
                  }));
noSharedUnsupportedCurveRow.tokens.erase(
    std::remove_if(noSharedUnsupportedCurveRow.tokens.begin(),
                   noSharedUnsupportedCurveRow.tokens.end(),
                   [](const DRW_SabToken& token) {
                       return token.tag == DRW_SabTag::Pointer;
                   }),
    noSharedUnsupportedCurveRow.tokens.end());
const std::vector<std::uint8_t> noSharedUnsupportedCurveRowBytes =
    sab21800FromGraph(noSharedUnsupportedCurveRowFixture.data);
DRW_SabData parsedNoSharedUnsupportedCurveRow;
const bool noSharedUnsupportedCurveRowParsed =
    !noSharedUnsupportedCurveRowBytes.empty()
    && drw_parseSab(noSharedUnsupportedCurveRowBytes.data(),
                    noSharedUnsupportedCurveRowBytes.size(),
                    parsedNoSharedUnsupportedCurveRow);
const DRW_AcisModel noSharedUnsupportedCurveRowModel =
    drw_buildAcisModel(parsedNoSharedUnsupportedCurveRow);
const std::size_t noSharedUnsupportedCurveRowBudget =
    minimumAcisOutputBudget(noSharedUnsupportedCurveRowModel);
const std::size_t sharedUnsupportedAcrossBodiesBudget =
    minimumAcisOutputBudget(sharedUnsupportedAcrossBodiesModel);
DRW_SabParseLimits oneUnderSharedUnsupportedAcrossBodiesBudget;
if (sharedUnsupportedAcrossBodiesBudget
    != std::numeric_limits<std::size_t>::max()
    && sharedUnsupportedAcrossBodiesBudget > 0u) {
    oneUnderSharedUnsupportedAcrossBodiesBudget.maxOutputItems =
        sharedUnsupportedAcrossBodiesBudget - 1u;
}
std::vector<DRW_AcisBodyProjection>
    rejectedSharedUnsupportedAcrossBodiesBudget(1u);
DRW_AcisRootedProjectionReport
    rejectedSharedUnsupportedAcrossBodiesBudgetReport;
const bool sharedUnsupportedAcrossBodiesWithinOneUnderBudget =
    drw_extractAcisBodyWireframes(
        sharedUnsupportedAcrossBodiesModel,
        rejectedSharedUnsupportedAcrossBodiesBudget,
        rejectedSharedUnsupportedAcrossBodiesBudgetReport,
        oneUnderSharedUnsupportedAcrossBodiesBudget);
t.expect(sharedCurvePointerCount == 1u
             && noSharedUnsupportedCurveRowParsed
             && noSharedUnsupportedCurveRowBudget
                    != std::numeric_limits<std::size_t>::max()
             && sharedUnsupportedAcrossBodiesBudget
                    == noSharedUnsupportedCurveRowBudget + 2u
             && !sharedUnsupportedAcrossBodiesWithinOneUnderBudget
             && rejectedSharedUnsupportedAcrossBodiesBudget.empty()
             && rejectedSharedUnsupportedAcrossBodiesBudgetReport.failure
                    == DRW_AcisProjectionFailure::ResourceLimit,
         "ACIS output budget charges one shared unsupported-curve pointer row per rooted body and refuses one item below the exact bound");

AcisGraphFixture noOrderedUnsupportedCurveRowFixture =
    orderedUnsupportedCurveFixture;
DRW_SabRecord& noOrderedUnsupportedCurveRow =
    noOrderedUnsupportedCurveRowFixture.data.records[
        static_cast<std::size_t>(orderedUnsupportedCurve)];
const std::size_t orderedUnsupportedCurvePointerCount =
    static_cast<std::size_t>(std::count_if(
        noOrderedUnsupportedCurveRow.tokens.begin(),
        noOrderedUnsupportedCurveRow.tokens.end(),
        [](const DRW_SabToken& token) {
            return token.tag == DRW_SabTag::Pointer;
        }));
noOrderedUnsupportedCurveRow.tokens.erase(
    std::remove_if(noOrderedUnsupportedCurveRow.tokens.begin(),
                   noOrderedUnsupportedCurveRow.tokens.end(),
                   [](const DRW_SabToken& token) {
                       return token.tag == DRW_SabTag::Pointer;
                   }),
    noOrderedUnsupportedCurveRow.tokens.end());
const std::vector<std::uint8_t> noOrderedUnsupportedCurveRowBytes =
    sab21800FromGraph(noOrderedUnsupportedCurveRowFixture.data);
DRW_SabData parsedNoOrderedUnsupportedCurveRow;
const bool noOrderedUnsupportedCurveRowParsed =
    !noOrderedUnsupportedCurveRowBytes.empty()
    && drw_parseSab(noOrderedUnsupportedCurveRowBytes.data(),
                    noOrderedUnsupportedCurveRowBytes.size(),
                    parsedNoOrderedUnsupportedCurveRow);
const DRW_AcisModel noOrderedUnsupportedCurveRowModel =
    drw_buildAcisModel(parsedNoOrderedUnsupportedCurveRow);
const std::size_t noOrderedUnsupportedCurveRowBudget =
    minimumAcisOutputBudget(noOrderedUnsupportedCurveRowModel);
const std::size_t orderedUnsupportedCurveRowBudget =
    minimumAcisOutputBudget(orderedUnsupportedCurveModel);
DRW_SabParseLimits oneUnderOrderedUnsupportedCurveRowBudget;
if (orderedUnsupportedCurveRowBudget
        != std::numeric_limits<std::size_t>::max()
    && orderedUnsupportedCurveRowBudget > 0u) {
    oneUnderOrderedUnsupportedCurveRowBudget.maxOutputItems =
        orderedUnsupportedCurveRowBudget - 1u;
}
std::vector<DRW_AcisBodyProjection>
    rejectedOrderedUnsupportedCurveRowBudget(1u);
DRW_AcisRootedProjectionReport
    rejectedOrderedUnsupportedCurveRowBudgetReport;
const bool orderedUnsupportedCurveRowFitsOneUnderBudget =
    drw_extractAcisBodyWireframes(
        orderedUnsupportedCurveModel,
        rejectedOrderedUnsupportedCurveRowBudget,
        rejectedOrderedUnsupportedCurveRowBudgetReport,
        oneUnderOrderedUnsupportedCurveRowBudget);
t.expect(orderedUnsupportedCurvePointerCount == 3u
             && noOrderedUnsupportedCurveRowParsed
             && noOrderedUnsupportedCurveRowBudget
                    != std::numeric_limits<std::size_t>::max()
             && orderedUnsupportedCurveRowBudget
                    == noOrderedUnsupportedCurveRowBudget + 3u
             && !orderedUnsupportedCurveRowFitsOneUnderBudget
             && rejectedOrderedUnsupportedCurveRowBudget.empty()
             && rejectedOrderedUnsupportedCurveRowBudgetReport.failure
                    == DRW_AcisProjectionFailure::ResourceLimit,
         "ACIS output budget charges every ordered unsupported-curve pointer slot and refuses one item below the exact bound");

const std::size_t noOrderedUnsupportedCurveWorkBudget =
    minimumAcisExtractionWorkUnits(noOrderedUnsupportedCurveRowModel);
const std::size_t orderedUnsupportedCurveWorkBudget =
    minimumAcisExtractionWorkUnits(orderedUnsupportedCurveModel);
DRW_SabParseLimits oneUnderOrderedUnsupportedCurveWorkBudget;
if (orderedUnsupportedCurveWorkBudget
        != std::numeric_limits<std::size_t>::max()
    && orderedUnsupportedCurveWorkBudget > 0u) {
    oneUnderOrderedUnsupportedCurveWorkBudget.maxExtractionWorkUnits =
        orderedUnsupportedCurveWorkBudget - 1u;
}
std::vector<DRW_AcisBodyProjection>
    rejectedOrderedUnsupportedCurveWorkBudget(1u);
DRW_AcisRootedProjectionReport
    rejectedOrderedUnsupportedCurveWorkBudgetReport;
const bool orderedUnsupportedCurveWithinOneUnderWorkBudget =
    drw_extractAcisBodyWireframes(
        orderedUnsupportedCurveModel,
        rejectedOrderedUnsupportedCurveWorkBudget,
        rejectedOrderedUnsupportedCurveWorkBudgetReport,
        oneUnderOrderedUnsupportedCurveWorkBudget);
t.expect(noOrderedUnsupportedCurveWorkBudget
                != std::numeric_limits<std::size_t>::max()
             && orderedUnsupportedCurveWorkBudget
                    == noOrderedUnsupportedCurveWorkBudget + 3u
             && !orderedUnsupportedCurveWithinOneUnderWorkBudget
             && rejectedOrderedUnsupportedCurveWorkBudget.empty()
             && rejectedOrderedUnsupportedCurveWorkBudgetReport.failure
                    == DRW_AcisProjectionFailure::ResourceLimit,
         "ACIS extraction-work budget charges every ordered unsupported-curve pointer slot and refuses one unit below the exact bound");

wireProjectionWorkLimit = DRW_SabParseLimits();
wireProjectionWorkLimit.maxExtractionWorkUnits = 0u;
}

struct WireNonFiniteLocationCase {
    double value;
    const char* label;
};
const std::array<WireNonFiniteLocationCase, 3> wireNonFiniteLocationCases {{
    {std::numeric_limits<double>::quiet_NaN(), "NaN"},
    {std::numeric_limits<double>::infinity(), "+infinity"},
    {-std::numeric_limits<double>::infinity(), "-infinity"}
}};
const std::array<const char*, 3> wireCoordinateNames {{"x", "y", "z"}};

void testAcisWireSafetyZeroBudget(TestContext& t,
    const DRW_AcisModel& parsedComplexModel, bool parsedComplexProjected,
    const DRW_SabParseLimits& wireProjectionWorkLimit) {
    std::vector<DRW_AcisBodyProjection> rejectedWireProjections(1u);
    DRW_AcisRootedProjectionReport rejectedWireProjectionReport;
    const bool wireProjectionWithinZeroBudget = drw_extractAcisBodyWireframes(
        parsedComplexModel, rejectedWireProjections,
        rejectedWireProjectionReport, wireProjectionWorkLimit);
    t.expect(parsedComplexProjected && !wireProjectionWithinZeroBudget
                 && rejectedWireProjections.empty()
                 && rejectedWireProjectionReport.failure
                        == DRW_AcisProjectionFailure::ResourceLimit,
             "parsed complex SAB graph refuses rooted traversal at zero extraction-work budget");
}

void testAcisWireSafetyNonFiniteOrigins(TestContext& t,
    const AcisGraphFixture& complexFixture, const SyntheticAcisBody& root,
    int unsupportedSurface) {
    for (const WireNonFiniteLocationCase& invalidLocation :
         wireNonFiniteLocationCases) {
        for (std::size_t component = 0u; component < wireCoordinateNames.size();
             ++component) {
            AcisGraphFixture invalidLocationFixture = complexFixture;
            bool locationChanged = false;
            for (DRW_SabToken& token : invalidLocationFixture.data.records[
                     static_cast<std::size_t>(root.point0)].tokens) {
                if (token.tag != DRW_SabTag::LocationVec)
                    continue;
                if (component == 0u)
                    token.vec.x = invalidLocation.value;
                else if (component == 1u)
                    token.vec.y = invalidLocation.value;
                else
                  token.vec.z = invalidLocation.value;
                locationChanged = true;
                break;
            }
            const std::vector<std::uint8_t> invalidLocationBytes =
                sab21800FromGraph(invalidLocationFixture.data);
            DRW_SabData invalidLocationSab;
            const bool invalidLocationParsed =
                locationChanged && !invalidLocationBytes.empty() &&
                drw_parseSab(invalidLocationBytes.data(),
                             invalidLocationBytes.size(), invalidLocationSab);
            const DRW_AcisModel invalidLocationModel =
                drw_buildAcisModel(invalidLocationSab);
            std::vector<DRW_AcisBodyProjection> invalidLocationProjections(1u);
            DRW_AcisRootedProjectionReport invalidLocationReport;
            const bool invalidLocationProjected = drw_extractAcisBodyWireframes(
                invalidLocationModel, invalidLocationProjections,
                invalidLocationReport);
            t.expect(invalidLocationParsed && !invalidLocationProjected &&
                         invalidLocationProjections.empty() &&
                         invalidLocationReport.failure ==
                             DRW_AcisProjectionFailure::InvalidModel &&
                         invalidLocationReport.failedNodeIndex == root.point0,
                     std::string("SAB 21800 parser-fed non-finite point ") +
                         invalidLocation.label + " coordinate " +
                         wireCoordinateNames[component] +
                         " refuses rooted projection transactionally");
        }
    }

    for (std::size_t component = 0u; component < wireCoordinateNames.size();
         ++component) {
      for (const WireNonFiniteLocationCase &invalidSurfaceOrigin :
           wireNonFiniteLocationCases) {
        AcisGraphFixture invalidSurfaceFixture = complexFixture;
        double originComponents[] = {0.0, 0.0, 0.0};
        originComponents[component] = invalidSurfaceOrigin.value;
        invalidSurfaceFixture.data
            .records[static_cast<std::size_t>(unsupportedSurface)] = acisRecord(
            "plane-surface",
            {acisPointer(-1),
             acisLocation(originComponents[0], originComponents[1],
                          originComponents[2]),
             acisDirection(0.0, 0.0, 1.0), acisDirection(1.0, 0.0, 0.0)});
        const std::vector<std::uint8_t> invalidSurfaceBytes =
            sab21800FromGraph(invalidSurfaceFixture.data);
        DRW_SabData invalidSurfaceSab;
        const bool invalidSurfaceParsed =
            !invalidSurfaceBytes.empty() &&
            drw_parseSab(invalidSurfaceBytes.data(), invalidSurfaceBytes.size(),
                         invalidSurfaceSab);
        const DRW_AcisModel invalidSurfaceModel =
            drw_buildAcisModel(invalidSurfaceSab);
        std::vector<DRW_AcisBodyProjection> invalidSurfaceProjections(1u);
        DRW_AcisRootedProjectionReport invalidSurfaceReport;
        const bool invalidSurfaceProjected = drw_extractAcisBodyWireframes(
            invalidSurfaceModel, invalidSurfaceProjections,
            invalidSurfaceReport);
        t.expect(invalidSurfaceParsed && !invalidSurfaceProjected &&
                     invalidSurfaceProjections.empty() &&
                     invalidSurfaceReport.failure ==
                         DRW_AcisProjectionFailure::InvalidModel &&
                     invalidSurfaceReport.failedNodeIndex == unsupportedSurface,
                 std::string("SAB 21800 parser-fed non-finite plane origin ") +
                     wireCoordinateNames[component] + " " +
                     invalidSurfaceOrigin.label +
                     " refuses at its surface node transactionally");
      }
    }
}

void testAcisWireSafetyNonFiniteTransforms(TestContext& t,
    const AcisGraphFixture& complexFixture, const SyntheticAcisBody& root) {
    struct WireNonFiniteTransformCase {
        const char* value;
        const char* label;
    };
    const std::array<WireNonFiniteTransformCase, 3> nonFiniteTransformCases {{
        {"nan", "NaN"}, {"inf", "+infinity"}, {"-inf", "-infinity"}
    }};
    const auto checkNonFiniteTransformCandidate = [
        &t, &complexFixture, &root](
            std::size_t componentCount, std::size_t componentIndex,
            const WireNonFiniteTransformCase& invalidTransform) {
            AcisGraphFixture invalidTransformFixture = complexFixture;
            std::string transformLiteral;
            for (std::size_t index = 0u; index < componentCount; ++index) {
                if (index != 0u)
                    transformLiteral += ' ';
                transformLiteral += index == componentIndex
                    ? invalidTransform.value
                    : std::to_string(index + 1u);
            }
            bool transformLiteralChanged = false;
            for (DRW_SabToken& token : invalidTransformFixture.data.records[
                     static_cast<std::size_t>(root.transform)].tokens) {
                if (token.tag == DRW_SabTag::LiteralStr) {
                    token.sval = transformLiteral;
                    transformLiteralChanged = true;
                    break;
                }
            }
            const std::vector<std::uint8_t> invalidTransformBytes =
                sab21800FromGraph(invalidTransformFixture.data);
            DRW_SabData invalidTransformSab;
            const bool invalidTransformParsed = transformLiteralChanged
                && !invalidTransformBytes.empty()
                && drw_parseSab(invalidTransformBytes.data(),
                                invalidTransformBytes.size(),
                                invalidTransformSab);
            const DRW_AcisModel invalidTransformModel =
                drw_buildAcisModel(invalidTransformSab);
            std::vector<DRW_AcisBodyProjection> invalidTransformProjections;
            DRW_AcisRootedProjectionReport invalidTransformReport;
            const bool invalidTransformProjected = drw_extractAcisBodyWireframes(
                invalidTransformModel, invalidTransformProjections,
                invalidTransformReport);
            const bool transformCandidateRefused = invalidTransformProjected
                && invalidTransformProjections.size() == 1u
                && invalidTransformProjections.front().transform.state
                    == DRW_AcisTransformState::Invalid
                && invalidTransformProjections.front().transform
                    .rawLiteralPresent
                && invalidTransformProjections.front().transform.rawLiteral
                    == transformLiteral
                && invalidTransformProjections.front().transform
                    .rawLiteralTokenIndex == 3u
                && !invalidTransformProjections.front().transform
                    .candidateComponentsPresent
                && !invalidTransformProjections.front().report
                    .bodyTransformsApplied
                && invalidTransformReport.failure
                    == DRW_AcisProjectionFailure::NoFailure;
            t.expect(invalidTransformParsed && transformCandidateRefused,
                     std::string("SAB 21800 parser-fed non-finite transform ")
                         + "component " + std::to_string(componentIndex + 1u)
                         + " of " + std::to_string(componentCount) + " "
                         + invalidTransform.label
                         + " remains raw and unapplied with an invalid candidate state");
    };
    for (std::size_t componentIndex = 0u; componentIndex < 12u;
         ++componentIndex) {
        for (const WireNonFiniteTransformCase& invalidTransform :
             nonFiniteTransformCases) {
            checkNonFiniteTransformCandidate(
                12u, componentIndex, invalidTransform);
        }
    }
    for (const WireNonFiniteTransformCase& invalidTransform :
         nonFiniteTransformCases) {
        checkNonFiniteTransformCandidate(13u, 12u, invalidTransform);
    }
}

void testAcisRootedBodyProjectionWireSafetyCases(TestContext& t, const AcisRootedBodyProjectionContext& context) {
    const DRW_AcisModel& parsedComplexModel = context.parsedComplexModel;
    const bool parsedComplexProjected = context.parsedComplexProjected;
    const DRW_SabParseLimits& wireProjectionWorkLimit = context.wireProjectionWorkLimit;
    const AcisGraphFixture& complexFixture = context.fixture;
    const SyntheticAcisBody& root = context.root;
    const int unsupportedCurve = context.unsupportedCurve;
    const int unsupportedSurface = context.unsupportedSurface;
    testAcisWireSafetyZeroBudget(t, parsedComplexModel,
        parsedComplexProjected, wireProjectionWorkLimit);
    testAcisWireSafetyNonFiniteOrigins(
        t, complexFixture, root, unsupportedSurface);
struct WireNonFinitePlaneVectorCase {
  int tag;
  std::size_t occurrence;
  const char *field;
  double value;
  const char *label;
};
const std::array<WireNonFinitePlaneVectorCase, 6> nonFinitePlaneVectorCases{
    {{DRW_SabTag::DirectionVec, 0u, "normal",
      std::numeric_limits<double>::quiet_NaN(), "NaN"},
     {DRW_SabTag::DirectionVec, 0u, "normal",
      std::numeric_limits<double>::infinity(), "+infinity"},
     {DRW_SabTag::DirectionVec, 0u, "normal",
      -std::numeric_limits<double>::infinity(), "-infinity"},
     {DRW_SabTag::DirectionVec, 1u, "U direction",
      std::numeric_limits<double>::quiet_NaN(), "NaN"},
     {DRW_SabTag::DirectionVec, 1u, "U direction",
      std::numeric_limits<double>::infinity(), "+infinity"},
     {DRW_SabTag::DirectionVec, 1u, "U direction",
      -std::numeric_limits<double>::infinity(), "-infinity"}}};
for (std::size_t component = 0u; component < wireCoordinateNames.size();
     ++component) {
  for (const WireNonFinitePlaneVectorCase &invalidPlaneVector :
       nonFinitePlaneVectorCases) {
    AcisGraphFixture invalidPlaneVectorFixture = complexFixture;
    DRW_SabRecord &planeRecord =
        invalidPlaneVectorFixture.data
            .records[static_cast<std::size_t>(unsupportedSurface)];
    planeRecord = acisRecord("plane-surface",
                             {acisPointer(-1), acisLocation(0.0, 0.0, 0.0),
                              acisDirection(0.0, 0.0, 1.0),
                              acisDirection(1.0, 0.0, 0.0)});
    std::size_t matchingVectors = 0;
    bool vectorChanged = false;
    for (DRW_SabToken &token : planeRecord.tokens) {
      if (token.tag != invalidPlaneVector.tag)
        continue;
      if (matchingVectors++ == invalidPlaneVector.occurrence) {
        if (component == 0u)
          token.vec.x = invalidPlaneVector.value;
        else if (component == 1u)
          token.vec.y = invalidPlaneVector.value;
        else
          token.vec.z = invalidPlaneVector.value;
        vectorChanged = true;
        break;
      }
    }
    const std::vector<std::uint8_t> invalidPlaneVectorBytes =
        sab21800FromGraph(invalidPlaneVectorFixture.data);
    DRW_SabData invalidPlaneVectorSab;
    const bool invalidPlaneVectorParsed =
        vectorChanged && !invalidPlaneVectorBytes.empty() &&
        drw_parseSab(invalidPlaneVectorBytes.data(),
                     invalidPlaneVectorBytes.size(), invalidPlaneVectorSab);
    const DRW_AcisModel invalidPlaneVectorModel =
        drw_buildAcisModel(invalidPlaneVectorSab);
    std::vector<DRW_AcisBodyProjection> invalidPlaneVectorProjections(1u);
    DRW_AcisRootedProjectionReport invalidPlaneVectorReport;
    const bool invalidPlaneVectorProjected = drw_extractAcisBodyWireframes(
        invalidPlaneVectorModel, invalidPlaneVectorProjections,
        invalidPlaneVectorReport);
    t.expect(
        invalidPlaneVectorParsed && !invalidPlaneVectorProjected &&
            invalidPlaneVectorProjections.empty() &&
            invalidPlaneVectorReport.failure ==
                DRW_AcisProjectionFailure::InvalidModel &&
            invalidPlaneVectorReport.failedNodeIndex == unsupportedSurface,
        std::string("SAB 21800 parser-fed non-finite plane ") +
            invalidPlaneVector.field + " " + wireCoordinateNames[component] +
            " " + invalidPlaneVector.label +
            " refuses at its surface node transactionally");
  }
}

struct WireNonFiniteStraightCurveVectorCase {
  int tag;
  std::size_t occurrence;
  const char *field;
  double value;
  const char *label;
};
const std::array<WireNonFiniteStraightCurveVectorCase, 6>
    nonFiniteStraightCurveVectorCases{
        {{DRW_SabTag::LocationVec, 0u, "origin",
          std::numeric_limits<double>::quiet_NaN(), "NaN"},
         {DRW_SabTag::LocationVec, 0u, "origin",
          std::numeric_limits<double>::infinity(), "+infinity"},
         {DRW_SabTag::LocationVec, 0u, "origin",
          -std::numeric_limits<double>::infinity(), "-infinity"},
         {DRW_SabTag::DirectionVec, 0u, "direction",
          std::numeric_limits<double>::quiet_NaN(), "NaN"},
         {DRW_SabTag::DirectionVec, 0u, "direction",
          std::numeric_limits<double>::infinity(), "+infinity"},
         {DRW_SabTag::DirectionVec, 0u, "direction",
          -std::numeric_limits<double>::infinity(), "-infinity"}}};
for (std::size_t component = 0u; component < wireCoordinateNames.size();
     ++component) {
  for (const WireNonFiniteStraightCurveVectorCase &invalidCurveVector :
       nonFiniteStraightCurveVectorCases) {
    AcisGraphFixture invalidCurveVectorFixture = complexFixture;
    DRW_SabRecord &curveRecord =
        invalidCurveVectorFixture.data
            .records[static_cast<std::size_t>(unsupportedCurve)];
    curveRecord = acisRecord(
        "straight-curve", {acisPointer(-1), acisLocation(10.0, 20.0, 30.0),
                           acisDirection(1.0, 0.0, 0.0)});
    std::size_t matchingVectors = 0;
    bool vectorChanged = false;
    for (DRW_SabToken &token : curveRecord.tokens) {
      if (token.tag != invalidCurveVector.tag)
        continue;
      if (matchingVectors++ == invalidCurveVector.occurrence) {
        if (component == 0u)
          token.vec.x = invalidCurveVector.value;
        else if (component == 1u)
          token.vec.y = invalidCurveVector.value;
        else
          token.vec.z = invalidCurveVector.value;
        vectorChanged = true;
        break;
      }
    }
    const std::vector<std::uint8_t> invalidCurveVectorBytes =
        sab21800FromGraph(invalidCurveVectorFixture.data);
    DRW_SabData invalidCurveVectorSab;
    const bool invalidCurveVectorParsed =
        vectorChanged && !invalidCurveVectorBytes.empty() &&
        drw_parseSab(invalidCurveVectorBytes.data(),
                     invalidCurveVectorBytes.size(), invalidCurveVectorSab);
    const DRW_AcisModel invalidCurveVectorModel =
        drw_buildAcisModel(invalidCurveVectorSab);
    std::vector<DRW_AcisBodyProjection> invalidCurveVectorProjections(1u);
    DRW_AcisRootedProjectionReport invalidCurveVectorReport;
    const bool invalidCurveVectorProjected = drw_extractAcisBodyWireframes(
        invalidCurveVectorModel, invalidCurveVectorProjections,
        invalidCurveVectorReport);
    t.expect(
        invalidCurveVectorParsed && !invalidCurveVectorProjected &&
            invalidCurveVectorProjections.empty() &&
            invalidCurveVectorReport.failure ==
                DRW_AcisProjectionFailure::InvalidModel &&
            invalidCurveVectorReport.failedNodeIndex == unsupportedCurve,
        std::string("SAB 21800 parser-fed non-finite straight-curve ") +
            invalidCurveVector.field + " " + wireCoordinateNames[component] +
            " " + invalidCurveVector.label +
            " refuses rooted projection transactionally");
  }
}

struct WireEllipseFiniteField {
  int tag;
  std::size_t occurrence;
  int component;
  const char *name;
};
const std::array<WireEllipseFiniteField, 10> ellipseFiniteFields{
    {{DRW_SabTag::LocationVec, 0u, 0, "center"},
     {DRW_SabTag::LocationVec, 0u, 1, "center"},
     {DRW_SabTag::LocationVec, 0u, 2, "center"},
     {DRW_SabTag::DirectionVec, 0u, 0, "normal"},
     {DRW_SabTag::DirectionVec, 0u, 1, "normal"},
     {DRW_SabTag::DirectionVec, 0u, 2, "normal"},
     {DRW_SabTag::DirectionVec, 1u, 0, "major axis"},
     {DRW_SabTag::DirectionVec, 1u, 1, "major axis"},
     {DRW_SabTag::DirectionVec, 1u, 2, "major axis"},
     {DRW_SabTag::Double, 0u, -1, "ratio"}}};
for (const WireEllipseFiniteField &finiteField : ellipseFiniteFields) {
  for (const WireNonFiniteLocationCase &invalidValue :
       wireNonFiniteLocationCases) {
    AcisGraphFixture invalidEllipseFixture = complexFixture;
    DRW_SabRecord &ellipseRecord =
        invalidEllipseFixture.data
            .records[static_cast<std::size_t>(unsupportedCurve)];
    ellipseRecord = acisRecord(
        "ellipse-curve", {acisPointer(-1), acisLocation(0.0, 0.0, 5.0),
                          acisDirection(0.0, 0.0, 1.0),
                          acisDirection(3.0, 0.0, 0.0), acisDouble(0.5)});
    std::size_t matchingFields = 0;
    bool fieldChanged = false;
    for (DRW_SabToken &token : ellipseRecord.tokens) {
      if (token.tag != finiteField.tag)
        continue;
      if (matchingFields++ != finiteField.occurrence)
        continue;
      if (finiteField.component < 0) {
        token.dval = invalidValue.value;
      } else if (finiteField.component == 0) {
        token.vec.x = invalidValue.value;
      } else if (finiteField.component == 1) {
        token.vec.y = invalidValue.value;
      } else {
        token.vec.z = invalidValue.value;
      }
      fieldChanged = true;
      break;
    }
    const std::vector<std::uint8_t> invalidEllipseBytes =
        sab21800FromGraph(invalidEllipseFixture.data);
    DRW_SabData invalidEllipseSab;
    const bool invalidEllipseParsed =
        fieldChanged && !invalidEllipseBytes.empty() &&
        drw_parseSab(invalidEllipseBytes.data(), invalidEllipseBytes.size(),
                     invalidEllipseSab);
    const DRW_AcisModel invalidEllipseModel =
        drw_buildAcisModel(invalidEllipseSab);
    std::vector<DRW_AcisBodyProjection> invalidEllipseProjections(1u);
    DRW_AcisRootedProjectionReport invalidEllipseReport;
    const bool invalidEllipseProjected = drw_extractAcisBodyWireframes(
        invalidEllipseModel, invalidEllipseProjections,
        invalidEllipseReport);
    t.expect(invalidEllipseParsed && !invalidEllipseProjected &&
                 invalidEllipseProjections.empty() &&
                 invalidEllipseReport.failure ==
                     DRW_AcisProjectionFailure::InvalidModel &&
                 invalidEllipseReport.failedNodeIndex == unsupportedCurve,
             std::string("SAB 21800 parser-fed non-finite ellipse ") +
                 finiteField.name + " " +
                 (finiteField.component >= 0
                      ? wireCoordinateNames[static_cast<std::size_t>(
                            finiteField.component)] +
                            std::string(" ")
                      : std::string()) +
                 invalidValue.label +
                 " refuses rooted projection transactionally");
  }
}

struct WireSurfaceFiniteField {
  const char *surfaceType;
  int tag;
  std::size_t occurrence;
  bool vector;
  const char *name;
};
const std::array<WireSurfaceFiniteField, 11> surfaceFiniteFields{
    {{"cone-surface", DRW_SabTag::LocationVec, 0u, true, "origin"},
     {"cone-surface", DRW_SabTag::DirectionVec, 0u, true, "axis"},
     {"cone-surface", DRW_SabTag::DirectionVec, 1u, true, "major axis"},
     {"cone-surface", DRW_SabTag::Double, 0u, false, "ratio"},
     {"cone-surface", DRW_SabTag::Double, 1u, false, "sine angle"},
     {"cone-surface", DRW_SabTag::Double, 2u, false, "cosine angle"},
     {"torus-surface", DRW_SabTag::LocationVec, 0u, true, "center"},
     {"torus-surface", DRW_SabTag::DirectionVec, 0u, true, "axis"},
     {"torus-surface", DRW_SabTag::Double, 0u, false, "major radius"},
     {"torus-surface", DRW_SabTag::Double, 1u, false, "minor radius"},
     {"torus-surface", DRW_SabTag::DirectionVec, 1u, true, "U direction"}}};
for (const WireSurfaceFiniteField &finiteField : surfaceFiniteFields) {
  const std::size_t componentCount =
      finiteField.vector ? wireCoordinateNames.size() : 1u;
  for (std::size_t component = 0u; component < componentCount;
       ++component) {
    for (const WireNonFiniteLocationCase &invalidValue :
         wireNonFiniteLocationCases) {
      AcisGraphFixture invalidSurfaceFixture = complexFixture;
      std::vector<DRW_SabToken> surfaceTokens{acisPointer(-1)};
      if (std::string(finiteField.surfaceType) == "cone-surface") {
        surfaceTokens.insert(surfaceTokens.end(),
                             {acisLocation(0.0, 0.0, 0.0),
                              acisDirection(0.0, 0.0, 1.0),
                              acisDirection(1.0, 0.0, 0.0), acisDouble(0.5),
                              acisDouble(0.3), acisDouble(0.95)});
      } else if (std::string(finiteField.surfaceType) == "torus-surface") {
        surfaceTokens.insert(surfaceTokens.end(),
                             {acisLocation(0.0, 0.0, 0.0),
                              acisDirection(0.0, 0.0, 1.0),
                              acisDouble(10.0), acisDouble(2.0),
                              acisDirection(1.0, 0.0, 0.0)});
      } else {
        surfaceTokens.insert(surfaceTokens.end(),
                             {acisLocation(0.0, 0.0, 0.0),
                              acisDirection(0.0, 0.0, 1.0),
                              acisDouble(10.0), acisDouble(2.0)});
      }
      DRW_SabRecord &surfaceRecord =
          invalidSurfaceFixture.data
              .records[static_cast<std::size_t>(unsupportedSurface)];
      surfaceRecord =
          acisRecord(finiteField.surfaceType, std::move(surfaceTokens));
      std::size_t matchingFields = 0;
      bool fieldChanged = false;
      for (DRW_SabToken &token : surfaceRecord.tokens) {
        if (token.tag != finiteField.tag)
          continue;
        if (matchingFields++ != finiteField.occurrence)
          continue;
        if (!finiteField.vector)
          token.dval = invalidValue.value;
        else if (component == 0u)
          token.vec.x = invalidValue.value;
        else if (component == 1u)
          token.vec.y = invalidValue.value;
        else
          token.vec.z = invalidValue.value;
        fieldChanged = true;
        break;
      }
      const std::vector<std::uint8_t> invalidSurfaceBytes =
          sab21800FromGraph(invalidSurfaceFixture.data);
      DRW_SabData invalidSurfaceSab;
      const bool invalidSurfaceParsed =
          fieldChanged && !invalidSurfaceBytes.empty() &&
          drw_parseSab(invalidSurfaceBytes.data(),
                       invalidSurfaceBytes.size(), invalidSurfaceSab);
      const DRW_AcisModel invalidSurfaceModel =
          drw_buildAcisModel(invalidSurfaceSab);
      std::vector<DRW_AcisBodyProjection> invalidSurfaceProjections(1u);
      DRW_AcisRootedProjectionReport invalidSurfaceReport;
      const bool invalidSurfaceProjected = drw_extractAcisBodyWireframes(
          invalidSurfaceModel, invalidSurfaceProjections,
          invalidSurfaceReport);
      t.expect(invalidSurfaceParsed && !invalidSurfaceProjected &&
                   invalidSurfaceProjections.empty() &&
                   invalidSurfaceReport.failure ==
                       DRW_AcisProjectionFailure::InvalidModel &&
                   invalidSurfaceReport.failedNodeIndex ==
                       unsupportedSurface,
               std::string("SAB 21800 parser-fed non-finite ") +
                   finiteField.surfaceType + " " + finiteField.name +
                   (finiteField.vector
                        ? std::string(" ") + wireCoordinateNames[component]
                        : std::string()) +
                   " " + invalidValue.label +
                   " refuses at its surface node transactionally");
    }
  }
}

for (std::size_t controlPointComponent = 0u; controlPointComponent < 6u;
     ++controlPointComponent) {
  for (const WireNonFiniteLocationCase &invalidValue :
       wireNonFiniteLocationCases) {
    AcisGraphFixture invalidIntcurveFixture = complexFixture;
    DRW_SabRecord &intcurveRecord =
        invalidIntcurveFixture.data
            .records[static_cast<std::size_t>(unsupportedCurve)];
    intcurveRecord =
        acisRecord("intcurve-curve",
                   {acisPointer(-1), acisEntityType("nubs"), acisInteger(2),
                    acisDouble(0.0), acisDouble(1.0), acisDouble(7.0),
                    acisDouble(8.0), acisDouble(9.0), acisDouble(10.0),
                    acisDouble(11.0), acisDouble(12.0)});
    std::size_t doubleOccurrence = 0u;
    bool controlPointChanged = false;
    for (DRW_SabToken &token : intcurveRecord.tokens) {
      if (token.tag != DRW_SabTag::Double)
        continue;
      const std::size_t currentDouble = doubleOccurrence++;
      if (currentDouble != controlPointComponent + 2u)
        continue;
      token.dval = invalidValue.value;
      controlPointChanged = true;
      break;
    }
    const std::vector<std::uint8_t> invalidIntcurveBytes =
        sab21800FromGraph(invalidIntcurveFixture.data);
    DRW_SabData invalidIntcurveSab;
    const bool invalidIntcurveParsed =
        controlPointChanged && !invalidIntcurveBytes.empty() &&
        drw_parseSab(invalidIntcurveBytes.data(),
                     invalidIntcurveBytes.size(), invalidIntcurveSab);
    const DRW_AcisModel invalidIntcurveModel =
        drw_buildAcisModel(invalidIntcurveSab);
    std::vector<DRW_AcisBodyProjection> invalidIntcurveProjections(1u);
    DRW_AcisRootedProjectionReport invalidIntcurveReport;
    const bool invalidIntcurveProjected = drw_extractAcisBodyWireframes(
        invalidIntcurveModel, invalidIntcurveProjections,
        invalidIntcurveReport);
    const std::string intcurveLabel =
        std::string("SAB 21800 parser-fed non-finite intcurve ") +
        "control point component " + std::to_string(controlPointComponent) +
        " " + invalidValue.label;
    t.expect(controlPointChanged,
             intcurveLabel + " targets a control-point token");
    t.expect(invalidIntcurveParsed, intcurveLabel + " parses and builds");
    t.expect(!invalidIntcurveProjected &&
                 invalidIntcurveProjections.empty() &&
                 invalidIntcurveReport.failure ==
                     DRW_AcisProjectionFailure::InvalidModel &&
                 invalidIntcurveReport.failedNodeIndex == unsupportedCurve,
             intcurveLabel + " refuses rooted projection transactionally");
  }
}

    testAcisWireSafetyNonFiniteTransforms(t, complexFixture, root);
}
}
